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

template <typename ColourOf>
std::string painted(std::size_t pixels, const std::vector<std::uint8_t>& part, ColourOf colourOf)
{
    std::string out(pixels * k_bytes, static_cast<char>(static_cast<std::uint8_t>(k_paper[0])));
    for (std::size_t i = 0; i < part.size(); ++i) {
        const Colour colour = colourOf(part[i]);
        for (std::size_t c = 0; c < k_bytes; ++c)
            out[i * k_bytes + c] = static_cast<char>(static_cast<std::uint8_t>(colour[c]));
    }
    return out;
}

} // namespace

std::string partOf(const glbsketch::Drawing& drawing, Part part)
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
    case Part::All: break;
    }
    return coloured(drawing, fillsFor(drawing.seen));
}

} // namespace viewer
