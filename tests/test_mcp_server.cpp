/**
 * \file tests/test_mcp_server.cpp
 * \brief Tests of what an MCP client is answered.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2026-12-30
 *
 * \copyright Copyright (c) 2026 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#include "mcp_server.hpp"

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <sstream>
#include <stdexcept>
#include <string>

namespace {

using nlohmann::json;
using viewer::McpServer;

json asked(McpServer& server, const json& request)
{
    return json::parse(server.answer(request.dump()));
}

json request(const std::string& method, const json& params = json::object())
{
    return {{"jsonrpc", "2.0"}, {"id", 7}, {"method", method}, {"params", params}};
}

/// As a client that tells its version on every request.
json modern(const std::string& method, const std::string& version = "2026-07-28")
{
    return request(method, {{"_meta", {{"io.modelcontextprotocol/protocolVersion", version}, {"io.modelcontextprotocol/clientCapabilities", json::object()}}}});
}

int errorOf(const json& answer)
{
    return answer.contains("error") ? answer["error"]["code"].get<int>() : 0;
}

TEST(McpServer, TellsOfItselfWithoutAHandshake)
{
    McpServer  server("1.2.3");
    const json answer = asked(server, modern("server/discover"));
    EXPECT_EQ(answer["id"], 7);
    const json result = answer["result"];
    EXPECT_EQ(result["resultType"], "complete");
    EXPECT_EQ(result["supportedVersions"], json::array({"2026-07-28"}));
    EXPECT_TRUE(result["capabilities"]["tools"].is_object());
    EXPECT_EQ(result["_meta"]["io.modelcontextprotocol/serverInfo"]["version"], "1.2.3");
    EXPECT_GE(result["ttlMs"], 0);
    EXPECT_EQ(result["cacheScope"], "public");

    const json list = asked(server, modern("tools/list"))["result"];
    EXPECT_TRUE(list["tools"].is_array());
    EXPECT_EQ(list["resultType"], "complete");
    EXPECT_TRUE(list.contains("ttlMs") && list.contains("cacheScope"));
}

TEST(McpServer, RefusesAVersionItDoesNotKnowAndTellsWhichItDoes)
{
    McpServer  server("1");
    const json answer = asked(server, modern("tools/list", "1900-01-01"));
    EXPECT_EQ(errorOf(answer), -32022);
    EXPECT_EQ(answer["error"]["data"]["requested"], "1900-01-01");
    EXPECT_EQ(answer["error"]["data"]["supported"], json::array({"2026-07-28", "2025-11-25", "2025-06-18"}));
}

TEST(McpServer, WantsTheVersionAndTheCapabilitiesOnEveryRequest)
{
    McpServer server("1");
    EXPECT_EQ(errorOf(asked(server, request("tools/list"))), -32602);
    EXPECT_EQ(errorOf(asked(server, request("tools/list", {{"_meta", 5}}))), -32602);
    json without = modern("tools/list");
    without["params"]["_meta"].erase("io.modelcontextprotocol/clientCapabilities");
    EXPECT_EQ(errorOf(asked(server, without)), -32602);
}

TEST(McpServer, ServesAClientThatBeginsWithInitialize)
{
    McpServer server("1.2.3");
    EXPECT_EQ(asked(server, request("ping"))["result"], json::object());

    const json older = asked(server, request("initialize", {{"protocolVersion", "2025-06-18"}}))["result"];
    EXPECT_EQ(older["protocolVersion"], "2025-06-18");
    EXPECT_EQ(older["serverInfo"], (json{{"name", "glbsketch-viewer"}, {"version", "1.2.3"}}));
    // One not known here, or none: the newest of its kind.
    EXPECT_EQ(asked(server, request("initialize", {{"protocolVersion", "2024-11-05"}}))["result"]["protocolVersion"], "2025-11-25");
    EXPECT_EQ(asked(server, request("initialize", {{"protocolVersion", 5}}))["result"]["protocolVersion"], "2025-11-25");

    EXPECT_EQ(server.answer(R"({"jsonrpc":"2.0","method":"notifications/initialized"})"), "");
    EXPECT_TRUE(asked(server, request("tools/list"))["result"]["tools"].is_array());
}

TEST(McpServer, RefusesAMethodItDoesNotHave)
{
    McpServer server("1");
    EXPECT_EQ(errorOf(asked(server, modern("prompts/list"))), -32601);
    EXPECT_EQ(errorOf(asked(server, modern("initialize"))), -32601);
    static_cast<void>(server.answer(request("initialize").dump()));
    EXPECT_EQ(errorOf(asked(server, request("prompts/list"))), -32601);
}

TEST(McpServer, CallsAToolForClientsOfBothKinds)
{
    const viewer::Tool echo{"echo", "Echo", "Says it again.", {{"type", "object"}}, [](const json& arguments) {
                                if (!arguments.contains("words"))
                                    throw std::runtime_error("no words");
                                return json::array({viewer::text(arguments["words"])});
                            }};
    McpServer  server("1", {echo});
    json       call   = modern("tools/call");
    call["params"].update({{"name", "echo"}, {"arguments", {{"words", "hello"}}}});
    const json result = asked(server, call)["result"];
    EXPECT_EQ(result["content"], json::parse(R"([{"type":"text","text":"hello"}])"));
    EXPECT_EQ(result["isError"], false);
    EXPECT_EQ(result["resultType"], "complete");
    EXPECT_FALSE(result.contains("ttlMs"));
    EXPECT_EQ(asked(server, modern("tools/list"))["result"]["tools"][0]["name"], "echo");

    static_cast<void>(server.answer(request("initialize").dump()));
    const json failed = asked(server, request("tools/call", {{"name", "echo"}}))["result"]; // no arguments at all
    EXPECT_EQ(failed["isError"], true);
    EXPECT_EQ(failed["content"][0]["text"], "no words");
    EXPECT_EQ(errorOf(asked(server, request("tools/call", {{"name", "other"}}))), -32602);
    EXPECT_EQ(errorOf(asked(server, request("tools/call"))), -32602);
    EXPECT_EQ(errorOf(asked(server, request("tools/call", {{"name", "echo"}, {"arguments", 5}}))), -32602);
}

TEST(McpServer, AnswersWhatIsNoRequestWithAnError)
{
    McpServer  server("1");
    const auto answerTo = [&](const std::string& message) { return json::parse(server.answer(message)); };
    for (const char* broken : {"{", "nonsense", "\"\xC5", "{\"id\":1,\"method\":\"\xFF\"}", "1e999"}) {
        const json answer = answerTo(broken);
        EXPECT_EQ(errorOf(answer), -32700) << broken;
        EXPECT_FALSE(answer.contains("id"));
    }
    for (const char* wrong : {"5", "[]", "{}", R"({"jsonrpc":"1.0","id":1,"method":"ping"})", R"({"jsonrpc":"2.0","id":1,"method":5})",
                              R"({"jsonrpc":"2.0","id":null,"method":"ping"})", R"({"jsonrpc":"2.0","id":1.5,"method":"ping"})"})
        EXPECT_EQ(errorOf(answerTo(wrong)), -32600) << wrong;
    EXPECT_EQ(errorOf(answerTo(R"({"jsonrpc":"2.0","id":1,"method":"ping","params":[]})")), -32602);
    EXPECT_EQ(answerTo(R"({"jsonrpc":"2.0","id":"a","method":"ping"})")["id"], "a");
}

TEST(McpServer, ServesLineByLineUntilTheInputEnds)
{
    McpServer          server("1");
    std::istringstream in("\n" + request("ping").dump() + "\r\n  \nnonsense\n" + request("ping").dump()); // the last with no end of its line
    std::ostringstream out;
    server.serve(in, out);
    std::istringstream answers(out.str());
    std::string        line;
    int                count = 0;
    for (; std::getline(answers, line); ++count)
        EXPECT_TRUE(json::accept(line)) << line;
    EXPECT_EQ(count, 3);
}

} // namespace
