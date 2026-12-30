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

#include <array>
#include <cstdint>
#include <memory>
#include <new>
#include <vector>

namespace viewer {

std::string coloured(const glbsketch::Drawing& drawing)
{
    using Colour = std::array<float, 3>;
    constexpr Colour k_paper{255, 255, 255}, k_shade{208, 209, 222}, k_grid{90, 165, 240}, k_ink{25, 27, 40};
    constexpr float  k_most = 255, k_gridStrength = 0.45f, k_inkStrength = 0.82f;
    std::string      out(drawing.ink.size() * k_paper.size(), 0);
    for (std::size_t i = 0; i < drawing.ink.size(); ++i)
        for (std::size_t c = 0; c < k_paper.size(); ++c) {
            float      v    = k_paper[c];
            const auto over = [&](const std::vector<std::uint8_t>& part, float colour, float strength) {
                if (!part.empty())
                    v += (colour - v) * static_cast<float>(part[i]) / k_most * strength;
            };
            over(drawing.shade, k_shade[c], 1);
            over(drawing.grid, k_grid[c], k_gridStrength);
            over(drawing.ink, k_ink[c], k_inkStrength);
            out[i * k_paper.size() + c] = static_cast<char>(static_cast<std::uint8_t>(v));
        }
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
