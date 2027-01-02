/**
 * \file src/compare_strip.cpp
 * \brief The tools, the rows and the bars of the strip.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#include "compare_strip.hpp"

#include "times.hpp"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <optional>
#include <string>

namespace viewer {

namespace {

constexpr int   k_mostTimes = 1000; //!< One picture is drawn to be measured.
constexpr float k_percent   = 100;
constexpr float k_bar       = 0.6f; //!< Its height, in that of a letter.
constexpr float k_gap       = 2;    //!< Between two parts of a bar.

constexpr ImVec4 k_warning{1, 0.6f, 0.2f, 1};
constexpr ImU32  k_pointedAt = IM_COL32(255, 255, 255, 25); //!< A row: with no colour of its own, or a bar would be lost in it.
constexpr ImU32  k_untold = IM_COL32(120, 120, 120, 255); //!< Of a bar whose parts are not known.

/// A stage of drawing, and its colour: told apart on the dark ground by those who see few colours too.
struct Stage {
    const char*    name;
    double Stages::*took;
    ImU32          colour;
};
constexpr std::array<Stage, 3> k_stages{{{"looking", &Stages::looking, IM_COL32(0x39, 0x87, 0xe5, 255)}, {"lines", &Stages::lines, IM_COL32(0x19, 0x9e, 0x70, 255)}, {"pixels", &Stages::pixels, IM_COL32(0xc9, 0x85, 0x00, 255)}}};

struct Shown {
    const char* name;
    View        view;
    ImGuiKey    key;
};
constexpr std::array<Shown, 3> k_views{{{"A", View::First, ImGuiKey_1}, {"B", View::Second, ImGuiKey_2}, {"Difference", View::Difference, ImGuiKey_3}}};

/// A button that looks pressed while \p is.
bool choice(const char* name, bool is)
{
    ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(is ? ImGuiCol_ButtonActive : ImGuiCol_FrameBg));
    const bool pressed = ImGui::SmallButton(name);
    ImGui::PopStyleColor();
    return pressed;
}

void explain(const std::string& text)
{
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip))
        ImGui::SetTooltip("%s", text.c_str());
}

void cost(const std::optional<double>& milliseconds)
{
    ImGui::TableNextColumn();
    if (milliseconds)
        ImGui::Text("%.1f ms", *milliseconds);
    else
        ImGui::TextDisabled("-");
    explain("What the picture takes more with it than without it. Measure finds out.");
}

/// The time as a length, \p longest filling the cell: in its stages where they are told.
void showBar(const CompareRow& row, double longest)
{
    const float  letter = ImGui::GetFontSize();
    const ImVec2 at = ImGui::GetCursorScreenPos(), room{std::max(1.0f, ImGui::GetContentRegionAvail().x), letter};
    ImGui::Dummy(room);
    if (!row.took || longest <= 0)
        return;
    const float top = at.y + letter * (1 - k_bar) / 2, scale = room.x / static_cast<float>(longest);
    const auto  part = [&](float from, double took, ImU32 colour) {
        const float end = from + static_cast<float>(took) * scale;
        ImGui::GetWindowDrawList()->AddRectFilled({from, top}, {std::max(from + 1, end - k_gap), top + letter * k_bar}, colour);
        return end;
    };
    if (!row.stages) {
        part(at.x, *row.took, k_untold);
        explain("This glbsketch does not tell where its time goes.");
        return;
    }
    float       x = at.x;
    std::string told;
    for (const Stage& stage : k_stages) {
        x = part(x, *row.stages.*stage.took, stage.colour);
        told += std::format("{} {:.1f} ms\n", stage.name, *row.stages.*stage.took);
    }
    told.pop_back();
    explain(told);
}

} // namespace

void CompareStrip::update()
{
    const std::size_t now = m_bench.versions().all().size();
    m_isOpen              = m_isOpen || now > m_versions; // else a plug-in would be loaded and nothing be seen of it
    m_versions            = now;
    if (now > 1 && !ImGui::GetIO().WantTextInput)
        for (const Shown& one : k_views)
            if (ImGui::IsKeyPressed(one.key, false))
                m_bench.setView(one.view);
}

float CompareStrip::height() const
{
    const ImGuiStyle& style = ImGui::GetStyle();
    const float       row   = ImGui::GetTextLineHeight() + 2 * style.CellPadding.y;
    return ImGui::GetFrameHeightWithSpacing() + row * static_cast<float>(m_bench.versions().all().size() + 1) + 2 * style.WindowPadding.y;
}

void CompareStrip::show()
{
    showTools();
    const std::vector<CompareRow> rows    = rowsOf(m_bench.versions());
    double                        longest = 0;
    for (const CompareRow& row : rows)
        longest = std::max(longest, row.took.value_or(0));

    if (!ImGui::BeginTable("versions", 9, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoSavedSettings))
        return;
    for (const char* name : {"##letter", "Version", "Time", "Against A"})
        ImGui::TableSetupColumn(name);
    ImGui::TableSetupColumn("Where the time goes", ImGuiTableColumnFlags_WidthStretch);
    for (const char* name : {"Shade", "Occlusion", "Picture", "##remove"})
        ImGui::TableSetupColumn(name);
    ImGui::TableHeadersRow();
    for (std::size_t i = 0; i < rows.size(); ++i) {
        ImGui::PushID(static_cast<int>(i));
        const bool stays = showRow(i, rows[i], longest);
        ImGui::PopID();
        if (!stays) {
            m_bench.remove(i);
            break;
        }
    }
    ImGui::EndTable();
}

void CompareStrip::showTools()
{
    if (ImGui::Button("+ Add a version..."))
        m_askOfVersion();
    explain("A plug-in with another glbsketch in it. It is built with two commands: see \"Comparing versions of glbsketch\" in the README.");
    ImGui::SameLine();
    ImGui::BeginDisabled(!m_bench.scene() || m_bench.isMeasuring());
    if (ImGui::Button(m_bench.isMeasuring() ? "Measuring...###measure" : "Measure###measure"))
        m_bench.measure(m_times);
    ImGui::EndDisabled();
    explain("Draws the picture so many times with each version, in turns, and as often without shade and without occlusion.");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 6);
    if (ImGui::InputInt("times", &m_times))
        m_times = std::clamp(m_times, 2, k_mostTimes);
    ImGui::SameLine();
    if (bool is = m_bench.isAlwaysWhole(); ImGui::Checkbox("Draw whole while moving", &is))
        m_bench.setAlwaysWhole(is);
    explain("Else the picture is coarser while the camera moves. So the real cost is felt.");
    if (m_bench.versions().all().size() > 1) {
        ImGui::SameLine(0, ImGui::GetFontSize() * 2);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("Show");
        for (const Shown& one : k_views) {
            ImGui::SameLine();
            if (choice(one.name, m_bench.versions().view() == one.view))
                m_bench.setView(one.view);
            explain(std::format("Key {}{}", static_cast<int>(one.view) + 1, one.view == View::Difference ? ". Red: B has more there. Blue: less." : ""));
        }
    }
    showLegend();
}

void CompareStrip::showLegend()
{
    const float letter = ImGui::GetFontSize();
    ImGui::SameLine(0, letter * 2);
    for (const Stage& stage : k_stages) {
        const ImVec2 at = ImGui::GetCursorScreenPos();
        const float  top = at.y + (ImGui::GetFrameHeight() - letter * k_bar) / 2;
        ImGui::GetWindowDrawList()->AddRectFilled({at.x, top}, {at.x + letter * k_bar, top + letter * k_bar}, stage.colour);
        ImGui::Dummy({letter * k_bar, letter});
        ImGui::SameLine();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(stage.name);
        if (&stage != &k_stages.back())
            ImGui::SameLine();
    }
}

/// \return False when the version is to go.
bool CompareStrip::showRow(std::size_t at, const CompareRow& row, double longest)
{
    const VersionList& versions = m_bench.versions();
    const Version&     version  = versions.all()[at];

    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::TextUnformatted(at == versions.first() ? "A" : at == versions.second() ? "B" : "");
    ImGui::TableNextColumn();
    showName(at, row.name);
    if (!version.library->measures()) {
        ImGui::SameLine();
        ImGui::TextColored(k_warning, "no Release build");
        explain("Its times say little.");
    }

    ImGui::TableNextColumn();
    if (row.took) {
        ImGui::Text("%.1f ms", *row.took);
        const auto [best, median, worst] = timesOf(version.drawn->took);
        explain(std::format("{} x {}, drawn {} times\nbest {:.1f}, median {:.1f}, worst {:.1f} ms\nand coloured in {:.1f} ms", version.drawn->drawing.width, version.drawn->drawing.height,
                            version.drawn->took.size(), best, median, worst, m_bench.colouredIn()));
    } else {
        ImGui::TextDisabled("-");
    }
    ImGui::TableNextColumn();
    if (row.more) {
        const std::string told = std::format("{:+} %", std::lround(*row.more * k_percent)); // whole: there is no -0
        if (row.measured)
            ImGui::TextUnformatted(told.c_str());
        else
            ImGui::TextDisabled("%s ?", told.c_str());
        explain(row.measured ? "How much longer it takes than A." : "Of one picture only, which says little: press Measure.");
    } else {
        ImGui::TextDisabled("-");
    }
    ImGui::TableNextColumn();
    showBar(row, longest);
    cost(row.shade);
    cost(row.occlusion);
    ImGui::TableNextColumn();
    showPicture(version, at == versions.first());
    ImGui::TableNextColumn();
    if (version.library->isBuiltIn())
        return true;
    const bool goes = ImGui::SmallButton("Remove");
    explain("From this list only: the file stays.");
    return !goes;
}

/// The whole row is its name's: a click compares the version with A, and the right button makes it A.
void CompareStrip::showName(std::size_t at, const std::string& name)
{
    const VersionList& versions = m_bench.versions();
    const Version&     version  = versions.all()[at];
    const bool         isOther  = at != versions.first() && at != versions.second();
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, k_pointedAt);
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, k_pointedAt);
    const bool clicked = ImGui::Selectable(name.c_str(), false, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap);
    ImGui::PopStyleColor(2);
    if (clicked && isOther)
        m_bench.choose(versions.first(), at);
    explain(version.library->name() + (version.file.empty() ? "" : '\n' + version.file) + (isOther ? "\nClick to compare it with A." : ""));
    if (at != versions.first() && ImGui::BeginPopupContextItem("row")) {
        if (ImGui::MenuItem("Compare the others with this one"))
            m_bench.choose(at, at == versions.second() ? versions.first() : versions.second());
        ImGui::EndPopup();
    }
}

void CompareStrip::showPicture(const Version& version, bool isFirst)
{
    if (!version.problem.empty()) {
        ImGui::TextColored(k_warning, "not read");
        explain(version.problem);
    } else if (isFirst || !version.differs) {
        ImGui::TextDisabled("-");
    } else if (version.differs->pixels == 0) {
        ImGui::TextUnformatted("same as A");
    } else {
        ImGui::Text("%zu pixels differ", version.differs->pixels);
        explain(std::format("By up to {} of 255.", version.differs->most));
    }
}

} // namespace viewer
