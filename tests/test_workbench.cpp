/**
 * \file tests/test_workbench.cpp
 * \brief What the window does with a scene and its versions, without the window.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#include "compare_row.hpp"
#include "workbench.hpp"

#include <glb_builder.hpp>

#include <gtest/gtest.h>

#include <chrono>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <thread>

namespace {

using namespace std::chrono_literals;

/// A folder of the test that runs, gone with it.
struct Folder {
    Folder() { std::filesystem::create_directory(path); }
    ~Folder() { std::filesystem::remove_all(path); }
    Folder(const Folder&)            = delete;
    Folder& operator=(const Folder&) = delete;

    const std::filesystem::path path = std::filesystem::temp_directory_path() / (std::string("glbsketch-") + testing::UnitTest::GetInstance()->current_test_info()->name());
};

/// A workbench with a file beside it, and a window that only asks and looks.
class WorkbenchTest : public testing::Test {
protected:
    WorkbenchTest()
    {
        write("table");
        m_bench.setSize(k_width, k_height);
    }

    void write(const std::string& thing) const
    {
        GlbBuilder file;
        file.box(thing, {-1, -1, 0}, {1, 1, 1});
        const Bytes bytes = file.write();
        std::ofstream(m_file, std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    }

    /// Does what the window does at every frame until \p is. \return Whether it came to that.
    bool until(const std::function<bool()>& is)
    {
        constexpr auto k_patience = 60s;
        constexpr auto k_frame    = 5ms;
        for (const auto start = std::chrono::steady_clock::now(); !is();) {
            if (std::chrono::steady_clock::now() - start > k_patience)
                return false;
            m_bench.update();
            if (m_bench.scene())
                m_bench.ask();
            std::this_thread::sleep_for(k_frame);
        }
        return true;
    }
    bool untilWhole()
    {
        return until([&] { return m_bench.picture() && !m_bench.isMoving() && !m_bench.isCoarse(); });
    }

    static constexpr int k_width = 1200, k_height = 800; //!< More than is drawn while the camera moves.

    const Folder                m_folder;
    const std::filesystem::path m_file = m_folder.path / "scene.glb";
    viewer::Workbench           m_bench{[] {}}; //!< The last: it may be reading the file.
};

TEST_F(WorkbenchTest, DrawsCoarselyWhileTheShotChangesAndWholeOnceItStands)
{
    m_bench.open(m_file.string());
    ASSERT_TRUE(until([&] { return m_bench.picture() != nullptr; }));
    EXPECT_TRUE(m_bench.isCoarse());
    EXPECT_LT(m_bench.picture()->width, k_width);
    ASSERT_TRUE(untilWhole());
    EXPECT_EQ(m_bench.picture()->width, k_width);
    EXPECT_EQ(m_bench.picture()->height, k_height);
    EXPECT_TRUE(m_bench.takeNews());
    EXPECT_FALSE(m_bench.takeNews());
}

TEST_F(WorkbenchTest, KeepsTheCameraWhenTheFileIsWrittenAgain)
{
    m_bench.open(m_file.string());
    ASSERT_TRUE(untilWhole());
    constexpr float k_turned = 33;
    m_bench.shot().camera.yaw = k_turned;
    m_bench.touch();
    write("another table");
    ASSERT_TRUE(until([&] { return m_bench.things().at(0).name == "another table"; }));
    EXPECT_FLOAT_EQ(m_bench.shot().camera.yaw, k_turned);

    std::ofstream(m_file, std::ios::binary) << "no scene";
    ASSERT_TRUE(until([&] { return !m_bench.problem().empty(); }));
    EXPECT_TRUE(m_bench.scene()) << "the last one stays";
}

TEST_F(WorkbenchTest, ComparesTheVersionsChosen)
{
    const auto copy = m_folder.path / ("copy" + std::filesystem::path(TEST_PLUGIN).extension().string());
    std::filesystem::copy_file(TEST_PLUGIN, copy);
    m_bench.open(m_file.string());
    m_bench.open(TEST_PLUGIN);
    m_bench.open(copy.string());
    const auto& versions = m_bench.versions();
    ASSERT_EQ(versions.all().size(), 3u) << m_bench.problem();
    EXPECT_EQ(versions.second(), 2u) << "the one loaded last";
    const auto same = [&](std::size_t at) { return versions.all()[at].differs && versions.all()[at].differs->pixels == 0; };
    ASSERT_TRUE(until([&] { return same(2); }));
    EXPECT_FALSE(versions.all()[1].drawn) << "it is not one of the two";

    auto rows = viewer::rowsOf(versions);
    ASSERT_EQ(rows.size(), 3u);
    EXPECT_TRUE(rows[0].name.ends_with(" (built in)")) << rows[0].name;
    EXPECT_TRUE(rows[2].name.starts_with(m_folder.path.filename().string() + ": ")) << rows[2].name;
    EXPECT_FALSE(rows[1].took);
    EXPECT_FALSE(rows[0].more) << "it is the one the others are held against";
    ASSERT_TRUE(rows[2].more && rows[2].took && rows[0].took);
    constexpr double k_near = 1e-9;
    EXPECT_NEAR(*rows[2].more, *rows[2].took / *rows[0].took - 1, k_near);
    EXPECT_FALSE(rows[2].measured || rows[2].occlusion);

    constexpr int k_times = 3;
    m_bench.measure(k_times);
    ASSERT_TRUE(until([&] { return (rows = viewer::rowsOf(versions))[2].measured; }));
    EXPECT_TRUE(rows[1].measured) << "all are, not only the two chosen";
    EXPECT_TRUE(rows[2].occlusion);
    EXPECT_FALSE(rows[2].shade) << "there is none to leave out";
    EXPECT_EQ(rows[2].stages.has_value(), versions.all()[2].library->tellsInside());

    m_bench.choose(0, 1);
    EXPECT_TRUE(until([&] { return same(1); })) << "chosen, it is drawn, though the first is the one shown";

    m_bench.setView(viewer::View::Difference);
    m_bench.remove(1);
    EXPECT_EQ(versions.all().size(), 2u);
    EXPECT_EQ(versions.second(), 0u);
    EXPECT_EQ(versions.view(), viewer::View::First) << "nothing is left to compare it with";
}

TEST_F(WorkbenchTest, ShowsTheInsideOnceItIsChosen)
{
    m_bench.open(m_file.string());
    ASSERT_TRUE(untilWhole());
    const auto& inside = [&]() -> const viewer::DrawingInside& { return m_bench.versions().shown().drawn->inside; };
    EXPECT_TRUE(inside().distance.empty());
    const bool tells = m_bench.versions().shown().library->tellsInside();
    EXPECT_EQ(m_bench.gapAt(k_width / 2, k_height / 2).has_value(), tells);

    m_bench.setPart(viewer::Part::Distance);
    ASSERT_TRUE(untilWhole());
    EXPECT_EQ(inside().distance.empty(), !tells);
    const auto distance = m_bench.picture();
    m_bench.setPart(viewer::Part::Facing);
    EXPECT_FALSE(m_bench.isMoving()) << "it is there already";
    EXPECT_NE(m_bench.picture(), distance);
}

TEST_F(WorkbenchTest, TellsWhatIsNoPlugIn)
{
    const auto file = m_folder.path / "broken.so";
    std::ofstream(file) << "no code";
    m_bench.open(file.string());
    EXPECT_NE(m_bench.problem(), "");
    EXPECT_EQ(m_bench.versions().all().size(), 1u);
}

TEST_F(WorkbenchTest, ComesBackToAShotKept)
{
    m_bench.open(m_file.string());
    ASSERT_TRUE(untilWhole());
    constexpr float k_kept = 12, k_other = 80;
    m_bench.shot().camera.yaw = k_kept;
    m_bench.keepShot("here");
    m_bench.keepShot("here");
    ASSERT_EQ(m_bench.shots().size(), 1u) << "one of a name";
    EXPECT_EQ(viewer::readShots(viewer::shotFileOf(m_file.string())).size(), 1u);

    m_bench.shot().camera.yaw = k_other;
    m_bench.goTo(m_bench.shots().at(0));
    EXPECT_FLOAT_EQ(m_bench.shot().camera.yaw, k_kept);
    m_bench.dropShot(0);
    EXPECT_TRUE(viewer::readShots(viewer::shotFileOf(m_file.string())).empty());
}

} // namespace
