/**
 * \file src/main.cpp
 * \brief Starts the MCP server on the standard streams.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2026-12-30
 *
 * \copyright Copyright (c) 2026 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#include "mcp_server.hpp"
#include "scene_tools.hpp"

#include <cstdio>
#include <iostream>
#include <string_view>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

namespace {

constexpr const char* k_help = R"(glbsketch-viewer: shows an AI assistant what a 3D scene looks like.

  glbsketch-viewer mcp         the MCP server, on the standard streams: for a client to start
  glbsketch-viewer --version
)";

} // namespace

int main(int count, char** words)
{
    const std::string_view word = count == 2 ? words[1] : "";
    if (word == "--version") {
        std::cout << GLBSKETCH_VIEWER_VERSION << '\n';
        return 0;
    }
    if (word == "--help") {
        std::cout << k_help;
        return 0;
    }
    if (word != "mcp") {
        std::cerr << k_help;
        return 2;
    }

#ifdef _WIN32
    // The messages as they are: no \r put before \n, and no end of the input at a Ctrl+Z in it.
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    viewer::McpServer(GLBSKETCH_VIEWER_VERSION, viewer::sceneTools(), viewer::sceneInstructions()).serve(std::cin, std::cout);
    return 0;
}
