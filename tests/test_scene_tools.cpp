/**
 * \file tests/test_scene_tools.cpp
 * \brief Tests of the tools, on scenes written to files.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2026-12-30
 *
 * \copyright Copyright (c) 2026 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#include "scene_tools.hpp"

#include "picture.hpp"

#include <glb_builder.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>

namespace {

using nlohmann::json;

/// What the tool \p name answers.
json asked(const std::string& name, const json& arguments)
{
    const auto tools = viewer::sceneTools();
    return std::ranges::find(tools, name, &viewer::Tool::name)->run(arguments);
}

/// Its words; those of a refusal too.
std::string told(const std::string& name, const json& arguments)
{
    try {
        return asked(name, arguments).back()["text"];
    } catch (const std::exception& e) {
        return std::string("refused: ") + e.what();
    }
}

bool has(const std::string& text, const std::string& part) { return text.find(part) != text.npos; }

/// Files of one test, gone after it.
class SceneTools : public testing::Test {
protected:
    void SetUp() override { std::filesystem::create_directories(m_folder); }
    void TearDown() override { std::filesystem::remove_all(m_folder); }

    /// Writes a file; \return its path in UTF-8, as an assistant gives it.
    [[nodiscard]] std::string file(const std::u8string& name, const Bytes& bytes) const
    {
        const auto path = m_folder / std::filesystem::path(name);
        std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        const std::u8string out = path.u8string();
        return {out.begin(), out.end()};
    }

    /// A floor with a crate on it, and a door in two versions.
    [[nodiscard]] static Bytes room()
    {
        GlbBuilder b;
        b.box("floor", {0, 0, -0.1f}, {4, 4, 0});
        b.box("crate", {1, 2, 0}, {2, 3, 1});
        b.box("door@shut", {3, 2, 0}, {3.1f, 3, 2});
        b.box("door@open", {3, 3, 0}, {4, 3.1f, 2});
        return b.write();
    }

private:
    std::filesystem::path m_folder = std::filesystem::path(testing::TempDir()) / (std::string("viewer-") + testing::UnitTest::GetInstance()->current_test_info()->name());
};

TEST_F(SceneTools, TellsWhatIsInAFileWhateverItsName)
{
    const std::string out = told("scene", {{"file", file(u8"zażółć 部屋.glb", room())}});
    EXPECT_TRUE(has(out, "4 things, 48 triangles")) << out;
    EXPECT_TRUE(has(out, "\"crate\" 1 x 1 x 1, from (1, 2, 0) to (2, 3, 1)")) << out;
    EXPECT_TRUE(has(out, "\"door@open\"")) << out;
}

TEST_F(SceneTools, ReadsTheFileAnewAtEachCall)
{
    const std::string path = file(u8"room.glb", room());
    EXPECT_TRUE(has(told("scene", {{"file", path}}), "crate"));
    GlbBuilder b;
    b.box("ball", {0, 0, 0}, {1, 1, 1});
    static_cast<void>(file(u8"room.glb", b.write()));
    EXPECT_TRUE(has(told("scene", {{"file", path}}), "\"ball\""));
}

TEST_F(SceneTools, DrawsWhatTheLibraryDraws)
{
    const json  answer = asked("look", {{"file", file(u8"room.glb", room())}, {"from", {1.5, -2, 1}}, {"yaw", 0}, {"size", {160, 90}}, {"show", {"door@open"}}, {"hide", {"floor"}}, {"grid", 0.5}});
    const Bytes bytes  = room();
    glbsketch::Shot shot;
    shot.camera.at = {1.5f, -2, 1};
    shot.versions  = {{"door", "open"}};
    shot.hidden    = {"floor"};
    const auto drawing = glbsketch::draw(glbsketch::Scene::read(bytes), shot, {.width = 160, .height = 90, .shade = false, .grid = true, .occlusion = true});
    ASSERT_EQ(answer.size(), 2u);
    EXPECT_EQ(answer[0]["mimeType"], "image/png");
    EXPECT_EQ(answer[0]["data"], viewer::base64Of(viewer::pngOf(160, 90, viewer::coloured(*drawing))));
}

TEST_F(SceneTools, TellsWhatIsSeenHowMuchAndWhatIsNot)
{
    GlbBuilder b;
    b.box("wall", {-50, 10, -50}, {50, 11, 50});
    b.box("crate", {0, 5, -1}, {1, 6, 1});
    b.box("behind", {0, 20, 0}, {1, 21, 1});
    b.box("lid@on", {-1, 5, 0}, {0, 6, 1});
    b.box("lid@off", {-1, 5, 3}, {0, 6, 4});
    const std::string path = file(u8"wall.glb", b.write());
    const std::string out  = told("look", {{"file", path}, {"from", {0, 0, 0}}, {"to", {0, 5, 0}}, {"angle", 90}, {"size", {200, 200}}, {"hide", {"lid"}}});
    EXPECT_TRUE(has(out, "Camera: from (0, 0, 0), yaw 0, pitch 0, roll 0, angle 90, lens straight.")) << out;
    // At 5 m, 10 m are across the picture: the crate, 1 m by 2 m, from the middle.
    EXPECT_TRUE(has(out, "\"crate\" 2 %, across 0.5 to 0.6, down 0.4 to 0.6")) << out;
    EXPECT_TRUE(has(out, "\"wall\" 98 %, across 0 to 1, down 0 to 1")) << out;
    EXPECT_LT(out.find("\"wall\""), out.find("\"crate\"")); // the largest first
    EXPECT_TRUE(has(out, "tiny: \"behind\".")) << out;
    EXPECT_TRUE(has(out, "Left out, being hidden, a version not shown, or round the camera: \"lid@on\", \"lid@off\".")) << out;

    EXPECT_TRUE(has(told("look", {{"file", path}, {"from", {0, 0, 0}}, {"yaw", 180}, {"size", {64, 64}}}), "Nothing is seen."));
}

TEST_F(SceneTools, TellsMoreThingsApartThanTheLibraryDoesAtOnce)
{
    GlbBuilder    b;
    constexpr int k_side = 20;
    for (int x = 0; x < k_side; ++x)
        for (int z = 0; z < k_side; ++z)
            b.box("box " + std::to_string(x * k_side + z), {static_cast<float>(x), 10, static_cast<float>(z)}, {static_cast<float>(x) + 0.8f, 10.5f, static_cast<float>(z) + 0.8f});
    const std::string out = told("look", {{"file", file(u8"many.glb", b.write())}, {"from", {10, -10, 10}}, {"to", {10, 10, 10}}, {"size", {400, 400}}});
    EXPECT_FALSE(has(out, "Not seen")) << out;
    EXPECT_TRUE(has(out, "\"box 0\"") && has(out, "\"box 399\"")) << out;
}

TEST_F(SceneTools, PutsSeveralViewsOnOneSheet)
{
    const std::string path  = file(u8"room.glb", room());
    const json        front = {{"from", {1.5, -2, 1}}, {"yaw", 0}};
    const json        sheet = asked("look", {{"file", path}, {"size", {160, 160}}, {"start", "whole"}, {"hide", {"floor"}}, {"views", {front, {{"start", "above"}, {"show", {"door@open"}}}, json::object()}}});
    const std::string out   = sheet[1]["text"];
    // A view's own place stands in place of the start told beside the views.
    EXPECT_TRUE(has(out, "Each view is 78 by 78 pixels.")) << out;
    EXPECT_TRUE(has(out, "View 1, row 1 column 1. Camera: from (1.5, -2, 1), yaw 0")) << out;
    EXPECT_TRUE(has(out, "View 2, row 1 column 2.") && has(out, "View 3, row 2 column 1.")) << out;
    EXPECT_TRUE(has(out, "\"crate\"")) << out;
    EXPECT_TRUE(has(out, "Left out of them all, being hidden, a version not shown, or round the camera: \"floor\".")) << out;

    // A picture is the one its view gives alone.
    const json alone = asked("look", {{"file", path}, {"size", {80, 64}}, {"views", {front}}});
    EXPECT_EQ(alone[0], asked("look", {{"file", path}, {"size", {80, 64}}, {"from", {1.5, -2, 1}}, {"yaw", 0}})[0]);

    const std::string away = told("look", {{"file", path}, {"size", {64, 64}}, {"views", {{{"from", {0, -5, 1}}, {"yaw", 180}}}}});
    EXPECT_TRUE(has(away, "Nothing is seen.") && has(away, "Seen in none of them: \"floor\", \"crate\", \"door@shut\".")) << away;
}

TEST_F(SceneTools, GoesRoundTheWholeSceneAndTakesTheWallInTheWayOut)
{
    GlbBuilder b;
    b.box("floor", {0, 0, -0.1f}, {4, 8, 0});
    b.box("ceiling", {0, 0, 2.5f}, {4, 8, 2.6f});
    b.box("near wall", {0, 0, 0}, {4, 0.1f, 2.5f});
    b.box("far wall", {0, 7.9f, 0}, {4, 8, 2.5f});
    b.box("left wall", {0, 0, 0}, {0.1f, 8, 2.5f});
    b.box("right wall", {3.9f, 0, 0}, {4, 8, 2.5f});
    b.box("crate", {1, 7, 0}, {2, 8.5f, 1}); // it sticks out of the far wall
    const std::string path = file(u8"house.glb", b.write());
    const auto        left = [&](const json& more) {
        json arguments{{"file", path}, {"size", {100, 80}}};
        arguments.update(more);
        const std::string out = told("look", arguments);
        const auto at = out.find("Left out");
        return at == out.npos ? out : out.substr(out.find(": ", at) + 2);
    };
    EXPECT_EQ(left({{"yaw", 180}}), "\"far wall\".\n");
    EXPECT_EQ(left({{"yaw", 90}}), "\"left wall\".\n");
    EXPECT_EQ(left({{"yaw", -90}, {"angle", 200}}), "\"right wall\".\n");
    EXPECT_EQ(left({{"subject", "crate"}, {"yaw", 180}}), "\"far wall\".\n");
    EXPECT_EQ(left({{"yaw", 45}, {"pitch", -40}}), "\"ceiling\", \"near wall\", \"left wall\".\n");
}

TEST_F(SceneTools, GoesRoundASubject)
{
    GlbBuilder b;
    b.box("floor", {-9, -9, -0.1f}, {9, 9, 0});
    b.box("post", {-0.2f, -0.2f, 0}, {0.2f, 0.2f, 1.7f});
    const json        call{{"file", file(u8"post.glb", b.write())}, {"subject", "post"}, {"yaw", 120}};
    const std::string out = told("look", call);
    EXPECT_TRUE(has(out, "yaw 120,")) << out;
    json middle      = call;
    middle["points"] = {{0.5, 0.5}};
    EXPECT_TRUE(has(told("at", middle), "\"post\"")) << told("at", middle);

    // Told with its version, that one is shown.
    const std::string open = told("look", {{"file", file(u8"room.glb", room())}, {"subject", "door@open"}});
    EXPECT_TRUE(has(open.substr(0, open.find("Left out")), "\"door@open\"")) << open;
}

TEST_F(SceneTools, FillsTheThingsNamedAndTellsWithWhat)
{
    const std::string path  = file(u8"room.glb", room());
    const json        plain{{"file", path}, {"from", {1.5, -2, 1}}, {"yaw", 0}, {"size", {64, 64}}};
    json              filled = plain;
    filled["colour"]         = {"door", "crate"};
    const json answer        = asked("look", filled);
    EXPECT_TRUE(has(answer[1]["text"], "Coloured: \"door\" red, \"crate\" green.\n")) << answer[1]["text"];
    EXPECT_NE(answer[0], asked("look", plain)[0]);
    EXPECT_TRUE(has(answer[1]["text"], asked("look", plain)[1]["text"].get<std::string>())); // else it tells the same
}

TEST_F(SceneTools, HidesAndFillsAVersionOnlyWhereItIsShown)
{
    const json plain{{"file", file(u8"room.glb", room())}, {"from", {2, -4, 1}}, {"yaw", 10}, {"size", {128, 128}}}; // the shut door is shown
    const auto with = [&](const json& more) {
        json arguments = plain;
        arguments.update(more);
        return asked("look", arguments);
    };
    const json bare = asked("look", plain), open = json::array({"door@open"});
    EXPECT_EQ(with({{"hide", {"door@shut"}}}), with({{"hide", {"door"}}}));
    EXPECT_NE(with({{"hide", {"door@shut"}}})[0], bare[0]);
    EXPECT_EQ(with({{"hide", {"door@open"}}}), bare); // the shut one stays
    EXPECT_EQ(with({{"hide", open}, {"show", open}})[0], with({{"hide", {"door"}}})[0]);
    EXPECT_EQ(with({{"hide", open}, {"subject", "door@open"}})[0], with({{"hide", {"door"}}})[0]); // the subject's version is the one shown

    EXPECT_EQ(with({{"colour", {"door@shut"}}})[0], with({{"colour", {"door"}}})[0]);
    EXPECT_NE(with({{"colour", {"door@shut"}}})[0], bare[0]);
    EXPECT_EQ(with({{"colour", {"door@open"}}})[0], bare[0]);
    // Each version has its own colour, and those after it keep theirs.
    const json both = json::array({"door@open", "door@shut", "crate"});
    EXPECT_EQ(with({{"colour", both}, {"hide", {"floor"}}})[0], with({{"colour", {"floor", "door", "crate"}}, {"hide", {"floor"}}})[0]);
    EXPECT_NE(with({{"colour", both}})[0], with({{"colour", {"door", "crate"}}})[0]);
    EXPECT_TRUE(has(with({{"colour", both}})[1]["text"], "Coloured: \"door@open\" red, \"door@shut\" green, \"crate\" yellow.\n")) << with({{"colour", both}})[1]["text"];
}

TEST_F(SceneTools, ChecksWhatGoesThroughWhatAndWhatHangs)
{
    GlbBuilder b;
    b.box("floor", {0, 0, -0.1f}, {4, 4, 0});
    b.box("table", {1, 1, 0}, {2, 2, 0.75f});
    b.box("post", {1.5f, 1.2f, 0}, {1.6f, 1.3f, 2});
    b.box("cup", {1.1f, 1.1f, 0.9f}, {1.2f, 1.2f, 1});
    b.box("lid@on", {3, 3, 0}, {3.5f, 3.5f, 0.1f});
    b.box("lid@off", {3, 3, 1}, {3.5f, 3.5f, 1.1f});
    const std::string path = file(u8"post.glb", b.write());
    const std::string out  = told("check", {{"file", path}});
    EXPECT_TRUE(has(out, "5 things checked.\nGo through each other, with the shortest way for one to come free:\n  \"table\" has to move 300 mm (towards +y) to come free of \"post\", at (")) << out;
    EXPECT_TRUE(has(out, "Hang in the air, joined to nothing that stands, with the nearest thing:\n  \"cup\", 150 mm from \"table\"\n")) << out;
    EXPECT_TRUE(has(out, "Not checked, another version being there; give them in show: \"lid@off\".")) << out;
    EXPECT_TRUE(has(told("check", {{"file", path}, {"show", {"lid@off"}}}), "\"lid@off\", 1000 mm from \"floor\"")) << told("check", {{"file", path}, {"show", {"lid@off"}}});
    EXPECT_TRUE(has(told("check", {{"file", path}, {"least", 5}}), "None goes through another by more than 5000 mm."));

    EXPECT_EQ(told("check", {{"file", file(u8"room.glb", room())}, {"show", {"door@shut"}}}),
              "3 things checked.\nNone goes through another by more than 10 mm.\nNone hangs in the air.\nNot checked, another version being there; give them in show: \"door@open\".\n");
}

TEST_F(SceneTools, TellsWhatIsAtPlacesOfThePicture)
{
    const std::string path = file(u8"room.glb", room());
    const std::string out  = told("at", {{"file", path}, {"from", {1.5, 0, 0.5}}, {"subject", "crate"}, {"points", {{0.5, 0.5}, {0.5, 0}}}});
    EXPECT_TRUE(has(out, "(0.5, 0.5): \"crate\" at (1.5, 2, 0.5), 2 m from the camera\n(0.5, 0): nothing")) << out;
}

TEST_F(SceneTools, TakeWhatTheirFileSaysTheyTake)
{
    const std::string path = file(u8"room.glb", room());
    for (const viewer::Tool& tool : viewer::sceneTools()) {
        const json& declared = tool.schema["properties"];
        const auto  answers  = [&](const std::string& name, const json& value) {
            json arguments{{"file", path}};
            if (declared.contains("points"))
                arguments["points"] = json::array({{0.5, 0.5}});
            arguments[name] = value;
            return told(tool.name, arguments);
        };
        for (const auto& [name, schema] : declared.items()) {
            EXPECT_FALSE(has(answers(name, json::object()), "no argument")) << tool.name << ' ' << name;
            if (schema.contains("minItems")) {
                const int         least = schema["minItems"], most = schema["maxItems"];
                const std::string many  = (least == most ? "" : std::to_string(least) + " to ") + std::to_string(most);
                EXPECT_TRUE(has(answers(name, json::array()), "a list of " + many + ' ')) << tool.name << ' ' << name;
            }
            for (const std::string one : schema.value("enum", json::array()))
                EXPECT_TRUE(has(answers(name, "none of them"), one)) << tool.name << ' ' << name << ' ' << one;
        }
        if (!declared.contains("views"))
            continue;
        for (const auto& [name, schema] : declared["views"]["items"]["properties"].items())
            EXPECT_FALSE(has(answers("views", json::array({{{name, json::object()}}})), "no argument")) << "views, " << name;
    }
}

TEST_F(SceneTools, SaysWhatIsWrongWithACall)
{
    const std::string path    = file(u8"room.glb", room());
    const auto        refused = [&](const json& more, const std::string& tool = "look") {
        json arguments{{"file", path}};
        arguments.update(more);
        const std::string out = told(tool, arguments);
        EXPECT_TRUE(out.starts_with("refused: ")) << out;
        return out;
    };
    Bytes cut = room();
    cut.resize(cut.size() / 2);
    EXPECT_TRUE(has(told("look", json::object()), "file is missing"));
    EXPECT_TRUE(has(refused({{"file", path + ".no"}}), "There is no file"));
    EXPECT_TRUE(has(refused({{"file", 5}}), "text"));
    EXPECT_TRUE(has(refused({{"file", file(u8"cut.glb", cut)}}), "try again"));
    EXPECT_TRUE(has(refused({{"file", file(u8"empty.glb", {})}}), "try again"));
    EXPECT_TRUE(has(refused({{"strat", "eye"}}), "no argument strat"));
    EXPECT_TRUE(has(refused({{"file", path}, {"colour", 1}}, "scene"), "no argument colour"));
    EXPECT_TRUE(has(refused({{"start", "up"}}), "one of: above, close, eye, low, whole"));
    EXPECT_TRUE(has(refused({{"start", "eye"}, {"from", {0, 0, 0}}}), "not both"));
    EXPECT_TRUE(has(refused({{"to", {0, 0, 0}}, {"yaw", 5}}), "not both"));
    EXPECT_TRUE(has(refused({{"from", {1, 1, 1}}, {"to", {1, 1, 1}}}), "where the camera stands"));
    EXPECT_TRUE(has(refused({{"from", {1, 1}}}), "a list of 3 numbers"));
    EXPECT_TRUE(has(refused({{"from", {1, 1, "x"}}}), "a number from"));
    EXPECT_TRUE(has(refused({{"size", {100000, 100000}}}), "64 to 2000"));
    EXPECT_TRUE(has(refused({{"angle", "wide"}}), "a number from"));
    EXPECT_TRUE(has(refused({{"upright", 1}}), "true or false"));
    EXPECT_TRUE(has(refused({{"hide", "floor"}}), "a list of names"));
    EXPECT_TRUE(has(refused({{"hide", {5}}}), "a list of names"));
    EXPECT_TRUE(has(refused({{"hide", {"roof"}}, {"show", {"door@ajar"}}, {"subject", "cat"}}), "\"door@ajar\", \"roof\", \"cat\""));
    EXPECT_TRUE(has(refused({{"from", {0, 0, 1}}, {"subject", "crate"}, {"hide", {"crate"}}}), "cannot be turned"));
    EXPECT_TRUE(has(refused({{"colour", {"cat"}}}), "Not in the scene: \"cat\""));
    EXPECT_TRUE(has(refused({{"colour", {"crate", "crate"}}}), "twice"));
    EXPECT_TRUE(has(refused({{"colour", {"door", "door@open"}}}), "twice"));
    EXPECT_TRUE(has(refused({{"colour", {"crate@open"}}, {"hide", {"crate"}}}), "Not in the scene: \"crate@open\""));
    EXPECT_TRUE(has(refused({{"hide", {"door@ajar"}}}), "Not in the scene: \"door@ajar\""));
    EXPECT_TRUE(has(refused({{"colour", json::array({"1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13"})}}), "up to 12"));
    EXPECT_TRUE(has(refused({{"views", json::array()}}), "1 to 6 objects"));
    EXPECT_TRUE(has(refused({{"views", {5}}}), "1 to 6 objects"));
    EXPECT_TRUE(has(refused({{"views", {{{"size", {100, 100}}}}}}), "the same for all views"));
    EXPECT_TRUE(has(refused({{"views", {{{"strat", "eye"}}}}}), "no argument strat"));
    EXPECT_TRUE(has(refused({{"views", {{{"start", "eye"}, {"from", {0, 0, 1}}}}}}), "not both"));
    EXPECT_TRUE(has(refused({{"show", {"door@ajar"}}}, "check"), "\"door@ajar\""));
    EXPECT_TRUE(has(refused({{"least", 0}}, "check"), "a number from"));
    EXPECT_TRUE(has(refused({{"hide", {"floor"}}}, "check"), "no argument hide"));
    EXPECT_TRUE(has(refused(json::object(), "at"), "points"));
    EXPECT_TRUE(has(refused({{"views", {json::object()}}, {"points", {{0, 0}}}}, "at"), "no argument views"));
    EXPECT_TRUE(has(refused({{"points", {{0.5, 2}}}}, "at"), "from 0 to 1"));
}

} // namespace
