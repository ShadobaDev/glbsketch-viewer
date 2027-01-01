/**
 * \file src/drawing_thread.cpp
 * \brief Draws pictures one after another, beside the thread that shows them.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#include "drawing_thread.hpp"

#include "picture.hpp"

#include <chrono>
#include <exception>
#include <utility>

namespace viewer {

DrawingThread::DrawingThread(std::function<void()> ready) : m_ready(std::move(ready)), m_thread([this](const std::stop_token& end) { work(end); }) {}

DrawingThread::~DrawingThread()
{
    m_thread.request_stop(); // before what is drawn is given up, or another would be begun
    forget();
}

void DrawingThread::ask(Job job)
{
    {
        const std::scoped_lock lock(m_mutex);
        m_next = std::move(job);
        if (!m_finished)
            m_stop.request_stop();
    }
    m_asked.notify_one();
}

void DrawingThread::forget()
{
    const std::scoped_lock lock(m_mutex);
    m_next.reset();
    m_picture.reset();
    m_stop.request_stop();
}

std::optional<DrawingThread::Picture> DrawingThread::take()
{
    const std::scoped_lock lock(m_mutex);
    return std::exchange(m_picture, std::nullopt);
}

void DrawingThread::work(const std::stop_token& end)
{
    for (std::unique_lock lock(m_mutex); m_asked.wait(lock, end, [this] { return m_next.has_value(); }) && !end.stop_requested();) {
        const Job job   = *std::exchange(m_next, std::nullopt);
        m_stop          = {};
        m_finished      = job.finished;
        const auto stop = m_stop.get_token();
        lock.unlock();
        auto picture = pictureOf(job, stop);
        lock.lock();
        if (!picture || stop.stop_requested()) // it may have been asked too late to be given up
            continue;
        m_picture = std::move(picture);
        lock.unlock();
        m_ready();
        lock.lock();
    }
}

std::optional<DrawingThread::Picture> DrawingThread::pictureOf(const Job& job, const std::stop_token& stop)
{
    using Clock       = std::chrono::steady_clock;
    const auto start  = Clock::now();
    const auto passed = [start] { return std::chrono::duration<double, std::milli>(Clock::now() - start).count(); };
    Picture    out;
    out.coarse = job.coarse;
    try {
        const auto drawing = glbsketch::draw(job.scene, job.shot, job.options, stop);
        if (!drawing)
            return std::nullopt;
        out.drawn  = passed();
        out.width  = drawing->width;
        out.height = drawing->height;
        out.rgb    = coloured(*drawing);
        out.whole  = passed();
    } catch (const std::exception& e) { // no memory left, say
        out.problem = e.what();
    }
    return out;
}

} // namespace viewer
