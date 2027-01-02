/**
 * \file src/scene_reader.hpp
 * \brief Reads a scene for every version of glbsketch, beside the thread that shows it.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#ifndef GLBSKETCH_VIEWER_SCENE_READER_HPP
#define GLBSKETCH_VIEWER_SCENE_READER_HPP

#include "file_watch.hpp"
#include "library.hpp"

#include <glbsketch/scene.hpp>

#include <chrono>
#include <future>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace viewer {

/**
 * \class SceneReader
 * \brief Reads one file on a thread of its own, and again whenever it is written again.
 */
class SceneReader {
public:
    /// A file that was read.
    struct Read {
        /// As one plug-in read it.
        struct ByPlugin {
            std::shared_ptr<const Library>      library;
            std::shared_ptr<const LibraryScene> scene;
            std::string                         problem; //!< Why there is no scene.
        };

        std::optional<glbsketch::Scene> scene;
        std::string                     problem; //!< Why there is no scene.
        std::vector<ByPlugin>           others;
    };

    void open(const std::string& file); //!< In place of the last, which is given no more.
    void again();                       //!< The file is read once more, if there is one: a plug-in was loaded.

    /// Begins reading when it is time to, for \p plugins too. To be called often. \return What was read, once.
    [[nodiscard]] std::optional<Read> update(const std::vector<std::shared_ptr<const Library>>& plugins);

    [[nodiscard]] const std::string& file() const noexcept { return m_file; }
    [[nodiscard]] bool               isReading() const noexcept { return m_reading.valid(); }

private:
    std::string                           m_file;
    std::optional<FileWatch>              m_watch;
    std::chrono::steady_clock::time_point m_looked;
    bool                                  m_toRead = false;
    std::future<Read>                     m_reading;
    std::string                           m_readingFile;
};

} // namespace viewer

#endif // GLBSKETCH_VIEWER_SCENE_READER_HPP
