/**
 * \file src/things.hpp
 * \brief The things of a scene, each with all its versions.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#ifndef GLBSKETCH_VIEWER_THINGS_HPP
#define GLBSKETCH_VIEWER_THINGS_HPP

#include <glbsketch/scene.hpp>
#include <glbsketch/shot.hpp>

#include <string>
#include <vector>

namespace viewer {

/// A thing of the scene with all its versions.
struct Thing {
    std::string              name;
    std::vector<std::string> versions; //!< One, empty, when it has none.
};

[[nodiscard]] std::vector<Thing> thingsOf(const glbsketch::Scene& scene);

/// The version of \p thing that \p shot shows.
[[nodiscard]] const std::string& versionOf(const Thing& thing, const glbsketch::Shot& shot);

} // namespace viewer

#endif // GLBSKETCH_VIEWER_THINGS_HPP
