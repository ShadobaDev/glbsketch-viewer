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

#include <glbsketch/drawing.hpp>
#include <glbsketch/scene.hpp>
#include <glbsketch/shot.hpp>

#include <condition_variable>
#include <functional>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <thread>

namespace viewer {

/**
 * \class DrawingThread
 * \brief Draws what was asked for last, beside the thread that asks.
 *
 * Only the last picture asked for matters: one that waits is replaced by it, and one being drawn is given up, unless it is to be finished.
 */
class DrawingThread {
public:
    struct Job {
        glbsketch::Scene       scene;
        glbsketch::Shot        shot;
        glbsketch::DrawOptions options;
        /// It is drawn to its end though another is asked for: while the camera moves none would ever be seen otherwise.
        bool finished = false;
        bool coarse   = false; //!< Only told back with the picture.
    };
    struct Picture {
        int         width = 0, height = 0;
        bool        coarse = false; //!< \see Job::coarse
        std::string rgb;        //!< \see coloured
        double      drawn = 0;  //!< Milliseconds glbsketch took,
        double      whole = 0;  //!< and with the colouring.
        std::string problem;    //!< Why there is no picture; empty when there is one.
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
