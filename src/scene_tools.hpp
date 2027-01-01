/**
 * \file src/scene_tools.hpp
 * \brief The tools that show a scene.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2026-12-30
 *
 * \copyright Copyright (c) 2026 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#ifndef GLBSKETCH_VIEWER_SCENE_TOOLS_HPP
#define GLBSKETCH_VIEWER_SCENE_TOOLS_HPP

#include "tool.hpp"

#include <string>
#include <vector>

namespace viewer {

/// `scene` tells what is in a file, `check` tells what goes through what in it, `look` draws it, `at` tells what is at points of a picture.
/// What the assistant is told of them is in mcp/tools.json, which is built into the program.
[[nodiscard]] std::vector<Tool> sceneTools();

/// What an assistant is told before it uses them, from the same file.
[[nodiscard]] std::string sceneInstructions();

} // namespace viewer

#endif // GLBSKETCH_VIEWER_SCENE_TOOLS_HPP
