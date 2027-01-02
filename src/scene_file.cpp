/**
 * \file src/scene_file.cpp
 * \brief Reads a scene from a file on the disk.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#include "scene_file.hpp"

#include <filesystem>
#include <format>
#include <fstream>
#include <ios>
#include <stdexcept>
#include <system_error>

namespace viewer {

std::vector<std::byte> readBytes(const std::string& name, const glbsketch::Limits& limits)
{
    const std::filesystem::path path(std::u8string(name.begin(), name.end()));
    std::error_code             failed;
    if (!std::filesystem::is_regular_file(path, failed)) // a pipe would be waited on for ever
        throw std::runtime_error("There is no file " + name + ". Give its whole path.");
    const auto size = std::filesystem::file_size(path, failed);
    if (!failed && size > limits.bytes)
        throw std::runtime_error(std::format("{} is larger than {} MB.", name, limits.bytes >> 20));
    std::ifstream          file(path, std::ios::binary);
    std::vector<std::byte> bytes(failed ? 0 : static_cast<std::size_t>(size));
    if (failed || !file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())))
        throw std::runtime_error("Could not read " + name + ". If it is being written, try again.");
    return bytes;
}

glbsketch::Scene readScene(const std::string& name, const glbsketch::Limits& limits)
{
    return sceneIn(readBytes(name, limits), name, limits);
}

glbsketch::Scene sceneIn(std::span<const std::byte> bytes, const std::string& name, const glbsketch::Limits& limits)
{
    try {
        return glbsketch::Scene::read(bytes, limits);
    } catch (const glbsketch::SceneError& e) {
        throw std::runtime_error(name + ": " + e.what() + " If it is being written, try again.");
    }
}

} // namespace viewer
