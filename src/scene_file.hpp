/**
 * \file src/scene_file.hpp
 * \brief Reads a scene from a file on the disk.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#ifndef GLBSKETCH_VIEWER_SCENE_FILE_HPP
#define GLBSKETCH_VIEWER_SCENE_FILE_HPP

#include <glbsketch/scene.hpp>

#include <string>

namespace viewer {

/**
 * \brief The scene in the file \p name, a path in UTF-8, as it is on the disk now.
 * \throws std::runtime_error when there is none to be read, in a sentence that tells why.
 */
[[nodiscard]] glbsketch::Scene readScene(const std::string& name, const glbsketch::Limits& limits = {});

} // namespace viewer

#endif // GLBSKETCH_VIEWER_SCENE_FILE_HPP
