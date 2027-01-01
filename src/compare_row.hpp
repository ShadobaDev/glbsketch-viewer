/**
 * \file src/compare_row.hpp
 * \brief What is told of a version of glbsketch beside the others: reckoned here, shown by CompareStrip.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#ifndef GLBSKETCH_VIEWER_COMPARE_ROW_HPP
#define GLBSKETCH_VIEWER_COMPARE_ROW_HPP

#include "drawing_inside.hpp"
#include "version_list.hpp"

#include <optional>
#include <string>
#include <vector>

namespace viewer {

/// Times are medians, in milliseconds; there is none of what was not drawn or not measured.
struct CompareRow {
    std::string           name;             //!< Short: the glbsketch in it, and the folder a plug-in was built in.
    std::optional<double> took;
    std::optional<double> more;             //!< Than the first of the two compared, as a share of its time: -0.1 is a tenth less. None for that one.
    bool                  measured = false; //!< Drawn more than once, and so was the first: what \ref more tells can be relied on.
    std::optional<Stages> stages;           //!< None either of a version that does not tell them.
    std::optional<double> shade, occlusion; //!< What each costs.
};

/// One for each of \p versions, in their order.
[[nodiscard]] std::vector<CompareRow> rowsOf(const VersionList& versions);

} // namespace viewer

#endif // GLBSKETCH_VIEWER_COMPARE_ROW_HPP
