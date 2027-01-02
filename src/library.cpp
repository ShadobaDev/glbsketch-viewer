/**
 * \file src/library.cpp
 * \brief A glbsketch that draws: the one built into the program, or one loaded from a plug-in.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#include "library.hpp"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_loadso.h>
#include <glbsketch_plugin.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <format>
#include <functional>
#include <new>
#include <random>
#include <stdexcept>
#include <system_error>
#include <utility>
#include <vector>

extern "C" const GlbsketchPlugin* glbsketch_plugin(void); // the one built in

namespace viewer {

namespace {

constexpr std::size_t k_problem = 1024; //!< Bytes a problem is told in.

/// Names as a plug-in takes them: they stay in \p names.
template <typename Names, typename NameOf>
std::vector<const char*> wordsOf(const Names& names, NameOf nameOf)
{
    std::vector<const char*> out;
    for (const auto& name : names)
        out.push_back(std::invoke(nameOf, name).c_str());
    return out;
}

GlbsketchPluginNames given(const std::vector<const char*>& words)
{
    return {words.data(), words.size()};
}

std::string inUtf8(const std::filesystem::path& path)
{
    const std::u8string text = path.u8string();
    return {text.begin(), text.end()};
}

/// A shot and options as a plug-in takes them. They have to stay while it is used: their names are not copied.
struct GivenJob {
    GivenJob(const glbsketch::Shot& shot, const glbsketch::DrawOptions& options, bool insidePictures)
        : sources(wordsOf(shot.light.sources, std::identity{})), versionsOf(wordsOf(shot.versions, &glbsketch::Shot::Version::name)),
          versions(wordsOf(shot.versions, &glbsketch::Shot::Version::version)), hidden(wordsOf(shot.hidden, std::identity{})), subjects(wordsOf(options.subjects, std::identity{}))
    {
        const glbsketch::Camera& camera = shot.camera;
        job = {
            .at             = {camera.at.x, camera.at.y, camera.at.z},
            .yaw            = camera.yaw,
            .pitch          = camera.pitch,
            .roll           = camera.roll,
            .width          = camera.width,
            .lens           = static_cast<std::int32_t>(camera.lens),
            .keepVerticals  = camera.keepVerticals,
            .sun            = shot.light.sun,
            .sunYaw         = shot.light.sunYaw,
            .sunHeight      = shot.light.sunHeight,
            .sources        = given(sources),
            .versionsOf     = given(versionsOf),
            .versions       = given(versions),
            .hidden         = given(hidden),
            .pictureWidth   = options.width,
            .pictureHeight  = options.height,
            .fineness       = options.fineness,
            .shade          = options.shade,
            .grid           = options.grid,
            .occlusion      = options.occlusion,
            .threads        = options.threads,
            .line           = options.line,
            .gridEvery      = options.gridEvery,
            .subjects       = given(subjects),
            .insidePictures = insidePictures,
        };
    }
    GivenJob(const GivenJob&)            = delete;
    GivenJob& operator=(const GivenJob&) = delete;

    std::vector<const char*> sources, versionsOf, versions, hidden, subjects;
    GlbsketchPluginJob       job;
};

} // namespace

/// A plug-in's copy, while it is loaded.
struct Library::Loaded {
    explicit Loaded(const std::string& file)
    {
        static const std::uint32_t        s_run = std::random_device{}(); // two windows may have the same plug-in
        static std::atomic<std::uint32_t> s_number{0};
        const std::filesystem::path       from(std::u8string(file.begin(), file.end()));
        std::error_code                   failed;
        copy = std::filesystem::temp_directory_path() / std::format("glbsketch-plugin-{:08x}-{}", s_run, ++s_number);
        copy += from.extension();
        std::filesystem::copy_file(from, copy, failed);
        if (failed)
            throw std::runtime_error("Could not read " + file + ".");
        object = SDL_LoadObject(inUtf8(copy).c_str());
        if (!object) {
            const std::string why = SDL_GetError();
            std::filesystem::remove(copy, failed);
            throw std::runtime_error(file + " cannot be loaded: " + why);
        }
    }
    ~Loaded()
    {
        std::error_code failed; // a copy left behind harms nobody
        SDL_UnloadObject(object);
        std::filesystem::remove(copy, failed);
    }
    Loaded(const Loaded&)            = delete;
    Loaded& operator=(const Loaded&) = delete;

    std::filesystem::path copy;
    SDL_SharedObject*     object = nullptr;
};

Library::Library()  = default;
Library::~Library() = default;

std::shared_ptr<const Library> Library::builtIn()
{
    static const std::shared_ptr<const Library> s_builtIn = [] {
        const std::shared_ptr<Library> out(new Library);
        out->m_edge = glbsketch_plugin();
        return out;
    }();
    return s_builtIn;
}

std::shared_ptr<const Library> Library::load(const std::string& file)
{
    const std::shared_ptr<Library> out(new Library);
    out->m_loaded    = std::make_unique<Loaded>(file);
    const auto entry = reinterpret_cast<GlbsketchPluginEntry>(SDL_LoadFunction(out->m_loaded->object, GLBSKETCH_PLUGIN_ENTRY));
    if (!entry)
        throw std::runtime_error(file + " is no plug-in with a glbsketch.");
    out->m_edge = entry();
    if (!out->m_edge || out->m_edge->edge != GLBSKETCH_PLUGIN_EDGE)
        throw std::runtime_error(file + " was made for another version of this program: build it again.");
    return out;
}

std::string Library::name() const { return m_edge->name; }

bool Library::measures() const noexcept { return m_edge->release != 0; }

bool Library::tellsInside() const noexcept { return m_edge->tellsInside != 0; }

LibraryScene::LibraryScene(std::shared_ptr<const Library> library, std::span<const std::byte> glb, const glbsketch::Limits& limits) : m_library(std::move(library))
{
    std::array<char, k_problem> problem{};
    m_scene = m_library->m_edge->readScene(glb.data(), glb.size(), limits.bytes, limits.triangles, problem.data(), problem.size());
    if (!m_scene)
        throw std::runtime_error(problem.data());
}

LibraryScene::LibraryScene(const glbsketch::Scene& scene) : m_library(Library::builtIn()), m_scene(new glbsketch::Scene(scene)) {}

LibraryScene::~LibraryScene() { m_library->m_edge->dropScene(m_scene); }

std::optional<glbsketch::Drawing> LibraryScene::draw(const glbsketch::Shot& shot, const glbsketch::DrawOptions& options, const std::stop_token& stop) const
{
    DrawingInside unread;
    return draw(shot, options, stop, false, unread);
}

std::optional<Gap> LibraryScene::gapAt(const glbsketch::Shot& shot, const glbsketch::DrawOptions& options, int x, int y) const
{
    const GivenJob     given(shot, options, false);
    GlbsketchPluginGap gap{};
    if (!m_library->tellsInside() || m_library->m_edge->gapAt(m_scene, &given.job, x, y, &gap) == 0)
        return std::nullopt;
    return Gap{gap.turn, gap.turnOfLine, gap.step, gap.stepOfLine};
}

std::optional<glbsketch::Drawing> LibraryScene::draw(const glbsketch::Shot& shot, const glbsketch::DrawOptions& options, const std::stop_token& stop, bool pictures,
                                                     DrawingInside& inside) const
{
    const GivenJob                              given(shot, options, pictures);
    const GlbsketchPlugin&                      edge = *m_library->m_edge;
    const std::unique_ptr<void, void (*)(void*)> stopper(edge.makeStop(), edge.dropStop);
    if (!stopper)
        throw std::bad_alloc();
    const std::stop_callback    passOn(stop, [&] { edge.askToStop(stopper.get()); });
    std::array<char, k_problem> problem{};
    const std::unique_ptr<void, void (*)(void*)> drawing(edge.draw(m_scene, &given.job, stopper.get(), problem.data(), problem.size()), edge.dropDrawing);
    if (!drawing && problem.front() != 0)
        throw std::runtime_error(problem.data());
    if (!drawing)
        return std::nullopt;

    glbsketch::Drawing out;
    const auto         take = [&](const char* name, std::vector<std::uint8_t>& part) {
        std::size_t size = 0;
        if (const std::uint8_t* const bytes = edge.part(drawing.get(), name, &size))
            part.assign(bytes, bytes + size);
    };
    out.width  = options.width;
    out.height = options.height;
    take("ink", out.ink);
    take("shade", out.shade);
    take("occlusion", out.occlusion);
    take("grid", out.grid);
    take("seen", out.seen);
    take("lined", out.lined);
    out.lit = edge.isLit(drawing.get()) != 0;

    inside = {};
    if (!m_library->tellsInside())
        return out;
    inside.stages = {edge.stage(drawing.get(), "looking"), edge.stage(drawing.get(), "lines"), edge.stage(drawing.get(), "pixels")};
    take("strays", inside.strays);
    take("slivers", inside.slivers);
    std::size_t size = 0;
    if (const float* const distance = edge.numbers(drawing.get(), "distance", &size))
        inside.distance.assign(distance, distance + size);
    if (const float* const facing = edge.numbers(drawing.get(), "facing", &size))
        for (std::size_t i = 0; i < size; i += std::tuple_size_v<decltype(inside.facing)::value_type>)
            inside.facing.push_back({facing[i], facing[i + 1], facing[i + 2]});
    return out;
}

} // namespace viewer
