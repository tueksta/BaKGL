#pragma once

#include <GL/glew.h>

#include <array>
#include <chrono>
#include <string_view>

namespace Graphics {

// Measures how long each render pass takes on the GPU, using
// GL_TIME_ELAPSED queries. Results arrive a frame or two later, so every
// pass has a small ring of queries and only finished ones are read: the
// game never waits for the GPU. The CPU time spent issuing each pass is
// measured too (that is where culling and fewer GL calls show up).
// Times are smoothed for display.
class GpuTimers
{
public:
    enum Pass { Shadow, Sky, Scene, Post, Picking, Gui, PassCount };
    static constexpr std::array<std::string_view, PassCount> sNames{
        "Shadow map", "Sky", "World", "Post effects", "Picking", "GUI"};

    GpuTimers()
    {
        for (auto& pass : mQueries)
            glGenQueries(sRing, pass.data());
    }

    ~GpuTimers()
    {
        for (auto& pass : mQueries)
            glDeleteQueries(sRing, pass.data());
    }

    GpuTimers(const GpuTimers&) = delete;
    GpuTimers& operator=(const GpuTimers&) = delete;

    void Begin(Pass pass)
    {
        mCpuStart[pass] = Clock::now();
        Collect(pass);
        auto& slot = mNext[pass];
        if (mPending[pass][slot])
            return; // ring full, skip this frame's measurement
        glBeginQuery(GL_TIME_ELAPSED, mQueries[pass][slot]);
        mActive = pass;
    }

    void End(Pass pass)
    {
        const double cpuMs = std::chrono::duration<double, std::milli>(
            Clock::now() - mCpuStart[pass]).count();
        mCpuMs[pass] = mCpuMs[pass] == 0 ? cpuMs : mCpuMs[pass] * 0.9 + cpuMs * 0.1;
        if (mActive != pass)
            return;
        glEndQuery(GL_TIME_ELAPSED);
        mPending[pass][mNext[pass]] = true;
        mNext[pass] = (mNext[pass] + 1) % sRing;
        mActive = PassCount;
    }

    // Smoothed time of a pass in milliseconds
    double GetMs(Pass pass) const { return mMs[pass]; }

    // The pass did not run this frame: show it as taking no time
    void Idle(Pass pass)
    {
        mMs[pass] = 0;
        mCpuMs[pass] = 0;
    }

    // Smoothed CPU time spent issuing a pass, in milliseconds
    double GetCpuMs(Pass pass) const { return mCpuMs[pass]; }

    double GetTotalMs() const
    {
        double total = 0;
        for (unsigned i = 0; i < PassCount; i++)
            total += mMs[i];
        return total;
    }

private:
    void Collect(Pass pass)
    {
        for (unsigned i = 0; i < sRing; i++)
        {
            if (!mPending[pass][i])
                continue;
            GLint available = 0;
            glGetQueryObjectiv(mQueries[pass][i], GL_QUERY_RESULT_AVAILABLE, &available);
            if (!available)
                continue;
            GLuint64 ns = 0;
            glGetQueryObjectui64v(mQueries[pass][i], GL_QUERY_RESULT, &ns);
            mPending[pass][i] = false;
            const double ms = static_cast<double>(ns) / 1e6;
            mMs[pass] = mMs[pass] == 0 ? ms : mMs[pass] * 0.9 + ms * 0.1;
        }
    }

    using Clock = std::chrono::steady_clock;
    static constexpr unsigned sRing = 4;
    std::array<std::array<GLuint, sRing>, PassCount> mQueries{};
    std::array<std::array<bool, sRing>, PassCount> mPending{};
    std::array<unsigned, PassCount> mNext{};
    std::array<double, PassCount> mMs{};
    std::array<double, PassCount> mCpuMs{};
    std::array<Clock::time_point, PassCount> mCpuStart{};
    unsigned mActive{PassCount};
};

}
