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

#include <cstddef>
#include <span>
#include <string>
#include <vector>

namespace viewer {

/**
 * \brief The scene in the file \p name, a path in UTF-8, as it is on the disk now.
 * \throws std::runtime_error when there is none to be read, in a sentence that tells why.
 */
[[nodiscard]] glbsketch::Scene readScene(const std::string& name, const glbsketch::Limits& limits = {});

/// \name readScene() in two
/// For one who needs the bytes too. They throw as it does.
/// \{
[[nodiscard]] std::vector<std::byte> readBytes(const std::string& name, const glbsketch::Limits& limits = {});
[[nodiscard]] glbsketch::Scene sceneIn(std::span<const std::byte> bytes, const std::string& name, const glbsketch::Limits& limits = {}); //!< \p name: to tell of.
/// \}

} // namespace viewer

#endif // GLBSKETCH_VIEWER_SCENE_FILE_HPP
