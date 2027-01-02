/**
 * \file src/window.cpp
 * \brief A window that shows a scene as glbsketch draws it: for those who develop glbsketch.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#include "compare_strip.hpp"
#include "gui.hpp"
#include "panel.hpp"
#include "picture_view.hpp"
#include "workbench.hpp"
#ifndef _WIN32
#include "icon.hpp"
#endif

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h> // the words of the command line in UTF-8, on Windows too
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

#include <algorithm>
#include <cstdint>
#include <exception>
#include <memory>
#include <string>

namespace {

constexpr int   k_width = 1600, k_height = 900; //!< The window's at first, on a screen that enlarges nothing.
constexpr float k_panel = 340;                  //!< The panel's width, the same way.
constexpr float k_mostStrip = 0.5f;             //!< Of the window's height, with many versions: it is scrolled then.
constexpr int   k_rest  = 100;                  //!< Milliseconds between two looks at a window nothing happens in.
constexpr int   k_awake = 3;                    //!< So many frames are shown after something happened: Dear ImGui answers it in the second.

constexpr ImGuiWindowFlags k_fixed = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus;

/// How much the screen enlarges what is shown.
float scaleOfScreen()
{
    const float scale = SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay());
    return scale > 0 ? scale : 1; // not known
}

#ifdef _WIN32
constexpr SDL_DialogFileFilter k_plugins{"Plug-ins with a glbsketch", "dll"};
#else
constexpr SDL_DialogFileFilter k_plugins{"Plug-ins with a glbsketch", "so"};
#endif
constexpr SDL_DialogFileFilter k_scenes{"Scenes (GLB)", "glb"};

/**
 * \brief Lets the user choose \p what, without waiting for it.
 * \param what   One of the above: it is read until the answer comes.
 * \param chosen The event that then comes: data1 is the file's name, or data2 what went wrong; both are to be freed with SDL_free().
 */
void askOf(const SDL_DialogFileFilter& what, SDL_Window* window, std::uint32_t chosen)
{
    const auto tell = [](void* event, const char* const* files, int) { // maybe on another thread, and after the window is gone
        if (files && !*files)
            return; // nothing was chosen
        SDL_Event told{};
        told.type       = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(event));
        told.user.data1 = files ? SDL_strdup(*files) : nullptr;
        told.user.data2 = files ? nullptr : SDL_strdup(SDL_GetError());
        SDL_PushEvent(&told);
    };
    SDL_ShowOpenFileDialog(tell, reinterpret_cast<void*>(static_cast<std::uintptr_t>(chosen)), window, &what, 1, nullptr, false);
}

/// The window, with the picture and the panel in it.
class Window {
public:
    Window()
        : m_ready(SDL_RegisterEvents(2)), m_chosen(m_ready + 1), m_scale(scaleOfScreen()),
          m_window(viewer::orThrow(SDL_CreateWindow("glbsketch-window " GLBSKETCH_VIEWER_VERSION, scaled(k_width), scaled(k_height), SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY))),
          m_renderer(viewer::orThrow(SDL_CreateRenderer(m_window.get(), nullptr))), m_gui(m_window.get(), m_renderer.get(), m_scale),
          m_bench([ready = m_ready] {
              SDL_Event event{};
              event.type = ready;
              SDL_PushEvent(&event);
          }),
          m_picture(m_bench, m_window.get(), m_renderer.get()), m_strip(m_bench, [this] { askOf(k_plugins, m_window.get(), m_chosen); }),
          m_panel(m_bench, m_picture, m_strip, m_scale, [this] { askOf(k_scenes, m_window.get(), m_chosen); })
    {
        SDL_SetRenderVSync(m_renderer.get(), 1);
#ifndef _WIN32 // there it is the program file's
        if (SDL_Surface* const icon = SDL_LoadPNG_IO(SDL_IOFromConstMem(viewer::k_icon, sizeof viewer::k_icon), true)) { // without it the window works as well
            SDL_SetWindowIcon(m_window.get(), icon);
            SDL_DestroySurface(icon);
        }
#endif
    }

    void open(const std::string& file) { m_bench.open(file); } //!< A scene or a plug-in.

