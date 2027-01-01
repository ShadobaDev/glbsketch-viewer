/**
 * \file src/drawing_part.hpp
 * \brief One part of a drawing, to be looked at alone.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#ifndef GLBSKETCH_VIEWER_DRAWING_PART_HPP
#define GLBSKETCH_VIEWER_DRAWING_PART_HPP

#include <glbsketch/drawing.hpp>

#include <string>

namespace viewer {

/// What of a drawing is shown.
enum class Part {
    All,       //!< \see coloured
    Ink,
    Shade,
    Occlusion,
    Grid,
    Seen,      //!< Whose surface is there, of the things told apart,
    Lined,     //!< and whose line.
};

/**
 * \brief \p part of \p drawing as RGB row by row: the more of it, the darker, just as the bytes are; what is told apart in the colours of k_paints.
 * All: the drawing coloured, the things told apart filled. A part it does not have is white.
 */
[[nodiscard]] std::string partOf(const glbsketch::Drawing& drawing, Part part);

} // namespace viewer

#endif // GLBSKETCH_VIEWER_DRAWING_PART_HPP
