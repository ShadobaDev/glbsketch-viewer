/**
 * \file src/workbench.hpp
 * \brief A scene, the shot of it and the versions of glbsketch that draw it: all of the window but the window.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#ifndef GLBSKETCH_VIEWER_WORKBENCH_HPP
#define GLBSKETCH_VIEWER_WORKBENCH_HPP

#include "drawing_part.hpp"
#include "drawing_thread.hpp"
#include "scene_reader.hpp"
#include "shot_list.hpp"
#include "things.hpp"
#include "version_list.hpp"

#include <glbsketch/drawing.hpp>
#include <glbsketch/scene.hpp>
#include <glbsketch/shot.hpp>

#include <array>
#include <chrono>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace viewer {

/// The sizes a picture can have whatever the window's is, so that times can be compared. The first is the window's.
struct PictureSize {
    const char* name;
    int         width, height;
};
inline constexpr std::array<PictureSize, 6> k_sizes{{{"The window's", 0, 0}, {"1280 x 720", 1280, 720}, {"1600 x 900", 1600, 900}, {"1920 x 1080", 1920, 1080}, {"2560 x 1440", 2560, 1440}, {"3840 x 2160", 3840, 2160}}};

/// A picture in colours, as RGB row by row.
struct ColouredPicture {
    int         width = 0, height = 0;
    std::string rgb;
};

/**
 * \class Workbench
 * \brief Keeps the picture of a shot what the shot is, drawn by each version of glbsketch: coarsely while the shot changes, whole once it stands.
 *
 * The shot and the options are changed in place, and touch() is called then. It knows nothing of a window, and draws and reads beside the thread that calls it.
 */
class Workbench {
public:
    /// \param ready Called on another thread when update() has a picture to take.
    explicit Workbench(std::function<void()> ready);

    /// Takes \p file for what it is: a plug-in is loaded, a scene is shown in place of the last once it is read.
    void open(const std::string& file);

    void update();                 //!< Takes what was read and drawn meanwhile. To be called often.
    void ask();                    //!< Asks for the picture, when it is not asked for yet.
    [[nodiscard]] bool takeNews(); //!< Whether anything changed since the last time, and is to be shown.

    /// \name What changes the picture
    /// \{
    void touch(); //!< The shot is another: it is drawn coarsely for now, as what changed once may change on.
    void start(glbsketch::Start from);
    void setSize(int width, int height); //!< Of the whole picture, in pixels.
    void setPart(Part part);             //!< It is drawn from now on if it was not.
    void setView(View view);
    void choose(std::size_t first, std::size_t second); //!< The versions to be compared.
    void remove(std::size_t version);
    void setAlwaysWhole(bool is); //!< While the shot changes too.
    void measure(int times);      //!< Every version draws the picture so many times, once.
    void chooseSize(std::size_t size) noexcept { m_sizeChosen = size; } //!< Of k_sizes.
    /// \}

    /// \name The shots kept beside the scene
    /// \{
    void keepShot(const std::string& name); //!< In place of another of that name.
    void dropShot(std::size_t at);
    void goTo(const NamedShot& kept);
    [[nodiscard]] const std::vector<NamedShot>& shots() const noexcept { return m_shots; }
    /// \}

    [[nodiscard]] glbsketch::Shot&        shot() noexcept { return m_shot; }
    [[nodiscard]] glbsketch::DrawOptions& options() noexcept { return m_options; } //!< But for the size.

    [[nodiscard]] const std::optional<glbsketch::Scene>& scene() const noexcept { return m_scene; } //!< None until it is read.
    [[nodiscard]] const std::vector<Thing>&              things() const noexcept { return m_things; }
    [[nodiscard]] const SceneReader&                     reader() const noexcept { return m_reader; }
    [[nodiscard]] const VersionList&                     versions() const noexcept { return m_versions; }
    [[nodiscard]] const std::string&                     problem() const noexcept { return m_problem; }

    /// How near the pixel at \p x, \p y is to having a line, by the version shown. \see LibraryScene::gapAt()
    [[nodiscard]] std::optional<Gap> gapAt(int x, int y) const;

    /// What is to be seen, another object whenever it changes; null when nothing is drawn yet.
    [[nodiscard]] const std::shared_ptr<const ColouredPicture>& picture() const noexcept { return m_picture; }
    [[nodiscard]] double      colouredIn() const noexcept { return m_coloured; } //!< Milliseconds.
    [[nodiscard]] Part        part() const noexcept { return m_part; }
    [[nodiscard]] std::size_t sizeChosen() const noexcept { return m_sizeChosen; }
    [[nodiscard]] bool        isMoving() const noexcept { return m_moving; }
    [[nodiscard]] bool        isCoarse() const noexcept { return m_coarse; }
    [[nodiscard]] bool        isMeasuring() const noexcept { return m_measures; }
    [[nodiscard]] bool        isAlwaysWhole() const noexcept { return m_alwaysWhole; }
    [[nodiscard]] std::size_t changes() const noexcept { return m_changes; } //!< How often the shot became another.

private:
    using Clock = std::chrono::steady_clock;

    void openScene(const std::string& file);
    void load(const std::string& plugin);
    void take(glbsketch::Scene scene, const std::vector<SceneReader::Read::ByPlugin>& others);
    void takePicture();
    [[nodiscard]] glbsketch::DrawOptions wholeOptions() const;
    bool colour();
    void writeShots();

    SceneReader            m_reader;
    std::string            m_problem;
    bool                   m_hasNews = false;
    Clock::time_point      m_lookedAtPlugins;

    std::optional<glbsketch::Scene> m_scene;
    std::vector<Thing>              m_things;
    glbsketch::Shot                 m_shot;
    glbsketch::DrawOptions          m_options{.shade = false, .occlusion = true};
    int                             m_width = 0, m_height = 0;
    std::size_t                     m_sizeChosen = 0;
    std::vector<NamedShot>          m_shots;

    VersionList                            m_versions;
    Part                                   m_part = Part::All;
    std::shared_ptr<const ColouredPicture> m_picture;
    double                                 m_coloured = 0;

    bool              m_moving = false, m_toAsk = false, m_alwaysWhole = false;
    Clock::time_point m_touched;
    std::size_t       m_changes = 0;
    double            m_cost;           //!< Milliseconds a pixel took last while moving.
    bool              m_coarse = false; //!< The last picture is.
    int               m_times  = 1;     //!< The next one is drawn so often.
    bool              m_measures = false;
    DrawingThread     m_drawing; //!< The last: it ends before the rest does.
};

} // namespace viewer

#endif // GLBSKETCH_VIEWER_WORKBENCH_HPP
