/**
 * \file src/scene_tools.cpp
 * \brief The tools that show a scene.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2026-12-30
 *
 * \copyright Copyright (c) 2026 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#include "scene_tools.hpp"

#include "arguments.hpp"
#include "picture.hpp"

#include <glbsketch/check.hpp>
#include <glbsketch/drawing.hpp>
#include <glbsketch/scene.hpp>
#include <glbsketch/shot.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <map>
#include <numbers>
#include <optional>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace viewer {

namespace {

using nlohmann::json;
using namespace glbsketch;

constexpr int         k_width = 1200, k_height = 900;           //!< Of a picture nobody told the size of.
constexpr float       k_leastSide = 64, k_mostSide = 2000;      //!< In pixels.
constexpr float       k_farthest   = 100'000;                   //!< A camera from the middle of the world, in metres.
constexpr float       k_mostAngle  = 360;
constexpr float       k_leastSquare = 0.01f, k_mostSquare = 100; //!< Of the grid, in metres.
constexpr std::size_t k_mostThings = 500;                       //!< Told of one scene.
constexpr std::size_t k_mostPoints = 50;                        //!< Asked of one picture: each goes through the whole scene.
constexpr std::size_t k_mostSubjects = 255;                     //!< glbsketch tells so many things apart at once.

constexpr int         k_mostViews  = 6;                         //!< On one sheet: more would be too small to tell anything from.
constexpr float       k_leastMove = 0.001f, k_mostMove = 10;      //!< Of check, in metres.
constexpr double      k_millimetres = 1000;                     //!< In a metre.
constexpr int         k_sheetWidth = 1600, k_sheetHeight = 1200; //!< Of a sheet nobody told the size of.
constexpr float       k_wall       = 0.5f;                      //!< A wall is thinner than this, in metres,
constexpr float       k_wallsShare = 0.5f;                      //!< and takes more than this of the scene's length and height.
constexpr float       k_sameSpot   = 0.001f;                    //!< Two points nearer than this are one, in metres.
constexpr float       k_mostStoodBack = 120;                    //!< A wider picture still has the scene in it from as far as this one, in degrees.
constexpr float       k_airRound   = 1.05f;                     //!< Left round a scene seen whole.

/// What things are filled with when asked for, told by their names.
struct Paint {
    const char* name;
    Colour      colour;
};
constexpr std::array<Paint, 12> k_paints{{{"red", {230, 25, 75}}, {"green", {60, 180, 75}}, {"yellow", {255, 225, 25}}, {"blue", {67, 99, 216}}, {"orange", {245, 130, 49}}, {"purple", {145, 30, 180}},
                                          {"cyan", {66, 212, 244}}, {"magenta", {240, 50, 230}}, {"lime", {191, 239, 69}}, {"pink", {250, 190, 212}}, {"teal", {70, 153, 144}}, {"brown", {154, 99, 36}}}};

/// To the centimetre, with no more digits than it takes.
std::string number(double v)
{
    return std::format("{}", std::round(v * 100) / 100 + 0.0); // + 0: no -0
}

std::string place(const Vec3& p)
{
    return std::format("({}, {}, {})", number(p.x), number(p.y), number(p.z));
}

/// Its name with its version, as it is given to show.
std::string wholeName(const Object& thing)
{
    return thing.version.empty() ? thing.name : thing.name + '@' + thing.version;
}

/// Whether \p name is that of \p thing: with its version, or without, whichever that is.
bool isCalled(const Object& thing, const std::string& name)
{
    return name == thing.name || name == wholeName(thing);
}

/// As it is given to show, hide, subject or colour; in quotes, for it may have anything in it.
std::string quoted(const Object& thing)
{
    return json(wholeName(thing)).dump(-1, ' ', false, json::error_handler_t::replace);
}

std::string listed(const std::vector<std::string>& names)
{
    std::string out;
    for (std::size_t i = 0; i < names.size() && i < k_mostThings; ++i)
        out += (i ? ", " : "") + names[i];
    return names.size() > k_mostThings ? out + std::format(" and {} more", names.size() - k_mostThings) : out;
}

Vec3 middle(const Box& box)
{
    return {(box.low.x + box.high.x) / 2, (box.low.y + box.high.y) / 2, (box.low.z + box.high.z) / 2};
}

/// The scene in the file the arguments name, as it is on the disk now.
Scene sceneOf(Arguments& given)
{
    const auto name = given.words("file");
    if (!name)
        throw std::invalid_argument("file is missing: the path of a GLB file.");
    const std::filesystem::path path(std::u8string(name->begin(), name->end()));
    std::error_code             failed;
    if (!std::filesystem::is_regular_file(path, failed)) // a pipe would be waited on for ever
        throw std::runtime_error("There is no file " + *name + ". Give its whole path.");
    const auto size = std::filesystem::file_size(path, failed);
    if (!failed && size > Limits{}.bytes)
        throw std::runtime_error(std::format("{} is larger than {} MB.", *name, Limits{}.bytes >> 20));
    std::ifstream     file(path, std::ios::binary);
    std::vector<char> bytes(failed ? 0 : static_cast<std::size_t>(size));
    if (failed || !file.read(bytes.data(), static_cast<std::streamsize>(bytes.size())))
        throw std::runtime_error("Could not read " + *name + ". If it is being written, try again.");
    try {
        return Scene::read(std::as_bytes(std::span(bytes)));
    } catch (const SceneError& e) {
        throw std::runtime_error(*name + ": " + e.what() + " If it is being written, try again.");
    }
}

struct Size {
    int width, height;
};

Size sizeOf(Arguments& given, Size otherwise)
{
    const auto size = given.numbers("size", 2, k_leastSide, k_mostSide);
    return size ? Size{static_cast<int>((*size)[0]), static_cast<int>((*size)[1])} : otherwise;
}

/// One picture: the scene, from where, and how large.
struct View {
    Scene scene;
    Shot  shot;
    int   width, height;

    [[nodiscard]] float aspect() const { return static_cast<float>(width) / static_cast<float>(height); }
};

template <class T>
T choice(Arguments& given, const std::string& name, const std::map<std::string, T>& choices, T otherwise)
{
    const auto word = given.words(name);
    if (!word)
        return otherwise;
    if (const auto it = choices.find(*word); it != choices.end())
        return it->second;
    std::string all;
    for (const auto& [one, value] : choices)
        all += (all.empty() ? "" : ", ") + one;
    throw std::invalid_argument(name + " is to be one of: " + all + '.');
}

/// Whether some thing of the scene has this name, whichever its version.
bool named(const Scene& scene, const std::string& name)
{
    return std::ranges::find(scene.objects(), name, &Object::name) != scene.objects().end();
}

[[noreturn]] void refuseAbsent(const std::vector<std::string>& absent)
{
    throw std::invalid_argument("Not in the scene: " + listed(absent) + ". The tool scene tells the names.");
}

/// Hides the walls and the ceiling the camera has to look through: what is flat, large, and between it and the middle of the scene.
void hideWallsBefore(View& view)
{
    const auto  sides  = [](const Vec3& v) { return std::array<float, 3>{v.x, v.y, v.z}; };
    const Box   all    = view.scene.box();
    const auto  camera = sides(view.shot.camera.at), centre = sides(middle(all)), from = sides(all.low), to = sides(all.high);
    for (const Object& o : view.scene.objects()) {
        const auto low = sides(o.box.low), high = sides(o.box.high);
        for (std::size_t k = 0; k < 3; ++k) {
            const auto large = [&](std::size_t other) { return high[other] - low[other] > k_wallsShare * (to[other] - from[other]); };
            if (high[k] - low[k] < k_wall && large((k + 1) % 3) && large((k + 2) % 3) && (camera[k] < low[k] ? centre[k] > high[k] : camera[k] > high[k] && centre[k] < low[k]))
                view.shot.hidden.push_back(o.name);
        }
    }
}

/// Puts the camera outside the scene, all of it in the picture, looking the way it looks now.
void standBack(View& view)
{
    const Box   box    = view.scene.box();
    Camera&     camera = view.shot.camera;
    const float half   = std::tan(std::min(camera.width, k_mostStoodBack) / 2 * std::numbers::pi_v<float> / 180); // of the longer side, a metre away
    const float across = view.aspect() >= 1 ? half : half * view.aspect(), down = view.aspect() >= 1 ? half / view.aspect() : half;
    camera.at          = {};
    const auto  dot    = [](const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; };
    const Vec3  right  = slid(camera, 1, 0).at, up = slid(camera, 0, 1).at;
    const Vec3  ahead{up.y * right.z - up.z * right.y, up.z * right.x - up.x * right.z, up.x * right.y - up.y * right.x};
    const Vec3  centre = middle(box);
    float       away   = 0;
    for (int corner = 0; corner < 8; ++corner) {
        const Vec3 p{(corner & 1 ? box.high.x : box.low.x) - centre.x, (corner & 2 ? box.high.y : box.low.y) - centre.y, (corner & 4 ? box.high.z : box.low.z) - centre.z};
        away = std::max({away, std::abs(dot(p, right)) / across - dot(p, ahead), std::abs(dot(p, up)) / down - dot(p, ahead)});
    }
    away *= k_airRound;
    camera.at = {centre.x - ahead.x * away, centre.y - ahead.y * away, centre.z - ahead.z * away};
}

/// The thing called \p name, its version with it, or the end of the scene's things.
auto withVersion(const Scene& scene, const std::string& name)
{
    return std::ranges::find_if(scene.objects(), [&](const Object& o) { return name == wholeName(o); });
}

/// The things \p shot shows, wherever its camera is: none is left out for being round it.
std::vector<std::size_t> shownFromAnywhere(const Scene& scene, Shot shot)
{
    shot.camera.at.z = scene.box().high.z + 1; // over it all, and so in nothing
    return drawnObjects(scene, shot);
}

/// Puts the versions to show into \p shot. \return The names the scene does not have.
std::vector<std::string> show(Arguments& given, const Scene& scene, Shot& shot)
{
    std::vector<std::string> absent;
    for (const std::string& name : given.list("show")) {
        const auto it = withVersion(scene, name);
        if (it == scene.objects().end())
            absent.push_back(json(name).dump());
        else
            shot.versions.push_back({it->name, it->version});
    }
    return absent;
}

View viewOf(Arguments& given, const Scene& scene, Size size)
{
    View                     view{scene, {}, size.width, size.height};
    const auto&              things = view.scene.objects();
    std::vector<std::string> absent = show(given, scene, view.shot);
    auto                     subject = given.words("subject");
    if (subject && !named(scene, *subject))
        if (const auto it = withVersion(scene, *subject); it != things.end()) { // told with its version: that one is shown
            view.shot.versions.push_back({it->name, it->version});
            subject = it->name;
        }
    const auto shown = shownFromAnywhere(scene, view.shot);
    for (const std::string& name : given.list("hide")) {
        const auto called = [&](const Object& o) { return isCalled(o, name); };
        if (std::ranges::none_of(things, called))
            absent.push_back(json(name).dump());
        else if (const auto it = std::ranges::find_if(shown, [&](std::size_t i) { return called(things[i]); }); it != shown.end())
            view.shot.hidden.push_back(things[*it].name); // a version that is not shown needs no hiding, and the one that is, stays
    }
    if (subject && !named(scene, *subject))
        absent.push_back(json(*subject).dump());
    if (!absent.empty())
        refuseAbsent(absent);

    // From where: a place of one's own, or one of the starting shots.
    const auto from = given.numbers("from", 3, -k_farthest, k_farthest);
    if (from && given.has("start"))
        throw std::invalid_argument("Give start or from, not both: each says where the camera stands.");
    const Start start = choice<Start>(given, "start", {{"whole", Start::Whole}, {"eye", Start::EyeLevel}, {"low", Start::Low}, {"above", Start::Above}, {"close", Start::Close}},
                                      subject ? Start::EyeLevel : Start::Whole);
    Camera& camera = view.shot.camera;
    if (from)
        camera.at = {(*from)[0], (*from)[1], (*from)[2]};
    const auto to = given.numbers("to", 3, -k_farthest, k_farthest);
    const auto yaw = given.number("yaw", -k_mostAngle, k_mostAngle), pitch = given.number("pitch", -k_steepest, k_steepest);
    if (to && (yaw || pitch))
        throw std::invalid_argument("Give to, or yaw and pitch, not both: each says which way the camera looks.");
    const auto angle = given.number("angle", 1, k_mostAngle);
    if (from) {
        camera.yaw   = yaw.value_or(camera.yaw);
        camera.pitch = pitch.value_or(camera.pitch);
    } else if (start == Start::Whole && (yaw || pitch)) {
        camera.yaw   = yaw.value_or(0);
        camera.pitch = pitch.value_or(0);
        camera.width = angle.value_or(camera.width);
        standBack(view);
        hideWallsBefore(view);
    } else {
        view.shot = startingShot(view.scene, start, view.aspect(), view.shot, subject.value_or(""));
        if (yaw || pitch) // the same thing from another side: round what is in the middle of the picture
            if (const auto seen = seenAt(view.scene, view.shot, view.aspect(), 0.5f, 0.5f)) {
                camera = orbited(camera, seen->point, yaw.value_or(camera.yaw) - camera.yaw, pitch.value_or(camera.pitch) - camera.pitch);
                hideWallsBefore(view);
            }
    }
    if (to) {
        const Vec3 point{(*to)[0], (*to)[1], (*to)[2]};
        if (std::hypot(point.x - camera.at.x, point.y - camera.at.y, point.z - camera.at.z) < k_sameSpot)
            throw std::invalid_argument("to is where the camera stands: it is to be another point.");
        camera = aimed(camera, point);
    } else if (from && subject && !yaw && !pitch) {
        const auto drawn = drawnObjects(view.scene, view.shot);
        const auto seen  = std::ranges::find_if(drawn, [&](std::size_t i) { return things[i].name == *subject; });
        if (seen == drawn.end())
            throw std::invalid_argument("The camera cannot be turned to the subject: it is hidden, or the camera stands in it.");
        camera = aimed(camera, middle(things[*seen].box));
    }
    camera.roll          = given.number("roll", -k_mostAngle, k_mostAngle).value_or(camera.roll);
    camera.width         = angle.value_or(camera.width);
    camera.lens          = choice<Lens>(given, "lens", {{"straight", Lens::Straight}, {"panorama", Lens::Panorama}, {"fisheye", Lens::Fisheye}}, camera.lens);
    camera.keepVerticals = given.yes("upright");
    return view;
}

/// How much of a picture a thing takes and where, in pixels.
struct Share {
    std::size_t pixels = 0;
    int         left = 0, right = 0, top = 0, bottom = 0;
};

/// Counts the subjects of \p drawing, named \p names, into \p shares.
void count(const Drawing& drawing, std::span<const std::string> names, std::map<std::string, Share>& shares)
{
    std::size_t at = 0;
    for (int y = 0; y < drawing.height; ++y)
        for (int x = 0; x < drawing.width; ++x, ++at) {
            if (drawing.seen[at] == 0)
                continue;
            Share& s = shares[names[drawing.seen[at] - 1u]];
            if (s.pixels++ == 0)
                s = {1, x, x + 1, y, y + 1};
            s.left   = std::min(s.left, x);
            s.right  = std::max(s.right, x + 1);
            s.bottom = y + 1;
        }
}

/// What is seen in the picture and what is not, in words.
std::string seenIn(const View& view, const std::vector<std::size_t>& drawn, const std::map<std::string, Share>& shares)
{
    const auto&              things = view.scene.objects();
    std::vector<std::size_t> in;
    std::vector<std::string> unseen, left;
    for (std::size_t i = 0; i < things.size(); ++i) {
        if (std::ranges::find(drawn, i) == drawn.end())
            left.push_back(quoted(things[i]));
        else if (shares.contains(things[i].name))
            in.push_back(i);
        else
            unseen.push_back(quoted(things[i]));
    }
    std::ranges::stable_sort(in, std::ranges::greater{}, [&](std::size_t i) { return shares.at(things[i].name).pixels; });

    std::string out = in.empty() ? "Nothing is seen.\n" : "Seen, with its share of the picture, and from where to where across and down it (0 to 1, from the upper left):\n";
    for (std::size_t n = 0; n < in.size() && n < k_mostThings; ++n) {
        const Share& s      = shares.at(things[in[n]].name);
        const double pixels = static_cast<double>(view.width) * view.height;
        const double share  = 100 * static_cast<double>(s.pixels) / pixels;
        out += std::format("  {} {} %, across {} to {}, down {} to {}\n", quoted(things[in[n]]), share < 0.01 ? "under 0.01" : number(share),
                           number(double(s.left) / view.width), number(double(s.right) / view.width), number(double(s.top) / view.height),
                           number(double(s.bottom) / view.height));
    }
    if (in.size() > k_mostThings)
        out += std::format("  and {} more\n", in.size() - k_mostThings);
    if (!unseen.empty())
        out += "Not seen, being outside the picture, behind something or tiny: " + listed(unseen) + ".\n";
    if (!left.empty())
        out += "Left out, being hidden, a version not shown, or round the camera: " + listed(left) + ".\n";
    return out;
}

std::string cameraIn(const Camera& c)
{
    const char* lens = c.lens == Lens::Straight ? "straight" : c.lens == Lens::Panorama ? "panorama" : "fisheye";
    return std::format("Camera: from {}, yaw {}, pitch {}, roll {}, angle {}, lens {}{}.\n", place(c.at), number(c.yaw), number(c.pitch), number(c.roll), number(c.width), lens,
                       c.keepVerticals ? ", upright" : "");
}

json tellScene(const json& arguments)
{
    Arguments   given(arguments);
    const Scene scene = sceneOf(given);
    given.nothingElse();
    const auto& things = scene.objects();
    std::string out    = std::format("{} things, {} triangles, from {} to {}, in metres, z up.\n", things.size(), scene.triangleCount(), place(scene.box().low), place(scene.box().high));
    for (std::size_t i = 0; i < things.size() && i < k_mostThings; ++i) {
        const auto& [low, high] = things[i].box;
        out += std::format("  {} {} x {} x {}, from {} to {}\n", quoted(things[i]), number(high.x - low.x), number(high.y - low.y), number(high.z - low.z), place(low), place(high));
    }
    if (things.size() > k_mostThings)
        out += std::format("  and {} more\n", things.size() - k_mostThings);
    return json::array({text(out)});
}

/// A view drawn: its picture, and what is in it.
struct Seeing {
    View                         view;
    std::vector<std::size_t>     drawn; //!< Places in Scene::objects().
    std::map<std::string, Share> shares;
    std::string                  rgb;
};

/// \param coloured Names of the things that are filled, each with the paint of its place.
Seeing see(View view, std::optional<float> grid, const std::vector<std::string>& coloured)
{
    DrawOptions how{.width = view.width, .height = view.height, .shade = false, .grid = grid.has_value()};
    how.occlusion = true; // and no shade: a room is dark all over unless told which of its things shine
    how.gridEvery = grid.value_or(how.gridEvery);

    Seeing out{std::move(view), {}, {}, {}};
    out.drawn = drawnObjects(out.view.scene, out.view.shot);
    const auto&              things = out.view.scene.objects();
    std::vector<std::string> names; // the coloured first, so that their places are those of their fills
    std::vector<Colour>      fills;
    for (std::size_t n = 0; n < coloured.size(); ++n)
        if (const auto it = std::ranges::find_if(out.drawn, [&](std::size_t i) { return isCalled(things[i], coloured[n]); }); it != out.drawn.end()) {
            names.push_back(things[*it].name);
            fills.push_back(k_paints[n].colour);
        }
    for (const std::size_t i : out.drawn)
        if (std::ranges::count(std::span(names).first(fills.size()), things[i].name) == 0)
            names.push_back(things[i].name);

    // The picture tells the first things apart itself; for those past what it can, it is drawn again, roughly.
    for (std::size_t at = 0; at == 0 || at < names.size(); at += k_mostSubjects) {
        const auto some = std::span(names).subspan(at, std::min(k_mostSubjects, names.size() - at));
        how.subjects    = {some.begin(), some.end()};
        if (at > 0) {
            how.fineness = 1;
            how.occlusion = how.grid = false;
        }
        const Drawing drawing = draw(out.view.scene, out.view.shot, how).value();
        if (at == 0)
            out.rgb = viewer::coloured(drawing, fills);
        if (!some.empty())
            count(drawing, some, out.shares);
    }
    return out;
}

/// What is seen in the views of a sheet: for each in short, and what is in none of them.
std::string seenOn(const std::vector<Seeing>& sheet, int columns)
{
    const auto& things = sheet.front().view.scene.objects();
    std::string out;
    for (std::size_t n = 0; n < sheet.size(); ++n) {
        const auto& [view, drawn, shares, rgb] = sheet[n];
        out += std::format("View {}, row {} column {}. ", n + 1, n / static_cast<std::size_t>(columns) + 1, n % static_cast<std::size_t>(columns) + 1) + cameraIn(view.shot.camera);
        std::vector<std::size_t> in;
        std::ranges::copy_if(drawn, std::back_inserter(in), [&](std::size_t i) { return shares.contains(things[i].name); });
        std::ranges::stable_sort(in, std::ranges::greater{}, [&](std::size_t i) { return shares.at(things[i].name).pixels; });
        std::vector<std::string> names;
        for (const std::size_t i : in)
            names.push_back(quoted(things[i]));
        out += names.empty() ? "  Nothing is seen.\n" : "  Seen, the largest first: " + listed(names) + ".\n";
    }
    std::vector<std::string> unseen, left;
    for (std::size_t i = 0; i < things.size(); ++i) {
        const auto isDrawn = [&](const Seeing& s) { return std::ranges::find(s.drawn, i) != s.drawn.end(); };
        if (std::ranges::none_of(sheet, isDrawn))
            left.push_back(quoted(things[i]));
        else if (std::ranges::none_of(sheet, [&](const Seeing& s) { return isDrawn(s) && s.shares.contains(things[i].name); }))
            unseen.push_back(quoted(things[i]));
    }
    if (!unseen.empty())
        out += "Seen in none of them: " + listed(unseen) + ".\n";
    if (!left.empty())
        out += "Left out of them all, being hidden, a version not shown, or round the camera: " + listed(left) + ".\n";
    return out;
}

json look(const json& arguments)
{
    Arguments   given(arguments);
    const Scene scene    = sceneOf(given);
    const auto  coloured = given.list("colour");
    if (coloured.size() > k_paints.size())
        throw std::invalid_argument(std::format("colour takes up to {} names: more colours could not be told apart.", k_paints.size()));
    std::vector<std::string> absent;
    for (std::size_t i = 0; i < coloured.size(); ++i) {
        const auto called = [&](const Object& o) { return isCalled(o, coloured[i]); };
        if (std::ranges::none_of(scene.objects(), called))
            absent.push_back(json(coloured[i]).dump());
        for (const std::string& before : std::span(coloured).first(i))
            if (std::ranges::any_of(scene.objects(), [&](const Object& o) { return called(o) && isCalled(o, before); }))
                throw std::invalid_argument("colour names " + json(coloured[i]).dump() + " twice: one thing takes one colour.");
    }
    if (!absent.empty())
        refuseAbsent(absent);

    // Each view of a sheet is what the call says, with what the view says in its place.
    std::vector<json> views;
    int               columns = 1;
    if (const auto told = given.objects("views", k_mostViews); !told.empty()) {
        while (columns * columns < static_cast<int>(told.size()))
            ++columns;
        for (const json& one : told) {
            for (const char* whole : {"file", "size", "colour", "views"})
                if (one.contains(whole))
                    throw std::invalid_argument(std::string(whole) + " is the same for all views: give it beside views, not in one.");
            json view = arguments;
            view.erase("views");
            // Where from and which way are each said in one of two ways: the view's own puts the other away.
            const std::array<std::pair<const char*, const char*>, 6> instead{{{"from", "start"}, {"start", "from"}, {"to", "yaw"}, {"to", "pitch"}, {"yaw", "to"}, {"pitch", "to"}}};
            for (const auto& [said, other] : instead)
                if (one.contains(said))
                    view.erase(other);
            view.update(one);
            views.push_back(std::move(view));
        }
    } else
        views.push_back(arguments);
    const int  rows  = (static_cast<int>(views.size()) + columns - 1) / columns;
    const Size whole = sizeOf(given, columns == 1 ? Size{k_width, k_height} : Size{k_sheetWidth, k_sheetHeight});
    const Size size{(whole.width - (columns - 1) * k_between) / columns, (whole.height - (rows - 1) * k_between) / rows};

    std::vector<Seeing>      sheet;
    std::vector<std::string> pictures;
    for (const json& view : views) {
        Arguments of(view);
        for (const char* read : {"file", "size", "colour", "views"})
            static_cast<void>(of.has(read));
        View       one  = viewOf(of, scene, size);
        const auto grid = of.number("grid", k_leastSquare, k_mostSquare);
        of.nothingElse();
        sheet.push_back(see(std::move(one), grid, coloured));
        pictures.push_back(std::move(sheet.back().rgb));
    }
    int         width = size.width, height = size.height;
    const std::string rgb = sheetOf(pictures, columns, width, height);

    std::string words;
    if (given.has("views"))
        words = std::format("Each view is {} by {} pixels.\n", size.width, size.height) + seenOn(sheet, columns);
    else
        words = cameraIn(sheet.front().view.shot.camera) + seenIn(sheet.front().view, sheet.front().drawn, sheet.front().shares);
    for (std::size_t i = 0; i < coloured.size(); ++i)
        words += (i ? ", " : "Coloured: ") + json(coloured[i]).dump() + ' ' + k_paints[i].name + (i + 1 == coloured.size() ? ".\n" : "");
    return json::array({{{"type", "image"}, {"data", base64Of(pngOf(width, height, rgb))}, {"mimeType", "image/png"}}, text(words)});
}

/// To a tenth of a millimetre.
std::string millimetres(double metres)
{
    return std::format("{} mm", std::round(metres * k_millimetres * 10) / 10);
}

/// \p lines under \p title; past the most, how many more there are.
std::string told(const std::string& title, const std::vector<std::string>& lines)
{
    std::string out = title + '\n';
    for (std::size_t i = 0; i < lines.size() && i < k_mostThings; ++i)
        out += "  " + lines[i] + '\n';
    return lines.size() > k_mostThings ? out + std::format("  and {} more\n", lines.size() - k_mostThings) : out;
}

/// Two things in each other: how far and which way one has to go to come free, the smaller, or the one that is lifted and not sunk.
std::string wayOut(const std::vector<Object>& things, const Checked::Through& through)
{
    const auto  size    = [](const Object& o) { return std::hypot(o.box.high.x - o.box.low.x, o.box.high.y - o.box.low.y, o.box.high.z - o.box.low.z); };
    const bool  first   = through.move.z > 0 || (!(through.move.z < 0) && size(things[through.first]) < size(things[through.second]));
    const float sign    = first ? 1.f : -1.f, x = through.move.x * sign, y = through.move.y * sign, z = through.move.z * sign; // along one axis: the other two are nothing
    const float far     = std::max({std::abs(x), std::abs(y), std::abs(z)});
    const char* towards = z > 0 ? "up" : x > 0 ? "towards +x" : x < 0 ? "towards -x" : y > 0 ? "towards +y" : "towards -y";
    return std::format("{} has to move {} ({}) to come free of {}, at {}", quoted(things[first ? through.first : through.second]), millimetres(far), towards,
                       quoted(things[first ? through.second : through.first]), place(through.at));
}

json tellCheck(const json& arguments)
{
    Arguments                      given(arguments);
    const Scene                    scene = sceneOf(given);
    Shot                           shot;
    const std::vector<std::string> absent = show(given, scene, shot);
    const CheckOptions             how{.least = given.number("least", k_leastMove, k_mostMove).value_or(CheckOptions{}.least)};
    given.nothingElse();
    if (!absent.empty())
        refuseAbsent(absent);

    const auto&              things = scene.objects();
    const auto               there  = shownFromAnywhere(scene, shot);
    const Checked            found  = check(scene, there, how).value();
    std::vector<std::string> through, hanging, unsure, others;
    for (const Checked::Through& one : found.through)
        through.push_back(wayOut(things, one));
    for (const auto& [object, nearest, distance] : found.hanging)
        hanging.push_back(quoted(things[object]) + (nearest ? std::format(", {} from {}", millimetres(distance), quoted(things[*nearest])) : ""));
    for (const auto& [first, second] : found.unsure)
        unsure.push_back(std::format("{} and {}", quoted(things[first]), quoted(things[second])));
    for (std::size_t i = 0; i < things.size(); ++i)
        if (std::ranges::find(there, i) == there.end())
            others.push_back(quoted(things[i]));

    std::string out = std::format("{} things checked.\n", there.size());
    out += through.empty() ? std::format("None goes through another by more than {}.\n", millimetres(how.least)) : told("Go through each other, with the shortest way for one to come free:", through);
    out += hanging.empty() ? "None hangs in the air.\n" : told("Hang in the air, joined to nothing that stands, with the nearest thing:", hanging);
    if (!unsure.empty())
        out += told("Meet, but how deep cannot be told, as both have holes in their surface:", unsure);
    if (!others.empty())
        out += "Not checked, another version being there; give them in show: " + listed(others) + ".\n";
    return json::array({text(out)});
}

json tellAt(const json& arguments)
{
    Arguments   given(arguments);
    const Scene scene = sceneOf(given);
    const View  view  = viewOf(given, scene, sizeOf(given, {k_width, k_height}));
    const auto  points = given.rows("points", k_mostPoints, 2, 0, 1);
    for (const char* ofThePicture : {"grid", "colour"}) // they change nothing here
        static_cast<void>(given.has(ofThePicture));
    given.nothingElse();
    std::string out;
    for (const auto& p : points) {
        const auto seen = seenAt(view.scene, view.shot, view.aspect(), p[0], p[1]);
        out += std::format("({}, {}): ", p[0], p[1])
             + (seen ? std::format("{} at {}, {} m from the camera\n", quoted(view.scene.objects()[seen->object]), place(seen->point), number(seen->distance)) : "nothing\n");
    }
    return json::array({text(out)});
}

/// The schema of the arguments that say what is looked at and from where, with \p more of a tool's own.
json viewSchema(const json& more, const json& required)
{
    const auto numbers = [](int count, const char* what) { return json{{"type", "array"}, {"items", {{"type", "number"}}}, {"minItems", count}, {"maxItems", count}, {"description", what}}; };
    const auto names   = [](const char* what) { return json{{"type", "array"}, {"items", {{"type", "string"}}}, {"description", what}}; };
    const auto one     = [](const char* type, const char* what) { return json{{"type", type}, {"description", what}}; };
    json       properties{
        {"file", one("string", "The whole path of a GLB file.")},
        {"start", {{"type", "string"}, {"enum", {"whole", "eye", "low", "above", "close"}},
                         {"description", "Where the camera is put: whole, outside the scene with the wall in front hidden, a doll's house; the others near the subject: eye, as somebody standing by; low, from near the floor; "
                                         "above, over a head; close, its face. With yaw or pitch, the same from the side from which it looks that way, walls and ceiling in the way hidden: whole with yaw 45 and pitch -30 is over a corner. Not given: eye with a subject, else whole."}}},
        {"subject", one("string", "The thing start is about, or, with from, the thing looked at. Told as \"door@open\", that version is shown. Not given: a person if there is one, else the middle.")},
        {"from", numbers(3, "In place of start: where the camera stands, x y z in metres. Eyes are at z 1.6.")},
        {"to", numbers(3, "The point the camera looks at, x y z. In place of yaw and pitch.")},
        {"yaw", one("number", "0 looks along y, 90 along x.")},
        {"pitch", one("number", "Above level is more, -88 to 88.")},
        {"roll", one("number", "The picture leans to the left as it grows.")},
        {"angle", one("number", "Degrees taken in along the picture's longer side; 60 as a rule.")},
        {"lens", {{"type", "string"}, {"enum", {"straight", "panorama", "fisheye"}}, {"description", "straight as a rule; the others take in 100 degrees and more."}}},
        {"upright", one("boolean", "Walls stay upright though the camera looks up or down.")},
        {"show", names("Versions to show, as \"door@open\". Of a thing with versions, one is shown: the first, unless said here.")},
        {"hide", names("Things to leave out: a wall in the way. \"door\" is the door in any version, \"door@open\" only the open one.")},
        {"size", numbers(2, "Width and height of the picture, or of the whole sheet, in pixels, 64 to 2000; [1200, 900] as a rule, [1600, 1200] of a sheet.")},
        {"grid", one("number", "Draws a grid on flat surfaces, so many metres to a square: 0.5 to judge sizes in a room.")},
        {"colour", names("Up to 12 things to fill with a colour each, named as in hide; the answer tells which has which. For telling small or crowded things apart.")}};
    properties.update(more);
    return {{"type", "object"}, {"properties", properties}, {"required", required}, {"additionalProperties", false}};
}

} // namespace

std::vector<Tool> sceneTools()
{
    const json points{{"type", "array"}, {"items", {{"type", "array"}, {"items", {{"type", "number"}}}, {"minItems", 2}, {"maxItems", 2}}}, {"minItems", 1}, {"maxItems", k_mostPoints},
                      {"description", "Places in the picture, each [across, down], from [0, 0] at the upper left to [1, 1]."}};
    json ofAView = json::object(); // what each is, is told once, beside views
    for (const char* name : {"start", "subject", "from", "to", "yaw", "pitch", "roll", "angle", "lens", "upright", "show", "hide", "grid"})
        ofAView[name] = json::object();
    const json views{{"type", "array"}, {"items", {{"type", "object"}, {"properties", ofAView}, {"additionalProperties", false}}}, {"minItems", 1}, {"maxItems", k_mostViews},
                     {"description", "Several pictures on one sheet, row by row. What a view does not say is as said "
                                     "beside views: [{\"yaw\": 45, \"pitch\": -30}, {\"yaw\": 225, \"pitch\": -30}, {\"from\": [1, 1, 1.6], \"subject\": \"table\"}]."}};
    return {
        {"scene", "What is in a scene",
         "Tells what is in a GLB file: each thing at the top of the scene with its size and where it stands. Things named door@shut and door@open are versions of one door, of which a picture shows one.",
         {{"type", "object"}, {"properties", {{"file", {{"type", "string"}, {"description", "The whole path of a GLB file."}}}}}, {"required", json::array({"file"})}, {"additionalProperties", false}}, tellScene},
        {"check", "Check a scene for mistakes",
         "Tells which things go through each other, how far one has to move to come free and where they meet, and which hang in the air. It is counted from the shapes, so it finds what is easily missed in a picture. It tells what is so, and you judge: "
         "a lamp may hang, a person sinks into a seat, a window sits in its wall. Look at each place it tells before calling it a mistake: look with to at that point.",
         {{"type", "object"},
          {"properties",
           {{"file", {{"type", "string"}, {"description", "The whole path of a GLB file."}}},
            {"show", {{"type", "array"}, {"items", {{"type", "string"}}}, {"description", "Versions to check, as \"door@open\". Of a thing with versions the first is checked, unless said here."}}},
            {"least", {{"type", "number"}, {"description", "Metres; what comes free by moving less only touches. 0.01 as a rule."}}}}},
          {"required", json::array({"file"})},
          {"additionalProperties", false}},
         tellCheck},
        {"look", "Look at a scene",
         "Draws a scene as lines, with grey where things are close together, and tells what is seen in the picture, what is not, and where the camera stood. Everything but file may be left out. To move the camera a little, give "
         "from, yaw and pitch again with other numbers. To review a scene, ask for several views on one sheet: one side hides what another shows.",
         viewSchema({{"views", views}}, json::array({"file"})), look},
        {"at", "What is at a place in the picture",
         "Tells what thing is at places of a picture, where in the scene that is, and how far. Give the arguments look was given, and the points; of a sheet, those of the one view with its size.",
         viewSchema({{"points", points}}, json::array({"file", "points"})), tellAt},
    };
}

} // namespace viewer
