/**
 * \file src/version_list.cpp
 * \brief Loads, chooses and compares versions of glbsketch.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#include "version_list.hpp"

#include <algorithm>
#include <exception>
#include <utility>

namespace viewer {

VersionList::VersionList()
{
    Version builtIn;
    builtIn.library = Library::builtIn();
    m_versions.push_back(std::move(builtIn));
}

bool VersionList::load(const std::string& file)
{
    auto at = std::ranges::find(m_versions, file, &Version::file);
    try {
        Version made;
        made.file = file;
        made.watch.emplace(file);
        made.library = Library::load(file);
        if (at == m_versions.end())
            at = m_versions.insert(at, std::move(made));
        else
            *at = std::move(made);
    } catch (const std::exception& e) {
        if (at == m_versions.end())
            throw;
        at->problem = e.what();
        return false;
    }
    m_second = static_cast<std::size_t>(at - m_versions.begin());
    return true;
}

void VersionList::remove(std::size_t at)
{
    m_versions.erase(m_versions.begin() + static_cast<std::ptrdiff_t>(at));
    const auto moved = [&](std::size_t chosen) { return chosen == at ? 0 : chosen > at ? chosen - 1 : chosen; };
    m_first          = moved(m_first);
    m_second         = moved(m_second);
    if (m_first == m_second)
        m_view = View::First;
}

std::vector<std::string> VersionList::changed()
{
    std::vector<std::string> out;
    for (Version& version : m_versions)
        if (version.watch && version.watch->changed())
            out.push_back(version.file);
    return out;
}

void VersionList::choose(std::size_t first, std::size_t second)
{
    m_first  = first;
    m_second = second;
    compare(m_isWhole);
}

void VersionList::forgetScene()
{
    for (Version& version : m_versions) {
        version.scene.reset();
        version.drawn.reset();
        version.differs.reset();
    }
}

void VersionList::setScene(const glbsketch::Scene& scene, const std::vector<SceneReader::Read::ByPlugin>& others)
{
    for (Version& version : m_versions) {
        const auto read = std::ranges::find(others, version.library, &SceneReader::Read::ByPlugin::library);
        if (version.library->isBuiltIn()) {
            version.scene = std::make_shared<LibraryScene>(scene);
        } else if (read != others.end()) { // else it was loaded meanwhile, and the file is read once more
            version.scene   = read->scene;
            version.problem = read->problem;
        }
    }
}

void VersionList::take(DrawingThread::Picture picture)
{
    for (Version& version : m_versions) {
        const auto drawn = std::ranges::find(picture.drawn, version.scene, &DrawingThread::Drawn::scene);
        version.drawn.reset();
        if (!version.scene || drawn == picture.drawn.end())
            continue;
        version.problem = drawn->problem;
        if (drawn->problem.empty())
            version.drawn = std::move(*drawn);
    }
    compare(!picture.coarse);
}

/// Counts what each version drew otherwise than the first.
void VersionList::compare(bool isWhole)
{
    m_isWhole         = isWhole;
    const auto& first = m_versions[m_first].drawn;
    for (Version& version : m_versions)
        version.differs = isWhole && first && version.drawn && &version.drawn != &first ? std::optional(differenceOf(first->drawing, version.drawn->drawing)) : std::nullopt;
}

std::vector<std::shared_ptr<const Library>> VersionList::plugins() const
{
    std::vector<std::shared_ptr<const Library>> out;
    for (const Version& version : m_versions)
        if (!version.library->isBuiltIn())
            out.push_back(version.library);
    return out;
}

const glbsketch::Drawing* VersionList::firstDrawing() const
{
    const auto& drawn = m_versions[m_first].drawn;
    return drawn ? &drawn->drawing : nullptr;
}

const glbsketch::Drawing* VersionList::shownDrawing() const
{
    const auto& drawn = m_versions[m_view == View::First ? m_first : m_second].drawn;
    return drawn ? &drawn->drawing : nullptr;
}

} // namespace viewer
