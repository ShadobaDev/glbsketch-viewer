/**
 * \file src/picture_view.hpp
 * \brief The picture in the window, and what the mouse does on it.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#ifndef GLBSKETCH_VIEWER_PICTURE_VIEW_HPP
#define GLBSKETCH_VIEWER_PICTURE_VIEW_HPP

#include "camera_mover.hpp"
#include "gui.hpp"
#include "picture_zoom.hpp"
#include "workbench.hpp"

#include <imgui.h>

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace viewer {

/**
 * \class PictureView
 * \brief Shows a workbench's picture, lets the mouse and the keys move its camera, and tells what is under the pointer.
 */
class PictureView {
public:
    PictureView(Workbench& bench, SDL_Window* window, SDL_Renderer* renderer) : m_bench(bench), m_window(window), m_renderer(renderer) {}

    /// Fills what is left of Dear ImGui's window. The workbench has a scene. \param by How far the mouse went since the last time.
    void show(ImVec2 by);

    [[nodiscard]] bool        walks() const noexcept { return m_mover.walks(); } //!< The keys send nothing while they are held: it is to be shown again at once.
    [[nodiscard]] std::string takePicked() { return std::exchange(m_picked, {}); } //!< The thing clicked with the right button, once; else nothing.
    void                      resetZoom() { m_zoom.reset(); }

private:
    void                      upload();
    void                      zoom(ImVec2 density, ImVec2 corner, ImVec2 room, ImVec2 by, bool over, bool holds);
    void                      lookUnder(ImVec2 shownAt, ImVec2 shownSize, ImVec2 at);
    [[nodiscard]] std::string underPointer(ImVec2 place) const;

    Workbench&                             m_bench;
    SDL_Window*                            m_window;
    SDL_Renderer*                          m_renderer;
    std::unique_ptr<SDL_Texture, Closer>   m_texture;
    std::shared_ptr<const ColouredPicture> m_uploaded; //!< What is in it.

    CameraMover                    m_mover;
    ImVec2                         m_size; //!< The whole picture's, in pixels.
    PictureZoom                    m_zoom;
    bool                           m_slides = false; //!< The enlarged picture, with the pointer.
    std::optional<glbsketch::Seen> m_under;          //!< What was under the pointer when it was at m_pointer,
    ImVec2                         m_pointer;
    std::optional<std::size_t>     m_underOf;        //!< and the shot was this one of Workbench::changes(). None: it is to be looked for.
    std::optional<Gap>                m_gap;            //!< There,
    std::weak_ptr<const LibraryScene> m_gapBy;          //!< as this one tells.
    std::string                       m_picked;
};

} // namespace viewer

#endif // GLBSKETCH_VIEWER_PICTURE_VIEW_HPP
