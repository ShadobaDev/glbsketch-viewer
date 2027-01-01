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

#include "drawing_thread.hpp"
#include "file_watch.hpp"

#include <glb_builder.hpp>
#include <glbsketch/shot.hpp>

#include <gtest/gtest.h>

#include <chrono>
#include <cstddef>
#include <filesystem>
#include <fstream>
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
        return {*m_scene, m_shot, {.width = side, .height = side, .fineness = side > k_small ? k_slow : 1}, finished, false};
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
    EXPECT_EQ(picture->problem, "");
    EXPECT_EQ(picture->width, k_small);
    EXPECT_EQ(picture->rgb.size(), std::size_t{k_small} * k_small * 3);
    EXPECT_GE(picture->whole, picture->drawn);
    EXPECT_FALSE(m_thread.take()) << "it is given once";
}

TEST_F(Drawing, FinishesAPictureThatIsToBeFinished)
{
    std::vector<int>                     widths;
    std::counting_semaphore<>            drawn{0};
    std::optional<viewer::DrawingThread> thread;
    thread.emplace([&] { // taken at once, or the next could come in its place
        if (const auto picture = thread->take())
            widths.push_back(picture->width);
        drawn.release();
    });
    thread->ask(job(k_middle, true));
    std::this_thread::sleep_for(200ms); // it is begun
    thread->ask(job(k_small, false));
    ASSERT_TRUE(drawn.try_acquire_for(k_patience));
    ASSERT_TRUE(drawn.try_acquire_for(k_patience));
    EXPECT_EQ(widths, (std::vector{int{k_middle}, int{k_small}}));
}

TEST_F(Drawing, TellsWhyThereIsNoPicture)
{
    m_thread.ask(job(0, false));
    ASSERT_TRUE(m_drawn.try_acquire_for(k_patience));
    const auto picture = m_thread.take();
    ASSERT_TRUE(picture);
    EXPECT_NE(picture->problem, "");
}

} // namespace