    void run()
    {
        for (bool open = true; open;) {
            SDL_Event event;
            m_by = {};
            for (bool any = SDL_WaitEventTimeout(&event, m_awake > 0 ? 0 : k_rest); any; any = SDL_PollEvent(&event)) {
                m_awake = k_awake;
                ImGui_ImplSDL3_ProcessEvent(&event);
                if (event.type == SDL_EVENT_QUIT)
                    open = false;
                if (event.type == SDL_EVENT_DROP_FILE)
                    m_bench.open(event.drop.data);
                if (event.type == m_chosen)
                    take(event.user);
                if (event.type == SDL_EVENT_MOUSE_MOTION) {
                    m_by.x += event.motion.xrel;
                    m_by.y += event.motion.yrel;
                }
            }
            m_bench.update();
            if (m_bench.takeNews())
                m_awake = k_awake;
            const bool idle = m_awake == 0 && !m_bench.isMoving(); // nothing to show anew: it takes no time from what is measured
            m_awake         = std::max(0, m_awake - 1);
            if (open && !idle && !(SDL_GetWindowFlags(m_window.get()) & SDL_WINDOW_MINIMIZED))
                show();
            if (m_bench.takeNews())
                m_awake = k_awake;
        }
    }

private:
    [[nodiscard]] int scaled(int length) const { return static_cast<int>(static_cast<float>(length) * m_scale); }

    /// What askOf() tells.
    void take(const SDL_UserEvent& chosen)
    {
        if (chosen.data1)
            m_bench.open(static_cast<const char*>(chosen.data1));
        else
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "glbsketch-window", static_cast<const char*>(chosen.data2), m_window.get());
        SDL_free(chosen.data1);
        SDL_free(chosen.data2);
    }

    void show()
    {
        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();
        const ImGuiIO& io = ImGui::GetIO();
        m_strip.update();
        const float panel = k_panel * m_scale, wide = std::max(1.0f, io.DisplaySize.x - panel);
        const float strip = m_strip.isOpen() ? std::min(m_strip.height(), io.DisplaySize.y * k_mostStrip) : 0;

        ImGui::SetNextWindowPos({0, 0});
        ImGui::SetNextWindowSize({wide, std::max(1.0f, io.DisplaySize.y - strip)});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
        ImGui::Begin("picture", nullptr, k_fixed);
        ImGui::PopStyleVar(2);
        if (m_bench.scene()) {
            m_picture.show(m_by);
            if (m_picture.walks())
                m_awake = k_awake;
        }
        ImGui::End();

        if (m_strip.isOpen()) {
            ImGui::SetNextWindowPos({0, io.DisplaySize.y - strip});
            ImGui::SetNextWindowSize({wide, strip});
            ImGui::Begin("strip", nullptr, k_fixed & ~ImGuiWindowFlags_NoScrollbar);
            m_strip.show();
            ImGui::End();
        }

        ImGui::SetNextWindowPos({io.DisplaySize.x - panel, 0});
        ImGui::SetNextWindowSize({panel, io.DisplaySize.y});
        ImGui::Begin("panel", nullptr, k_fixed & ~ImGuiWindowFlags_NoScrollbar);
        m_panel.show();
        ImGui::End();

        ImGui::Render();
        SDL_SetRenderScale(m_renderer.get(), io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
        SDL_RenderClear(m_renderer.get());
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), m_renderer.get());
        SDL_RenderPresent(m_renderer.get());
    }

    // In this order: each is closed before those it stands on.
    viewer::Sdl                                   m_sdl;
    std::uint32_t                                 m_ready; //!< The event that says that a picture is drawn.
    std::uint32_t                                 m_chosen; //!< The one that says that a file is chosen.
    float                                         m_scale;
    std::unique_ptr<SDL_Window, viewer::Closer>   m_window;
    std::unique_ptr<SDL_Renderer, viewer::Closer> m_renderer;
    viewer::Gui                                   m_gui;
    viewer::Workbench                             m_bench;
    viewer::PictureView                           m_picture;
    viewer::CompareStrip                          m_strip;
    viewer::Panel                                 m_panel;

    int    m_awake = k_awake;
    ImVec2 m_by; //!< How far the mouse went since the last frame.
};

} // namespace

int main(int count, char** words)
{
    try {
        Window window;
        for (int i = 1; i < count; ++i)
            window.open(words[i]);
        window.run();
        return 0;
    } catch (const std::exception& e) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "glbsketch-window", e.what(), nullptr);
        return 1;
    }
}
