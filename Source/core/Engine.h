#pragma once

#include <array>
#include <cstddef>
#include <vector>

namespace vl
{
constexpr float minTimeMs = 30.0f;
constexpr float maxTimeMs = 2000.0f;

struct Settings
{
    float timeMs = 420.0f;
    float feedback = 0.45f;
    float mix = 0.6f;
    float outputDb = -2.0f;
    bool bypass = false;
};

// A single read head sweeps backwards through a stereo history buffer. Its
// delay grows at twice real time, so it replays the previous window at normal
// speed, reversed. Feedback writes that reversed signal back into the history,
// so each repeat is a reversed copy of the last.
// prepare() allocates; process() does no allocation.
class Engine
{
public:
    void prepare(double sampleRate);
    void reset();
    void setSettings(const Settings& settings);
    void process(float* const* channels, int channelCount, int samples);

private:
    struct Smoothed
    {
        float value = 0.0f, target = 0.0f;

        void aim(float newTarget) noexcept { target = newTarget; }
        void snap() noexcept { value = target; }

        float next(float coefficient) noexcept
        {
            value += (target - value) * coefficient;
            return value;
        }
    };

    float read(std::size_t channel, double delay) const noexcept;

    std::array<std::vector<float>, 2> history;
    std::array<float, 2> feedbackState {};
    std::size_t writeIndex = 0;
    double rate = 48000.0;
    int windowPosition = 0, window = 8;
    Smoothed time, feedback, mix, gain, bypass;
    float smoothing = 0.0f, damping = 0.0f;
    bool initial = true;
};
}
