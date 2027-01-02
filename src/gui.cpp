/**
 * \file src/gui.cpp
 * \brief Dear ImGui on a window of SDL, with the letters built into the program.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#include "gui.hpp"

#include "font.hpp"

#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

#include <iterator>

namespace viewer {

namespace {

constexpr float k_letters = 16; //!< Their height, on a screen that enlarges nothing.

} // namespace

Gui::Gui(SDL_Window* window, SDL_Renderer* renderer, float scale)
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr; // or it would write one where it is started
    ImFontConfig font;
    font.FontDataOwnedByAtlas = false;
    ImGui::GetIO().Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(k_font), static_cast<int>(std::size(k_font)), k_letters, &font); // only read
    ImGui::GetStyle().ScaleAllSizes(scale);
    ImGui::GetStyle().FontScaleDpi = scale;
    ImGui::GetStyle().HoverFlagsForTooltipMouse = ImGuiHoveredFlags_AllowWhenDisabled; // at once: nothing is drawn while the pointer rests
    ImGui_ImplSDL3_InitForSDLRenderer(window, renderer);
    ImGui_ImplSDLRenderer3_Init(renderer);
}

Gui::~Gui()
{
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
}

} // namespace viewer
