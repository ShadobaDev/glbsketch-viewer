/**
 * \file tests/test_window.cpp
 * \brief Tests of what of the window needs no window.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#include "drawing_part.hpp"
#include "drawing_thread.hpp"
#include "file_watch.hpp"
#include "picture.hpp"
#include "picture_zoom.hpp"

#include <glb_builder.hpp>
#include <glbsketch/shot.hpp>

#include <gtest/gtest.h>

#include <chrono>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <semaphore>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace std::chrono_literals;

TEST(FileWatch, TellsOfAFileWrittenAgainOnceItIsWhole)
{
    const auto path  = std::filesystem::temp_directory_path() / "glbsketch-watch-test.glb";
    const auto write = [&](const std::string& text) { std::ofstream(path, std::ios::binary) << text; };
    write("one");
    viewer::FileWatch watch(path.string());
    EXPECT_FALSE(watch.changed());

    write("half");
    EXPECT_FALSE(watch.changed()) << "it may still be being written";
    write("half and half");
    EXPECT_FALSE(watch.changed()) << "and it was";
    EXPECT_TRUE(watch.changed());
    EXPECT_FALSE(watch.changed()) << "it was told";

    std::filesystem::remove(path);
    EXPECT_FALSE(watch.changed());
    EXPECT_FALSE(watch.changed()) << "a file that is gone is nothing to read";
    write("back");
    EXPECT_FALSE(watch.changed());
    EXPECT_TRUE(watch.changed());
    std::filesystem::remove(path);
}

/// A thread that draws, and what it has drawn.
class Drawing : public testing::Test {
protected:
    Drawing()
    {
        GlbBuilder file;
        file.box("table", {-1, -1, 0}, {1, 1, 1});
        m_scene.emplace(glbsketch::Scene::read(file.write()));
        m_shot = glbsketch::startingShot(*m_scene, glbsketch::Start::Whole, 1);
    }

    [[nodiscard]] viewer::DrawingThread::Job job(int side, bool finished) const
    {
        return {{std::make_shared<viewer::LibraryScene>(*m_scene)}, m_shot, {.width = side, .height = side, .fineness = side > k_small ? k_slow : 1}, finished};
    }

    static constexpr int  k_small = 32, k_middle = 600, k_large = 2000, k_slow = 8; //!< The large one takes long enough to be given up.
    static constexpr auto k_patience = 60s;

    std::optional<glbsketch::Scene> m_scene;
    glbsketch::Shot                 m_shot;
    std::counting_semaphore<>       m_drawn{0};
    viewer::DrawingThread           m_thread{[this] { m_drawn.release(); }}; //!< The last: it uses the others.
};

TEST_F(Drawing, GivesThePictureAskedForLast)
{
    m_thread.ask(job(k_large, false));
    m_thread.ask(job(k_small, false));
    ASSERT_TRUE(m_drawn.try_acquire_for(k_patience));
    const auto picture = m_thread.take();
    ASSERT_TRUE(picture);
    EXPECT_EQ(picture->drawn.at(0).problem, "");
    EXPECT_EQ(picture->drawn.at(0).drawing.width, k_small);
    EXPECT_EQ(picture->drawn.at(0).took.size(), 1u);
    EXPECT_FALSE(m_thread.take()) << "it is given once";
}

TEST_F(Drawing, FinishesAPictureThatIsToBeFinished)
{
    std::vector<int>                     widths;
    std::counting_semaphore<>            drawn{0};
    std::optional<viewer::DrawingThread> thread;
    thread.emplace([&] { // taken at once, or the next could come in its place
        if (const auto picture = thread->take())
            widths.push_back(picture->drawn.at(0).drawing.width);
        drawn.release();
    });
    thread->ask(job(k_middle, true));
    std::this_thread::sleep_for(200ms); // it is begun
    thread->ask(job(k_small, false));
    ASSERT_TRUE(drawn.try_acquire_for(k_patience));
    ASSERT_TRUE(drawn.try_acquire_for(k_patience));
    EXPECT_EQ(widths, (std::vector{int{k_middle}, int{k_small}}));
}

TEST_F(Drawing, DrawsAsOftenAsAskedToBeMeasured)
{
    auto measured  = job(k_small, false);
    measured.times = 5;
    m_thread.ask(measured);
    ASSERT_TRUE(m_drawn.try_acquire_for(k_patience));
    const auto picture = m_thread.take();
    ASSERT_TRUE(picture);
    const auto& drawn = picture->drawn.at(0);
    EXPECT_EQ(drawn.took.size(), 5u);
    for (const double took : drawn.took)
        EXPECT_GT(took, 0);
    EXPECT_EQ(drawn.stages.size(), 5u);
    EXPECT_EQ(drawn.withoutShade.size(), 5u) << "it is on by default";
    EXPECT_TRUE(drawn.withoutOcclusion.empty()) << "there is none to leave out";
    EXPECT_FALSE(drawn.drawing.shade.empty()) << "what is shown is the whole";
}

TEST_F(Drawing, MakesThePicturesOfTheInsideWhenAskedTo)
{
    const bool tells = viewer::Library::builtIn()->tellsInside();
    for (const int times : {1, 2}) {
        auto asked              = job(k_small, false);
        asked.inside            = true;
        asked.times             = times;
        asked.options.occlusion = true;
        m_thread.ask(asked);
        ASSERT_TRUE(m_drawn.try_acquire_for(k_patience));
        const auto picture = m_thread.take();
        ASSERT_TRUE(picture);
        const auto& drawn = picture->drawn.at(0);
        EXPECT_EQ(drawn.inside.distance.size(), tells ? drawn.drawing.ink.size() : 0u);
        EXPECT_EQ(drawn.took.size(), static_cast<std::size_t>(times)) << "the pictures are made apart when it is measured";
        EXPECT_EQ(drawn.withoutOcclusion.size(), times > 1 ? 2u : 0u);
    }
}

TEST_F(Drawing, DrawsWithEachVersion)
{
    auto two = job(k_small, false);
    two.scenes.push_back(std::make_shared<viewer::LibraryScene>(*m_scene));
    two.times = 3;
    m_thread.ask(two);
    ASSERT_TRUE(m_drawn.try_acquire_for(k_patience));
    const auto picture = m_thread.take();
    ASSERT_TRUE(picture);
    ASSERT_EQ(picture->drawn.size(), 2u);
    for (std::size_t i = 0; i < 2; ++i) {
        EXPECT_EQ(picture->drawn[i].scene, two.scenes[i]);
        EXPECT_EQ(picture->drawn[i].took.size(), 3u);
    }
    EXPECT_EQ(picture->drawn[0].drawing.ink, picture->drawn[1].drawing.ink);
}

TEST_F(Drawing, TellsWhyThereIsNoPicture)
{
    m_thread.ask(job(0, false));
    ASSERT_TRUE(m_drawn.try_acquire_for(k_patience));
    const auto picture = m_thread.take();
    ASSERT_TRUE(picture);
    EXPECT_NE(picture->drawn.at(0).problem, "");
}

TEST(DrawingPart, ShowsItsBytes)
{
    glbsketch::Drawing drawing;
    drawing.width = 3, drawing.height = 1;
    drawing.ink    = {0, 100, 255};
    drawing.seen   = {0, 1, 13}; // the thirteenth has the first's colour again
    const auto ink = viewer::partOf(drawing, {}, viewer::Part::Ink);
    EXPECT_EQ(ink, std::string(3, '\xFF') + std::string(3, static_cast<char>(155)) + std::string(3, '\0'));
    EXPECT_EQ(viewer::partOf(drawing, {}, viewer::Part::Shade), std::string(9, '\xFF')) << "what was not asked for";
    const auto seen = viewer::partOf(drawing, {}, viewer::Part::Seen);
    EXPECT_EQ(seen.substr(0, 3), std::string(3, '\xFF'));
    EXPECT_EQ(static_cast<unsigned char>(seen[3]), static_cast<unsigned char>(viewer::k_paints[0].colour[0]));
    EXPECT_EQ(seen.substr(3, 3), seen.substr(6, 3));
    EXPECT_EQ(viewer::partOf(drawing, {}, viewer::Part::All).substr(0, 3), std::string(3, '\xFF'));
}

TEST(DrawingPart, ShowsTheInside)
{
    glbsketch::Drawing drawing;
    drawing.width = 3, drawing.height = 1;
    drawing.ink   = {0, 90, 0};
    viewer::DrawingInside inside;
    inside.distance = {1, 10, INFINITY};
    inside.facing   = {{1, 0, 0}, {0, 0, -1}, {0, 0, 0}};
    inside.strays   = {0, 0, 9};
    inside.slivers  = {9, 0, 0};
    const auto pixels = [&](viewer::Part part) {
        std::vector<int> out;
        for (const char byte : viewer::partOf(drawing, inside, part))
            out.push_back(static_cast<unsigned char>(byte));
        return out;
    };
    EXPECT_EQ(pixels(viewer::Part::Distance), (std::vector{0, 0, 0, 230, 230, 230, 255, 255, 255}));
    EXPECT_EQ(pixels(viewer::Part::Facing), (std::vector{255, 128, 128, 128, 128, 0, 255, 255, 255}));
    const auto taken = pixels(viewer::Part::Taken);
    EXPECT_GT(taken[2], taken[0]) << "blue for a sliver";
    EXPECT_EQ(taken[4], 255 - 30) << "a line that stayed, pale";
    EXPECT_GT(taken[6], taken[8]) << "red for a stray";

    inside.distance = {2, 2, 2};
    EXPECT_EQ(pixels(viewer::Part::Distance), std::vector<int>(9, 0)) << "all at one distance";
    inside = {};
    for (const auto part : {viewer::Part::Distance, viewer::Part::Facing, viewer::Part::Taken})
        EXPECT_EQ(pixels(part), std::vector<int>(9, 255)) << "a version that does not tell";
}

TEST(PictureZoom, EnlargesRoundThePointer)
{
    constexpr float     k_near = 1; // a place is put on a whole pixel
    constexpr ImVec2    k_picture{200, 100}, k_corner{10, 20}, k_room{200, 100}, k_at{60, 45};
    viewer::PictureZoom zoom;
    const auto          whole = zoom.place(k_picture, k_corner, k_room);
    EXPECT_NEAR(whole.corner.x, k_corner.x, k_near);
    EXPECT_NEAR(whole.size.x, k_picture.x, k_near);

    const float there = (k_at.x - whole.corner.x) / whole.size.x;
    for (int i = 0; i < 3; ++i) {
        zoom.step(true, k_picture, k_corner, k_room, k_at);
        const auto place = zoom.place(k_picture, k_corner, k_room);
        EXPECT_NEAR(place.size.x, k_picture.x * static_cast<float>(zoom.times()), k_near);
        EXPECT_NEAR(place.corner.x + there * place.size.x, k_at.x, k_near) << zoom.times();
    }
    EXPECT_EQ(zoom.times(), 8);
    const float before = zoom.place(k_picture, k_corner, k_room).corner.x;
    zoom.slide({-7, 0}, k_picture);
    EXPECT_NEAR(zoom.place(k_picture, k_corner, k_room).corner.x, before - 7, k_near);
    for (int i = 0; i < 4; ++i)
        zoom.step(false, k_picture, k_corner, k_room, k_at);
    EXPECT_EQ(zoom.times(), 0);
    EXPECT_NEAR(zoom.place(k_picture, k_corner, k_room).corner.x, k_corner.x, k_near);
}

TEST(PictureZoom, MakesALargePictureFitAndThenShowsItPixelByPixel)
{
    constexpr float     k_near = 1;
    constexpr ImVec2    k_picture{400, 100}, k_room{200, 200};
    viewer::PictureZoom zoom;
    const auto          whole = zoom.place(k_picture, {}, k_room);
    EXPECT_NEAR(whole.size.x, k_room.x, k_near);
    EXPECT_NEAR(whole.corner.y, (k_room.y - whole.size.y) / 2, k_near);
    zoom.step(true, k_picture, {}, k_room, {100, 100});
    EXPECT_EQ(zoom.times(), 1);
}

} // namespace
