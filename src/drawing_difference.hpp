/**
 * \file src/drawing_difference.hpp
 * \brief What two drawings of one shot differ in.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#ifndef GLBSKETCH_VIEWER_DRAWING_DIFFERENCE_HPP
#define GLBSKETCH_VIEWER_DRAWING_DIFFERENCE_HPP

#include "drawing_part.hpp"

#include <glbsketch/drawing.hpp>

#include <cstddef>
#include <string>

namespace viewer {

/// How much two drawings differ.
struct Difference {
    std::size_t pixels = 0; //!< So many have any byte of any part otherwise,
    int         most   = 0; //!< by so much at most, of 255; whose a pixel is differs by 255.
};

/// Parts only one of them has are not compared: a version may not know them. \throws std::invalid_argument when they are of two sizes.
[[nodiscard]] Difference differenceOf(const glbsketch::Drawing& first, const glbsketch::Drawing& second);

/**
 * \brief Where \p second has more of \p part than \p first, red; where less, blue; the lines of the first under it, pale, to tell the place by.
 *
 * As RGB row by row. However small a difference is, it is seen. All: the part that differs most at each pixel. Of one size, or it throws as differenceOf() does.
 */
[[nodiscard]] std::string differencePicture(const glbsketch::Drawing& first, const glbsketch::Drawing& second, Part part);

} // namespace viewer

#endif // GLBSKETCH_VIEWER_DRAWING_DIFFERENCE_HPP
