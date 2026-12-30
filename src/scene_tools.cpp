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

#include <glbsketch/drawing.hpp>
#include <glbsketch/scene.hpp>
#include <glbsketch/shot.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <format>
#include <fstream>
#include <map>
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

/// To the centimetre, with no more digits than it takes.
std::string number(double v)
{
    return std::format("{}", std::round(v * 100) / 100 + 0.0); // + 0: no -0
}

std::string place(const Vec3& p)
{
    return std::format("({}, {}, {})", number(p.x), number(p.y), number(p.z));
}

/// As it is given to show, hide or subject; in quotes, for it may have anything in it.
std::string quoted(const Object& thing)
{
    return json(thing.version.empty() ? thing.name : thing.name + '@' + thing.version).dump(-1, ' ', false, json::error_handler_t::replace);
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

/// What a call looks at: the scene, from where, and how large the picture is.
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

View viewOf(Arguments& given)
{
    View        view{sceneOf(given), {}, k_width, k_height};
    const auto& things = view.scene.objects();
    if (const auto size = given.numbers("size", 2, k_leastSide, k_mostSide)) {
        view.width  = static_cast<int>((*size)[0]);
        view.height = static_cast<int>((*size)[1]);
    }

    std::vector<std::string> absent;
    for (const std::string& name : given.list("show")) {
        const auto it = std::ranges::find_if(things, [&](const Object& o) { return name == (o.version.empty() ? o.name : o.name + '@' + o.version); });
        if (it == things.end())
            absent.push_back(json(name).dump());
        else
            view.shot.versions.push_back({it->name, it->version});
    }
    view.shot.hidden   = given.list("hide");
    const auto subject = given.words("subject");
    for (const std::string& name : view.shot.hidden)
        if (std::ranges::find(things, name, &Object::name) == things.end())
            absent.push_back(json(name).dump());
    if (subject && std::ranges::find(things, *subject, &Object::name) == things.end())
        absent.push_back(json(*subject).dump());
    if (!absent.empty())
        throw std::invalid_argument("Not in the scene: " + listed(absent) + ". The tool scene tells the names; hide and subject take one without its version.");

    // From where: a place of one's own, or one of the starting shots.
    const auto from = given.numbers("from", 3, -k_farthest, k_farthest);
    if (from && given.has("start"))
        throw std::invalid_argument("Give start or from, not both: each says where the camera stands.");
    const Start start = choice<Start>(given, "start", {{"whole", Start::Whole}, {"eye", Start::EyeLevel}, {"low", Start::Low}, {"above", Start::Above}, {"close", Start::Close}},
                                      subject ? Start::EyeLevel : Start::Whole);
    Camera& camera = view.shot.camera;
    if (from)
        camera.at = {(*from)[0], (*from)[1], (*from)[2]};
    else
        view.shot = startingShot(view.scene, start, view.aspect(), view.shot, subject.value_or(""));

    const auto to = given.numbers("to", 3, -k_farthest, k_farthest);
    const auto yaw = given.number("yaw", -k_mostAngle, k_mostAngle), pitch = given.number("pitch", -k_steepest, k_steepest);
    if (to && (yaw || pitch))
        throw std::invalid_argument("Give to, or yaw and pitch, not both: each says which way the camera looks.");
    if (to && camera.at.x == (*to)[0] && camera.at.y == (*to)[1] && camera.at.z == (*to)[2])
        throw std::invalid_argument("to is where the camera stands: it is to be another point.");
    if (to)
        camera = aimed(camera, {(*to)[0], (*to)[1], (*to)[2]});
    else if (from && subject && !yaw && !pitch) {
        const auto drawn = drawnObjects(view.scene, view.shot);
        const auto shown = std::ranges::find_if(drawn, [&](std::size_t i) { return things[i].name == *subject; });
        if (shown == drawn.end())
            throw std::invalid_argument("The camera cannot be turned to the subject: it is hidden, or the camera stands in it.");
        camera = aimed(camera, middle(things[*shown].box));
    }
    camera.yaw           = yaw.value_or(camera.yaw);
    camera.pitch         = pitch.value_or(camera.pitch);
    camera.roll          = given.number("roll", -k_mostAngle, k_mostAngle).value_or(camera.roll);
    camera.width         = given.number("angle", 1, k_mostAngle).value_or(camera.width);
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

json look(const json& arguments)
{
    Arguments   given(arguments);
    const View  view = viewOf(given);
    const auto  grid = given.number("grid", k_leastSquare, k_mostSquare);
    given.nothingElse();
    DrawOptions how{.width = view.width, .height = view.height, .grid = grid.has_value()};
    how.gridEvery = grid.value_or(how.gridEvery);

    // The picture tells the first things apart itself; for those past what it can, it is drawn again, roughly.
    const auto                   drawn = drawnObjects(view.scene, view.shot);
    std::vector<std::string>     names;
    std::map<std::string, Share> shares;
    for (const std::size_t i : drawn)
        names.push_back(view.scene.objects()[i].name);
    std::string png;
    for (std::size_t at = 0; at == 0 || at < names.size(); at += k_mostSubjects) {
        const auto some = std::span(names).subspan(at, std::min(k_mostSubjects, names.size() - at));
        how.subjects    = {some.begin(), some.end()};
        if (at > 0) {
            how.fineness = 1;
            how.shade = how.grid = false;
        }
        const Drawing drawing = draw(view.scene, view.shot, how).value();
        if (at == 0)
            png = pngOf(drawing.width, drawing.height, coloured(drawing));
        if (!some.empty())
            count(drawing, some, shares);
    }
    return json::array({{{"type", "image"}, {"data", base64Of(png)}, {"mimeType", "image/png"}}, text(cameraIn(view.shot.camera) + seenIn(view, drawn, shares))});
}

json tellAt(const json& arguments)
{
    Arguments  given(arguments);
    const View view   = viewOf(given);
    const auto points = given.rows("points", k_mostPoints, 2, 0, 1);
    static_cast<void>(given.number("grid", k_leastSquare, k_mostSquare)); // of the picture asked about; it changes nothing here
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
                         {"description", "Where the camera is put: whole, outside the scene with the wall in front hidden; the others near the subject: eye, as somebody standing by; low, from near the floor; "
                                         "above, over a head; close, its face. Not given: eye with a subject, else whole."}}},
        {"subject", one("string", "The thing start is about, or, with from, the thing looked at. Its name without a version. Not given: a person if there is one, else the middle.")},
        {"from", numbers(3, "In place of start: where the camera stands, x y z in metres. Eyes are at z 1.6.")},
        {"to", numbers(3, "The point the camera looks at, x y z. In place of yaw and pitch.")},
        {"yaw", one("number", "0 looks along y, 90 along x.")},
        {"pitch", one("number", "Above level is more, -88 to 88.")},
        {"roll", one("number", "The picture leans to the left as it grows.")},
        {"angle", one("number", "Degrees taken in along the picture's longer side; 60 as a rule.")},
        {"lens", {{"type", "string"}, {"enum", {"straight", "panorama", "fisheye"}}, {"description", "straight as a rule; the others take in 100 degrees and more."}}},
        {"upright", one("boolean", "Walls stay upright though the camera looks up or down.")},
        {"show", names("Versions to show, as \"door@open\". Of a thing with versions, one is shown: the first, unless said here.")},
        {"hide", names("Things to leave out, whichever their version: a wall in the way.")},
        {"size", numbers(2, "Width and height of the picture in pixels, 64 to 2000; [1200, 900] as a rule.")},
        {"grid", one("number", "Draws a grid on flat surfaces, so many metres to a square: 0.5 to judge sizes in a room.")}};
    properties.update(more);
    return {{"type", "object"}, {"properties", properties}, {"required", required}, {"additionalProperties", false}};
}

} // namespace

