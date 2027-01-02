/**
 * \file src/picture_view.cpp
 * \brief Shows the picture and moves its camera.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#include "picture_view.hpp"

#include <cmath>
#include <cstdint>
#include <format>
#include <vector>

namespace viewer {

namespace {

constexpr float k_millimetres = 1000; //!< In a metre.

std::string nameOf(const glbsketch::Object& object)
{
    return object.version.empty() ? object.name : object.name + '@' + object.version;
}

/// Writes \p text over the picture, its lower left corner at \p at.
void tell(ImDrawList& list, ImVec2 at, const std::string& text)
{
    constexpr ImU32 k_back = IM_COL32(40, 40, 50, 210);
    const ImVec2    pad = ImGui::GetStyle().WindowPadding, size = ImGui::CalcTextSize(text.c_str());
    list.AddRectFilled({at.x, at.y - size.y - 2 * pad.y}, {at.x + size.x + 2 * pad.x, at.y}, k_back);
    list.AddText({at.x + pad.x, at.y - size.y - pad.y}, IM_COL32_WHITE, text.c_str());
}

} // namespace

/// The picture, a pixel of it to a pixel of the screen once the camera stands, or enlarged.
void PictureView::show(ImVec2 by)
{
    const ImVec2       room = ImGui::GetContentRegionAvail(), density = ImGui::GetIO().DisplayFramebufferScale;
    const PictureSize& size = k_sizes[m_bench.sizeChosen()];
    const ImVec2       wanted{size.width > 0 ? static_cast<float>(size.width) : std::floor(room.x * density.x), size.height > 0 ? static_cast<float>(size.height) : std::floor(room.y * density.y)};
    if (wanted.x < 1 || wanted.y < 1)
        return;
    m_size = wanted;
    m_bench.setSize(static_cast<int>(wanted.x), static_cast<int>(wanted.y));
    const ImVec2 corner = ImGui::GetCursorScreenPos(), end{corner.x + room.x, corner.y + room.y}, at = ImGui::GetMousePos();
    ImGui::InvisibleButton("shown", room, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonMiddle | ImGuiButtonFlags_MouseButtonRight);
    const bool over = ImGui::IsItemHovered(), holds = ImGui::IsItemActive();
    zoom(density, corner, room, by, over, holds);

    const auto   placed = m_zoom.place(m_size, {corner.x * density.x, corner.y * density.y}, {room.x * density.x, room.y * density.y});
    const ImVec2 shownAt{placed.corner.x / density.x, placed.corner.y / density.y}, shownSize{placed.size.x / density.x, placed.size.y / density.y};
    const bool   isFree = !m_slides && !ImGui::GetIO().KeyCtrl; // else the picture is meant, not the camera
    if (m_mover.move(*m_bench.scene(), m_bench.shot(), {.corner = shownAt, .size = shownSize, .by = by, .over = over && isFree, .holds = holds && !m_slides}))
        m_bench.touch();
    if (SDL_GetWindowRelativeMouseMode(m_window) != m_mover.looksRound())
        SDL_SetWindowRelativeMouseMode(m_window, m_mover.looksRound());
    m_bench.ask();
    upload();

    ImDrawList& list = *ImGui::GetWindowDrawList();
    if (m_uploaded) {
        const ImGuiPlatformIO& backend = ImGui::GetPlatformIO();
        if (m_zoom.times() > 0 && !m_bench.isCoarse())
            list.AddCallback(backend.DrawCallback_SetSamplerNearest, nullptr);
        list.AddImage(static_cast<ImTextureID>(reinterpret_cast<std::intptr_t>(m_texture.get())), shownAt, {shownAt.x + shownSize.x, shownAt.y + shownSize.y});
        list.AddCallback(backend.DrawCallback_SetSamplerLinear, nullptr);
    }
    if (over && !m_bench.isMoving())
        lookUnder(shownAt, shownSize, at);
    if (over && !m_bench.isMoving())
        tell(list, {corner.x, end.y}, underPointer({(at.x - shownAt.x) / shownSize.x, (at.y - shownAt.y) / shownSize.y}));
    if (m_mover.clicked() && ImGui::IsMouseReleased(ImGuiMouseButton_Right) && m_under)
        m_picked = m_bench.scene()->objects()[m_under->object].name;
}

/// Finds what is under the pointer \p at, when it is not known yet: not at every frame, as it may go through the whole scene.
void PictureView::lookUnder(ImVec2 shownAt, ImVec2 shownSize, ImVec2 at)
{
    const auto shown = m_bench.versions().shown().scene;
    const bool moved = m_underOf != m_bench.changes() || at.x != m_pointer.x || at.y != m_pointer.y;
    if (moved)
        m_under = seenUnder(*m_bench.scene(), m_bench.shot(), shownAt, shownSize, at);
    if (moved || m_gapBy.lock() != shown)
        m_gap = m_bench.gapAt(static_cast<int>((at.x - shownAt.x) / shownSize.x * m_size.x), static_cast<int>((at.y - shownAt.y) / shownSize.y * m_size.y));
    m_gapBy   = shown;
    m_pointer = at;
    m_underOf = m_bench.changes();
}

/// Gives the screen the workbench's picture, when it is another than it has.
void PictureView::upload()
{
    constexpr int k_bytes = 3;
    if (m_uploaded == m_bench.picture())
        return;
    m_uploaded = m_bench.picture();
    if (!m_uploaded)
        return;
    if (!m_texture || m_texture->w != m_uploaded->width || m_texture->h != m_uploaded->height)
        m_texture.reset(orThrow(SDL_CreateTexture(m_renderer, SDL_PIXELFORMAT_RGB24, SDL_TEXTUREACCESS_STATIC, m_uploaded->width, m_uploaded->height)));
    orThrow(SDL_UpdateTexture(m_texture.get(), nullptr, m_uploaded->rgb.data(), m_uploaded->width * k_bytes));
}

/// With Ctrl, the wheel enlarges the picture and dragging slides it. \p density: the screen's pixels to a unit of \p room.
void PictureView::zoom(ImVec2 density, ImVec2 corner, ImVec2 room, ImVec2 by, bool over, bool holds)
{
    const ImGuiIO& io = ImGui::GetIO();
    if (ImGui::IsItemActivated())
        m_slides = io.KeyCtrl;
    m_slides = m_slides && holds;
    if (m_slides && (by.x != 0 || by.y != 0)) {
        m_zoom.slide({by.x * density.x, by.y * density.y}, m_size);
        m_underOf.reset();
    }
    if (over && io.KeyCtrl && io.MouseWheel != 0) {
        m_zoom.step(io.MouseWheel > 0, m_size, {corner.x * density.x, corner.y * density.y}, {room.x * density.x, room.y * density.y}, {io.MousePos.x * density.x, io.MousePos.y * density.y});
        m_underOf.reset();
    }
}

/// What is at \p place of the picture, 0 to 1: the thing, and how much of each part is on the pixel.
std::string PictureView::underPointer(ImVec2 place) const
{
    std::string                     out     = m_under ? std::format("{}, {:.2f} m", nameOf(m_bench.scene()->objects()[m_under->object]), m_under->distance) : "nothing";
    const glbsketch::Drawing* const drawing = m_bench.versions().shownDrawing();
    if (!drawing || m_bench.isCoarse())
        return out;
    const int x = static_cast<int>(std::floor(place.x * static_cast<float>(drawing->width))), y = static_cast<int>(std::floor(place.y * static_cast<float>(drawing->height)));
    if (x < 0 || y < 0 || x >= drawing->width || y >= drawing->height)
        return out;
    out += std::format("   pixel {}, {}:", x, y);
    const std::size_t               at    = static_cast<std::size_t>(y) * static_cast<std::size_t>(drawing->width) + static_cast<std::size_t>(x);
    const glbsketch::Drawing* const other = m_bench.versions().view() == View::Difference ? m_bench.versions().firstDrawing() : nullptr;
    const auto                      add   = [&](const char* name, std::vector<std::uint8_t> glbsketch::Drawing::*part) {
        if ((drawing->*part).empty())
            return;
        out += std::format(" {} ", name);
        if (other && !(other->*part).empty() && (other->*part)[at] != (drawing->*part)[at])
            out += std::format("{}, now ", (other->*part)[at]);
        out += std::format("{}", (drawing->*part)[at]);
    };
    add("ink", &glbsketch::Drawing::ink);
    add("shade", &glbsketch::Drawing::shade);
    add("occlusion", &glbsketch::Drawing::occlusion);
    add("grid", &glbsketch::Drawing::grid);
    if (const DrawingInside& inside = m_bench.versions().shown().drawn->inside; !inside.strays.empty() && (inside.strays[at] > 0 || inside.slivers[at] > 0))
        out += inside.strays[at] > 0 ? "   a line went with a stray ray" : "   a line went, too near to a stronger one";
    if (m_gap)
        out += std::format("   turn {:.1f} of {:.1f} degrees, step {:.1f} of {:.1f} mm", m_gap->turn, m_gap->turnOfLine, m_gap->step * k_millimetres, m_gap->stepOfLine * k_millimetres);
    if (m_zoom.times() > 0)
        out += std::format("   enlarged {} times", m_zoom.times());
    return out;
}

} // namespace viewer
