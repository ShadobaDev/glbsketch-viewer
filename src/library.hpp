/**
 * \file src/library.hpp
 * \brief A glbsketch that draws: the one built into the program, or one loaded from a plug-in.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#ifndef GLBSKETCH_VIEWER_LIBRARY_HPP
#define GLBSKETCH_VIEWER_LIBRARY_HPP

#include "drawing_inside.hpp"

#include <glbsketch/drawing.hpp>
#include <glbsketch/scene.hpp>
#include <glbsketch/shot.hpp>

#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <stop_token>
#include <string>

struct GlbsketchPlugin;

namespace viewer {

/**
 * \class Library
 * \brief One version of glbsketch, built in or loaded. All are reached the same way, by glbsketch_plugin.h, so that none has an advantage when they are measured.
 */
class Library {
public:
    [[nodiscard]] static std::shared_ptr<const Library> builtIn();

    /**
     * \brief Loads the plug-in \p file, a path in UTF-8. It is code, and runs.
     *
     * A copy of it is loaded, in the system's folder for temporary files: the file itself may be built again meanwhile. The copy goes when the library does.
     * \throws std::runtime_error when it is no plug-in, or one made for another window.
     */
    [[nodiscard]] static std::shared_ptr<const Library> load(const std::string& file);

    ~Library();
    Library(const Library&)            = delete;
    Library& operator=(const Library&) = delete;

    [[nodiscard]] std::string name() const;       //!< Its version, compiler and build.
    [[nodiscard]] bool measures() const noexcept; //!< Built so that its times say something.
    [[nodiscard]] bool isBuiltIn() const noexcept { return !m_loaded; }
    [[nodiscard]] bool tellsInside() const noexcept; //!< \see DrawingInside. Not every version does.

private:
    friend class LibraryScene;
    struct Loaded;

    Library();

    std::unique_ptr<Loaded> m_loaded;
    const GlbsketchPlugin*  m_edge = nullptr;
};

/**
 * \class LibraryScene
 * \brief A scene as one library has read it, to be drawn by it.
 */
class LibraryScene {
public:
    /// \throws std::runtime_error when \p library does not read it.
    LibraryScene(std::shared_ptr<const Library> library, std::span<const std::byte> glb, const glbsketch::Limits& limits);
    explicit LibraryScene(const glbsketch::Scene& scene); //!< Of the library built in, which has read it already.
    ~LibraryScene();
    LibraryScene(const LibraryScene&)            = delete;
    LibraryScene& operator=(const LibraryScene&) = delete;

    [[nodiscard]] const std::shared_ptr<const Library>& library() const noexcept { return m_library; }

    /// As glbsketch::draw(), but what is wrong is a std::runtime_error. A part this version does not know is empty.
    [[nodiscard]] std::optional<glbsketch::Drawing> draw(const glbsketch::Shot& shot, const glbsketch::DrawOptions& options, const std::stop_token& stop = {}) const;

    /// The same drawing, and its inside in \p inside. \param pictures Whether its pictures are wanted; they take a little time.
    [[nodiscard]] std::optional<glbsketch::Drawing> draw(const glbsketch::Shot& shot, const glbsketch::DrawOptions& options, const std::stop_token& stop, bool pictures,
                                                         DrawingInside& inside) const;

    /// At a pixel. Nothing where nothing is, or when this version does not tell.
    [[nodiscard]] std::optional<Gap> gapAt(const glbsketch::Shot& shot, const glbsketch::DrawOptions& options, int x, int y) const;

private:
    std::shared_ptr<const Library> m_library;
    void*                          m_scene = nullptr;
};

} // namespace viewer

#endif // GLBSKETCH_VIEWER_LIBRARY_HPP
