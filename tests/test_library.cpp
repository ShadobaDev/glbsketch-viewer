/**
 * \file tests/test_library.cpp
 * \brief Tests of plug-ins: loading them, drawing with them, and comparing what they draw.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#include "drawing_difference.hpp"
#include "library.hpp"
#include "shot_list.hpp"

#include <glb_builder.hpp>

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <optional>
#include <stdexcept>
#include <stop_token>
#include <string>

namespace {

constexpr float k_exact = 0; //!< A float written down and read again is the same.

/// A table, a lamp and a door in two versions, and a shot with something in every field.
class LibraryTest : public testing::Test {
protected:
    LibraryTest()
    {
        GlbBuilder file;
        file.box("floor", {-3, -3, -0.1f}, {3, 3, 0});
        file.box("table", {-1, -1, 0}, {1, 1, 1});
        file.box("lamp", {-0.1f, -0.1f, 2}, {0.1f, 0.1f, 2.2f});
        file.box("door@shut", {2, -1, 0}, {2.1f, 1, 2});
        file.box("door@open", {2, -1, 0}, {2.9f, -0.9f, 2});
        m_bytes = file.write();
        m_scene.emplace(glbsketch::Scene::read(m_bytes));
        m_shot                = glbsketch::startingShot(*m_scene, glbsketch::Start::Whole, 2);
        m_shot.versions       = {{"door", "open"}};
        m_shot.light.sources  = {"lamp"};
        m_shot.camera.roll    = 5;
        m_options             = {.width = 200, .height = 100, .grid = true, .subjects = {"table", "door"}, .occlusion = true};
    }

    Bytes                           m_bytes;
    std::optional<glbsketch::Scene> m_scene;
    glbsketch::Shot                 m_shot;
    glbsketch::DrawOptions          m_options;
};

void expectSame(const glbsketch::Drawing& a, const glbsketch::Drawing& b)
{
    EXPECT_EQ(a.width, b.width);
    EXPECT_EQ(a.height, b.height);
    EXPECT_EQ(a.ink, b.ink);
    EXPECT_EQ(a.shade, b.shade);
    EXPECT_EQ(a.occlusion, b.occlusion);
    EXPECT_EQ(a.grid, b.grid);
    EXPECT_EQ(a.seen, b.seen);
    EXPECT_EQ(a.lined, b.lined);
    EXPECT_EQ(a.lit, b.lit);
}

TEST_F(LibraryTest, DrawsThroughAPlugInWhatGlbsketchDraws)
{
    const auto expected = glbsketch::draw(*m_scene, m_shot, m_options).value();
    ASSERT_GT(std::ranges::max(expected.seen), 1) << "both things told apart are in the picture";

    expectSame(viewer::LibraryScene(*m_scene).draw(m_shot, m_options).value(), expected);

    const auto loaded = viewer::Library::load(TEST_PLUGIN);
    EXPECT_FALSE(loaded->isBuiltIn());
    EXPECT_EQ(loaded->name(), viewer::Library::builtIn()->name());
    const viewer::LibraryScene scene(loaded, m_bytes, {});
    expectSame(scene.draw(m_shot, m_options).value(), expected);

    m_options = {.width = 200, .height = 100, .shade = false};
    expectSame(scene.draw(m_shot, m_options).value(), glbsketch::draw(*m_scene, m_shot, m_options).value());
}

TEST_F(LibraryTest, TellsTheInsideIfItsGlbsketchDoes)
{
    const auto                 loaded = viewer::Library::load(TEST_PLUGIN);
    const viewer::LibraryScene scene(loaded, m_bytes, {});
    viewer::DrawingInside      inside;
    const auto                 drawing = scene.draw(m_shot, m_options, {}, true, inside).value();
    expectSame(drawing, glbsketch::draw(*m_scene, m_shot, m_options).value());
    const std::size_t pixels = loaded->tellsInside() ? drawing.ink.size() : 0;
    EXPECT_EQ(inside.distance.size(), pixels);
    EXPECT_EQ(inside.facing.size(), pixels);
    EXPECT_EQ(inside.strays.size(), pixels);
    EXPECT_EQ(inside.slivers.size(), pixels);
    EXPECT_EQ(inside.stages.looking > 0 && inside.stages.lines > 0 && inside.stages.pixels > 0, loaded->tellsInside());

    constexpr float k_near = 1e-3f; // metres
    int             told   = 0;
    for (std::size_t i = 0; i < pixels; ++i) {
        const int  x = static_cast<int>(i) % m_options.width, y = static_cast<int>(i) / m_options.width;
        if (x + 1 == m_options.width || y + 1 == m_options.height) // the next rays are not in the picture, and no line is looked for
            continue;
        if (drawing.ink[i] > 0 || inside.strays[i] > 0 || inside.slivers[i] > 0 || !std::isfinite(inside.distance[i]))
            continue;
        ++told;
        const auto gap = scene.gapAt(m_shot, m_options, x, y);
        ASSERT_TRUE(gap);
        EXPECT_LE(gap->turn, gap->turnOfLine) << "there is no line at " << x << ", " << y;
        EXPECT_LE(gap->step, gap->stepOfLine) << "there is no line at " << x << ", " << y;
        // The ray at the pixel's middle, of two across it, is the second.
        const auto seen = glbsketch::seenAt(*m_scene, m_shot, 2, (static_cast<float>(x) + 0.75f) / 200, (static_cast<float>(y) + 0.75f) / 100);
        ASSERT_TRUE(seen);
        EXPECT_NEAR(inside.distance[i], seen->distance, k_near);
    }
    EXPECT_EQ(told > 0, loaded->tellsInside());
    EXPECT_FALSE(scene.gapAt(m_shot, m_options, 0, 0)) << "the corner, where nothing is";
    m_options.fineness = 0;
    EXPECT_FALSE(scene.gapAt(m_shot, m_options, m_options.width / 2, m_options.height / 2)) << "what cannot be drawn";
}

TEST_F(LibraryTest, LoadsACopyThatGoesWithTheLibrary)
{
    const auto folder = std::filesystem::temp_directory_path();
    const auto copies = [&] {
        return std::ranges::count_if(std::filesystem::directory_iterator(folder), [](const auto& entry) { return entry.path().filename().string().starts_with("glbsketch-plugin-"); });
    };
    const auto before = copies();
    {
        const auto one = viewer::Library::load(TEST_PLUGIN), another = viewer::Library::load(TEST_PLUGIN);
        EXPECT_EQ(copies(), before + 2);
        EXPECT_TRUE(viewer::LibraryScene(one, m_bytes, {}).draw(m_shot, m_options));
        EXPECT_TRUE(viewer::LibraryScene(another, m_bytes, {}).draw(m_shot, m_options));
    }
    EXPECT_EQ(copies(), before);
}

TEST_F(LibraryTest, TellsWhatIsWrong)
{
    const auto notOne = std::filesystem::temp_directory_path() / "glbsketch-not-a-plugin.dll";
    std::ofstream(notOne) << "text";
    EXPECT_THROW((void)viewer::Library::load(notOne.string()), std::runtime_error);
    std::filesystem::remove(notOne);
    EXPECT_THROW((void)viewer::Library::load(notOne.string()), std::runtime_error) << "there is none";

    const auto loaded = viewer::Library::load(TEST_PLUGIN);
    EXPECT_THROW(viewer::LibraryScene(loaded, std::span(m_bytes).first(40), {}), std::runtime_error);
    m_options.fineness = 0;
    EXPECT_THROW((void)viewer::LibraryScene(loaded, m_bytes, {}).draw(m_shot, m_options), std::runtime_error);
}

TEST_F(LibraryTest, StopsWhenAsked)
{
    std::stop_source stop;
    stop.request_stop();
    EXPECT_FALSE(viewer::LibraryScene(viewer::Library::load(TEST_PLUGIN), m_bytes, {}).draw(m_shot, m_options, stop.get_token()));
}

TEST_F(LibraryTest, KeepsShotsInAFile)
{
    const std::string file = viewer::shotFileOf((std::filesystem::temp_directory_path() / "glbsketch-shots-test.glb").string());
    std::filesystem::remove(file);
    EXPECT_TRUE(viewer::readShots(file).empty());

    m_shot.camera.lens = glbsketch::Lens::Fisheye;
    m_shot.hidden      = {"floor"};
    viewer::writeShots(file, {{"first", m_shot, m_options}, {"second", {}, {}}});
    const auto read = viewer::readShots(file);
    ASSERT_EQ(read.size(), 2u);
    EXPECT_EQ(read[0].name, "first");
    EXPECT_NEAR(read[0].shot.camera.at.x, m_shot.camera.at.x, k_exact);
    expectSame(glbsketch::draw(*m_scene, read[0].shot, read[0].options).value(), glbsketch::draw(*m_scene, m_shot, m_options).value());

    std::ofstream(file) << "[{\"name\": \"half\"}]";
    EXPECT_THROW((void)viewer::readShots(file), std::runtime_error);
    std::filesystem::remove(file);
}

TEST(Difference, IsCountedAndSeen)
{
    glbsketch::Drawing first;
    first.width = 4, first.height = 1;
    first.ink = {0, 100, 100, 0};
    first.seen = {0, 1, 1, 1};
    auto second = first;
    EXPECT_EQ(viewer::differenceOf(first, second).pixels, 0u);

    second.ink       = {0, 101, 60, 0};
    second.occlusion = {9, 9, 9, 9}; // the first does not have it
    auto difference  = viewer::differenceOf(first, second);
    EXPECT_EQ(difference.pixels, 2u);
    EXPECT_EQ(difference.most, 40);

    const std::string picture = viewer::differencePicture(first, second, viewer::Part::Ink);
    const auto        at      = [&](std::size_t i) { return static_cast<int>(static_cast<unsigned char>(picture[i])); };
    EXPECT_EQ(at(0), 255);
    EXPECT_EQ(at(1), 255);
    EXPECT_GT(at(3), at(5) + 50) << "more is red, if only by one";
    EXPECT_GT(at(8), at(6) + 50) << "less is blue";

    second.seen = {0, 1, 1, 2};
    difference  = viewer::differenceOf(first, second);
    EXPECT_EQ(difference.pixels, 3u);
    EXPECT_EQ(difference.most, 255);

    second.width = 2;
    EXPECT_THROW((void)viewer::differenceOf(first, second), std::invalid_argument);
}

} // namespace
