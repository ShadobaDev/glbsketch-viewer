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
    using Clock = std::chrono::steady_clock;
    Picture out;
    out.coarse = job.coarse;
    for (const auto& scene : job.scenes)
        out.drawn.emplace_back().scene = scene;

    const bool measures      = job.times > 1;
    auto       noShade       = job.options, noOcclusion = job.options;
    noShade.shade            = false;
    noOcclusion.occlusion    = false;
    const auto draw = [&](Drawn& one, const glbsketch::DrawOptions& options, bool pictures, std::vector<double>& took) { // false when it was stopped
        DrawingInside inside;
        const auto    start   = Clock::now();
        auto          drawing = one.scene->draw(job.shot, options, stop, pictures, inside);
        if (!drawing)
            return false;
        took.push_back(std::chrono::duration<double, std::milli>(Clock::now() - start).count());
        if (&took == &one.took) {
            one.drawing = *std::move(drawing);
            one.stages.push_back(inside.stages);
            one.inside = std::move(inside);
        }
        return true;
    };
    const auto each = [&](const auto& work) { // false when it was stopped
        for (Drawn& one : out.drawn) {
            if (!one.problem.empty())
                continue;
            try {
                if (!work(one))
                    return false;
            } catch (const std::exception& e) { // no memory left, say
                one.problem = e.what();
            }
        }
        return true;
    };
    for (int i = 0; i < job.times; ++i) {
        if (!each([&](Drawn& one) { return draw(one, job.options, job.inside && !measures, one.took); }))
            return std::nullopt;
        if (measures && job.options.shade && !each([&](Drawn& one) { return draw(one, noShade, false, one.withoutShade); }))
            return std::nullopt;
        if (measures && job.options.occlusion && !each([&](Drawn& one) { return draw(one, noOcclusion, false, one.withoutOcclusion); }))
            return std::nullopt;
    }
    const auto addPictures = [&](Drawn& one) { return one.scene->draw(job.shot, job.options, stop, true, one.inside).has_value(); };
    if (measures && job.inside && !each(addPictures))
        return std::nullopt;
    return out;
}

} // namespace viewer
