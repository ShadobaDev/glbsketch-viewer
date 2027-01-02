/**
 * \file src/things.cpp
 * \brief Gathers the things of a scene.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#include "things.hpp"

#include <algorithm>
#include <cstddef>
#include <unordered_map>

namespace viewer {

std::vector<Thing> thingsOf(const glbsketch::Scene& scene)
{
    std::vector<Thing>                           out;
    std::unordered_map<std::string, std::size_t> places;
    for (const glbsketch::Object& object : scene.objects()) {
        const auto [at, isNew] = places.try_emplace(object.name, out.size());
        if (isNew)
            out.push_back({object.name, {}});
        out[at->second].versions.push_back(object.version);
    }
    return out;
}

const std::string& versionOf(const Thing& thing, const glbsketch::Shot& shot)
{
    const auto said = std::ranges::find(shot.versions, thing.name, &glbsketch::Shot::Version::name);
    return said != shot.versions.end() && std::ranges::find(thing.versions, said->version) != thing.versions.end() ? said->version : thing.versions.front();
}

} // namespace viewer
