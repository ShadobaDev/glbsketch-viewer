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

#include "camera_mover.hpp"
#include "drawing_thread.hpp"
#include "file_watch.hpp"
#include "font.hpp"
#include "scene_file.hpp"

#include <glbsketch/drawing.hpp>
#include <glbsketch/shot.hpp>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h> // the words of the command line in UTF-8, on Windows too
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <format>
#include <future>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

constexpr int   k_width = 1600, k_height = 900; //!< The window's at first, on a screen that enlarges nothing.
constexpr float k_panel = 340;                  //!< The panel's width, the same way.
constexpr float k_letters = 16;                 //!< And the letters' height.
constexpr int   k_rest  = 100;                  //!< Milliseconds between two looks at a window nothing happens in.
constexpr int   k_awake = 3;                    //!< So many frames are shown after something happened: Dear ImGui answers it in the second.
constexpr auto  k_look  = 500ms;                //!< Between two looks at the file.

// Keeping up with a camera that moves.
constexpr double k_frame       = 28;           //!< Milliseconds a picture may take then: some 30 a second, with the rest of the work.
constexpr double k_leastPixels = 480 * 300;    //!< Coarser than this it is not drawn.
constexpr double k_firstGuess  = k_frame / (960 * 540); //!< Milliseconds a pixel takes, before one is measured.
constexpr auto   k_settle      = 140ms;        //!< The camera stands when it has not moved for so long.

constexpr float k_narrowest = 10, k_widest = 120, k_widestBent = 340; //!< What a lens takes in, in degrees: a straight one, and a bent one.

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
        ImFontConfig font;
        font.FontDataOwnedByAtlas = false;
        ImGui::GetIO().Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(viewer::k_font), static_cast<int>(viewer::k_fontSize), k_letters, &font); // only read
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

/// A file that was read.
struct Read {
    std::optional<glbsketch::Scene> scene;
    std::string                     problem; //!< Why there is no scene.
};

/// A thing of the scene with all its versions.
struct Thing {
    std::string              name;
    std::vector<std::string> versions; //!< One, empty, when it has none.
};

std::vector<Thing> thingsOf(const glbsketch::Scene& scene)
{
    std::vector<Thing>                           out;
    std::unordered_map<std::string, std::size_t> places;
    for (const glbsketch::Object& object : scene.objects()) {
        const auto [at, isNew] = places.try_emplace(object.name, out.size());
        if (isNew)
            out.push_back({object.name, {}});
        out[at->second].versions.push_back(object.version);
    }
    return out;
}

/// The window, and the scene in it.
class Window {
public:
    Window() : m_ready(SDL_RegisterEvents(1)), m_drawing([ready = m_ready] {
        SDL_Event event{};
        event.type = ready;
        SDL_PushEvent(&event);
    })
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

    /// Shows \p file in place of what is shown, once it is read.
    void open(const std::string& file)
    {
        m_file = file;
        m_scene.reset();
        m_picture.reset();
        m_problem.clear();
        m_shot = {};
        m_drawing.forget();
        m_watch.emplace(file);
        m_toRead = true;
    }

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
                    this->open(event.drop.data);
                if (event.type == SDL_EVENT_MOUSE_MOTION) {
                    m_by.x += event.motion.xrel;
                    m_by.y += event.motion.yrel;
                }
            }
            read();
            takePicture();
            const bool idle = m_awake == 0 && !m_moving; // nothing to show anew: it takes no time from what is measured
            m_awake         = std::max(0, m_awake - 1);
            if (open && !idle && !(SDL_GetWindowFlags(m_window.get()) & SDL_WINDOW_MINIMIZED))
                show();
        }
    }

