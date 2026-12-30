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

#include <string>
#include <string_view>

namespace viewer {

/// The drawing's parts coloured, as RGB row by row: the colours of glbsketch's own tool.
[[nodiscard]] std::string coloured(const glbsketch::Drawing& drawing);

/// An RGB picture as the bytes of a PNG.
[[nodiscard]] std::string pngOf(int width, int height, const std::string& rgb);

[[nodiscard]] std::string base64Of(std::string_view bytes);

} // namespace viewer

#endif // GLBSKETCH_VIEWER_PICTURE_HPP
