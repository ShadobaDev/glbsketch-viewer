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
#include "drawing_part.hpp"
#include "drawing_thread.hpp"
#include "file_watch.hpp"
#include "font.hpp"
#include "picture_zoom.hpp"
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
#include <thread>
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

constexpr int   k_finest = 8;                      //!< Of glbsketch::DrawOptions, as the next three.
constexpr float k_thinnest = 0.5f, k_thickest = 24;
constexpr float k_leastSquare = 0.05f, k_mostSquare = 10;
constexpr float k_mostYaw = 180, k_mostHeight = 90; //!< Of the sun, in degrees.
constexpr int   k_mostTimes = 1000;                //!< One picture is drawn to be measured.
constexpr float k_leastList = 200;                 //!< The height the list of things has at least: the panel is scrolled then.

#ifdef GLBSKETCH_MEASURES
constexpr bool k_measures = true;
#else
constexpr bool k_measures = false; //!< Built so that the times say little.
#endif

/// The sizes a picture can have whatever the window's is, so that times can be compared. The first is the window's.
struct Size {
    const char* name;
    int         width, height;
};
constexpr std::array<Size, 6> k_sizes{{{"The window's", 0, 0}, {"1280 x 720", 1280, 720}, {"1600 x 900", 1600, 900}, {"1920 x 1080", 1920, 1080}, {"2560 x 1440", 2560, 1440}, {"3840 x 2160", 3840, 2160}}};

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
        m_options.subjects.clear();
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
        m_shot = glbsketch::startingShot(*m_scene, from, m_size.y > 0 ? m_size.x / m_size.y : 1, m_shot);
        touch();
    }

    void takePicture()
    {
        auto picture = m_drawing.take();
        if (!picture)
            return;
        m_measures = false;
        if (!picture->problem.empty()) {
            m_problem = picture->problem;
            return;
        }
        m_told = *std::move(picture);
        if (m_told.coarse)
            m_cost = m_told.took.back() / (static_cast<double>(m_told.drawing.width) * m_told.drawing.height);
        colour();
    }

    /// Shows what of the last drawing is chosen.
    void colour()
    {
        constexpr int     k_bytes = 3;
        const auto&       drawing = m_told.drawing;
        const auto        start   = Clock::now();
        const std::string rgb     = viewer::partOf(drawing, m_part);
        m_coloured                = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
        if (!m_picture || m_picture->w != drawing.width || m_picture->h != drawing.height)
            m_picture.reset(orThrow(SDL_CreateTexture(m_renderer.get(), SDL_PIXELFORMAT_RGB24, SDL_TEXTUREACCESS_STATIC, drawing.width, drawing.height)));
        orThrow(SDL_UpdateTexture(m_picture.get(), nullptr, rgb.data(), drawing.width * k_bytes));
    }

    /// The shot is another: it is drawn coarsely for now, as what changed once may change on.
    void touch()
    {
        m_touched = Clock::now();
        m_moving = m_toAsk = true;
        m_isUnderKnown     = false;
        m_awake            = k_awake;
    }

    /// Asks for the picture, when it is not asked for yet.
    void ask()
    {
        if (m_moving && Clock::now() - m_touched > k_settle) {
            m_moving = false;
            m_toAsk  = m_toAsk || !m_alwaysWhole;
        }
        if (!m_toAsk)
            return;
        m_toAsk            = false;
        const bool isWhole = !m_moving || m_alwaysWhole;
        auto       options = m_options;
        options.width      = static_cast<int>(m_size.x);
        options.height     = static_cast<int>(m_size.y);
        if (!isWhole) {
            const double share = std::sqrt(std::max(k_frame / m_cost, k_leastPixels) / (static_cast<double>(options.width) * options.height));
            const auto   less  = [share](int side) { return std::max(1, static_cast<int>(std::lround(side * std::min(1.0, share)))); };
            options.width      = less(options.width);
            options.height     = less(options.height);
            options.fineness   = 1;
            options.shade      = options.shade && m_part == viewer::Part::Shade; // what is looked at stays, whatever it takes
            options.occlusion  = options.occlusion && m_part == viewer::Part::Occlusion;
        }
        m_measures = m_times > 1;
        m_drawing.ask({.scene = *m_scene, .shot = m_shot, .options = options, .finished = m_moving, .coarse = !isWhole, .times = m_times});
        m_times = 1;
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
        ImGui::Begin("panel", nullptr, k_fixed & ~ImGuiWindowFlags_NoScrollbar);
        showPanel();
        ImGui::End();

        ImGui::Render();
        SDL_SetRenderScale(m_renderer.get(), io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
        SDL_RenderClear(m_renderer.get());
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), m_renderer.get());
        SDL_RenderPresent(m_renderer.get());
    }

    /// The picture, a pixel of it to a pixel of the screen once the camera stands, or enlarged. \p density: the screen's pixels to a unit of \p room.
    void showPicture(ImVec2 room, ImVec2 density)
    {
        const Size&  size = k_sizes[m_sizeChosen];
        const ImVec2 wanted{size.width > 0 ? static_cast<float>(size.width) : std::floor(room.x * density.x), size.height > 0 ? static_cast<float>(size.height) : std::floor(room.y * density.y)};
        if (wanted.x < 1 || wanted.y < 1)
            return;
        if (wanted.x != m_size.x || wanted.y != m_size.y) {
            m_size = wanted;
            touch();
        }
        const ImVec2 corner = ImGui::GetCursorScreenPos(), end{corner.x + room.x, corner.y + room.y}, at = ImGui::GetMousePos();
        ImGui::InvisibleButton("shown", room, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonMiddle | ImGuiButtonFlags_MouseButtonRight);
        const bool over = ImGui::IsItemHovered(), holds = ImGui::IsItemActive();
        zoom(density, corner, room, over, holds);

        const auto   placed = m_zoom.place(m_size, {corner.x * density.x, corner.y * density.y}, {room.x * density.x, room.y * density.y});
        const ImVec2 shownAt{placed.corner.x / density.x, placed.corner.y / density.y}, shownSize{placed.size.x / density.x, placed.size.y / density.y};
        const bool   isFree = !m_slides && !ImGui::GetIO().KeyCtrl; // else the picture is meant, not the camera
        if (m_mover.move(*m_scene, m_shot, {.corner = shownAt, .size = shownSize, .by = m_by, .over = over && isFree, .holds = holds && !m_slides}))
            touch();
        if (m_mover.walks())
            m_awake = k_awake; // the keys send nothing while they are held
        if (SDL_GetWindowRelativeMouseMode(m_window.get()) != m_mover.looksRound())
            SDL_SetWindowRelativeMouseMode(m_window.get(), m_mover.looksRound());
        ask();

        ImDrawList& list = *ImGui::GetWindowDrawList();
        if (m_picture) {
            const ImGuiPlatformIO& backend = ImGui::GetPlatformIO();
            if (m_zoom.times() > 0 && !m_told.coarse)
                list.AddCallback(backend.DrawCallback_SetSamplerNearest, nullptr);
            list.AddImage(static_cast<ImTextureID>(reinterpret_cast<std::intptr_t>(m_picture.get())), shownAt, {shownAt.x + shownSize.x, shownAt.y + shownSize.y});
            list.AddCallback(backend.DrawCallback_SetSamplerLinear, nullptr);
        }
        if (!m_moving && over && (!m_isUnderKnown || at.x != m_pointer.x || at.y != m_pointer.y)) {
            m_under        = viewer::seenUnder(*m_scene, m_shot, shownAt, shownSize, at); // not at every frame: it may go through the whole scene
            m_pointer      = at;
            m_isUnderKnown = true;
        }
        if (over && !m_moving)
            tell(list, {corner.x, end.y}, underPointer({(at.x - shownAt.x) / shownSize.x, (at.y - shownAt.y) / shownSize.y}));
        if (m_mover.clicked() && ImGui::IsMouseReleased(ImGuiMouseButton_Right) && m_under)
            m_toPick = m_scene->objects()[m_under->object].name;
    }

    /// With Ctrl, the wheel enlarges the picture and dragging slides it.
    void zoom(ImVec2 density, ImVec2 corner, ImVec2 room, bool over, bool holds)
    {
        const ImGuiIO& io = ImGui::GetIO();
        if (ImGui::IsItemActivated())
            m_slides = io.KeyCtrl;
        m_slides = m_slides && holds;
        if (m_slides && (m_by.x != 0 || m_by.y != 0)) {
            m_zoom.slide({m_by.x * density.x, m_by.y * density.y}, m_size);
            m_isUnderKnown = false;
        }
        if (over && io.KeyCtrl && io.MouseWheel != 0) {
            m_zoom.step(io.MouseWheel > 0, m_size, {corner.x * density.x, corner.y * density.y}, {room.x * density.x, room.y * density.y}, {io.MousePos.x * density.x, io.MousePos.y * density.y});
            m_isUnderKnown = false;
        }
    }

    /// What is at \p place of the picture, 0 to 1: the thing, and how much of each part is on the pixel.
    [[nodiscard]] std::string underPointer(ImVec2 place) const
    {
        std::string out     = m_under ? std::format("{}, {:.2f} m", nameOf(m_scene->objects()[m_under->object]), m_under->distance) : "nothing";
        const auto& drawing = m_told.drawing;
        const int   x = static_cast<int>(std::floor(place.x * static_cast<float>(drawing.width))), y = static_cast<int>(std::floor(place.y * static_cast<float>(drawing.height)));
        if (m_told.coarse || x < 0 || y < 0 || x >= drawing.width || y >= drawing.height)
            return out;
        out += std::format("   pixel {}, {}:", x, y);
        const std::size_t at  = static_cast<std::size_t>(y) * static_cast<std::size_t>(drawing.width) + static_cast<std::size_t>(x);
        const auto        add = [&](const char* name, const std::vector<std::uint8_t>& part) {
            if (!part.empty())
                out += std::format(" {} {}", name, part[at]);
        };
        add("ink", drawing.ink);
        add("shade", drawing.shade);
        add("occlusion", drawing.occlusion);
        add("grid", drawing.grid);
        if (m_zoom.times() > 0)
            out += std::format("   enlarged {} times", m_zoom.times());
        return out;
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

    /// What can be done with a thing: a click of the right button on it, in the picture or in the list.
    void showMenu()
    {
        if (!m_toPick.empty()) {
            m_picked = std::exchange(m_toPick, {});
            ImGui::OpenPopup("thing");
        }
        if (!ImGui::BeginPopup("thing"))
            return;
        const auto thing = std::ranges::find(m_things, m_picked, &Thing::name);
        if (thing != m_things.end()) {
            ImGui::TextUnformatted(thing->name.c_str());
            ImGui::Separator();
            const auto among = [&](std::vector<std::string>& names, const char* label) {
                const bool is = std::ranges::find(names, thing->name) != names.end();
                if (ImGui::MenuItem(label, nullptr, is))
                    put(names, thing->name, !is);
            };
            among(m_shot.hidden, "Hidden");
            among(m_shot.light.sources, "Shines");
            among(m_options.subjects, "Told apart");
            if (thing->versions.size() > 1)
                ImGui::Separator();
            if (thing->versions.size() > 1)
                for (const std::string& version : thing->versions)
                    if (ImGui::MenuItem(labelOf(version), nullptr, version == versionOf(*thing)))
                        choose(thing->name, version);
        }
        ImGui::EndPopup();
    }

    /// \p name is among \p names from now on, or is not.
    void put(std::vector<std::string>& names, const std::string& name, bool is)
    {
        std::erase(names, name);
        if (is)
            names.push_back(name);
        touch();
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
        if (ImGui::CollapsingHeader("Times", ImGuiTreeNodeFlags_DefaultOpen))
            showTimes();
        if (ImGui::CollapsingHeader("Camera", ImGuiTreeNodeFlags_DefaultOpen))
            showCamera();
        if (ImGui::CollapsingHeader("Drawing", ImGuiTreeNodeFlags_DefaultOpen))
            showOptions();
        if (ImGui::CollapsingHeader("Light"))
            showLight();
        if (ImGui::CollapsingHeader("Things", ImGuiTreeNodeFlags_DefaultOpen))
            showThings();
        showMenu();
    }

    void showTimes()
    {
        ImGui::TextWrapped("%s", GLBSKETCH_BUILD);
        if (!k_measures)
            ImGui::TextColored({1, 0.6f, 0.2f, 1}, "Not a Release build: the times say little.");
        if (m_picture && !m_told.took.empty()) {
            auto took = m_told.took;
            std::ranges::sort(took);
            ImGui::Text("%d x %d in %.1f ms", m_told.drawing.width, m_told.drawing.height, m_told.took.back());
            if (took.size() > 1)
                ImGui::Text("of %zu: best %.1f, median %.1f, worst %.1f ms", took.size(), took.front(), took[took.size() / 2], took.back());
            else
                ImGui::TextDisabled("drawn once"); // the line is always there: nothing below it jumps
            ImGui::Text("and coloured in %.1f ms", m_coloured);
        }
        if (ImGui::SmallButton("Measure")) {
            m_times = m_timesChosen;
            m_toAsk = true;
        }
        ImGui::SameLine();
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 6);
        if (ImGui::InputInt("times", &m_timesChosen))
            m_timesChosen = std::clamp(m_timesChosen, 2, k_mostTimes);
        if (m_measures) {
            ImGui::SameLine();
            ImGui::TextUnformatted("...");
        }
        if (ImGui::Checkbox("Draw whole while moving", &m_alwaysWhole))
            touch();
    }

    void showOptions()
    {
        constexpr const char* k_parts = "All, coloured\0Ink\0Shade\0Occlusion\0Grid\0Whose surface\0Whose line\0"; // in the order of viewer::Part
        if (int part = static_cast<int>(m_part); ImGui::Combo("Show", &part, k_parts)) {
            m_part = static_cast<viewer::Part>(part);
            // What is chosen to be looked at is drawn.
            bool* const needed = m_part == viewer::Part::Shade ? &m_options.shade : m_part == viewer::Part::Occlusion ? &m_options.occlusion : m_part == viewer::Part::Grid ? &m_options.grid : nullptr;
            if (needed && !std::exchange(*needed, true))
                touch();
            else if (m_picture)
                colour();
        }
        if ((m_part == viewer::Part::Seen || m_part == viewer::Part::Lined) && m_options.subjects.empty())
            ImGui::TextWrapped("Choose what is told apart: right click on a thing.");
        bool changed = ImGui::Checkbox("Shade", &m_options.shade);
        ImGui::SameLine();
        changed |= ImGui::Checkbox("Occlusion", &m_options.occlusion);
        ImGui::SameLine();
        changed |= ImGui::Checkbox("Grid", &m_options.grid);
        if (m_options.grid)
            changed |= ImGui::SliderFloat("Square", &m_options.gridEvery, k_leastSquare, k_mostSquare, "%.2f m", ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
        changed |= ImGui::SliderInt("Fineness", &m_options.fineness, 1, k_finest, "%d", ImGuiSliderFlags_AlwaysClamp);
        changed |= ImGui::SliderFloat("Line", &m_options.line, k_thinnest, k_thickest, "%.1f pixels", ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
        if (int threads = static_cast<int>(m_options.threads); ImGui::SliderInt("Threads", &threads, 0, m_mostThreads, threads == 0 ? "glbsketch's choice" : "%d", ImGuiSliderFlags_AlwaysClamp)) {
            m_options.threads = static_cast<unsigned>(threads);
            changed           = true;
        }
        if (ImGui::BeginCombo("Size", k_sizes[m_sizeChosen].name)) {
            for (std::size_t i = 0; i < k_sizes.size(); ++i)
                if (ImGui::Selectable(k_sizes[i].name, i == m_sizeChosen)) {
                    m_sizeChosen = i;
                    m_zoom.reset();
                }
            ImGui::EndCombo();
        }
        if (changed)
            touch();
    }

    void showLight()
    {
        glbsketch::Light& light = m_shot.light;
        if (!m_options.shade)
            ImGui::TextWrapped("Seen only with Shade.");
        else if (!m_told.coarse && !m_told.drawing.shade.empty() && !m_told.drawing.lit)
            ImGui::TextWrapped("No light reaches anything in the picture: it is drawn without shadow.");
        bool changed = ImGui::Checkbox("Sun", &light.sun);
        if (light.sun) {
            changed |= ImGui::SliderFloat("From", &light.sunYaw, -k_mostYaw, k_mostYaw, "%.0f degrees", ImGuiSliderFlags_AlwaysClamp);
            changed |= ImGui::SliderFloat("Height", &light.sunHeight, 0, k_mostHeight, "%.0f degrees", ImGuiSliderFlags_AlwaysClamp);
        }
        ImGui::TextWrapped("%zu things shine. Right click on one to change it.", light.sources.size());
        if (changed)
            touch();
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
        m_filter.Draw("Find", ImGui::GetContentRegionAvail().x / 2);
        ImGui::SameLine();
        if (ImGui::SmallButton("Show all")) {
            m_shot.hidden.clear();
            touch();
        }
        std::vector<const Thing*> found;
        for (const Thing& thing : m_things)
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

    void showThing(const Thing& thing)
    {
        bool shown = std::ranges::find(m_shot.hidden, thing.name) == m_shot.hidden.end();
        if (ImGui::Checkbox("##shown", &shown))
            put(m_shot.hidden, thing.name, !shown);
        ImGui::SameLine();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(thing.name.c_str()); // not the box's label: a name may have ## in it
        if (ImGui::IsItemClicked(ImGuiMouseButton_Right))
            m_toPick = thing.name;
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
    ImVec2                          m_by, m_size; //!< How far the mouse went since the last frame; the whole picture's size in pixels.
    viewer::PictureZoom             m_zoom;
    bool                            m_slides = false; //!< The enlarged picture, with the pointer.
    std::optional<glbsketch::Seen>  m_under;      //!< What was under the pointer when it was at m_pointer,
    ImVec2                          m_pointer;
    bool                            m_isUnderKnown = false; //!< and is still: the shot is the same.
    std::string                     m_toPick, m_picked; //!< The thing the menu is to be opened for, and the one it is of.
    ImGuiTextFilter                 m_filter;

    // Its drawing.
    int                            m_awake = k_awake;
    bool                           m_moving = false, m_toAsk = false, m_alwaysWhole = false;
    Clock::time_point              m_touched;
    double                         m_cost = k_firstGuess; //!< Milliseconds a pixel took last while moving.
    double                         m_coloured = 0;        //!< Milliseconds.
    viewer::DrawingThread::Picture m_told;                //!< The last one.
    viewer::Part                   m_part = viewer::Part::All;
    glbsketch::DrawOptions         m_options{.shade = false, .occlusion = true}; //!< But for the size.
    std::size_t                    m_sizeChosen = 0;      //!< Of k_sizes.
    int                            m_mostThreads = static_cast<int>(std::max(1u, std::thread::hardware_concurrency()));
    int                            m_timesChosen = 10, m_times = 1; //!< To be measured, and the next picture.
    bool                           m_measures = false;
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
