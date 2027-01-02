/**
 * \file src/picture_zoom.cpp
 * \brief Where a picture lies in the room it is shown in, and how enlarged.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#include "picture_zoom.hpp"

#include <algorithm>
#include <cmath>

namespace viewer {

namespace {

constexpr int k_most = 32;

} // namespace

PictureZoom::Place PictureZoom::place(ImVec2 picture, ImVec2 corner, ImVec2 room) const
{
    const float  times = m_times > 0 ? static_cast<float>(m_times) : std::min({1.0f, room.x / picture.x, room.y / picture.y});
    const ImVec2 size{picture.x * times, picture.y * times};
    // On whole pixels of the screen, or the picture would be blurred between them.
    return {{std::round(corner.x + room.x / 2 - m_middle.x * size.x), std::round(corner.y + room.y / 2 - m_middle.y * size.y)}, size};
}

void PictureZoom::step(bool nearer, ImVec2 picture, ImVec2 corner, ImVec2 room, ImVec2 at)
{
    const Place  before = place(picture, corner, room);
    const ImVec2 there{(at.x - before.corner.x) / before.size.x, (at.y - before.corner.y) / before.size.y};
    // From whole, the first step is the first that enlarges it: one pixel to one may be as it is.
    const int first = before.size.x < picture.x ? 1 : 2;
    m_times         = nearer ? std::min(m_times == 0 ? first : m_times * 2, k_most) : m_times / 2;
    if (m_times == 0) {
        reset();
        return;
    }
    const float times = static_cast<float>(m_times);
    m_middle          = {std::clamp(there.x + (corner.x + room.x / 2 - at.x) / (picture.x * times), 0.0f, 1.0f),
                         std::clamp(there.y + (corner.y + room.y / 2 - at.y) / (picture.y * times), 0.0f, 1.0f)};
}

void PictureZoom::slide(ImVec2 by, ImVec2 picture)
{
    if (m_times == 0)
        return;
    const float times = static_cast<float>(m_times);
    m_middle          = {std::clamp(m_middle.x - by.x / (picture.x * times), 0.0f, 1.0f), std::clamp(m_middle.y - by.y / (picture.y * times), 0.0f, 1.0f)};
}

} // namespace viewer
