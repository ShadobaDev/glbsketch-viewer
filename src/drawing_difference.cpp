/**
 * \file src/drawing_difference.cpp
 * \brief What two drawings of one shot differ in.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#include "drawing_difference.hpp"

#include "picture.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <stdexcept>
#include <vector>

namespace viewer {

namespace {

constexpr int k_most = 255;

/// A part both have, and how it is compared.
struct Pair {
    const std::vector<std::uint8_t>*first, *second;
    bool                            tells = false; //!< Its bytes say whose, not how much.

    /// How much more the second has at \p i: -255 to 255.
    [[nodiscard]] int at(std::size_t i) const
    {
        const int by = (*second)[i] - (*first)[i];
        return !tells || by == 0 ? by : k_most;
    }
};

std::vector<Pair> pairsOf(const glbsketch::Drawing& first, const glbsketch::Drawing& second, Part part)
{
    if (first.width != second.width || first.height != second.height)
        throw std::invalid_argument("Two drawings of different sizes cannot be compared.");
    std::vector<Pair> out;
    const auto        add = [&](Part one, std::vector<std::uint8_t> glbsketch::Drawing::*bytes, bool tells = false) {
        if ((part == Part::All || part == one) && !(first.*bytes).empty() && !(second.*bytes).empty())
            out.push_back({&(first.*bytes), &(second.*bytes), tells});
    };
    add(Part::Ink, &glbsketch::Drawing::ink);
    add(Part::Shade, &glbsketch::Drawing::shade);
    add(Part::Occlusion, &glbsketch::Drawing::occlusion);
    add(Part::Grid, &glbsketch::Drawing::grid);
    add(Part::Seen, &glbsketch::Drawing::seen, true);
    add(Part::Lined, &glbsketch::Drawing::lined, true);
    return out;
}

/// The largest of them at \p i, with its sign.
int largestAt(const std::vector<Pair>& pairs, std::size_t i)
{
    int out = 0;
    for (const Pair& pair : pairs)
        if (const int by = pair.at(i); std::abs(by) > std::abs(out))
            out = by;
    return out;
}

} // namespace

Difference differenceOf(const glbsketch::Drawing& first, const glbsketch::Drawing& second)
{
    const auto pairs = pairsOf(first, second, Part::All);
    Difference out;
    for (std::size_t i = 0; i < first.ink.size(); ++i) {
        const int by = std::abs(largestAt(pairs, i));
        out.pixels += by > 0 ? 1 : 0;
        out.most = std::max(out.most, by);
    }
    return out;
}

std::string differencePicture(const glbsketch::Drawing& first, const glbsketch::Drawing& second, Part part)
{
    constexpr Colour k_paper{255, 255, 255}, k_more{220, 20, 30}, k_less{20, 70, 230};
    constexpr float  k_pale = 0.2f, k_leastSeen = 0.35f; // of a line, and of a difference of one
    const auto       pairs = pairsOf(first, second, part);
    std::string      out(first.ink.size() * k_paper.size(), 0);
    for (std::size_t i = 0; i < first.ink.size(); ++i) {
        const int   by    = largestAt(pairs, i);
        const float line  = static_cast<float>(first.ink[i]) / k_most * k_pale;
        const float share = by == 0 ? 0 : k_leastSeen + (1 - k_leastSeen) * static_cast<float>(std::abs(by)) / k_most;
        for (std::size_t c = 0; c < k_paper.size(); ++c) {
            const float under               = k_paper[c] * (1 - line);
            out[i * k_paper.size() + c] = static_cast<char>(static_cast<std::uint8_t>(under + ((by > 0 ? k_more : k_less)[c] - under) * share));
        }
    }
    return out;
}

} // namespace viewer
