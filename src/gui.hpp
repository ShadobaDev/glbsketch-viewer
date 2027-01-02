/**
 * \file src/gui.hpp
 * \brief SDL and Dear ImGui, from their start to their end.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#ifndef GLBSKETCH_VIEWER_GUI_HPP
#define GLBSKETCH_VIEWER_GUI_HPP

#include <SDL3/SDL.h>

#include <stdexcept>

namespace viewer {

/// \throws std::runtime_error with what SDL says is wrong, when \p done is false or null.
template <typename Done>
Done orThrow(Done done)
{
    if (!done)
        throw std::runtime_error(SDL_GetError());
    return done;
}

struct Closer {
    void operator()(SDL_Window* window) const { SDL_DestroyWindow(window); }
    void operator()(SDL_Renderer* renderer) const { SDL_DestroyRenderer(renderer); }
    void operator()(SDL_Texture* texture) const { SDL_DestroyTexture(texture); }
};

/// SDL, from its start to its end.
struct Sdl {
    Sdl() { orThrow(SDL_Init(SDL_INIT_VIDEO)); }
    ~Sdl() { SDL_Quit(); }
    Sdl(const Sdl&)            = delete;
    Sdl& operator=(const Sdl&) = delete;
};

/// Dear ImGui on a window, from its start to its end.
struct Gui {
    Gui(SDL_Window* window, SDL_Renderer* renderer, float scale);
    ~Gui();
    Gui(const Gui&)            = delete;
    Gui& operator=(const Gui&) = delete;
};

} // namespace viewer

#endif // GLBSKETCH_VIEWER_GUI_HPP