private:
    /// Begins reading the file when it is to be, and takes what was read.
    void read()
    {
        if (m_watch && Clock::now() - m_looked > k_look) {
            m_looked = Clock::now();
            m_toRead = m_watch->changed() || m_toRead;
        }
        if (m_reading.valid() && m_reading.wait_for(0s) == std::future_status::ready) {
            Read got = m_reading.get();
            if (m_readingFile == m_file) { // else another was opened meanwhile
                m_problem = std::move(got.problem);
                if (got.scene)
                    take(*std::move(got.scene));
            }
            m_awake = k_awake;
        }
        if (m_toRead && !m_reading.valid()) {
            m_toRead      = false;
            m_readingFile = m_file;
            m_reading     = std::async(std::launch::async, [file = m_file] {
                try {
                    return Read{viewer::readScene(file, k_limits), {}};
                } catch (const std::exception& e) {
                    return Read{{}, e.what()};
                }
            });
        }
    }

    /// \p scene is shown from now on: from where the last was, when it is the same file written again.
    void take(glbsketch::Scene scene)
    {
        const bool isNew = !m_scene;
        m_scene          = std::move(scene);
        m_things         = thingsOf(*m_scene);
        if (isNew)
            start(glbsketch::Start::Whole);
        touch();
    }

    void start(glbsketch::Start from)
    {
        m_shot = glbsketch::startingShot(*m_scene, from, m_room.y > 0 ? m_room.x / m_room.y : 1, m_shot);
        touch();
    }

    void takePicture()
    {
        auto picture = m_drawing.take();
        if (!picture)
            return;
        if (!picture->problem.empty()) {
            m_problem = picture->problem;
            return;
        }
        constexpr int k_bytes = 3;
        if (!m_picture || m_picture->w != picture->width || m_picture->h != picture->height)
            m_picture.reset(orThrow(SDL_CreateTexture(m_renderer.get(), SDL_PIXELFORMAT_RGB24, SDL_TEXTUREACCESS_STATIC, picture->width, picture->height)));
        orThrow(SDL_UpdateTexture(m_picture.get(), nullptr, picture->rgb.data(), picture->width * k_bytes));
        picture->rgb.clear();
        if (picture->coarse)
            m_cost = picture->whole / (static_cast<double>(picture->width) * picture->height);
        m_told = *std::move(picture);
    }

    /// The shot is another: it is drawn coarsely for now, as what changed once may change on.
    void touch()
    {
        m_touched = Clock::now();
        m_moving = m_toAsk = true;
        m_isUnderKnown     = false;
        m_awake            = k_awake;
    }

    /// Asks for the picture, \p width by \p height of the screen's pixels, when it is not asked for yet.
    void ask(int width, int height)
    {
        if (m_moving && Clock::now() - m_touched > k_settle) {
            m_moving = false;
            m_toAsk  = m_toAsk || !m_alwaysWhole;
        }
        if (!m_toAsk)
            return;
        m_toAsk            = false;
        const bool isWhole = !m_moving || m_alwaysWhole;
        glbsketch::DrawOptions options{.width = width, .height = height, .shade = false, .occlusion = isWhole};
        if (!isWhole) {
            const double share = std::sqrt(std::max(k_frame / m_cost, k_leastPixels) / (static_cast<double>(width) * height));
            const auto   less  = [share](int side) { return std::max(1, static_cast<int>(std::lround(side * std::min(1.0, share)))); };
            options.width      = less(width);
            options.height     = less(height);
            options.fineness   = 1;
        }
        m_drawing.ask({.scene = *m_scene, .shot = m_shot, .options = options, .finished = m_moving, .coarse = !isWhole});
    }

    void show()
    {
        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();
        const ImGuiIO& io    = ImGui::GetIO();
        const float    panel = k_panel * m_scale;

        ImGui::SetNextWindowPos({0, 0});
        ImGui::SetNextWindowSize({std::max(1.0f, io.DisplaySize.x - panel), io.DisplaySize.y});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
        ImGui::Begin("picture", nullptr, k_fixed);
        ImGui::PopStyleVar(2);
        if (m_scene)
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

    /// The picture, a pixel of it to a pixel of the screen once the camera stands. \p density: the screen's pixels to a unit of \p room.
    void showPicture(ImVec2 room, ImVec2 density)
    {
        const int width = static_cast<int>(room.x * density.x), height = static_cast<int>(room.y * density.y);
        if (width < 1 || height < 1)
            return;
        if (room.x != m_room.x || room.y != m_room.y) {
            m_room = room;
            touch();
        }
        const ImVec2 corner = ImGui::GetCursorScreenPos(), end{corner.x + room.x, corner.y + room.y};
        ImGui::InvisibleButton("shown", room, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonMiddle | ImGuiButtonFlags_MouseButtonRight);
        const bool over = ImGui::IsItemHovered();
        if (m_mover.move(*m_scene, m_shot, {.corner = corner, .size = room, .by = m_by, .over = over, .holds = ImGui::IsItemActive()}))
            touch();
        if (m_mover.walks())
            m_awake = k_awake; // the keys send nothing while they are held
        if (SDL_GetWindowRelativeMouseMode(m_window.get()) != m_mover.looksRound())
            SDL_SetWindowRelativeMouseMode(m_window.get(), m_mover.looksRound());
        ask(width, height);

        ImDrawList& list = *ImGui::GetWindowDrawList();
        if (m_picture)
            list.AddImage(static_cast<ImTextureID>(reinterpret_cast<std::intptr_t>(m_picture.get())), corner, end);
        if (const ImVec2 at = ImGui::GetMousePos(); !m_moving && over && (!m_isUnderKnown || at.x != m_pointer.x || at.y != m_pointer.y)) {
            m_under        = viewer::seenUnder(*m_scene, m_shot, corner, room, at); // not at every frame: it may go through the whole scene
            m_pointer      = at;
            m_isUnderKnown = true;
        }
        if (m_under && over && !m_moving)
            tell(list, {corner.x, end.y}, std::format("{}, {:.2f} m", nameOf(m_scene->objects()[m_under->object]), m_under->distance));
        showMenu();
    }

    [[nodiscard]] static std::string nameOf(const glbsketch::Object& object)
    {
        return object.version.empty() ? object.name : object.name + '@' + object.version;
    }

    /// Writes \p text over the picture, its lower left corner at \p at.
    static void tell(ImDrawList& list, ImVec2 at, const std::string& text)
    {
        constexpr ImU32 k_back = IM_COL32(40, 40, 50, 210);
        const ImVec2    pad = ImGui::GetStyle().WindowPadding, size = ImGui::CalcTextSize(text.c_str());
        list.AddRectFilled({at.x, at.y - size.y - 2 * pad.y}, {at.x + size.x + 2 * pad.x, at.y}, k_back);
        list.AddText({at.x + pad.x, at.y - size.y - pad.y}, IM_COL32_WHITE, text.c_str());
    }

    /// What can be done with a thing of the picture: a click of the right button on it.
    void showMenu()
    {
        if (m_mover.clicked() && ImGui::IsMouseReleased(ImGuiMouseButton_Right) && m_under) {
            m_picked = m_scene->objects()[m_under->object].name;
            ImGui::OpenPopup("thing");
        }
        if (!ImGui::BeginPopup("thing"))
            return;
        const auto thing = std::ranges::find(m_things, m_picked, &Thing::name);
        if (thing != m_things.end()) {
            ImGui::TextUnformatted(thing->name.c_str());
            ImGui::Separator();
            if (ImGui::MenuItem("Hide"))
                hide(thing->name, true);
            if (thing->versions.size() > 1)
                for (const std::string& version : thing->versions)
                    if (ImGui::MenuItem(labelOf(version), nullptr, version == versionOf(*thing)))
                        choose(thing->name, version);
        }
        ImGui::EndPopup();
    }

    [[nodiscard]] static const char* labelOf(const std::string& version) { return version.empty() ? "(no version)" : version.c_str(); }

    /// The version of \p thing that is shown.
    [[nodiscard]] const std::string& versionOf(const Thing& thing) const
    {
        const auto said = std::ranges::find(m_shot.versions, thing.name, &glbsketch::Shot::Version::name);
        return said != m_shot.versions.end() && std::ranges::find(thing.versions, said->version) != thing.versions.end() ? said->version : thing.versions.front();
    }

    void choose(const std::string& name, const std::string& version)
    {
        std::erase_if(m_shot.versions, [&](const auto& said) { return said.name == name; });
        m_shot.versions.push_back({name, version});
        touch();
    }

    void hide(const std::string& name, bool hidden)
    {
        std::erase(m_shot.hidden, name);
        if (hidden)
            m_shot.hidden.push_back(name);
        touch();
    }

    void showPanel()
    {
        if (m_file.empty())
            ImGui::TextWrapped("Drop a GLB file here.");
        else
            ImGui::TextWrapped("%s", m_file.c_str());
        if (m_reading.valid())
            ImGui::TextUnformatted("Reading...");
        if (!m_problem.empty())
            ImGui::TextWrapped("%s", m_problem.c_str());
        if (!m_scene)
            return;
        ImGui::Text("%zu things, %zu triangles", m_things.size(), m_scene->triangleCount());
        if (m_picture)
            ImGui::Text("%d x %d: drawn in %.0f ms, coloured in %.0f ms", m_told.width, m_told.height, m_told.drawn, m_told.whole - m_told.drawn);
        if (ImGui::Checkbox("Draw whole while moving", &m_alwaysWhole))
            touch();
        ImGui::SeparatorText("Camera");
        showCamera();
        ImGui::SeparatorText("Things");
        showThings();
    }

    void showCamera()
    {
        constexpr std::array<std::pair<const char*, glbsketch::Start>, 5> k_starts{{{"Whole", glbsketch::Start::Whole}, {"Eye level", glbsketch::Start::EyeLevel},
                                                                                     {"Low", glbsketch::Start::Low}, {"Above", glbsketch::Start::Above}, {"Close", glbsketch::Start::Close}}};
        for (const auto& [name, from] : k_starts) {
            if (from != k_starts.front().second)
                ImGui::SameLine();
            if (ImGui::SmallButton(name))
                start(from);
        }
        glbsketch::Camera& camera = m_shot.camera;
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
            touch();
        ImGui::Text("at %.2f, %.2f, %.2f  yaw %.0f  pitch %.0f", camera.at.x, camera.at.y, camera.at.z, camera.yaw, camera.pitch);
    }

    void showThings()
    {
        m_filter.Draw("Find");
        ImGui::SameLine();
        if (ImGui::SmallButton("Show all")) {
            m_shot.hidden.clear();
            touch();
        }
        std::vector<const Thing*> found;
        for (const Thing& thing : m_things)
            if (m_filter.PassFilter(thing.name.c_str()))
                found.push_back(&thing);
        ImGui::BeginChild("list");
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

    void showThing(const Thing& thing)
    {
        bool shown = std::ranges::find(m_shot.hidden, thing.name) == m_shot.hidden.end();
        if (ImGui::Checkbox("##shown", &shown))
            hide(thing.name, !shown);
        ImGui::SameLine();
        ImGui::TextUnformatted(thing.name.c_str()); // not the box's label: a name may have ## in it
        if (thing.versions.size() < 2)
            return;
        ImGui::SameLine();
        ImGui::SetNextItemWidth(-1);
        if (!ImGui::BeginCombo("##version", labelOf(versionOf(thing))))
            return;
        for (const std::string& version : thing.versions)
            if (ImGui::Selectable(labelOf(version), version == versionOf(thing)))
                choose(thing.name, version);
        ImGui::EndCombo();
    }

    // In this order: each is closed before those it stands on.
    Sdl                                   m_sdl;
    std::uint32_t                         m_ready;     //!< The event that says that a picture is drawn.
    float                                 m_scale = 1; //!< How much the screen enlarges what is shown.
    std::unique_ptr<SDL_Window, Closer>   m_window;
    std::unique_ptr<SDL_Renderer, Closer> m_renderer;
    std::optional<Gui>                    m_gui;
    std::unique_ptr<SDL_Texture, Closer>  m_picture;

    // The file.
    std::string                      m_file, m_problem;
    std::optional<viewer::FileWatch> m_watch;
    Clock::time_point                m_looked;
    bool                             m_toRead = false;
    std::future<Read>                m_reading;
    std::string                      m_readingFile;

    // What is shown.
    std::optional<glbsketch::Scene> m_scene;
    std::vector<Thing>              m_things;
    glbsketch::Shot                 m_shot;
    viewer::CameraMover             m_mover;
    ImVec2                          m_by, m_room; //!< How far the mouse went since the last frame; the picture's size.
    std::optional<glbsketch::Seen>  m_under;      //!< What was under the pointer when it was at m_pointer,
    ImVec2                          m_pointer;
    bool                            m_isUnderKnown = false; //!< and is still: the shot is the same.
    std::string                     m_picked;     //!< The thing the menu is of.
    ImGuiTextFilter                 m_filter;

    // Its drawing.
    int                            m_awake = k_awake;
    bool                           m_moving = false, m_toAsk = false, m_alwaysWhole = false;
    Clock::time_point              m_touched;
    double                         m_cost = k_firstGuess; //!< Milliseconds a pixel took last while moving.
    viewer::DrawingThread::Picture m_told;                //!< The last one, but for its pixels.
    viewer::DrawingThread          m_drawing;             //!< The last: it ends before the rest does.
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
