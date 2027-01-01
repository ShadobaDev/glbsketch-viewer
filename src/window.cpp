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

#include "picture.hpp"
#include "scene_file.hpp"

#include <glbsketch/drawing.hpp>
#include <glbsketch/shot.hpp>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h> // the words of the command line in UTF-8, on Windows too
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>

namespace {

constexpr int   k_width = 1600, k_height = 900; //!< The window's at first, on a screen that enlarges nothing.
constexpr float k_panel = 340;                  //!< The panel's width, the same way.
constexpr int   k_rest  = 100;                  //!< Milliseconds between two looks at a window nothing happens in.

/// Larger scenes than an assistant's are drawn here: how glbsketch holds in them is to be seen.
constexpr glbsketch::Limits k_limits{.bytes = std::size_t{4} << 30, .triangles = 100'000'000};

constexpr ImGuiWindowFlags k_fixed = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus;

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
    Gui(SDL_Window* window, SDL_Renderer* renderer, float scale)
    {
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGui::GetIO().IniFilename = nullptr; // it writes no file
        ImGui::GetStyle().ScaleAllSizes(scale);
        ImGui::GetStyle().FontScaleDpi = scale;
        ImGui_ImplSDL3_InitForSDLRenderer(window, renderer);
        ImGui_ImplSDLRenderer3_Init(renderer);
    }
    ~Gui()
    {
        ImGui_ImplSDLRenderer3_Shutdown();
        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext();
    }
    Gui(const Gui&)            = delete;
    Gui& operator=(const Gui&) = delete;
};

/// The window, and the scene in it.
class Window {
public:
    Window()
    {
        m_scale = SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay());
        if (m_scale <= 0) // not known
            m_scale = 1;
        const auto scaled = [this](int length) { return static_cast<int>(static_cast<float>(length) * m_scale); };
        m_window.reset(orThrow(SDL_CreateWindow("glbsketch-window", scaled(k_width), scaled(k_height), SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY)));
        m_renderer.reset(orThrow(SDL_CreateRenderer(m_window.get(), nullptr)));
        SDL_SetRenderVSync(m_renderer.get(), 1);
        m_gui.emplace(m_window.get(), m_renderer.get(), m_scale);
    }

    void open(const std::string& file)
    {
        m_file = file;
        m_picture.reset();
        m_scene.reset();
        m_problem.clear();
        try {
            m_scene = viewer::readScene(file, k_limits);
        } catch (const std::exception& e) {
            m_problem = e.what();
        }
    }

    void run()
    {
        for (bool open = true; open;) {
            SDL_Event event;
            for (bool any = SDL_WaitEventTimeout(&event, k_rest); any; any = SDL_PollEvent(&event)) {
                ImGui_ImplSDL3_ProcessEvent(&event);
                if (event.type == SDL_EVENT_QUIT)
                    open = false;
                if (event.type == SDL_EVENT_DROP_FILE)
                    this->open(event.drop.data);
            }
            if (open && !(SDL_GetWindowFlags(m_window.get()) & SDL_WINDOW_MINIMIZED))
                show();
        }
    }

private:
    void show()
    {
        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();
        const ImGuiIO& io    = ImGui::GetIO();
        const float    panel = k_panel * m_scale;

        ImGui::SetNextWindowPos({0, 0});
        ImGui::SetNextWindowSize({io.DisplaySize.x - panel, io.DisplaySize.y});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
        ImGui::Begin("picture", nullptr, k_fixed);
        ImGui::PopStyleVar(2);
        showPicture(ImGui::GetContentRegionAvail(), io.DisplayFramebufferScale);
        ImGui::End();

        ImGui::SetNextWindowPos({io.DisplaySize.x - panel, 0});
        ImGui::SetNextWindowSize({panel, io.DisplaySize.y});
        ImGui::Begin("panel", nullptr, k_fixed);
        showPanel();
        ImGui::End();

        ImGui::Render();
        SDL_SetRenderScale(m_renderer.get(), io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
        SDL_RenderClear(m_renderer.get());
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), m_renderer.get());
        SDL_RenderPresent(m_renderer.get());
    }

    /// The picture, a pixel of it to a pixel of the screen. \p density: the screen's pixels to a unit of \p room.
    void showPicture(ImVec2 room, ImVec2 density)
    {
        const int width = static_cast<int>(room.x * density.x), height = static_cast<int>(room.y * density.y);
        if (!m_scene || width < 1 || height < 1)
            return;
        if (!m_picture || m_picture->w != width || m_picture->h != height)
            draw(width, height);
        ImGui::Image(static_cast<ImTextureID>(reinterpret_cast<std::intptr_t>(m_picture.get())), room);
    }

    void draw(int width, int height)
    {
        using Clock = std::chrono::steady_clock;
        const float aspect = static_cast<float>(width) / static_cast<float>(height);
        const auto  shot   = glbsketch::startingShot(*m_scene, glbsketch::Start::Whole, aspect);
        const auto  before = Clock::now();
        const auto  drawing = glbsketch::draw(*m_scene, shot, {.width = width, .height = height, .occlusion = true}).value(); // nobody stops it
        m_took = std::chrono::duration<double, std::milli>(Clock::now() - before).count();

        constexpr int     k_bytes = 3;
        const std::string rgb     = viewer::coloured(drawing);
        m_picture.reset(orThrow(SDL_CreateTexture(m_renderer.get(), SDL_PIXELFORMAT_RGB24, SDL_TEXTUREACCESS_STATIC, width, height)));
        orThrow(SDL_UpdateTexture(m_picture.get(), nullptr, rgb.data(), width * k_bytes));
    }

    void showPanel() const
    {
        if (m_file.empty())
            ImGui::TextWrapped("Drop a GLB file here.");
        else
            ImGui::TextWrapped("%s", m_file.c_str());
        if (!m_problem.empty())
            ImGui::TextWrapped("%s", m_problem.c_str());
        if (!m_scene)
            return;
        ImGui::Text("%zu things, %zu triangles", m_scene->objects().size(), m_scene->triangleCount());
        if (m_picture)
            ImGui::Text("%d x %d in %.0f ms", m_picture->w, m_picture->h, m_took);
    }

    // In this order: each is closed before those it stands on.
    Sdl                                   m_sdl;
    float                                 m_scale = 1; //!< How much the screen enlarges what is shown.
    std::unique_ptr<SDL_Window, Closer>   m_window;
    std::unique_ptr<SDL_Renderer, Closer> m_renderer;
    std::optional<Gui>                    m_gui;
    std::unique_ptr<SDL_Texture, Closer>  m_picture;

    std::string                     m_file, m_problem;
    std::optional<glbsketch::Scene> m_scene;
    double                          m_took = 0; //!< The last drawing, in milliseconds: glbsketch's work alone.
};

} // namespace

int main(int count, char** words)
{
    try {
        Window window;
        if (count > 1)
            window.open(words[1]);
        window.run();
        return 0;
    } catch (const std::exception& e) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "glbsketch-window", e.what(), nullptr);
        return 1;
    }
}
