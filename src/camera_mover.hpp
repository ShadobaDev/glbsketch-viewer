/**
 * \file src/camera_mover.hpp
 * \brief Moves a camera by the mouse and the keys, as in a game.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#ifndef GLBSKETCH_VIEWER_CAMERA_MOVER_HPP
#define GLBSKETCH_VIEWER_CAMERA_MOVER_HPP

#include <glbsketch/drawing.hpp>
#include <glbsketch/scene.hpp>
#include <glbsketch/shot.hpp>

#include <imgui.h>

#include <optional>

namespace viewer {

/**
 * \class CameraMover
 * \brief Moves a shot's camera by what Dear ImGui tells of the mouse and the keys.
 *
 * Dragging looks round, W A S D or the arrows walk, E and Q go up and down, and the wheel comes nearer to what is under the pointer. The middle button goes round it,
 * and with Shift slides along the picture.
 */
class CameraMover {
public:
    /// Where the picture is, and what the mouse did on it since the last time.
    struct Hand {
        ImVec2 corner, size;    //!< Of the picture.
        ImVec2 by;              //!< How far the mouse went, even where the pointer could go no farther.
        bool   over   = false;  //!< The pointer is on the picture,
        bool   holds  = false;  //!< or a button pressed on it is still down.
    };

    /// Call it once a frame, right after the item the picture is. \return Whether the camera moved.
    bool move(const glbsketch::Scene& scene, glbsketch::Shot& shot, const Hand& hand);

    /// The head turns: the pointer is to be hidden and held, or it would stop at the screen's edge.
    [[nodiscard]] bool looksRound() const noexcept { return m_mode == Mode::Look && m_moved; }
    [[nodiscard]] bool walks() const noexcept { return m_walked > 0; }
    /// The last button let go had moved nothing: it was a click.
    [[nodiscard]] bool clicked() const noexcept { return m_clicked; }

private:
    enum class Mode { None, Look, Orbit, Slide };

    bool drag(const glbsketch::Scene& scene, glbsketch::Shot& shot, const Hand& hand);
    bool walk(glbsketch::Camera& camera);

    Mode             m_mode  = Mode::None;
    bool             m_moved = false, m_clicked = false;
    glbsketch::Vec3  m_pivot;        //!< What was under the pointer when it was pressed,
    float            m_distance = 0; //!< and how far.
    float            m_walked   = 0; //!< For how long, in seconds.
};

/// What \p shot has under the pointer \p at, in a picture at \p corner of \p size.
[[nodiscard]] std::optional<glbsketch::Seen> seenUnder(const glbsketch::Scene& scene, const glbsketch::Shot& shot, ImVec2 corner, ImVec2 size, ImVec2 at);

} // namespace viewer

#endif // GLBSKETCH_VIEWER_CAMERA_MOVER_HPP