std::vector<Tool> sceneTools()
{
    const json points{{"type", "array"}, {"items", {{"type", "array"}, {"items", {{"type", "number"}}}, {"minItems", 2}, {"maxItems", 2}}}, {"minItems", 1}, {"maxItems", k_mostPoints},
                      {"description", "Places in the picture, each [across, down], from [0, 0] at the upper left to [1, 1]."}};
    return {
        {"scene", "What is in a scene",
         "Tells what is in a GLB file: each thing at the top of the scene with its size and where it stands. Things named door@shut and door@open are versions of one door, of which a picture shows one.",
         {{"type", "object"}, {"properties", {{"file", {{"type", "string"}, {"description", "The whole path of a GLB file."}}}}}, {"required", json::array({"file"})}, {"additionalProperties", false}}, tellScene},
        {"look", "Look at a scene",
         "Draws a scene as lines and shadow, and tells what is seen in the picture, what is not, and where the camera stood. Everything but file may be left out. To move the camera a little, give "
         "from, yaw and pitch again with other numbers.",
         viewSchema(json::object(), json::array({"file"})), look},
        {"at", "What is at a place in the picture",
         "Tells what thing is at places of a picture, where in the scene that is, and how far. Give the arguments look was given, and the points.",
         viewSchema({{"points", points}}, json::array({"file", "points"})), tellAt},
    };
}

} // namespace viewer
