/**
 * \file src/file_watch.cpp
 * \brief Tells when a file was written again.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#include "file_watch.hpp"

#include <system_error>
#include <utility>

namespace viewer {

FileWatch::FileWatch(const std::string& name) : m_path(std::u8string(name.begin(), name.end())), m_told(look()), m_last(m_told) {}

bool FileWatch::changed()
{
    const auto now  = look();
    const bool done = std::exchange(m_last, now) == now;
    if (!now || !done || now == m_told)
        return false;
    m_told = now;
    return true;
}

std::optional<FileWatch::Stamp> FileWatch::look() const
{
    std::error_code noTime, noSize;
    const Stamp     out{std::filesystem::last_write_time(m_path, noTime), std::filesystem::file_size(m_path, noSize)};
    return noTime || noSize ? std::nullopt : std::optional(out);
}

} // namespace viewer
