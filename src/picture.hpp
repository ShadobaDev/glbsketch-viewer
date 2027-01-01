/**
 * \file src/picture.hpp
 * \brief Makes a drawing into a file an assistant can be shown.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2026-12-30
 *
 * \copyright Copyright (c) 2026 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#ifndef GLBSKETCH_VIEWER_PICTURE_HPP
#define GLBSKETCH_VIEWER_PICTURE_HPP

#include <glbsketch/drawing.hpp>

#include <array>
#include <span>
#include <string>
#include <string_view>

namespace viewer {

using Colour = std::array<float, 3>; //!< Red, green and blue, 0 to 255.

/// What things are filled with when asked for, told by their names.
struct Paint {
    const char* name;
    Colour      colour;
};
inline constexpr std::array<Paint, 12> k_paints{{{"red", {230, 25, 75}}, {"green", {60, 180, 75}}, {"yellow", {255, 225, 25}}, {"blue", {67, 99, 216}}, {"orange", {245, 130, 49}}, {"purple", {145, 30, 180}},
                                                 {"cyan", {66, 212, 244}}, {"magenta", {240, 50, 230}}, {"lime", {191, 239, 69}}, {"pink", {250, 190, 212}}, {"teal", {70, 153, 144}}, {"brown", {154, 99, 36}}}};

/**
 * \brief The drawing's parts coloured, as RGB row by row: its lines, its grid, its shadow and its occlusion.
 * \param fills Of the drawing's first subjects, in their order: the paper under them has these colours.
 */
[[nodiscard]] std::string coloured(const glbsketch::Drawing& drawing, std::span<const Colour> fills = {});

/**
 * \brief Pictures of one size put on a sheet, row by row, a line between them.
 * \param columns How many go in a row, one at least. A last row with fewer is filled up with grey.
 * \param[in,out] width, height Of one picture; then of the sheet.
 */
[[nodiscard]] std::string sheetOf(std::span<const std::string> pictures, int columns, int& width, int& height);

constexpr int k_between = 4; //!< Pixels between the pictures of a sheet.

/// An RGB picture as the bytes of a PNG.
[[nodiscard]] std::string pngOf(int width, int height, const std::string& rgb);

[[nodiscard]] std::string base64Of(std::string_view bytes);

} // namespace viewer

#endif // GLBSKETCH_VIEWER_PICTURE_HPP
