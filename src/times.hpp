/**
 * \file src/times.hpp
 * \brief Times of one thing done many times.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#ifndef GLBSKETCH_VIEWER_TIMES_HPP
#define GLBSKETCH_VIEWER_TIMES_HPP

#include <algorithm>
#include <vector>

namespace viewer {

/// In milliseconds.
struct Times {
    double best = 0, median = 0, worst = 0;
};

/// \param took At least one.
[[nodiscard]] inline Times timesOf(std::vector<double> took)
{
    std::ranges::sort(took);
    return {took.front(), took[took.size() / 2], took.back()};
}

} // namespace viewer

#endif // GLBSKETCH_VIEWER_TIMES_HPP
