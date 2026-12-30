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

TEST(Picture, Base64OfEveryLength)
{
    EXPECT_EQ(viewer::base64Of(""), "");
    EXPECT_EQ(viewer::base64Of("f"), "Zg==");
    EXPECT_EQ(viewer::base64Of("fo"), "Zm8=");
    EXPECT_EQ(viewer::base64Of("foo"), "Zm9v");
    EXPECT_EQ(viewer::base64Of("\xFF\xFE\xFD\xFC"), "//79/A==");
}

} // namespace
