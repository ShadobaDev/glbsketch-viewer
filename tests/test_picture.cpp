/**
 * \file tests/test_picture.cpp
 * \brief Tests of the picture's file.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2026-12-30
 *
 * \copyright Copyright (c) 2026 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#include "picture.hpp"

#include <gtest/gtest.h>
#include <miniz.h>

#include <array>
#include <cstddef>
#include <string>

namespace {

std::size_t numberAt(const std::string& bytes, std::size_t at)
{
    std::size_t out = 0;
    for (std::size_t i = 0; i < 4; ++i)
        out = out << 8 | static_cast<unsigned char>(bytes[at + i]);
    return out;
}

TEST(Picture, APngHoldsThePixelsItWasGiven)
{
    constexpr int     k_width = 5, k_height = 3;
    const std::size_t row = k_width * 3;
    std::string       rgb;
    for (std::size_t i = 0; i < row * k_height; ++i)
        rgb += static_cast<char>(i * 7);
    const std::string png = viewer::pngOf(k_width, k_height, rgb);
    ASSERT_TRUE(png.starts_with("\x89PNG\r\n\x1A\n"));
    EXPECT_EQ(numberAt(png, 16), 5u);
    EXPECT_EQ(numberAt(png, 20), 3u);

    const std::size_t at = png.find("IDAT");
    ASSERT_NE(at, png.npos);
    std::string rows((row + 1) * k_height, 0);
    mz_ulong    size = static_cast<mz_ulong>(rows.size());
    ASSERT_EQ(mz_uncompress(reinterpret_cast<unsigned char*>(rows.data()), &size, reinterpret_cast<const unsigned char*>(png.data()) + at + 4, static_cast<mz_ulong>(numberAt(png, at - 4))), MZ_OK);
    for (std::size_t y = 0; y < k_height; ++y) {
        EXPECT_EQ(rows[y * (row + 1)], 0); // the row is as it is, not told by its neighbours
        EXPECT_EQ(rows.substr(y * (row + 1) + 1, row), rgb.substr(y * row, row));
    }
}

TEST(Picture, FillsWithAColourUnderTheRest)
{
    glbsketch::Drawing drawing;
    drawing.width = 4, drawing.height = 1;
    drawing.ink   = {0, 0, 0, 0};
    drawing.occlusion = {0, 255, 0, 255};
    drawing.seen  = {1, 1, 2, 0}; // the second has no colour of its own
    const std::array<viewer::Colour, 1> fills{{{255, 0, 100}}};
    const std::string                   out = viewer::coloured(drawing, fills);
    const auto                          at  = [&](std::size_t i) { return static_cast<int>(static_cast<unsigned char>(out[i])); };
    EXPECT_EQ(at(0), 255);
    EXPECT_EQ(at(1), 0);
    EXPECT_EQ(at(2), 100);
    EXPECT_NEAR(at(3), 208, 1); // darker where it is shut in, and red still
    EXPECT_EQ(at(4), 0);
    EXPECT_EQ(at(6), 255);
    EXPECT_EQ(at(7), 255);
    EXPECT_NEAR(at(9), 208, 1);
    EXPECT_NEAR(at(10), 209, 1);
}

TEST(Picture, DarkensWhatIsInShadow)
{
    glbsketch::Drawing drawing;
    drawing.width = 2, drawing.height = 1;
    drawing.ink           = {0, 0};
    drawing.shade         = {0, 255};
    const std::string out = viewer::coloured(drawing);
    EXPECT_EQ(static_cast<unsigned char>(out[0]), 255);
    EXPECT_LT(static_cast<unsigned char>(out[3]), 200);
}

TEST(Picture, ASheetHasThePicturesRowByRow)
{
    const std::array<std::string, 3> pictures{std::string(6, 'a'), std::string(6, 'b'), std::string(6, 'c')}; // 2 pixels by 1
    int                              width = 2, height = 1;
    const std::string                out = viewer::sheetOf(pictures, 2, width, height);
    EXPECT_EQ(width, 2 * 2 + viewer::k_between);
    EXPECT_EQ(height, 2 * 1 + viewer::k_between);
    const std::size_t row = static_cast<std::size_t>(width) * 3;
    ASSERT_EQ(out.size(), row * static_cast<std::size_t>(height));
    const std::string grey(static_cast<std::size_t>(viewer::k_between) * 3, static_cast<char>(128));
    EXPECT_EQ(out.substr(0, row), pictures[0] + grey + pictures[1]);
    EXPECT_EQ(out.substr(row * static_cast<std::size_t>(height - 1)), pictures[2] + grey + std::string(6, static_cast<char>(128)));
}

TEST(Picture, Base64OfEveryLength)
{
    EXPECT_EQ(viewer::base64Of(""), "");
    EXPECT_EQ(viewer::base64Of("f"), "Zg==");
    EXPECT_EQ(viewer::base64Of("fo"), "Zm8=");
    EXPECT_EQ(viewer::base64Of("foo"), "Zm9v");
    EXPECT_EQ(viewer::base64Of("\xFF\xFE\xFD\xFC"), "//79/A==");
}

} // namespace
