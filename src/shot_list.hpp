/**
 * \file src/shot_list.hpp
 * \brief The places a scene is compared from, kept in a file beside it.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#ifndef GLBSKETCH_VIEWER_SHOT_LIST_HPP
#define GLBSKETCH_VIEWER_SHOT_LIST_HPP

#include <glbsketch/drawing.hpp>
#include <glbsketch/scene.hpp>
#include <glbsketch/shot.hpp>

#include <string>
#include <vector>

namespace viewer {

/// A shot with a name, and how it is drawn.
struct NamedShot {
    std::string            name;
    glbsketch::Shot        shot;
    glbsketch::DrawOptions options;
};

[[nodiscard]] std::string shotFileOf(const std::string& sceneFile); //!< Where the shots of a scene are kept: its file's name with .shots.json after it.

/// Those in \p file, a path in UTF-8; none when there is no such file. \throws std::runtime_error when it is there and cannot be read.
[[nodiscard]] std::vector<NamedShot> readShots(const std::string& file);
/// \throws std::runtime_error when it cannot be written.
void writeShots(const std::string& file, const std::vector<NamedShot>& shots);

/// Shots to compare a scene from when none are kept: those glbsketch begins from, \p width by \p height, with and without what takes long.
[[nodiscard]] std::vector<NamedShot> startingShots(const glbsketch::Scene& scene, int width, int height);

} // namespace viewer

#endif // GLBSKETCH_VIEWER_SHOT_LIST_HPP
