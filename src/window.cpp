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
#include "drawing_difference.hpp"
#include "drawing_part.hpp"
#include "drawing_thread.hpp"
#include "file_watch.hpp"
#include "font.hpp"
#include "library.hpp"
#include "picture_zoom.hpp"
#include "scene_file.hpp"
#include "shot_list.hpp"
#include "times.hpp"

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
#include <filesystem>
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
        ImGui::GetIO().IniFilename = nullptr; // or it would write one where it is started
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

/// A version of glbsketch, and what it did last.
struct Version {
    std::string                                         file; //!< The plug-in's; empty of the one built in.
    std::shared_ptr<const viewer::Library>              library;
    std::shared_ptr<const viewer::LibraryScene>         scene;   //!< None until it has read it.
    std::optional<viewer::FileWatch>                    watch;   //!< Of the plug-in: built again, it is loaded again.
    std::string                                         problem;
    std::optional<viewer::DrawingThread::Drawn>         drawn;   //!< Of the last picture, when it had a part in it.
    std::optional<viewer::Difference>                   differs; //!< From the first one, when both drew the picture whole.
};

/// A file that was read.
struct Read {
    /// As one plug-in read it.
    struct ByPlugin {
        std::shared_ptr<const viewer::Library>      library;
        std::shared_ptr<const viewer::LibraryScene> scene;
        std::string                                 problem; //!< Why there is no scene.
    };

    std::optional<glbsketch::Scene> scene;
    std::string                     problem; //!< Why there is no scene.
    std::vector<ByPlugin>           others;
};

Read readFor(const std::string& file, const std::vector<std::shared_ptr<const viewer::Library>>& plugins)
{
    Read out;
    try {
        const auto bytes = viewer::readBytes(file, k_limits);
        out.scene        = viewer::sceneIn(bytes, file, k_limits);
        for (const auto& library : plugins) {
            try {
                out.others.push_back({library, std::make_shared<viewer::LibraryScene>(library, bytes, k_limits), {}});
            } catch (const std::exception& e) {
                out.others.push_back({library, nullptr, e.what()});
            }
        }
    } catch (const std::exception& e) {
        out.problem = e.what();
    }
    return out;
}

bool isPlugin(const std::string& file)
{
    return file.ends_with(".dll") || file.ends_with(".so");
}

