/**
 * \file src/tool.hpp
 * \brief What an assistant can call.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2026-12-30
 *
 * \copyright Copyright (c) 2026 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#ifndef GLBSKETCH_VIEWER_TOOL_HPP
#define GLBSKETCH_VIEWER_TOOL_HPP

#include <nlohmann/json.hpp>

#include <functional>
#include <string>

namespace viewer {

/// One thing an assistant can ask for. It changes nothing, in the files or here.
struct Tool {
    std::string    name;
    std::string    title;       //!< For a person.
    std::string    description; //!< For the assistant.
    nlohmann::json schema;      //!< Of the arguments, as a JSON Schema.
    /// Gives the answer's parts, a list. What it throws is told to the assistant.
    std::function<nlohmann::json(const nlohmann::json& arguments)> run;
};

/// A part of an answer that is text.
[[nodiscard]] inline nlohmann::json text(const std::string& words)
{
    return {{"type", "text"}, {"text", words}};
}

} // namespace viewer

#endif // GLBSKETCH_VIEWER_TOOL_HPP
