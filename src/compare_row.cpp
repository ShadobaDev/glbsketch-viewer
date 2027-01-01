/**
 * \file src/compare_row.cpp
 * \brief Reckons what is told of a version of glbsketch beside the others.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#include "compare_row.hpp"

#include "times.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <string_view>
#include <utility>

namespace viewer {

namespace {

double medianOf(std::vector<double> took) { return timesOf(std::move(took)).median; }

/// The median of what \p value has of each of \p all.
double medianOf(const std::vector<Stages>& all, double Stages::*value)
{
    std::vector<double> took;
    for (const Stages& one : all)
        took.push_back(one.*value);
    return medianOf(std::move(took));
}

/// The folder the plug-in \p file was built in, past the one Visual Studio makes for the kind of build.
std::string folderOf(const std::string& file)
{
    constexpr std::array<std::string_view, 4> k_builds{"Release", "RelWithDebInfo", "MinSizeRel", "Debug"};
    const auto nameOf = [](const std::filesystem::path& folder) {
        const std::u8string name = folder.filename().u8string();
        return std::string(name.begin(), name.end());
    };
    const auto        folder = std::filesystem::path(std::u8string(file.begin(), file.end())).parent_path();
    const std::string name   = nameOf(folder);
    return std::ranges::find(k_builds, name) == k_builds.end() ? name : nameOf(folder.parent_path());
}

std::string nameOf(const Version& version)
{
    const std::string whole     = version.library->name();
    const std::string glbsketch = whole.substr(0, whole.find(',')); // the compiler and the build come after it
    return version.library->isBuiltIn() ? glbsketch + " (built in)" : folderOf(version.file) + ": " + glbsketch;
}

} // namespace

std::vector<CompareRow> rowsOf(const VersionList& versions)
{
    std::vector<CompareRow> out;
    const auto&             first = versions.all()[versions.first()].drawn;
    for (const Version& version : versions.all()) {
        CompareRow& row = out.emplace_back();
        row.name        = nameOf(version);
        if (!version.drawn || version.drawn->took.empty())
            continue;
        const DrawingThread::Drawn& drawn = *version.drawn;
        row.took                          = medianOf(drawn.took);
        row.measured                      = drawn.took.size() > 1 && first && first->took.size() > 1;
        if (first && !first->took.empty() && &version.drawn != &first)
            row.more = *row.took / medianOf(first->took) - 1;
        if (version.library->tellsInside() && !drawn.stages.empty())
            row.stages = Stages{medianOf(drawn.stages, &Stages::looking), medianOf(drawn.stages, &Stages::lines), medianOf(drawn.stages, &Stages::pixels)};
        if (!drawn.withoutShade.empty())
            row.shade = *row.took - medianOf(drawn.withoutShade);
        if (!drawn.withoutOcclusion.empty())
            row.occlusion = *row.took - medianOf(drawn.withoutOcclusion);
    }
    return out;
}

} // namespace viewer
