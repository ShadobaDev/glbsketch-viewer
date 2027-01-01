/**
 * \file src/mcp_server.hpp
 * \brief Answers the messages of an MCP client.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2026-12-30
 *
 * \copyright Copyright (c) 2026 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#ifndef GLBSKETCH_VIEWER_MCP_SERVER_HPP
#define GLBSKETCH_VIEWER_MCP_SERVER_HPP

#include "tool.hpp"

#include <nlohmann/json_fwd.hpp>

#include <iosfwd>
#include <string>
#include <vector>

namespace viewer {

/**
 * \class McpServer
 * \brief The Model Context Protocol, one line a message, as its stdio transport has it.
 *
 * It speaks both kinds of the protocol: the one where every request tells its version (2026-07-28), and the older ones, where
 * the client begins with `initialize` (2025-11-25 and 2025-06-18). Nothing is kept between requests but that such a client has begun.
 */
class McpServer {
public:
    /**
     * \param version      This program's, told to the client.
     * \param tools        What it offers, in the order it is told.
     * \param instructions What every assistant is told before it uses them.
     */
    explicit McpServer(std::string version, std::vector<Tool> tools = {}, std::string instructions = {});

    /**
     * \brief Answers one message.
     * \param message A line from the client, whatever is in it.
     * \return The answer, one line without its end. Empty: the message asks for none.
     */
    [[nodiscard]] std::string answer(const std::string& message);

    /// Answers \p in line by line on \p out until \p in ends or \p out can no longer be written to.
    void serve(std::istream& in, std::ostream& out);

private:
    [[nodiscard]] nlohmann::json resultOf(const std::string& method, const nlohmann::json& params);
    [[nodiscard]] nlohmann::json serverInfo() const;
    [[nodiscard]] nlohmann::json toolList() const;
    [[nodiscard]] nlohmann::json called(const nlohmann::json& params) const;

    std::string       m_version;
    std::vector<Tool> m_tools;
    std::string       m_instructions;
    bool              m_begun = false; //!< A client of the older kind has sent `initialize`.
};

} // namespace viewer

#endif // GLBSKETCH_VIEWER_MCP_SERVER_HPP
