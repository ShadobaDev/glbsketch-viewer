/**
 * \file src/compare.cpp
 * \brief Tells whether versions of glbsketch draw a scene the same, and how fast: for a command line.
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
#include "scene_file.hpp"
#include "shot_list.hpp"
#include "times.hpp"

#include <SDL3/SDL_main.h> // the words of the command line in UTF-8, on Windows too

#include <charconv>
#include <chrono>
#include <cstddef>
#include <exception>
#include <format>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

constexpr const char* k_help = R"(glbsketch-compare: do versions of glbsketch draw a scene the same, and how fast?

  glbsketch-compare [--times N] SCENE.glb PLUGIN PLUGIN...
  glbsketch-compare --version

Each PLUGIN is a library with one glbsketch in it, or the word built-in. All are compared with the first. The shots are those kept beside the
scene by glbsketch-window, in SCENE.glb.shots.json, or ten of glbsketch's own. Each is drawn N times (5) by each version, in turns.
It ends with 0 when all pictures are the same, 1 when any is not, 2 when something is wrong.
)";

constexpr int k_same = 0, k_differ = 1, k_wrong = 2;
constexpr int k_width = 1600, k_height = 900; //!< Of glbsketch's own shots.

/// Larger than an assistant's: how glbsketch holds in large scenes is to be seen.
constexpr glbsketch::Limits k_limits{.bytes = std::size_t{4} << 30, .triangles = 100'000'000};

int numberOf(std::string_view word)
{
    int        out      = 0;
    const auto [end, e] = std::from_chars(word.data(), word.data() + word.size(), out);
    if (e != std::errc{} || end != word.data() + word.size() || out < 1)
        throw std::invalid_argument("--times takes a number, one at least.");
    return out;
}

int compare(const std::string& file, const std::vector<std::string>& plugins, int times)
{
    using Clock      = std::chrono::steady_clock;
    const auto bytes = viewer::readBytes(file, k_limits);
    std::vector<std::unique_ptr<viewer::LibraryScene>> versions;
    for (const std::string& plugin : plugins) {
        const auto library = plugin == "built-in" ? viewer::Library::builtIn() : viewer::Library::load(plugin);
        versions.push_back(std::make_unique<viewer::LibraryScene>(library, bytes, k_limits));
        std::cout << std::format("{}: glbsketch {}{}\n", versions.size(), library->name(), library->measures() ? "" : "  (not a Release build: its times say little)");
    }
    auto shots = viewer::readShots(viewer::shotFileOf(file));
    if (shots.empty())
        shots = viewer::startingShots(viewer::sceneIn(bytes, file, k_limits), k_width, k_height);

    bool same = true;
    for (const viewer::NamedShot& shot : shots) {
        std::vector<glbsketch::Drawing>  drawings(versions.size());
        std::vector<std::vector<double>> took(versions.size());
        for (int i = 0; i < times; ++i)
            for (std::size_t v = 0; v < versions.size(); ++v) {
                const auto start = Clock::now();
                drawings[v]      = versions[v]->draw(shot.shot, shot.options).value(); // nobody stops it
                took[v].push_back(std::chrono::duration<double, std::milli>(Clock::now() - start).count());
            }
        const double first = viewer::timesOf(took.front()).median;
        std::cout << std::format("\n{}, {} x {}\n  1: {:8.1f} ms\n", shot.name, shot.options.width, shot.options.height, first);
        for (std::size_t v = 1; v < versions.size(); ++v) {
            const double median     = viewer::timesOf(took[v]).median;
            const auto   difference = viewer::differenceOf(drawings.front(), drawings[v]);
            same                    = same && difference.pixels == 0;
            std::cout << std::format("  {}: {:8.1f} ms, {:.2f} of the first's; {}\n", v + 1, median, median / first,
                                     difference.pixels == 0 ? "the same picture" : std::format("{} pixels differ, by up to {}", difference.pixels, difference.most));
        }
        std::cout.flush();
    }
    return same ? k_same : k_differ;
}

} // namespace

int main(int count, char** words)
{
    try {
        std::vector<std::string> given(words + 1, words + count);
        int                      times = 5;
        if (given.size() == 1 && given.front() == "--version") {
            std::cout << GLBSKETCH_VIEWER_VERSION << '\n';
            return k_same;
        }
        if (given.size() > 1 && given.front() == "--times") {
            times = numberOf(given[1]);
            given.erase(given.begin(), given.begin() + 2);
        }
        constexpr std::size_t k_least = 3; // the scene and two versions
        if (given.size() < k_least) {
            std::cerr << k_help;
            return k_wrong;
        }
        return compare(given.front(), {given.begin() + 1, given.end()}, times);
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return k_wrong;
    }
}
