/**
 * \file src/scene_reader.cpp
 * \brief Reads a scene beside the thread that shows it.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#include "scene_reader.hpp"

#include "scene_file.hpp"

#include <cstddef>
#include <exception>
#include <utility>

namespace viewer {

namespace {

using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

constexpr auto k_look = 500ms; //!< Between two looks at the file.

/// Larger scenes than an assistant's are drawn here: how glbsketch holds in them is to be seen.
constexpr glbsketch::Limits k_limits{.bytes = std::size_t{4} << 30, .triangles = 100'000'000};

SceneReader::Read readFor(const std::string& file, const std::vector<std::shared_ptr<const Library>>& plugins)
{
    SceneReader::Read out;
    try {
        const auto bytes = readBytes(file, k_limits);
        out.scene        = sceneIn(bytes, file, k_limits);
        for (const auto& library : plugins) {
            try {
                out.others.push_back({library, std::make_shared<LibraryScene>(library, bytes, k_limits), {}});
            } catch (const std::exception& e) {
                out.others.push_back({library, nullptr, e.what()});
            }
        }
    } catch (const std::exception& e) {
        out.problem = e.what();
    }
    return out;
}

} // namespace

void SceneReader::open(const std::string& file)
{
    m_file = file;
    m_watch.emplace(file);
    m_toRead = true;
}

void SceneReader::again()
{
    m_toRead = m_toRead || !m_file.empty();
}

std::optional<SceneReader::Read> SceneReader::update(const std::vector<std::shared_ptr<const Library>>& plugins)
{
    if (m_watch && Clock::now() - m_looked > k_look) {
        m_looked = Clock::now();
        m_toRead = m_watch->changed() || m_toRead;
    }
    std::optional<Read> out;
    if (m_reading.valid() && m_reading.wait_for(0s) == std::future_status::ready) {
        Read got = m_reading.get();
        if (m_readingFile == m_file) // else another was opened meanwhile
            out = std::move(got);
    }
    if (m_toRead && !m_reading.valid()) {
        m_toRead      = false;
        m_readingFile = m_file;
        m_reading     = std::async(std::launch::async, readFor, m_file, plugins);
    }
    return out;
}

} // namespace viewer
