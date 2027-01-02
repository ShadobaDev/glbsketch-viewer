/**
 * \file src/camera_mover.cpp
 * \brief Moves a camera by the mouse and the keys, as in a game.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#include "camera_mover.hpp"

#include <glbsketch/camera.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace viewer {

namespace {

using glbsketch::Camera;
using glbsketch::Vec3;

constexpr float k_turn       = 2;     //!< A drag across the picture turns by so many times what the camera takes in,
constexpr float k_widestTurn = 90;    //!< but for a lens wider than this, in degrees.
constexpr float k_orbit      = 0.3f;  //!< Degrees a pixel, going round a thing.
constexpr float k_pace       = 1.5f;  //!< Metres a second,
constexpr float k_fastest    = 3;     //!< at most so many times faster,
constexpr float k_softly = 0.25f, k_untilFaster = 1.5f; //!< after so many seconds.
constexpr float k_longestStep  = 0.1f; //!< Seconds one step stands for at most, however long a frame took.
constexpr float k_nearer = 0.14f, k_farther = 0.16f;    //!< A share of the way to what is under the pointer, a notch.
constexpr float k_nothingThere = 3;    //!< Metres to what a gesture is about where nothing is.
constexpr float k_degree       = std::numbers::pi_v<float> / 180;

Vec3 aheadOf(const Camera& camera, float metres)
{
    const float yaw = camera.yaw * k_degree, pitch = camera.pitch * k_degree;
    return {camera.at.x + std::sin(yaw) * std::cos(pitch) * metres, camera.at.y + std::cos(yaw) * std::cos(pitch) * metres, camera.at.z + std::sin(pitch) * metres};
}

/// 1 with \p more down, -1 with \p less, by either of their keys.
float way(ImGuiKey more, ImGuiKey moreToo, ImGuiKey less, ImGuiKey lessToo)
{
    const auto down = [](ImGuiKey a, ImGuiKey b) { return ImGui::IsKeyDown(a) || ImGui::IsKeyDown(b) ? 1.0f : 0.0f; };
    return down(more, moreToo) - down(less, lessToo);
}

} // namespace

std::optional<glbsketch::Seen> seenUnder(const glbsketch::Scene& scene, const glbsketch::Shot& shot, ImVec2 corner, ImVec2 size, ImVec2 at)
{
    const float x = (at.x - corner.x) / size.x, y = (at.y - corner.y) / size.y;
    if (!(x >= 0 && x <= 1 && y >= 0 && y <= 1)) // nor is a pointer that is nowhere
        return std::nullopt;
    return glbsketch::seenAt(scene, shot, size.x / size.y, x, y);
}

bool CameraMover::move(const glbsketch::Scene& scene, glbsketch::Shot& shot, const Hand& hand)
{
    bool moved = drag(scene, shot, hand);
    if (const float notches = ImGui::GetIO().MouseWheel; hand.over && notches != 0) {
        const auto  seen  = seenUnder(scene, shot, hand.corner, hand.size, ImGui::GetMousePos());
        const float share = notches > 0 ? 1 - std::pow(1 - k_nearer, notches) : k_farther * notches;
        shot.camera       = glbsketch::neared(shot.camera, seen ? seen->point : aheadOf(shot.camera, k_nothingThere), share);
        moved             = true;
    }
    return walk(shot.camera) || moved;
}

bool CameraMover::drag(const glbsketch::Scene& scene, glbsketch::Shot& shot, const Hand& hand)
{
    Camera& camera = shot.camera;
    m_clicked      = false;
    if (!hand.holds) {
        m_clicked = m_mode != Mode::None && !m_moved;
        m_mode    = Mode::None;
        return false;
    }
    if (m_mode == Mode::None) {
        const auto seen = seenUnder(scene, shot, hand.corner, hand.size, ImGui::GetMousePos());
        m_distance      = seen ? seen->distance : k_nothingThere;
        m_pivot         = seen ? seen->point : aheadOf(camera, k_nothingThere);
        m_mode          = !ImGui::IsMouseDown(ImGuiMouseButton_Middle) ? Mode::Look : ImGui::GetIO().KeyShift ? Mode::Slide : Mode::Orbit;
        m_moved         = false;
        return false;
    }
    const auto dragged = [](ImGuiMouseButton button) { return ImGui::IsMouseDragging(button); };
    m_moved            = m_moved || dragged(ImGuiMouseButton_Left) || dragged(ImGuiMouseButton_Middle) || dragged(ImGuiMouseButton_Right);
    if (!m_moved || (hand.by.x == 0 && hand.by.y == 0))
        return false;
    const float wide = std::max(hand.size.x, hand.size.y), takenIn = std::min(camera.width, k_widestTurn);
    if (m_mode == Mode::Look) {
        const float turn = takenIn / wide * k_turn;
        camera           = glbsketch::turned(camera, hand.by.x * turn, -hand.by.y * turn);
    } else if (m_mode == Mode::Orbit) {
        camera = glbsketch::orbited(camera, m_pivot, hand.by.x * k_orbit, -hand.by.y * k_orbit);
    } else {
        const float metres = 2 * std::tan(takenIn * k_degree / 2) * m_distance / wide; // a pixel
        camera             = glbsketch::slid(camera, -hand.by.x * metres, hand.by.y * metres);
    }
    return true;
}

bool CameraMover::walk(Camera& camera)
{
    const ImGuiIO& io = ImGui::GetIO();
    const bool     writes = io.WantTextInput || io.KeyCtrl || io.KeyAlt || io.KeySuper;
    const float    ahead  = writes ? 0 : way(ImGuiKey_W, ImGuiKey_UpArrow, ImGuiKey_S, ImGuiKey_DownArrow);
    const float    right  = writes ? 0 : way(ImGuiKey_D, ImGuiKey_RightArrow, ImGuiKey_A, ImGuiKey_LeftArrow);
    const float    up     = writes ? 0 : way(ImGuiKey_E, ImGuiKey_PageUp, ImGuiKey_Q, ImGuiKey_PageDown);
    const float    all    = std::hypot(ahead, right, up);
    if (all < 1) {
        m_walked = 0;
        return false;
    }
    const float seconds = std::min(io.DeltaTime, k_longestStep);
    m_walked += seconds;
    const float fast   = std::min(1.0f, m_walked / k_softly) * std::clamp(1 + m_walked - k_untilFaster, 1.0f, k_fastest);
    const float metres = k_pace * fast * seconds / all;
    camera = io.KeyShift ? glbsketch::walked(camera, 0, right * metres, (ahead + up) * metres) // as in Platemaker: ahead and back are up and down then
                         : glbsketch::walked(camera, ahead * metres, right * metres, up * metres);
    return true;
}

} // namespace viewer
