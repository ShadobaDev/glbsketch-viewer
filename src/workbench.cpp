/**
 * \file src/workbench.cpp
 * \brief Reads, draws and compares what the window shows.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#include "workbench.hpp"

#include <algorithm>
#include <cmath>
#include <exception>

namespace viewer {

namespace {

using namespace std::chrono_literals;

constexpr auto k_look = 500ms; //!< Between two looks at the plug-ins.

// Keeping up with a camera that moves.
constexpr double k_frame       = 28;           //!< Milliseconds a picture may take then: some 30 a second, with the rest of the work.
constexpr double k_leastPixels = 480 * 300;    //!< Coarser than this it is not drawn.
constexpr double k_firstGuess  = k_frame / (960 * 540); //!< Milliseconds a pixel takes, before one is measured.
constexpr auto   k_settle      = 140ms;        //!< The camera stands when it has not moved for so long.

bool isPlugin(const std::string& file)
{
    return file.ends_with(".dll") || file.ends_with(".so");
}

} // namespace

Workbench::Workbench(std::function<void()> ready) : m_cost(k_firstGuess), m_drawing(std::move(ready)) {}

void Workbench::open(const std::string& file)
{
    if (isPlugin(file))
        load(file);
    else
        openScene(file);
}

void Workbench::openScene(const std::string& file)
{
    m_scene.reset();
    m_picture.reset();
    m_problem.clear();
    m_shot = {};
    m_options.subjects.clear();
    m_drawing.forget();
    m_versions.forgetScene();
    m_reader.open(file);
}

void Workbench::load(const std::string& plugin)
{
    try {
        if (m_versions.load(plugin))
            m_reader.again(); // its scene is another's no more than its code is
    } catch (const std::exception& e) {
        m_problem = e.what();
    }
    m_hasNews = true;
}

void Workbench::update()
{
    if (Clock::now() - m_lookedAtPlugins > k_look) {
        m_lookedAtPlugins = Clock::now();
        for (const std::string& plugin : m_versions.changed()) {
            const std::size_t second = m_versions.second();
            load(plugin);
            m_versions.choose(m_versions.first(), second); // what is compared stays
        }
    }
    if (auto got = m_reader.update(m_versions.plugins())) {
        m_problem = std::move(got->problem);
        if (got->scene)
            take(*std::move(got->scene), got->others);
        m_hasNews = true;
    }
    takePicture();
}

bool Workbench::takeNews()
{
    return std::exchange(m_hasNews, false);
}

/// \p scene is shown from now on: from where the last was, when it is the same file written again.
void Workbench::take(glbsketch::Scene scene, const std::vector<SceneReader::Read::ByPlugin>& others)
{
    const bool isNew = !m_scene;
    m_scene          = std::move(scene);
    m_things         = thingsOf(*m_scene);
    m_versions.setScene(*m_scene, others);
    if (isNew) {
        start(glbsketch::Start::Whole);
        m_shots.clear();
        try {
            m_shots = readShots(shotFileOf(m_reader.file()));
        } catch (const std::exception& e) {
            m_problem = e.what();
        }
    }
    touch();
}

void Workbench::takePicture()
{
    auto picture = m_drawing.take();
    if (!picture)
        return;
    m_measures = false;
    m_coarse   = picture->coarse;
    m_versions.take(*std::move(picture));
    double took = 0, pixels = 1;
    for (const Version& version : m_versions.all())
        if (version.drawn) {
            took += version.drawn->took.back();
            pixels = static_cast<double>(version.drawn->drawing.width) * version.drawn->drawing.height;
        }
    if (m_coarse && took > 0)
        m_cost = took / pixels;
    colour();
}

/// Shows what of the last drawing is chosen. \return False when the version chosen had no part in it.
bool Workbench::colour()
{
    const glbsketch::Drawing* const drawing = m_versions.shownDrawing();
    const glbsketch::Drawing* const first   = m_versions.firstDrawing();
    const bool                      differs = m_versions.view() == View::Difference;
    if (!drawing || (differs && !first))
        return false;
    const auto start = Clock::now();
    auto       rgb   = differs ? differencePicture(*first, *drawing, m_part) : partOf(*drawing, m_versions.shown().drawn->inside, m_part);
    m_coloured       = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    m_picture        = std::make_shared<const ColouredPicture>(ColouredPicture{drawing->width, drawing->height, std::move(rgb)});
    return true;
}

glbsketch::DrawOptions Workbench::wholeOptions() const
{
    auto options   = m_options;
    options.width  = m_width;
    options.height = m_height;
    return options;
}

std::optional<Gap> Workbench::gapAt(int x, int y) const
{
    const auto& scene = m_versions.shown().scene;
    return scene ? scene->gapAt(m_shot, wholeOptions(), x, y) : std::nullopt;
}

void Workbench::ask()
{
    if (m_moving && Clock::now() - m_touched > k_settle) {
        m_moving = false;
        m_toAsk  = m_toAsk || !m_alwaysWhole;
    }
    if (!m_toAsk)
        return;
    m_toAsk            = false;
    const bool isWhole = !m_moving || m_alwaysWhole;
    auto       options = wholeOptions();
    if (!isWhole) {
        const double share = std::sqrt(std::max(k_frame / m_cost, k_leastPixels) / (static_cast<double>(options.width) * options.height));
        const auto   less  = [share](int side) { return std::max(1, static_cast<int>(std::lround(side * std::min(1.0, share)))); };
        options.width      = less(options.width);
        options.height     = less(options.height);
        options.fineness   = 1;
        options.shade      = options.shade && m_part == Part::Shade; // what is looked at stays, whatever it takes
        options.occlusion  = options.occlusion && m_part == Part::Occlusion;
    }
    m_measures = m_times > 1;
    std::vector<std::shared_ptr<const LibraryScene>> scenes;
    const std::vector<Version>& all = m_versions.all();
    for (std::size_t i = 0; i < all.size(); ++i) {
        const bool isShown = (i == m_versions.first() && (isWhole || m_versions.view() != View::Second)) || (i == m_versions.second() && (isWhole || m_versions.view() != View::First));
        if (all[i].scene && (m_measures || isShown))
            scenes.push_back(all[i].scene);
    }
    m_drawing.ask({.scenes = std::move(scenes), .shot = m_shot, .options = options, .finished = m_moving, .coarse = !isWhole, .times = m_times, .inside = isOfInside(m_part)});
    m_times = 1;
}

void Workbench::touch()
{
    m_touched = Clock::now();
    m_moving = m_toAsk = m_hasNews = true;
    ++m_changes;
}

void Workbench::start(glbsketch::Start from)
{
    m_shot = glbsketch::startingShot(*m_scene, from, m_height > 0 ? static_cast<float>(m_width) / static_cast<float>(m_height) : 1, m_shot);
    touch();
}

void Workbench::setSize(int width, int height)
{
    if (width == m_width && height == m_height)
        return;
    m_width  = width;
    m_height = height;
    touch();
}

void Workbench::setPart(Part part)
{
    const bool toldInside = isOfInside(m_part);
    m_part                = part;
    // What is chosen to be looked at is drawn.
    bool* const needed = part == Part::Shade ? &m_options.shade : part == Part::Occlusion ? &m_options.occlusion : part == Part::Grid ? &m_options.grid : nullptr;
    if ((needed && !std::exchange(*needed, true)) || (isOfInside(part) && !toldInside))
        touch();
    else
        colour();
}

void Workbench::setView(View view)
{
    m_versions.setView(view);
    if (!colour()) // drawn anew only when it is not there
        touch();
}

void Workbench::choose(std::size_t first, std::size_t second)
{
    m_versions.choose(first, second);
    const auto isDrawn = [&](std::size_t at) { return m_versions.all()[at].drawn.has_value(); };
    if (!isDrawn(first) || !isDrawn(second) || !colour())
        touch();
}

void Workbench::remove(std::size_t version)
{
    m_versions.remove(version);
    touch();
}

void Workbench::setAlwaysWhole(bool is)
{
    m_alwaysWhole = is;
    touch();
}

void Workbench::measure(int times)
{
    m_times = times;
    m_toAsk = true;
}

void Workbench::keepShot(const std::string& name)
{
    NamedShot kept{name, m_shot, wholeOptions()};
    std::erase_if(m_shots, [&](const NamedShot& one) { return one.name == name; });
    m_shots.push_back(std::move(kept));
    writeShots();
}

void Workbench::dropShot(std::size_t at)
{
    m_shots.erase(m_shots.begin() + static_cast<std::ptrdiff_t>(at));
    writeShots();
}

void Workbench::writeShots()
{
    try {
        viewer::writeShots(shotFileOf(m_reader.file()), m_shots);
    } catch (const std::exception& e) {
        m_problem = e.what();
    }
}

void Workbench::goTo(const NamedShot& kept)
{
    m_shot          = kept.shot;
    m_options       = kept.options;
    const auto size = std::ranges::find_if(k_sizes, [&](const PictureSize& one) { return one.width == kept.options.width && one.height == kept.options.height; });
    m_sizeChosen    = size == k_sizes.end() ? 0 : static_cast<std::size_t>(size - k_sizes.begin()); // kept in a window of its size, it is the window's again
    touch();
}

} // namespace viewer
