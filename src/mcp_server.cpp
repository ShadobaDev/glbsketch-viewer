/**
 * \file src/mcp_server.cpp
 * \brief Answers the messages of an MCP client.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2026-12-30
 *
 * \copyright Copyright (c) 2026 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#include "mcp_server.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <exception>
#include <istream>
#include <ostream>
#include <string_view>
#include <utility>

namespace viewer {

namespace {

using nlohmann::json;

constexpr const char* k_name = "glbsketch-viewer";

/// What every assistant is told before it uses the tools.
constexpr const char* k_instructions =
    "Shows what a 3D scene in a GLB file looks like, to review what has been modelled: shape, proportion, placement. Start with scene for the names and "
    "sizes, then look. The file is read anew at each call, so export it again and look again. For mistakes, use check, and look at the places it tells: some of what it tells is meant to be so. Wrong sizes and wrong places it does not "
    "find. Compare the size scene tells of each thing with what such a thing measures in life: a door is about 2 m high, a seat 0.45 m. Places you see in look. Metres and degrees; z is up, x and y lie along the floor, "
    "as in Blender (a GLB's own x, y, z is x, -z, y here). Pictures are lines, and grey where something is close by: a corner, the floor under a table. There is no light and no shadow. Materials, colours, textures and transparency are never drawn, so say "
    "nothing of them from a picture.";

constexpr const char* k_perRequest = "2026-07-28"; //!< The version told on every request.
/// Those a client begins with `initialize`, the newest first.
constexpr std::array<std::string_view, 2> k_begun{"2025-11-25", "2025-06-18"};

constexpr const char* k_metaVersion      = "io.modelcontextprotocol/protocolVersion";
constexpr const char* k_metaCapabilities = "io.modelcontextprotocol/clientCapabilities";
constexpr const char* k_metaServer       = "io.modelcontextprotocol/serverInfo";

/// How long a client may keep what the server says of itself: it changes only with the program.
constexpr int k_keepMs = 3'600'000;

constexpr int k_parseError         = -32700;
constexpr int k_invalidRequest     = -32600;
constexpr int k_methodNotFound     = -32601;
constexpr int k_invalidParams      = -32602;
constexpr int k_unsupportedVersion = -32022;

/// A request that gets an error in place of a result.
struct Refusal {
    int         code;
    std::string message;
    json        data = nullptr;
};

/// What a client may keep.
json kept(json result)
{
    result["ttlMs"]      = k_keepMs;
    result["cacheScope"] = "public";
    return result;
}

std::string line(const json& message)
{
    return message.dump(-1, ' ', false, json::error_handler_t::replace); // a parser's error may quote half a character
}

/// \param id Null when it could not be read: MCP then has the answer without one.
std::string refused(const json& id, const Refusal& why)
{
    json out{{"jsonrpc", "2.0"}, {"error", {{"code", why.code}, {"message", why.message}}}};
    if (!id.is_null())
        out["id"] = id;
    if (!why.data.is_null())
        out["error"]["data"] = why.data;
    return line(out);
}

} // namespace

McpServer::McpServer(std::string version, std::vector<Tool> tools) : m_version(std::move(version)), m_tools(std::move(tools)) {}

json McpServer::serverInfo() const
{
    return {{"name", k_name}, {"version", m_version}};
}

json McpServer::toolList() const
{
    json list = json::array();
    for (const Tool& tool : m_tools)
        list.push_back({{"name", tool.name}, {"title", tool.title}, {"description", tool.description}, {"inputSchema", tool.schema},
                        {"annotations", {{"readOnlyHint", true}, {"openWorldHint", false}}}});
    return {{"tools", list}};
}

json McpServer::called(const json& params) const
{
    const json name      = params.value("name", json());
    const json arguments = params.value("arguments", json::object());
    const auto tool      = std::ranges::find_if(m_tools, [&](const Tool& t) { return name == t.name; });
    if (tool == m_tools.end())
        throw Refusal{k_invalidParams, "Unknown tool: " + name.dump()};
    if (!arguments.is_object())
        throw Refusal{k_invalidParams, "arguments is not an object"};
    try {
        return {{"content", tool->run(arguments)}, {"isError", false}};
    } catch (const std::exception& e) { // told to the assistant, which can put it right
        return {{"content", json::array({text(e.what())})}, {"isError", true}};
    }
}

json McpServer::resultOf(const std::string& method, const json& params)
{
    const json capabilities = {{"tools", json::object()}};

    const json meta = params.value("_meta", json::object());
    if (meta.is_object() && meta.contains(k_metaVersion)) {
        if (meta[k_metaVersion] != k_perRequest) {
            json supported = json::array({k_perRequest});
            for (const std::string_view version : k_begun)
                supported.push_back(version);
            throw Refusal{k_unsupportedVersion, "Unsupported protocol version", {{"supported", supported}, {"requested", meta[k_metaVersion]}}};
        }
        if (!meta.contains(k_metaCapabilities) || !meta[k_metaCapabilities].is_object())
            throw Refusal{k_invalidParams, std::string("_meta lacks ") + k_metaCapabilities};

        json result;
        if (method == "server/discover")
            result = kept({{"supportedVersions", {k_perRequest}}, {"capabilities", capabilities}, {"instructions", k_instructions}});
        else if (method == "tools/list")
            result = kept(toolList());
        else if (method == "tools/call")
            result = called(params);
        else
            throw Refusal{k_methodNotFound, "Unknown method: " + method};
        result["resultType"] = "complete";
        result["_meta"]      = {{k_metaServer, serverInfo()}};
        return result;
    }

    if (method == "initialize") {
        const json asked = params.value("protocolVersion", json());
        const bool known = asked.is_string() && std::ranges::find(k_begun, asked.get<std::string>()) != k_begun.end();
        m_begun          = true;
        return {{"protocolVersion", known ? asked : json(k_begun.front())}, {"capabilities", capabilities}, {"serverInfo", serverInfo()}, {"instructions", k_instructions}};
    }
    if (method == "ping")
        return json::object();
    if (!m_begun)
        throw Refusal{k_invalidParams, std::string("_meta lacks ") + k_metaVersion + ", and the client has not sent initialize"};
    if (method == "tools/list")
        return toolList();
    if (method == "tools/call")
        return called(params);
    throw Refusal{k_methodNotFound, "Unknown method: " + method};
}

std::string McpServer::answer(const std::string& message)
{
    json request;
    try {
        request = json::parse(message);
    } catch (const json::exception& e) { // a number past what a double holds is not a parse_error
        return refused(nullptr, {k_parseError, e.what()});
    }

    json id;
    if (request.is_object() && request.contains("id") && (request["id"].is_string() || request["id"].is_number_integer()))
        id = request["id"];
    if (!request.is_object() || request.value("jsonrpc", json()) != "2.0" || !request.contains("method") || !request["method"].is_string())
        return refused(id, {k_invalidRequest, "Not a JSON-RPC 2.0 request"});
    if (!request.contains("id"))
        return {}; // a notification; of those a client sends, none changes what is done here
    if (id.is_null())
        return refused(id, {k_invalidRequest, "The id is neither text nor a whole number"});

    try {
        const json params = request.value("params", json::object());
        if (!params.is_object())
            throw Refusal{k_invalidParams, "params is not an object"};
        return line({{"jsonrpc", "2.0"}, {"id", id}, {"result", resultOf(request["method"].get<std::string>(), params)}});
    } catch (const Refusal& why) {
        return refused(id, why);
    }
}

void McpServer::serve(std::istream& in, std::ostream& out)
{
    for (std::string message; out && std::getline(in, message);) {
        if (message.find_first_not_of(" \t\r") == std::string::npos)
            continue;
        if (const std::string reply = answer(message); !reply.empty())
            out << reply << '\n' << std::flush;
    }
}

} // namespace viewer
