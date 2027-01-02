/**
 * \file src/picture.cpp
 * \brief Makes a drawing into a file an assistant can be shown.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2026-12-30
 *
 * \copyright Copyright (c) 2026 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#include "picture.hpp"

#include <miniz.h>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <new>
#include <span>
#include <vector>

namespace viewer {

std::string coloured(const glbsketch::Drawing& drawing, std::span<const Colour> fills)
{
    constexpr Colour k_paper{255, 255, 255}, k_shut{208, 209, 222}, k_shade{168, 170, 190}, k_grid{90, 165, 240}, k_ink{25, 27, 40};
    constexpr float  k_most = 255, k_gridStrength = 0.45f, k_inkStrength = 0.82f;
    std::string      out(drawing.ink.size() * k_paper.size(), 0);
    for (std::size_t i = 0; i < drawing.ink.size(); ++i)
        for (std::size_t c = 0; c < k_paper.size(); ++c) {
            const bool filled = !drawing.seen.empty() && drawing.seen[i] > 0 && drawing.seen[i] <= fills.size();
            float      v      = filled ? fills[drawing.seen[i] - 1u][c] : k_paper[c];
            const auto over = [&](const std::vector<std::uint8_t>& part, float colour, float strength) {
                if (!part.empty())
                    v += (colour - v) * static_cast<float>(part[i]) / k_most * strength;
            };
            over(drawing.occlusion, filled ? v * k_shut[c] / k_paper[c] : k_shut[c], 1); // a colour is still itself under the grey
            over(drawing.shade, v * k_shade[c] / k_paper[c], 1);
            over(drawing.grid, k_grid[c], k_gridStrength);
            over(drawing.ink, k_ink[c], k_inkStrength);
            out[i * k_paper.size() + c] = static_cast<char>(static_cast<std::uint8_t>(v));
        }
    return out;
}

std::string sheetOf(std::span<const std::string> pictures, int columns, int& width, int& height)
{
    constexpr char    k_grey  = static_cast<char>(128);
    constexpr int     k_bytes = 3;
    const int         rows    = (static_cast<int>(pictures.size()) + columns - 1) / columns;
    const int         wide = columns * (width + k_between) - k_between, high = rows * (height + k_between) - k_between;
    const std::size_t row     = static_cast<std::size_t>(width) * k_bytes;
    std::string       out(static_cast<std::size_t>(wide) * static_cast<std::size_t>(high) * k_bytes, k_grey);
    for (int i = 0; i < static_cast<int>(pictures.size()); ++i)
        for (int y = 0; y < height; ++y) {
            const int down = i / columns * (height + k_between) + y, across = i % columns * (width + k_between);
            std::copy_n(pictures[static_cast<std::size_t>(i)].begin() + static_cast<std::ptrdiff_t>(row) * y, row,
                        out.begin() + (static_cast<std::ptrdiff_t>(down) * wide + across) * k_bytes);
        }
    width  = wide;
    height = high;
    return out;
}

std::string pngOf(int width, int height, const std::string& rgb)
{
    constexpr int                                 k_channels = 3;
    std::size_t                                   size       = 0;
    const std::unique_ptr<void, decltype(&mz_free)> png(tdefl_write_image_to_png_file_in_memory(rgb.data(), width, height, k_channels, &size), &mz_free);
    if (!png)
        throw std::bad_alloc();
    return {static_cast<const char*>(png.get()), size};
}

std::string base64Of(std::string_view bytes)
{
    constexpr std::string_view k_digits = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string                out;
    out.reserve((bytes.size() + 2) / 3 * 4);
    for (std::size_t at = 0; at < bytes.size(); at += 3) {
        const std::string_view three = bytes.substr(at, 3);
        std::uint32_t          bits  = 0;
        for (std::size_t i = 0; i < 3; ++i)
            bits = bits << 8 | (i < three.size() ? static_cast<std::uint8_t>(three[i]) : 0u);
        for (std::size_t i = 0; i < 4; ++i)
            out += i <= three.size() ? k_digits[bits >> (18 - 6 * i) & 63] : '=';
    }
    return out;
}

} // namespace viewer
