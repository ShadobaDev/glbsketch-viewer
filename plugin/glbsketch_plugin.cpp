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

#include <cstddef>
#include <cstdio>
#include <exception>
#include <new>
#include <span>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

#ifndef GLBSKETCH_PLUGIN_EXPORT // built into a program
#define GLBSKETCH_PLUGIN_EXPORT
#endif

namespace {

using namespace glbsketch;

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

void* drawJob(const void* scene, const GlbsketchPluginJob* job, void* stop, char* problem, std::size_t room)
{
    return guarded(problem, room, [&]() -> void* {
        DrawOptions options;
        options.width     = job->pictureWidth;
        options.height    = job->pictureHeight;
        options.fineness  = job->fineness;
        options.line      = job->line;
        options.shade     = job->shade != 0;
        options.grid      = job->grid != 0;
        options.threads   = job->threads;
        options.gridEvery = job->gridEvery;
        options.subjects  = listOf(job->subjects);
        options.occlusion = job->occlusion != 0;
        auto drawing      = draw(*static_cast<const Scene*>(scene), shotOf(*job), options, static_cast<std::stop_source*>(stop)->get_token());
        return drawing ? new Drawing(*std::move(drawing)) : nullptr;
    });
}

const std::uint8_t* partOf(const void* drawing, const char* name, std::size_t* size)
{
    const auto&            from = *static_cast<const Drawing*>(drawing);
    const std::string_view part = name;
    const auto*            out  = part == "ink" ? &from.ink : part == "shade" ? &from.shade : part == "occlusion" ? &from.occlusion : part == "grid" ? &from.grid : part == "seen" ? &from.seen
                                : part == "lined" ? &from.lined : nullptr;
    *size = out ? out->size() : 0;
    return *size > 0 ? out->data() : nullptr;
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
        .isLit       = [](const void* drawing) -> std::int32_t { return static_cast<const Drawing*>(drawing)->lit ? 1 : 0; },
        .dropDrawing = [](void* drawing) { delete static_cast<Drawing*>(drawing); },
    };
    return &k_plugin;
}
