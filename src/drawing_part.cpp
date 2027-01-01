/**
 * \file src/drawing_part.cpp
 * \brief One part of a drawing, to be looked at alone.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#include "drawing_part.hpp"

#include "picture.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace viewer {

namespace {

constexpr Colour      k_paper{255, 255, 255};
constexpr std::size_t k_bytes = k_paper.size();

/// Of the things told apart, in their order: the paints over and over.
std::vector<Colour> fillsFor(const std::vector<std::uint8_t>& whose)
{
    std::vector<Colour> out(whose.empty() ? 0 : *std::ranges::max_element(whose));
    for (std::size_t i = 0; i < out.size(); ++i)
        out[i] = k_paints[i % k_paints.size()].colour;
    return out;
}

template <typename Value, typename ColourOf>
std::string painted(std::size_t pixels, const std::vector<Value>& part, ColourOf colourOf)
{
    std::string out(pixels * k_bytes, static_cast<char>(static_cast<std::uint8_t>(k_paper[0])));
    for (std::size_t i = 0; i < part.size(); ++i) {
        const Colour colour = colourOf(part[i]);
        for (std::size_t c = 0; c < k_bytes; ++c)
            out[i * k_bytes + c] = static_cast<char>(static_cast<std::uint8_t>(colour[c]));
    }
    return out;
}

/// The nearest is black and the farthest nearly white. By how many times farther, not by how much: a street and a cup are both told.
std::string distancePicture(const std::vector<float>& distance, std::size_t pixels)
{
    constexpr float k_farthest = 230; // not as white as where there is nothing
    float           near = INFINITY, far = 0;
    for (const float d : distance)
        if (std::isfinite(d)) {
            near = std::min(near, d);
            far  = std::max(far, d);
        }
    const float times = far > near && near > 0 ? std::log(far / near) : 1;
    return painted(pixels, distance, [&](float d) {
        if (!std::isfinite(d))
            return k_paper;
        const float grey = near > 0 ? std::round(std::log(d / near) / times * k_farthest) : 0;
        return Colour{grey, grey, grey};
    });
}

/// Red for x, green for y, blue for z: full where it faces that way, none where it faces the other.
std::string facingPicture(const std::vector<std::array<float, 3>>& facing, std::size_t pixels)
{
    return painted(pixels, facing, [](const std::array<float, 3>& way) {
        constexpr float k_half = 127.5f, k_none = 0.5f; // a way is one long, and that of nothing has no length
        const auto      part   = [](float share) { return std::round((share + 1) * k_half); };
        return std::hypot(way[0], way[1], way[2]) < k_none ? k_paper : Colour{part(way[0]), part(way[1]), part(way[2])};
    });
}

std::string takenPicture(const std::vector<std::uint8_t>& ink, const DrawingInside& inside)
{
    constexpr Colour         k_stray{220, 20, 30}, k_sliver{20, 70, 230};
    constexpr float          k_pale = 3; // times paler than the ink
    std::vector<std::size_t> places(inside.strays.size());
    for (std::size_t i = 0; i < places.size(); ++i)
        places[i] = i;
    return painted(ink.size(), places, [&](std::size_t i) {
        const float line = std::round(ink[i] / k_pale);
        return inside.strays[i] > 0 ? k_stray : inside.slivers[i] > 0 ? k_sliver : Colour{k_paper[0] - line, k_paper[1] - line, k_paper[2] - line};
    });
}

} // namespace

std::string partOf(const glbsketch::Drawing& drawing, const DrawingInside& inside, Part part)
{
    const std::size_t pixels = drawing.ink.size();
    const auto        grey   = [&](const std::vector<std::uint8_t>& bytes) {
        return painted(pixels, bytes, [](std::uint8_t much) { return Colour{k_paper[0] - much, k_paper[1] - much, k_paper[2] - much}; });
    };
    const auto whose = [&](const std::vector<std::uint8_t>& bytes) {
        return painted(pixels, bytes, [fills = fillsFor(bytes)](std::uint8_t who) { return who == 0 ? k_paper : fills[who - 1u]; });
    };
    switch (part) {
    case Part::Ink: return grey(drawing.ink);
    case Part::Shade: return grey(drawing.shade);
    case Part::Occlusion: return grey(drawing.occlusion);
    case Part::Grid: return grey(drawing.grid);
    case Part::Seen: return whose(drawing.seen);
    case Part::Lined: return whose(drawing.lined);
    case Part::Distance: return distancePicture(inside.distance, pixels);
    case Part::Facing: return facingPicture(inside.facing, pixels);
    case Part::Taken: return takenPicture(drawing.ink, inside);
    case Part::All: break;
    }
    return coloured(drawing, fillsFor(drawing.seen));
}

} // namespace viewer
