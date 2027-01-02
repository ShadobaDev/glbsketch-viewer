/**
 * \file src/shot_list.cpp
 * \brief The places a scene is compared from, kept in a file beside it.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#include "shot_list.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <utility>

namespace viewer {

namespace {

using nlohmann::json;
using glbsketch::Camera;
using glbsketch::DrawOptions;
using glbsketch::Light;
using glbsketch::Shot;

constexpr std::array<const char*, 3> k_lenses{"straight", "panorama", "fisheye"}; //!< In the order of glbsketch::Lens.

std::filesystem::path pathOf(const std::string& file)
{
    return {std::u8string(file.begin(), file.end())};
}

json written(const NamedShot& named)
{
    const Camera&      camera   = named.shot.camera;
    const Light&       light    = named.shot.light;
    const DrawOptions& options  = named.options;
    json               versions = json::object();
    for (const Shot::Version& version : named.shot.versions)
        versions[version.name] = version.version;
    return {{"name", named.name},
            {"camera",
             {{"at", {camera.at.x, camera.at.y, camera.at.z}}, {"yaw", camera.yaw}, {"pitch", camera.pitch}, {"roll", camera.roll}, {"lens", k_lenses.at(static_cast<std::size_t>(camera.lens))},
              {"width", camera.width}, {"keepVerticals", camera.keepVerticals}}},
            {"light", {{"sun", light.sun}, {"sunYaw", light.sunYaw}, {"sunHeight", light.sunHeight}, {"sources", light.sources}}},
            {"versions", versions},
            {"hidden", named.shot.hidden},
            {"drawing",
             {{"width", options.width}, {"height", options.height}, {"fineness", options.fineness}, {"line", options.line}, {"shade", options.shade}, {"grid", options.grid},
              {"threads", options.threads}, {"gridEvery", options.gridEvery}, {"subjects", options.subjects}, {"occlusion", options.occlusion}}}};
}

/// Each value has to be there: a file with one left out was not written by this program.
NamedShot readOne(const json& from)
{
    NamedShot    out;
    const json  &camera = from.at("camera"), &light = from.at("light"), &drawing = from.at("drawing");
    const auto   at   = camera.at("at").get<std::array<float, 3>>();
    const auto   lens = std::ranges::find(k_lenses, camera.at("lens").get<std::string>());
    if (lens == k_lenses.end())
        throw std::invalid_argument("there is no such lens");
    from.at("name").get_to(out.name);
    Camera& to = out.shot.camera;
    to.at      = {at[0], at[1], at[2]};
    to.lens    = static_cast<glbsketch::Lens>(lens - k_lenses.begin());
    camera.at("yaw").get_to(to.yaw);
    camera.at("pitch").get_to(to.pitch);
    camera.at("roll").get_to(to.roll);
    camera.at("width").get_to(to.width);
    camera.at("keepVerticals").get_to(to.keepVerticals);
    light.at("sun").get_to(out.shot.light.sun);
    light.at("sunYaw").get_to(out.shot.light.sunYaw);
    light.at("sunHeight").get_to(out.shot.light.sunHeight);
    light.at("sources").get_to(out.shot.light.sources);
    for (const auto& [name, version] : from.at("versions").items())
        out.shot.versions.push_back({name, version.get<std::string>()});
    from.at("hidden").get_to(out.shot.hidden);
    drawing.at("width").get_to(out.options.width);
    drawing.at("height").get_to(out.options.height);
    drawing.at("fineness").get_to(out.options.fineness);
    drawing.at("line").get_to(out.options.line);
    drawing.at("shade").get_to(out.options.shade);
    drawing.at("grid").get_to(out.options.grid);
    drawing.at("threads").get_to(out.options.threads);
    drawing.at("gridEvery").get_to(out.options.gridEvery);
    drawing.at("subjects").get_to(out.options.subjects);
    drawing.at("occlusion").get_to(out.options.occlusion);
    return out;
}

} // namespace

std::string shotFileOf(const std::string& sceneFile) { return sceneFile + ".shots.json"; }

std::vector<NamedShot> readShots(const std::string& file)
{
    if (!std::filesystem::exists(pathOf(file)))
        return {};
    std::ifstream          from(pathOf(file), std::ios::binary);
    std::vector<NamedShot> out;
    try {
        for (const json& one : json::parse(from))
            out.push_back(readOne(one));
    } catch (const std::exception& e) {
        throw std::runtime_error(file + " is not a list of shots: " + e.what());
    }
    return out;
}

void writeShots(const std::string& file, const std::vector<NamedShot>& shots)
{
    json all = json::array();
    for (const NamedShot& shot : shots)
        all.push_back(written(shot));
    constexpr int k_indent = 2;
    std::ofstream to(pathOf(file), std::ios::binary);
    to << all.dump(k_indent) << '\n';
    to.close();
    if (!to)
        throw std::runtime_error("Could not write " + file + ".");
}

std::vector<NamedShot> startingShots(const glbsketch::Scene& scene, int width, int height)
{
    using glbsketch::Start;
    constexpr std::array<std::pair<const char*, Start>, 5> k_starts{{{"whole", Start::Whole}, {"eye level", Start::EyeLevel}, {"low", Start::Low}, {"above", Start::Above}, {"close", Start::Close}}};
    std::vector<NamedShot>                                 out;
    for (const auto& [name, start] : k_starts) {
        const Shot shot = glbsketch::startingShot(scene, start, static_cast<float>(width) / static_cast<float>(height));
        out.push_back({name, shot, {.width = width, .height = height, .shade = false}});
        out.push_back({std::string(name) + ", all", shot, {.width = width, .height = height, .grid = true, .occlusion = true}});
    }
    return out;
}

} // namespace viewer
