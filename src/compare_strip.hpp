/**
 * \file src/compare_strip.hpp
 * \brief The strip below the picture, in which versions of glbsketch are measured and compared.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#ifndef GLBSKETCH_VIEWER_COMPARE_STRIP_HPP
#define GLBSKETCH_VIEWER_COMPARE_STRIP_HPP

#include "compare_row.hpp"
#include "workbench.hpp"

#include <cstddef>
#include <functional>
#include <string>
#include <utility>

namespace viewer {

/**
 * \class CompareStrip
 * \brief A row for each version of glbsketch: its time, where it went, and what it draws otherwise. Two of them, A and B, can be shown in turns.
 */
class CompareStrip {
public:
    /// \param askOfVersion Lets the user choose a plug-in to be loaded.
    CompareStrip(Workbench& bench, std::function<void()> askOfVersion) : m_bench(bench), m_askOfVersion(std::move(askOfVersion)) {}

    void toggle() noexcept { m_isOpen = !m_isOpen; }

    /// To be called at every frame, before the strip's place is made: it opens when a plug-in was loaded, and answers the keys 1, 2 and 3 though it is shut.
    void update();

    [[nodiscard]] bool  isOpen() const noexcept { return m_isOpen; }
    [[nodiscard]] float height() const; //!< That shows all rows, in Dear ImGui's units.

    void show(); //!< In Dear ImGui's window.

private:
    void showTools();
    void showLegend();
    bool showRow(std::size_t at, const CompareRow& row, double longest);
    void showName(std::size_t at, const std::string& name);
    void showPicture(const Version& version, bool isFirst);

    Workbench&            m_bench;
    std::function<void()> m_askOfVersion;
    bool                  m_isOpen   = false;
    std::size_t           m_versions = 1;  //!< So many there were at the last update().
    int                   m_times    = 10; //!< To be measured.
};

} // namespace viewer

#endif // GLBSKETCH_VIEWER_COMPARE_STRIP_HPP
