/**
 * \file src/drawing_inside.hpp
 * \brief What a glbsketch tells of how it made a drawing.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#ifndef GLBSKETCH_VIEWER_DRAWING_INSIDE_HPP
#define GLBSKETCH_VIEWER_DRAWING_INSIDE_HPP

#include <array>
#include <cstdint>
#include <vector>

namespace viewer {

/// Milliseconds each stage of a drawing took.
struct Stages {
    double looking = 0; //!< What each ray meets, and the shadow and the occlusion there.
    double lines   = 0;
    double pixels  = 0; //!< Gathering the rays into the picture.
};

/// The inside of one drawing. The pictures are empty when they were not asked for, or the version has none.
struct DrawingInside {
    Stages                            stages;
    std::vector<float>                distance; //!< Metres, for each pixel; infinity where nothing is.
    std::vector<std::array<float, 3>> facing;   //!< The way the surface there faces, one long; no length where nothing is.
    std::vector<std::uint8_t>         strays;   //!< Lines taken away with a stray ray,
    std::vector<std::uint8_t>         slivers;  //!< and for being too near to a stronger one.
};

/// How near a pixel is to having a line: from the limits on there is one.
struct Gap {
    float turn = 0, turnOfLine = 0; //!< Degrees between the surfaces there.
    float step = 0, stepOfLine = 0; //!< Metres one stands before the other.
};

} // namespace viewer

#endif // GLBSKETCH_VIEWER_DRAWING_INSIDE_HPP
