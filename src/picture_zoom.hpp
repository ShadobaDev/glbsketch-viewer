/**
 * \file src/picture_zoom.hpp
 * \brief Where a picture lies in the room it is shown in, and how enlarged.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#ifndef GLBSKETCH_VIEWER_PICTURE_ZOOM_HPP
#define GLBSKETCH_VIEWER_PICTURE_ZOOM_HPP

#include <imgui.h>

namespace viewer {

/**
 * \class PictureZoom
 * \brief Where a picture lies in the room it is shown in: whole, or enlarged so many times around a place.
 *
 * All is in the screen's pixels. Enlarged, a pixel of the picture takes a whole number of the screen's.
 */
class PictureZoom {
public:
    struct Place {
        ImVec2 corner, size; //!< Of the whole picture: enlarged, it goes out of the room.
    };

    /// \param picture Its size. Whole, it is made smaller to fit, but never larger.
    [[nodiscard]] Place place(ImVec2 picture, ImVec2 corner, ImVec2 room) const;

    /// Enlarges twice more, or twice less, what is \p at staying there. Less than once is whole.
    void step(bool nearer, ImVec2 picture, ImVec2 corner, ImVec2 room, ImVec2 at);
    void slide(ImVec2 by, ImVec2 picture); //!< An enlarged picture, with the pointer.
    void reset() { *this = {}; }

    [[nodiscard]] int times() const noexcept { return m_times; } //!< 0: whole.

private:
    int    m_times = 0;
    ImVec2 m_middle{0.5f, 0.5f}; //!< What of the picture is in the room's middle, 0 to 1.
};

} // namespace viewer

#endif // GLBSKETCH_VIEWER_PICTURE_ZOOM_HPP
