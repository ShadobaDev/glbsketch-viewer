/**
 * \file src/panel.hpp
 * \brief The panel beside the picture: everything that can be set, and what is told of it.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#ifndef GLBSKETCH_VIEWER_PANEL_HPP
#define GLBSKETCH_VIEWER_PANEL_HPP

#include "picture_view.hpp"
#include "workbench.hpp"

#include <imgui.h>

#include <array>
#include <cstddef>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace viewer {

/**
 * \class Panel
 * \brief Shows a workbench's settings and times in sections, and changes what the user changes.
 */
class Panel {
public:
    /**
     * \param scale     How much the screen enlarges what is shown.
     * \param askOfFile Lets the user choose a file to be opened.
     */
    Panel(Workbench& bench, PictureView& view, float scale, std::function<void()> askOfFile) : m_bench(bench), m_view(view), m_scale(scale), m_askOfFile(std::move(askOfFile)) {}

    void show(); //!< In Dear ImGui's window.

private:
    void showTimes();
    bool showVersion(std::size_t at);
    void chooseView();
    void showShots();
    void showCamera();
    void showOptions();
    void explainInside();
    void showLight();
    void showThings();
    void showThing(const Thing& thing);
    void showMenu();

    void put(std::vector<std::string>& names, const std::string& name, bool is);
    void choose(const std::string& name, const std::string& version);

    Workbench&            m_bench;
    PictureView&          m_view;
    float                 m_scale;
    std::function<void()> m_askOfFile;
    std::size_t           m_versions = 1;  //!< So many there were when last shown.
    int                   m_times    = 10; //!< To be measured.
    std::array<char, 64>  m_shotName{};
    ImGuiTextFilter       m_filter;
    std::string           m_toPick, m_picked; //!< The thing the menu is to be opened for, and the one it is of.
};

} // namespace viewer

#endif // GLBSKETCH_VIEWER_PANEL_HPP
