/**
 * \file src/file_watch.hpp
 * \brief Tells when a file was written again.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#ifndef GLBSKETCH_VIEWER_FILE_WATCH_HPP
#define GLBSKETCH_VIEWER_FILE_WATCH_HPP

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

namespace viewer {

/**
 * \class FileWatch
 * \brief Tells when a file was written again, and only once the writing seems done: two looks in a row find it the same.
 */
class FileWatch {
public:
    explicit FileWatch(const std::string& name); //!< A path in UTF-8. Made before the file is read, it misses nothing written since.

    /// Looks at the file. \return Whether it is another than it was, told once. One that is not there is not told.
    [[nodiscard]] bool changed();

private:
    /// What a file written again has otherwise.
    struct Stamp {
        std::filesystem::file_time_type when;
        std::uintmax_t                  size = 0;

        bool operator==(const Stamp&) const = default;
    };

    [[nodiscard]] std::optional<Stamp> look() const;

    std::filesystem::path m_path;
    std::optional<Stamp>  m_told, m_last; //!< As it was told last, and as it was at the last look.
};

} // namespace viewer

#endif // GLBSKETCH_VIEWER_FILE_WATCH_HPP
