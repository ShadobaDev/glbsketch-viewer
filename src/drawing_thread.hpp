/**
 * \file src/drawing_thread.hpp
 * \brief Draws pictures one after another, beside the thread that shows them.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#ifndef GLBSKETCH_VIEWER_DRAWING_THREAD_HPP
#define GLBSKETCH_VIEWER_DRAWING_THREAD_HPP

#include "drawing_inside.hpp"
#include "library.hpp"

#include <glbsketch/drawing.hpp>
#include <glbsketch/shot.hpp>

#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

namespace viewer {

/**
 * \class DrawingThread
 * \brief Draws what was asked for last, beside the thread that asks.
 *
 * Several versions of glbsketch draw one after another and in turns, never at once: they would take the processor from each other, and a computer that
 * slows down for a while slows all of them.
 *
 * Only the last picture asked for matters: one that waits is replaced by it, and one being drawn is given up, unless it is to be finished.
 */
class DrawingThread {
public:
    struct Job {
        std::vector<std::shared_ptr<const LibraryScene>> scenes; //!< The same scene in each version of glbsketch that is to draw it.
        glbsketch::Shot                                  shot;
        glbsketch::DrawOptions                           options;
        /// It is drawn to its end though another is asked for: while the camera moves none would ever be seen otherwise.
        bool finished = false;
        bool coarse   = false; //!< Only told back with the picture.
        int  times    = 1;     //!< So often each draws it, to be measured, and each time without shade and without occlusion too.
        bool inside   = false; //!< The pictures of the inside are wanted. They are never made while it is measured.
    };
    /// What one version drew.
    struct Drawn {
        std::shared_ptr<const LibraryScene> scene;
        glbsketch::Drawing                  drawing;
        DrawingInside                       inside;
        std::vector<double>                 took;             //!< Milliseconds of each time it was drawn: glbsketch's work alone.
        std::vector<Stages>                 stages;           //!< Of each time.
        std::vector<double>                 withoutShade;     //!< As took; only when it is measured, and there is shade to leave out.
        std::vector<double>                 withoutOcclusion;
        std::string                         problem; //!< Why there is no drawing; empty when there is one.
    };
    struct Picture {
        std::vector<Drawn> drawn;          //!< In the order of Job::scenes.
        bool               coarse = false; //!< \see Job::coarse
    };

    /// \param ready Called on this thread when take() has something new.
    explicit DrawingThread(std::function<void()> ready);
    ~DrawingThread();
    DrawingThread(const DrawingThread&)            = delete;
    DrawingThread& operator=(const DrawingThread&) = delete;

    void ask(Job job);
    void forget(); //!< Nothing asked for before is given any more.

    /// The last picture, once.
    [[nodiscard]] std::optional<Picture> take();

private:
    void                                        work(const std::stop_token& end);
    [[nodiscard]] static std::optional<Picture> pictureOf(const Job& job, const std::stop_token& stop);

    std::function<void()>       m_ready;
    std::mutex                  m_mutex; //!< Of all below but the thread.
    std::condition_variable_any m_asked;
    std::optional<Job>          m_next;
    std::optional<Picture>      m_picture;
    std::stop_source            m_stop;             //!< Of the one being drawn.
    bool                        m_finished = false; //!< Job::finished of it.
    std::jthread                m_thread;           //!< The last: it uses the others.
};

} // namespace viewer

#endif // GLBSKETCH_VIEWER_DRAWING_THREAD_HPP