/// Which of the two chosen versions is shown.
enum class View { First, Second, Difference };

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
        Version builtIn;
        builtIn.library = viewer::Library::builtIn();
        m_versions.push_back(std::move(builtIn));
    }

    /// Takes \p file for what it is: a plug-in is loaded, a scene is shown in place of the last once it is read.
    void open(const std::string& file)
    {
        if (isPlugin(file))
            addVersion(file);
        else
            openScene(file);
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
    void openScene(const std::string& file)
    {
        m_file = file;
        m_scene.reset();
        m_picture.reset();
        m_problem.clear();
        m_shot = {};
        m_options.subjects.clear();
        m_drawing.forget();
        for (Version& version : m_versions) {
            version.scene.reset();
            version.drawn.reset();
            version.differs.reset();
        }
        m_watch.emplace(file);
        m_toRead = true;
    }

    /// Loads the plug-in \p file, or loads it again, and compares it with the first.
    void addVersion(const std::string& file)
    {
        auto at = std::ranges::find(m_versions, file, &Version::file);
        try {
            Version made;
            made.file = file;
            made.watch.emplace(file);
            made.library = viewer::Library::load(file);
            if (at == m_versions.end())
                at = m_versions.insert(at, std::move(made));
            else
                *at = std::move(made);
            m_second = static_cast<std::size_t>(at - m_versions.begin());
            m_toRead = m_toRead || !m_file.empty(); // its scene is another's no more than its code is
        } catch (const std::exception& e) {
            (at == m_versions.end() ? m_problem : at->problem) = e.what();
        }
        m_awake = k_awake;
    }

    void removeVersion(std::size_t at)
    {
        m_versions.erase(m_versions.begin() + static_cast<std::ptrdiff_t>(at));
        const auto moved = [&](std::size_t chosen) { return chosen == at ? 0 : chosen > at ? chosen - 1 : chosen; };
        m_first          = moved(m_first);
        m_second         = moved(m_second);
        if (m_first == m_second)
            m_view = View::First;
        touch();
    }

    /// Begins reading the file when it is to be, and takes what was read.
    void read()
    {
        if (m_watch && Clock::now() - m_looked > k_look) {
            m_looked = Clock::now();
            m_toRead = m_watch->changed() || m_toRead;
        }
        if (Clock::now() - m_lookedAtPlugins > k_look) {
            m_lookedAtPlugins = Clock::now();
            for (std::size_t i = 1; i < m_versions.size(); ++i)
                if (m_versions[i].watch->changed()) {
                    const std::size_t second = m_second;
                    addVersion(std::string(m_versions[i].file));
                    m_second = second; // what is compared stays
                }
        }
        if (m_reading.valid() && m_reading.wait_for(0s) == std::future_status::ready) {
            Read got = m_reading.get();
            if (m_readingFile == m_file) { // else another was opened meanwhile
                m_problem = std::move(got.problem);
                if (got.scene)
                    take(*std::move(got.scene), got.others);
            }
            m_awake = k_awake;
        }
        if (m_toRead && !m_reading.valid()) {
            m_toRead      = false;
            m_readingFile = m_file;
            std::vector<std::shared_ptr<const viewer::Library>> plugins;
            for (const Version& version : m_versions)
                if (!version.library->isBuiltIn())
                    plugins.push_back(version.library);
            m_reading = std::async(std::launch::async, readFor, m_file, std::move(plugins));
        }
    }

    /// \p scene is shown from now on: from where the last was, when it is the same file written again.
    void take(glbsketch::Scene scene, const std::vector<Read::ByPlugin>& others)
    {
        const bool isNew = !m_scene;
        m_scene          = std::move(scene);
        m_things         = thingsOf(*m_scene);
        for (Version& version : m_versions) {
            const auto read = std::ranges::find(others, version.library, &Read::ByPlugin::library);
            if (version.library->isBuiltIn()) {
                version.scene = std::make_shared<viewer::LibraryScene>(*m_scene);
            } else if (read != others.end()) { // else it was loaded meanwhile, and the file is read once more
                version.scene   = read->scene;
                version.problem = read->problem;
            }
        }
        if (isNew) {
            start(glbsketch::Start::Whole);
            m_shots.clear();
            try {
                m_shots = viewer::readShots(viewer::shotFileOf(m_file));
            } catch (const std::exception& e) {
                m_problem = e.what();
            }
        }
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
        m_measures    = false;
        m_coarse      = picture->coarse;
        double took   = 0, pixels = 1;
        for (Version& version : m_versions) {
            const auto drawn = std::ranges::find(picture->drawn, version.scene, &viewer::DrawingThread::Drawn::scene);
            version.differs.reset();
            version.drawn.reset();
            if (!version.scene || drawn == picture->drawn.end())
                continue;
            version.problem = drawn->problem;
            if (!drawn->problem.empty())
                continue;
            took += drawn->took.back();
            pixels        = static_cast<double>(drawn->drawing.width) * drawn->drawing.height;
            version.drawn = std::move(*drawn);
        }
        if (m_coarse && took > 0)
            m_cost = took / pixels;
        compare();
        colour();
    }

    /// Counts what each version drew otherwise than the first.
    void compare()
    {
        const auto& first = m_versions[m_first].drawn;
        for (Version& version : m_versions)
            version.differs = !m_coarse && first && version.drawn && &version.drawn != &first ? std::optional(viewer::differenceOf(first->drawing, version.drawn->drawing)) : std::nullopt;
    }

    /// The drawing that is shown; of the difference, the second's.
    [[nodiscard]] const glbsketch::Drawing* shownDrawing() const
    {
        const auto& drawn = m_versions[m_view == View::First ? m_first : m_second].drawn;
        return drawn ? &drawn->drawing : nullptr;
    }

    /// Shows what of the last drawing is chosen. \return False when the version chosen had no part in it.
    bool colour()
    {
        constexpr int                   k_bytes = 3;
        const glbsketch::Drawing* const drawing = shownDrawing();
        const auto&                     first   = m_versions[m_first].drawn;
        if (!drawing || (m_view == View::Difference && !first))
            return false;
        const auto        start = Clock::now();
        const std::string rgb   = m_view == View::Difference ? viewer::differencePicture(first->drawing, *drawing, m_part) : viewer::partOf(*drawing, m_part);
        m_coloured              = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
        if (!m_picture || m_picture->w != drawing->width || m_picture->h != drawing->height)
            m_picture.reset(orThrow(SDL_CreateTexture(m_renderer.get(), SDL_PIXELFORMAT_RGB24, SDL_TEXTUREACCESS_STATIC, drawing->width, drawing->height)));
        orThrow(SDL_UpdateTexture(m_picture.get(), nullptr, rgb.data(), drawing->width * k_bytes));
        return true;
    }

    /// Another version, or the difference, is to be shown: drawn anew only when it is not there.
    void show(View view)
    {
        m_view = view;
        if (!colour())
            touch();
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
        std::vector<std::shared_ptr<const viewer::LibraryScene>> scenes;
        for (std::size_t i = 0; i < m_versions.size(); ++i) {
            const bool isShown = (i == m_first && (isWhole || m_view != View::Second)) || (i == m_second && (isWhole || m_view != View::First));
            if (m_versions[i].scene && (m_measures || isShown))
                scenes.push_back(m_versions[i].scene);
        }
        m_drawing.ask({.scenes = std::move(scenes), .shot = m_shot, .options = options, .finished = m_moving, .coarse = !isWhole, .times = m_times});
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
            if (m_zoom.times() > 0 && !m_coarse)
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
        const glbsketch::Drawing* const drawing = shownDrawing();
        if (!drawing || m_coarse)
            return out;
        const int x = static_cast<int>(std::floor(place.x * static_cast<float>(drawing->width))), y = static_cast<int>(std::floor(place.y * static_cast<float>(drawing->height)));
        if (x < 0 || y < 0 || x >= drawing->width || y >= drawing->height)
            return out;
        out += std::format("   pixel {}, {}:", x, y);
        const std::size_t               at    = static_cast<std::size_t>(y) * static_cast<std::size_t>(drawing->width) + static_cast<std::size_t>(x);
        const auto&                     first = m_versions[m_first].drawn;
        const glbsketch::Drawing* const other = m_view == View::Difference && first ? &first->drawing : nullptr;
        const auto                      add   = [&](const char* name, std::vector<std::uint8_t> glbsketch::Drawing::*part) {
            if ((drawing->*part).empty())
                return;
            out += std::format(" {} ", name);
            if (other && !(other->*part).empty() && (other->*part)[at] != (drawing->*part)[at])
                out += std::format("{}, now ", (other->*part)[at]);
            out += std::format("{}", (drawing->*part)[at]);
        };
        add("ink", &glbsketch::Drawing::ink);
        add("shade", &glbsketch::Drawing::shade);
        add("occlusion", &glbsketch::Drawing::occlusion);
        add("grid", &glbsketch::Drawing::grid);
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
        if (ImGui::CollapsingHeader("Versions and times", ImGuiTreeNodeFlags_DefaultOpen))
            showTimes();
        if (ImGui::CollapsingHeader("Shots"))
            showShots();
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
        for (std::size_t i = 0; i < m_versions.size(); ++i) {
            ImGui::PushID(static_cast<int>(i));
            const bool stays = showVersion(i);
            ImGui::PopID();
            if (!stays) {
                removeVersion(i);
                break;
            }
        }
        if (m_versions.size() > 1)
            chooseView();
        else
            ImGui::TextDisabled("Drop a plug-in here to compare it.");
        ImGui::Text("Coloured in %.1f ms", m_coloured);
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

    /// One version: what it is, its times, and what it draws otherwise than the first. \return False when it is to go.
    bool showVersion(std::size_t at)
    {
        const Version& version = m_versions[at];
        bool           stays   = true;
        if (m_versions.size() > 1) {
            const auto choose = [&](const char* label, std::size_t& chosen) {
                if (ImGui::RadioButton(label, chosen == at)) {
                    chosen = at;
                    if (m_versions[m_first].drawn && m_versions[m_second].drawn)
                        compare();
                    show(m_view);
                }
                ImGui::SameLine();
            };
            choose("1", m_first);
            choose("2", m_second);
            if (!version.library->isBuiltIn()) {
                stays = !ImGui::SmallButton("x");
                ImGui::SameLine();
                ImGui::TextUnformatted(std::filesystem::path(std::u8string(version.file.begin(), version.file.end())).parent_path().filename().string().c_str());
            } else {
                ImGui::TextUnformatted("built in");
            }
        }
        ImGui::TextWrapped("%s", version.library->name().c_str());
        if (!version.library->measures())
            ImGui::TextColored({1, 0.6f, 0.2f, 1}, "Not a Release build: its times say little.");
        if (!version.problem.empty())
            ImGui::TextWrapped("%s", version.problem.c_str());
        // The lines are always there: nothing below them jumps.
        if (version.drawn && version.drawn->took.size() > 1) {
            const auto [best, median, worst] = viewer::timesOf(version.drawn->took);
            ImGui::Text("best %.1f, median %.1f, worst %.1f ms", best, median, worst);
        } else if (version.drawn) {
            ImGui::Text("%d x %d in %.1f ms", version.drawn->drawing.width, version.drawn->drawing.height, version.drawn->took.back());
        } else {
            ImGui::TextDisabled(version.scene || m_file.empty() ? "not drawn" : "reading...");
        }
        if (at == m_first)
            return stays;
        if (!version.differs)
            ImGui::TextDisabled("not compared");
        else if (version.differs->pixels == 0)
            ImGui::TextUnformatted("the same picture as 1");
        else
            ImGui::Text("%zu pixels differ, by up to %d", version.differs->pixels, version.differs->most);
        return stays;
    }

    void chooseView()
    {
        constexpr std::array<std::pair<const char*, View>, 3> k_views{{{"Show 1", View::First}, {"2", View::Second}, {"Difference", View::Difference}}};
        constexpr std::array<ImGuiKey, k_views.size()>        k_keys{ImGuiKey_1, ImGuiKey_2, ImGuiKey_3};
        for (std::size_t i = 0; i < k_views.size(); ++i) {
            const auto& [name, view] = k_views[i];
            if (i > 0)
                ImGui::SameLine();
            if (ImGui::RadioButton(name, m_view == view) || (!ImGui::GetIO().WantTextInput && ImGui::IsKeyPressed(k_keys[i], false)))
                show(view);
        }
        if (m_view == View::Difference)
            ImGui::TextWrapped("Red: 2 has more. Blue: less. Keys 1, 2, 3.");
        else
            ImGui::TextDisabled("Keys 1, 2, 3.");
    }

    /// The places kept beside the scene, for glbsketch-compare and to come back to.
    void showShots()
    {
        std::optional<std::size_t> gone;
        for (std::size_t i = 0; i < m_shots.size(); ++i) {
            ImGui::PushID(static_cast<int>(i));
            if (ImGui::SmallButton("x"))
                gone = i;
            ImGui::SameLine();
            if (ImGui::Selectable("##go"))
                go(m_shots[i]);
            ImGui::SameLine();
            ImGui::TextUnformatted(m_shots[i].name.c_str());
            ImGui::PopID();
        }
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x / 2);
        ImGui::InputTextWithHint("##name", "name", m_shotName.data(), m_shotName.size());
        ImGui::SameLine();
        ImGui::BeginDisabled(m_shotName.front() == 0);
        const bool keep = ImGui::SmallButton("Keep this shot");
        ImGui::EndDisabled();
        if (!keep && !gone)
            return;
        if (gone)
            m_shots.erase(m_shots.begin() + static_cast<std::ptrdiff_t>(*gone));
        if (keep) {
            viewer::NamedShot kept{m_shotName.data(), m_shot, m_options};
            kept.options.width  = static_cast<int>(m_size.x);
            kept.options.height = static_cast<int>(m_size.y);
            std::erase_if(m_shots, [&](const viewer::NamedShot& one) { return one.name == kept.name; });
            m_shots.push_back(std::move(kept));
            m_shotName.fill(0);
        }
        try {
            viewer::writeShots(viewer::shotFileOf(m_file), m_shots);
        } catch (const std::exception& e) {
            m_problem = e.what();
        }
    }

    void go(const viewer::NamedShot& to)
    {
        m_shot          = to.shot;
        m_options       = to.options;
        const auto size = std::ranges::find_if(k_sizes, [&](const Size& one) { return one.width == to.options.width && one.height == to.options.height; });
        m_sizeChosen    = size == k_sizes.end() ? 0 : static_cast<std::size_t>(size - k_sizes.begin()); // kept in a window of its size, it is the window's again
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
        else if (const glbsketch::Drawing* const drawing = shownDrawing(); drawing && !m_coarse && !drawing->shade.empty() && !drawing->lit)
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

    // Who draws it.
    std::vector<Version> m_versions; //!< The one built in first.
    std::size_t          m_first = 0, m_second = 0;
    View                 m_view = View::First;
    Clock::time_point    m_lookedAtPlugins;

    std::vector<viewer::NamedShot> m_shots;
    std::array<char, 64>           m_shotName{};

    // Its drawing.
    int                            m_awake = k_awake;
    bool                           m_moving = false, m_toAsk = false, m_alwaysWhole = false;
    Clock::time_point              m_touched;
    double                         m_cost = k_firstGuess; //!< Milliseconds a pixel took last while moving.
    double                         m_coloured = 0;        //!< Milliseconds.
    bool                           m_coarse = false;      //!< The last one is.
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
        for (int i = 1; i < count; ++i)
            window.open(words[i]);
        window.run();
        return 0;
    } catch (const std::exception& e) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "glbsketch-window", e.what(), nullptr);
        return 1;
    }
}
