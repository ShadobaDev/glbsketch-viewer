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
    const auto drawing = glbsketch::draw(glbsketch::Scene::read(bytes), shot, {.width = 160, .height = 90, .grid = true});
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

TEST_F(SceneTools, TellsWhatIsAtPlacesOfThePicture)
{
    const std::string path = file(u8"room.glb", room());
    const std::string out  = told("at", {{"file", path}, {"from", {1.5, 0, 0.5}}, {"subject", "crate"}, {"points", {{0.5, 0.5}, {0.5, 0}}}});
    EXPECT_TRUE(has(out, "(0.5, 0.5): \"crate\" at (1.5, 2, 0.5), 2 m from the camera\n(0.5, 0): nothing")) << out;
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
    EXPECT_TRUE(has(refused(json::object(), "at"), "points"));
    EXPECT_TRUE(has(refused({{"points", {{0.5, 2}}}}, "at"), "from 0 to 1"));
}

} // namespace
