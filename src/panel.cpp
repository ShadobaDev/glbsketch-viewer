/**
 * \file src/panel.cpp
 * \brief The sections of the panel.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#include "panel.hpp"

#include "times.hpp"

#include <algorithm>
#include <filesystem>
#include <format>
#include <optional>
#include <thread>
#include <utility>

namespace viewer {

namespace {

constexpr float k_narrowest = 10, k_widest = 120, k_widestBent = 340; //!< What a lens takes in, in degrees: a straight one, and a bent one.

constexpr int   k_finest = 8;                      //!< Of glbsketch::DrawOptions, as the next three.
constexpr float k_thinnest = 0.5f, k_thickest = 24;
constexpr float k_leastSquare = 0.05f, k_mostSquare = 10;
constexpr float k_mostYaw = 180, k_mostHeight = 90; //!< Of the sun, in degrees.
constexpr int   k_mostTimes = 1000;                //!< One picture is drawn to be measured.
constexpr float k_leastList = 200;                 //!< The height the list of things has at least: the panel is scrolled then.

/// The median of what \p value has of each of \p all.
template <typename Value>
double medianOf(const std::vector<Stages>& all, Value Stages::*value)
{
    std::vector<double> took;
    for (const Stages& one : all)
        took.push_back(one.*value);
    return timesOf(std::move(took)).median;
}

/// Where the time went. The lines are always two: nothing below them jumps.
void showStages(const Version& version)
{
    if (!version.library->tellsInside())
        ImGui::TextDisabled("does not tell its stages");
    else if (!version.drawn)
        ImGui::TextDisabled("looking, lines, pixels");
    else
        ImGui::Text("looking %.1f, lines %.1f, pixels %.1f ms", medianOf(version.drawn->stages, &Stages::looking), medianOf(version.drawn->stages, &Stages::lines),
                    medianOf(version.drawn->stages, &Stages::pixels));
    std::string costs;
    const auto  add = [&](const char* name, const std::vector<double>& without) {
        if (!without.empty())
            costs += std::format("{}{} {:.1f} ms", costs.empty() ? "" : ", ", name, timesOf(version.drawn->took).median - timesOf(without).median);
    };
    if (version.drawn) {
        add("shade", version.drawn->withoutShade);
        add("occlusion", version.drawn->withoutOcclusion);
    }
    if (costs.empty())
        ImGui::TextDisabled("Measure tells what shade and occlusion cost");
    else
        ImGui::Text("of it %s", costs.c_str());
}

const char* labelOf(const std::string& version) { return version.empty() ? "(no version)" : version.c_str(); }

} // namespace

void Panel::show()
{
    const std::string& file = m_bench.reader().file();
    if (ImGui::Button("Open..."))
        m_askOfFile();
    if (file.empty())
        ImGui::TextWrapped("Or drop a GLB file here.");
    else
        ImGui::TextWrapped("%s", file.c_str());
    if (m_bench.reader().isReading())
        ImGui::TextUnformatted("Reading...");
    if (!m_bench.problem().empty())
        ImGui::TextWrapped("%s", m_bench.problem().c_str());
    if (!m_bench.scene())
        return;
    ImGui::Text("%zu things, %zu triangles", m_bench.things().size(), m_bench.scene()->triangleCount());
    if (std::exchange(m_versions, m_bench.versions().all().size()) < m_bench.versions().all().size())
        ImGui::SetNextItemOpen(true); // else a plug-in would be loaded and nothing be seen of it
    if (ImGui::CollapsingHeader("Versions and times"))
        showTimes();
    if (ImGui::CollapsingHeader("Shots"))
        showShots();
    if (ImGui::CollapsingHeader("Camera", ImGuiTreeNodeFlags_DefaultOpen))
        showCamera();
    if (ImGui::CollapsingHeader("Drawing"))
        showOptions();
    if (ImGui::CollapsingHeader("Light"))
        showLight();
    if (ImGui::CollapsingHeader("Things", ImGuiTreeNodeFlags_DefaultOpen))
        showThings();
    showMenu();
}

void Panel::showTimes()
{
    for (std::size_t i = 0; i < m_bench.versions().all().size(); ++i) {
        ImGui::PushID(static_cast<int>(i));
        const bool stays = showVersion(i);
        ImGui::PopID();
        if (!stays) {
            m_bench.remove(i);
            break;
        }
    }
    if (m_bench.versions().all().size() > 1)
        chooseView();
    else
        ImGui::TextDisabled("Drop a plug-in here to compare it.");
    ImGui::Text("Coloured in %.1f ms", m_bench.colouredIn());
    if (ImGui::SmallButton("Measure"))
        m_bench.measure(m_times);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 6);
    if (ImGui::InputInt("times", &m_times))
        m_times = std::clamp(m_times, 2, k_mostTimes);
    if (m_bench.isMeasuring()) {
        ImGui::SameLine();
        ImGui::TextUnformatted("...");
    }
    if (bool is = m_bench.isAlwaysWhole(); ImGui::Checkbox("Draw whole while moving", &is))
        m_bench.setAlwaysWhole(is);
}

/// One version: what it is, its times, and what it draws otherwise than the first. \return False when it is to go.
bool Panel::showVersion(std::size_t at)
{
    const VersionList& versions = m_bench.versions();
    const Version&     version  = versions.all()[at];
    bool               stays    = true;
    if (versions.all().size() > 1) {
        if (ImGui::RadioButton("1", versions.first() == at))
            m_bench.choose(at, versions.second());
        ImGui::SameLine();
        if (ImGui::RadioButton("2", versions.second() == at))
            m_bench.choose(versions.first(), at);
        ImGui::SameLine();
        if (!version.library->isBuiltIn()) {
            stays = !ImGui::SmallButton("x");
            ImGui::SameLine();
            ImGui::TextUnformatted(std::filesystem::path(std::u8string(version.file.begin(), version.file.end())).parent_path().filename().string().c_str());
        } else {
            ImGui::TextUnformatted("built in");
        }
    }
    ImGui::TextWrapped("%s", version.library->name().c_str());
    if (!version.library->measures())
        ImGui::TextColored({1, 0.6f, 0.2f, 1}, "Not a Release build: its times say little.");
    if (!version.problem.empty())
        ImGui::TextWrapped("%s", version.problem.c_str());
    // The lines are always there: nothing below them jumps.
    if (version.drawn && version.drawn->took.size() > 1) {
        const auto [best, median, worst] = timesOf(version.drawn->took);
        ImGui::Text("best %.1f, median %.1f, worst %.1f ms", best, median, worst);
    } else if (version.drawn) {
        ImGui::Text("%d x %d in %.1f ms", version.drawn->drawing.width, version.drawn->drawing.height, version.drawn->took.back());
    } else {
        ImGui::TextDisabled(version.scene || m_bench.reader().file().empty() ? "not drawn" : "reading...");
    }
    showStages(version);
    if (at == versions.first())
        return stays;
    if (!version.differs)
        ImGui::TextDisabled("not compared");
    else if (version.differs->pixels == 0)
        ImGui::TextUnformatted("the same picture as 1");
    else
        ImGui::Text("%zu pixels differ, by up to %d", version.differs->pixels, version.differs->most);
    return stays;
}

void Panel::chooseView()
{
    constexpr std::array<std::pair<const char*, View>, 3> k_views{{{"Show 1", View::First}, {"2", View::Second}, {"Difference", View::Difference}}};
    constexpr std::array<ImGuiKey, k_views.size()>        k_keys{ImGuiKey_1, ImGuiKey_2, ImGuiKey_3};
    for (std::size_t i = 0; i < k_views.size(); ++i) {
        const auto& [name, view] = k_views[i];
        if (i > 0)
            ImGui::SameLine();
        if (ImGui::RadioButton(name, m_bench.versions().view() == view) || (!ImGui::GetIO().WantTextInput && ImGui::IsKeyPressed(k_keys[i], false)))
            m_bench.setView(view);
    }
    if (m_bench.versions().view() == View::Difference)
        ImGui::TextWrapped("Red: 2 has more. Blue: less. Keys 1, 2, 3.");
    else
        ImGui::TextDisabled("Keys 1, 2, 3.");
}

/// The places kept beside the scene, for glbsketch-compare and to come back to.
void Panel::showShots()
{
    const std::vector<NamedShot>& shots = m_bench.shots();
    std::optional<std::size_t>    gone;
    for (std::size_t i = 0; i < shots.size(); ++i) {
        ImGui::PushID(static_cast<int>(i));
        if (ImGui::SmallButton("x"))
            gone = i;
        ImGui::SameLine();
        if (ImGui::Selectable("##go"))
            m_bench.goTo(shots[i]);
        ImGui::SameLine();
        ImGui::TextUnformatted(shots[i].name.c_str());
        ImGui::PopID();
    }
    if (gone)
        m_bench.dropShot(*gone);
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x / 2);
    ImGui::InputTextWithHint("##name", "name", m_shotName.data(), m_shotName.size());
    ImGui::SameLine();
    ImGui::BeginDisabled(m_shotName.front() == 0);
    if (ImGui::SmallButton("Keep this shot")) {
        m_bench.keepShot(m_shotName.data());
        m_shotName.fill(0);
    }
    ImGui::EndDisabled();
}

void Panel::showOptions()
{
    constexpr const char* k_parts = "All, coloured\0Ink\0Shade\0Occlusion\0Grid\0Whose surface\0Whose line\0Distance\0Facing\0Lines taken away\0"; // in the order of Part
    if (int part = static_cast<int>(m_bench.part()); ImGui::Combo("Show", &part, k_parts, static_cast<int>(Part::Taken) + 1)) // all of them at once
        m_bench.setPart(static_cast<Part>(part));
    if ((m_bench.part() == Part::Seen || m_bench.part() == Part::Lined) && m_bench.options().subjects.empty())
        ImGui::TextWrapped("Choose what is told apart: right click on a thing.");
    if (isOfInside(m_bench.part()))
        explainInside();
    bool changed = ImGui::Checkbox("Shade", &m_bench.options().shade);
    ImGui::SameLine();
    changed |= ImGui::Checkbox("Occlusion", &m_bench.options().occlusion);
    ImGui::SameLine();
    changed |= ImGui::Checkbox("Grid", &m_bench.options().grid);
    if (m_bench.options().grid)
        changed |= ImGui::SliderFloat("Square", &m_bench.options().gridEvery, k_leastSquare, k_mostSquare, "%.2f m", ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
    changed |= ImGui::SliderInt("Fineness", &m_bench.options().fineness, 1, k_finest, "%d", ImGuiSliderFlags_AlwaysClamp);
    changed |= ImGui::SliderFloat("Line", &m_bench.options().line, k_thinnest, k_thickest, "%.1f pixels", ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
    static const int mostThreads = static_cast<int>(std::max(1u, std::thread::hardware_concurrency()));
    if (int threads = static_cast<int>(m_bench.options().threads); ImGui::SliderInt("Threads", &threads, 0, mostThreads, threads == 0 ? "glbsketch's choice" : "%d", ImGuiSliderFlags_AlwaysClamp)) {
        m_bench.options().threads = static_cast<unsigned>(threads);
        changed                   = true;
    }
    if (ImGui::BeginCombo("Size", k_sizes[m_bench.sizeChosen()].name)) {
        for (std::size_t i = 0; i < k_sizes.size(); ++i)
            if (ImGui::Selectable(k_sizes[i].name, i == m_bench.sizeChosen())) {
                m_bench.chooseSize(i);
                m_view.resetZoom();
            }
        ImGui::EndCombo();
    }
    if (changed)
        m_bench.touch();
}

void Panel::explainInside()
{
    if (m_bench.versions().view() == View::Difference)
        ImGui::TextWrapped("This is not compared: show 1 or 2.");
    else if (!m_bench.versions().shown().library->tellsInside())
        ImGui::TextWrapped("This glbsketch does not tell its inside.");
    else if (m_bench.part() == Part::Distance)
        ImGui::TextWrapped("The darker, the nearer.");
    else if (m_bench.part() == Part::Facing)
        ImGui::TextWrapped("A colour for each way: red x, green y, blue z.");
    else
        ImGui::TextWrapped("Red: with a stray ray. Blue: too near to a stronger line.");
    if (m_bench.versions().shown().library->tellsInside())
        ImGui::TextDisabled("It adds to the times, but for Measure's.");
}

void Panel::showLight()
{
    glbsketch::Light& light = m_bench.shot().light;
    if (!m_bench.options().shade)
        ImGui::TextWrapped("Seen only with Shade.");
    else if (const glbsketch::Drawing* const drawing = m_bench.versions().shownDrawing(); drawing && !m_bench.isCoarse() && !drawing->shade.empty() && !drawing->lit)
        ImGui::TextWrapped("No light reaches anything in the picture: it is drawn without shadow.");
    bool changed = ImGui::Checkbox("Sun", &light.sun);
    if (light.sun) {
        changed |= ImGui::SliderFloat("From", &light.sunYaw, -k_mostYaw, k_mostYaw, "%.0f degrees", ImGuiSliderFlags_AlwaysClamp);
        changed |= ImGui::SliderFloat("Height", &light.sunHeight, 0, k_mostHeight, "%.0f degrees", ImGuiSliderFlags_AlwaysClamp);
    }
    ImGui::TextWrapped("%zu things shine. Right click on one to change it.", light.sources.size());
    if (changed)
        m_bench.touch();
}

void Panel::showCamera()
{
    constexpr std::array<std::pair<const char*, glbsketch::Start>, 5> k_starts{{{"Whole", glbsketch::Start::Whole}, {"Eye level", glbsketch::Start::EyeLevel},
                                                                                 {"Low", glbsketch::Start::Low}, {"Above", glbsketch::Start::Above}, {"Close", glbsketch::Start::Close}}};
    for (const auto& [name, from] : k_starts) {
        if (from != k_starts.front().second)
            ImGui::SameLine();
        if (ImGui::SmallButton(name))
            m_bench.start(from);
    }
    glbsketch::Camera& camera = m_bench.shot().camera;
    constexpr const char* k_lenses = "Straight\0Panorama\0Fisheye\0"; // in the order of glbsketch::Lens
    int                   lens     = static_cast<int>(camera.lens);
    bool                  changed  = ImGui::Combo("Lens", &lens, k_lenses);
    camera.lens                    = static_cast<glbsketch::Lens>(lens);
    const float widest             = camera.lens == glbsketch::Lens::Straight ? k_widest : k_widestBent;
    camera.width                   = std::min(camera.width, widest);
    changed |= ImGui::SliderFloat("Takes in", &camera.width, k_narrowest, widest, "%.0f degrees", ImGuiSliderFlags_AlwaysClamp);
    if (camera.lens == glbsketch::Lens::Straight)
        changed |= ImGui::Checkbox("Walls upright", &camera.keepVerticals);
    if (changed)
        m_bench.touch();
    ImGui::Text("at %.2f, %.2f, %.2f  yaw %.0f  pitch %.0f", camera.at.x, camera.at.y, camera.at.z, camera.yaw, camera.pitch);
}

void Panel::showThings()
{
    m_filter.Draw("Find", ImGui::GetContentRegionAvail().x / 2);
    ImGui::SameLine();
    if (ImGui::SmallButton("Show all")) {
        m_bench.shot().hidden.clear();
        m_bench.touch();
    }
    std::vector<const Thing*> found;
    for (const Thing& thing : m_bench.things())
        if (m_filter.PassFilter(thing.name.c_str()))
            found.push_back(&thing);
    ImGui::BeginChild("list", {0, std::max(ImGui::GetContentRegionAvail().y, k_leastList * m_scale)});
    ImGuiListClipper clipper; // a large scene has thousands
    clipper.Begin(static_cast<int>(found.size()), ImGui::GetFrameHeightWithSpacing());
    while (clipper.Step())
        for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
            ImGui::PushID(i);
            showThing(*found[static_cast<std::size_t>(i)]);
            ImGui::PopID();
        }
    ImGui::EndChild();
}

void Panel::showThing(const Thing& thing)
{
    bool shown = std::ranges::find(m_bench.shot().hidden, thing.name) == m_bench.shot().hidden.end();
    if (ImGui::Checkbox("##shown", &shown))
        put(m_bench.shot().hidden, thing.name, !shown);
    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(thing.name.c_str()); // not the box's label: a name may have ## in it
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right))
        m_toPick = thing.name;
    if (thing.versions.size() < 2)
        return;
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    if (!ImGui::BeginCombo("##version", labelOf(versionOf(thing, m_bench.shot()))))
        return;
    for (const std::string& version : thing.versions)
        if (ImGui::Selectable(labelOf(version), version == versionOf(thing, m_bench.shot())))
            choose(thing.name, version);
    ImGui::EndCombo();
}

/// What can be done with a thing: a click of the right button on it, in the picture or in the list.
void Panel::showMenu()
{
    if (std::string picked = m_view.takePicked(); !picked.empty())
        m_toPick = std::move(picked);
    if (!m_toPick.empty()) {
        m_picked = std::exchange(m_toPick, {});
        ImGui::OpenPopup("thing");
    }
    if (!ImGui::BeginPopup("thing"))
        return;
    const auto thing = std::ranges::find(m_bench.things(), m_picked, &Thing::name);
    if (thing != m_bench.things().end()) {
        ImGui::TextUnformatted(thing->name.c_str());
        ImGui::Separator();
        const auto among = [&](std::vector<std::string>& names, const char* label) {
            const bool is = std::ranges::find(names, thing->name) != names.end();
            if (ImGui::MenuItem(label, nullptr, is))
                put(names, thing->name, !is);
        };
        among(m_bench.shot().hidden, "Hidden");
        among(m_bench.shot().light.sources, "Shines");
        among(m_bench.options().subjects, "Told apart");
        if (thing->versions.size() > 1)
            ImGui::Separator();
        if (thing->versions.size() > 1)
            for (const std::string& version : thing->versions)
                if (ImGui::MenuItem(labelOf(version), nullptr, version == versionOf(*thing, m_bench.shot())))
                    choose(thing->name, version);
    }
    ImGui::EndPopup();
}

/// \p name is among \p names from now on, or is not.
void Panel::put(std::vector<std::string>& names, const std::string& name, bool is)
{
    std::erase(names, name);
    if (is)
        names.push_back(name);
    m_bench.touch();
}

void Panel::choose(const std::string& name, const std::string& version)
{
    std::erase_if(m_bench.shot().versions, [&](const auto& said) { return said.name == name; });
    m_bench.shot().versions.push_back({name, version});
    m_bench.touch();
}

} // namespace viewer
