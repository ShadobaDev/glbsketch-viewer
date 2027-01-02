/**
 * \file plugin/glbsketch_plugin.cpp
 * \brief The edge of glbsketch_plugin.h round the glbsketch it is built with.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#include "glbsketch_plugin.h"

#include <glbsketch/drawing.hpp>
#include <glbsketch/scene.hpp>
#include <glbsketch/shot.hpp>
#ifdef GLBSKETCH_PLUGIN_INSIDE
#include GLBSKETCH_PLUGIN_INSIDE
#endif

#include <chrono>
#include <cstddef>
#include <cstdio>
#include <exception>
#include <new>
#include <span>
#include <stop_token>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#ifndef GLBSKETCH_PLUGIN_EXPORT // built into a program
#define GLBSKETCH_PLUGIN_EXPORT
#endif

namespace {

using namespace glbsketch;

#ifdef GLBSKETCH_PLUGIN_INSIDE
constexpr bool k_tellsInside = true;
#else // a version that does not tell it: as one that tells nothing
constexpr bool k_tellsInside = false;
struct Inside {
    bool                            pictures = false;
    std::chrono::steady_clock::duration looking{}, lines{}, pixels{};
    std::vector<float>              distance;
    std::vector<Vec3>               facing;
    std::vector<std::uint8_t>       strays, slivers;
};
#endif

/// What is given to the window as one drawing.
struct Drawn {
    Drawing drawing;
    Inside  inside;
};

/// What \p work gives; null, with \p problem told, when it throws: nothing thrown may cross to a program made by another compiler.
template <typename Work>
void* guarded(char* problem, std::size_t room, Work work) noexcept
{
    std::snprintf(problem, room, "%s", "");
    try {
        return work();
    } catch (const std::exception& e) {
        std::snprintf(problem, room, "%s", e.what());
    } catch (...) {
        std::snprintf(problem, room, "%s", "Something unknown went wrong.");
    }
    return nullptr;
}

std::vector<std::string> listOf(const GlbsketchPluginNames& names)
{
    return {names.names, names.names + names.count};
}

void* readScene(const void* glb, std::size_t size, std::size_t mostBytes, std::size_t mostTriangles, char* problem, std::size_t room)
{
    return guarded(problem, room, [&] { return new Scene(Scene::read({static_cast<const std::byte*>(glb), size}, {.bytes = mostBytes, .triangles = mostTriangles})); });
}

Shot shotOf(const GlbsketchPluginJob& job)
{
    Shot shot;
    shot.camera = {.at = {job.at[0], job.at[1], job.at[2]}, .yaw = job.yaw, .pitch = job.pitch, .roll = job.roll, .lens = static_cast<Lens>(job.lens), .width = job.width,
                   .keepVerticals = job.keepVerticals != 0};
    shot.light  = {.sun = job.sun != 0, .sunYaw = job.sunYaw, .sunHeight = job.sunHeight, .sources = listOf(job.sources)};
    shot.hidden = listOf(job.hidden);
    for (std::size_t i = 0; i < job.versions.count; ++i)
        shot.versions.push_back({job.versionsOf.names[i], job.versions.names[i]});
    return shot;
}

DrawOptions optionsOf(const GlbsketchPluginJob& job)
{
    DrawOptions options;
    options.width     = job.pictureWidth;
    options.height    = job.pictureHeight;
    options.fineness  = job.fineness;
    options.line      = job.line;
    options.shade     = job.shade != 0;
    options.grid      = job.grid != 0;
    options.threads   = job.threads;
    options.gridEvery = job.gridEvery;
    options.subjects  = listOf(job.subjects);
    options.occlusion = job.occlusion != 0;
    return options;
}

void* drawJob(const void* scene, const GlbsketchPluginJob* job, void* stop, char* problem, std::size_t room)
{
    return guarded(problem, room, [&]() -> void* {
        const Scene& from  = *static_cast<const Scene*>(scene);
        const auto   token = static_cast<std::stop_source*>(stop)->get_token();
        Inside       inside;
        inside.pictures = job->insidePictures != 0;
#ifdef GLBSKETCH_PLUGIN_INSIDE
        auto drawing = draw(from, shotOf(*job), optionsOf(*job), token, inside);
#else
        auto drawing = draw(from, shotOf(*job), optionsOf(*job), token);
#endif
        return drawing ? new Drawn{*std::move(drawing), std::move(inside)} : nullptr;
    });
}

const std::uint8_t* partOf(const void* drawing, const char* name, std::size_t* size)
{
    const auto& [from, inside]  = *static_cast<const Drawn*>(drawing);
    const std::string_view part = name;
    const auto*            out  = part == "ink" ? &from.ink : part == "shade" ? &from.shade : part == "occlusion" ? &from.occlusion : part == "grid" ? &from.grid : part == "seen" ? &from.seen
                                : part == "lined" ? &from.lined : part == "strays" ? &inside.strays : part == "slivers" ? &inside.slivers : nullptr;
    *size = out ? out->size() : 0;
    return *size > 0 ? out->data() : nullptr;
}

double stageOf(const void* drawing, const char* name)
{
    const Inside&          from  = static_cast<const Drawn*>(drawing)->inside;
    const std::string_view stage = name;
    const auto             took  = stage == "looking" ? from.looking : stage == "lines" ? from.lines : stage == "pixels" ? from.pixels : std::chrono::steady_clock::duration{};
    return std::chrono::duration<double, std::milli>(took).count();
}

const float* numbersOf(const void* drawing, const char* name, std::size_t* size)
{
    constexpr std::size_t k_each = 3; // to a way
    static_assert(sizeof(Vec3) == k_each * sizeof(float));
    const Inside&          from    = static_cast<const Drawn*>(drawing)->inside;
    const std::string_view numbers = name;
    *size = numbers == "distance" ? from.distance.size() : numbers == "facing" ? from.facing.size() * k_each : 0;
    return *size == 0 ? nullptr : numbers == "distance" ? from.distance.data() : &from.facing.front().x;
}

std::int32_t gapOf([[maybe_unused]] const void* scene, [[maybe_unused]] const GlbsketchPluginJob* job, [[maybe_unused]] std::int32_t x, [[maybe_unused]] std::int32_t y,
                   [[maybe_unused]] GlbsketchPluginGap* out)
{
#ifdef GLBSKETCH_PLUGIN_INSIDE
    try {
        if (const auto gap = gapAt(*static_cast<const Scene*>(scene), shotOf(*job), optionsOf(*job), x, y)) {
            *out = {gap->turn, gap->turnOfLine, gap->step, gap->stepOfLine};
            return 1;
        }
    } catch (const std::exception&) { // options that cannot be drawn: the drawing tells it
    }
#endif
    return 0;
}

} // namespace

extern "C" GLBSKETCH_PLUGIN_EXPORT const GlbsketchPlugin* glbsketch_plugin(void)
{
    static const GlbsketchPlugin k_plugin{
        .edge        = GLBSKETCH_PLUGIN_EDGE,
        .release     = GLBSKETCH_PLUGIN_RELEASE,
        .name        = GLBSKETCH_PLUGIN_NAME,
        .readScene   = &readScene,
        .dropScene   = [](void* scene) { delete static_cast<Scene*>(scene); },
        .makeStop    = []() -> void* { return new (std::nothrow) std::stop_source; },
        .askToStop   = [](void* stop) { static_cast<std::stop_source*>(stop)->request_stop(); },
        .dropStop    = [](void* stop) { delete static_cast<std::stop_source*>(stop); },
        .draw        = &drawJob,
        .part        = &partOf,
        .isLit       = [](const void* drawing) -> std::int32_t { return static_cast<const Drawn*>(drawing)->drawing.lit ? 1 : 0; },
        .dropDrawing = [](void* drawing) { delete static_cast<Drawn*>(drawing); },
        .tellsInside = k_tellsInside ? 1 : 0,
        .stage       = &stageOf,
        .numbers     = &numbersOf,
        .gapAt       = &gapOf,
    };
    return &k_plugin;
}
