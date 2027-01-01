/**
 * \file src/version_list.hpp
 * \brief The versions of glbsketch that draw a scene, and the two of them that are compared.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#ifndef GLBSKETCH_VIEWER_VERSION_LIST_HPP
#define GLBSKETCH_VIEWER_VERSION_LIST_HPP

#include "drawing_difference.hpp"
#include "drawing_thread.hpp"
#include "file_watch.hpp"
#include "library.hpp"
#include "scene_reader.hpp"

#include <glbsketch/drawing.hpp>
#include <glbsketch/scene.hpp>

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace viewer {

/// A version of glbsketch, and what it did last.
struct Version {
    std::string                                         file; //!< The plug-in's; empty of the one built in.
    std::shared_ptr<const Library>              library;
    std::shared_ptr<const LibraryScene>         scene;   //!< None until it has read it.
    std::optional<FileWatch>                    watch;   //!< Of the plug-in: built again, it is loaded again.
    std::string                                         problem;
    std::optional<DrawingThread::Drawn>         drawn;   //!< Of the last picture, when it had a part in it.
    std::optional<Difference>                   differs; //!< From the first one, when both drew the picture whole.
};

/// Which of the two chosen versions is shown.
enum class View { First, Second, Difference };

/**
 * \class VersionList
 * \brief The versions of glbsketch there are, each with the scene as it read it and what it drew last. Two of them are chosen to be compared.
 */
class VersionList {
public:
    VersionList(); //!< With the one built in, which stays and is the first.

    /**
     * \brief Loads the plug-in \p file, or loads it again, and chooses it as the second.
     * \return False when one that is there could not be loaded again: it stays as it was, and tells why.
     * \throws std::runtime_error when a new one cannot be loaded.
     */
    bool load(const std::string& file);
    void remove(std::size_t at);
    [[nodiscard]] std::vector<std::string> changed(); //!< The plug-ins built again since the last time.

    void choose(std::size_t first, std::size_t second);
    void setView(View view) noexcept { m_view = view; }

    /// \name The scene, as each has read it
    /// \{
    void forgetScene();
    void setScene(const glbsketch::Scene& scene, const std::vector<SceneReader::Read::ByPlugin>& others);
    /// \}

    /// Each takes what it drew; what is not in \p picture was not drawn.
    void take(DrawingThread::Picture picture);

    [[nodiscard]] const std::vector<Version>& all() const noexcept { return m_versions; }
    [[nodiscard]] std::size_t                 first() const noexcept { return m_first; }
    [[nodiscard]] std::size_t                 second() const noexcept { return m_second; }
    [[nodiscard]] View                        view() const noexcept { return m_view; }

    [[nodiscard]] std::vector<std::shared_ptr<const Library>> plugins() const;
    [[nodiscard]] const Version&                              shown() const { return m_versions[m_view == View::First ? m_first : m_second]; } //!< Of the difference, the second.
    [[nodiscard]] const glbsketch::Drawing*                   firstDrawing() const; //!< Null when it was not drawn.
    [[nodiscard]] const glbsketch::Drawing*                   shownDrawing() const; //!< The same, of shown().

private:
    void compare(bool isWhole);

    std::vector<Version> m_versions;
    std::size_t          m_first = 0, m_second = 0;
    View                 m_view    = View::First;
    bool                 m_isWhole = false; //!< The last picture is, and may be compared.
};

} // namespace viewer

#endif // GLBSKETCH_VIEWER_VERSION_LIST_HPP
