#include "Engine.h"
#include <algorithm>
#include <cmath>

namespace vl
{
namespace
{
constexpr double pi = 3.14159265358979323846;
// Active output has a -0.2 dBFS sample-peak ceiling. Not a true-peak limiter.
constexpr float ceiling = 0.9772372f;
constexpr float historyCeiling = 4.0f;

float bounded(float value, float lo, float hi, float fallback)
{
    return std::clamp(std::isfinite(value) ? value : fallback, lo, hi);
}

float finiteOrZero(float value)
{
    return std::isfinite(value) ? value : 0.0f;
}

// 0 at 0, 1 at 1.
float raisedCosine(double x)
{
    return float(0.5 - 0.5 * std::cos(pi * std::clamp(x, 0.0, 1.0)));
}
}

void Engine::prepare(double sampleRate)
{
    rate = std::clamp(std::isfinite(sampleRate) ? sampleRate : 48000.0, 8000.0, 384000.0);
    // One window is being captured while the previous one is replayed.
    const auto size = std::size_t(std::ceil(rate * (2.0 * maxTimeMs * 0.001 + 0.25))) + 8;
    for (auto& channel : history)
        channel.assign(size, 0.0f);
    smoothing = float(1.0 - std::exp(-1.0 / (rate * 0.02)));
    damping = float(1.0 - std::exp(-2.0 * pi * 4800.0 / rate));
    reset();
}

void Engine::reset()
{
    for (auto& channel : history)
        std::fill(channel.begin(), channel.end(), 0.0f);
    feedbackState = {};
    writeIndex = 0;
    windowPosition = 0;
    window = 8;
    initial = true;
}

void Engine::setSettings(const Settings& s)
{
    time.aim(bounded(s.timeMs, minTimeMs, maxTimeMs, 420.0f));
    feedback.aim(bounded(s.feedback, 0.0f, 0.9f, 0.0f));
    mix.aim(bounded(s.mix, 0.0f, 1.0f, 0.0f));
    gain.aim(std::pow(10.0f, bounded(s.outputDb, -24.0f, 6.0f, 0.0f) / 20.0f));
    bypass.aim(s.bypass ? 1.0f : 0.0f);
    if (initial)
    {
        for (auto* smoother : { &time, &feedback, &mix, &gain, &bypass })
            smoother->snap();
        initial = false;
    }
}

float Engine::read(std::size_t channel, double delay) const noexcept
{
    const auto& buffer = history[channel];
    const auto size = buffer.size();
    delay = std::clamp(delay, 0.0, double(size - 3));
    const auto whole = std::size_t(delay);
    const auto fraction = float(delay - double(whole));
    const auto index = (writeIndex + size - whole) % size;
    const auto older = index == 0 ? size - 1 : index - 1;
    return buffer[index] * (1.0f - fraction) + buffer[older] * fraction;
}

void Engine::process(float* const* channels, int channelCount, int samples)
{
    const int count = std::clamp(channelCount, 0, 2);
    if (channels == nullptr || count == 0 || samples <= 0 || history[0].empty())
        return;

    const auto size = history[0].size();

    for (int i = 0; i < samples; ++i)
    {
        const float timeMs = time.next(smoothing);
        const float feedbackAmount = feedback.next(smoothing);
        const float mixAmount = mix.next(smoothing);
        const float outputGain = gain.next(smoothing);
        const float bypassAmount = bypass.next(smoothing);

        // Whole-sample windows keep each reversed chunk aligned sample for sample.
        // The length is latched at each window start: changing it mid-window
        // would move the fade envelope under the read head and click.
        if (windowPosition == 0 || windowPosition >= window)
        {
            windowPosition = 0;
            window = std::clamp(int(std::lround(double(timeMs) * 0.001 * rate)), 8, int((size - 6) / 2));
        }
        const double phase = double(windowPosition) / double(window);
        const double delay = 2.0 * double(windowPosition) + 1.0;
        const double fade = std::clamp(0.004 * rate / double(window), 1.0 / double(window), 0.2);

        float envelope = 1.0f;
        if (phase < fade)
            envelope = raisedCosine(phase / fade);
        else if (phase > 1.0 - fade)
            envelope = raisedCosine((1.0 - phase) / fade);

        for (int ch = 0; ch < count; ++ch)
        {
            const auto channel = std::size_t(ch);
            const float input = finiteOrZero(channels[ch][i]);
            const float wet = read(channel, delay) * envelope;
            auto& held = feedbackState[channel];
            held += damping * (wet - held);
            history[channel][writeIndex] = std::clamp(input + held * feedbackAmount, -historyCeiling, historyCeiling);

            const float output = std::clamp((input + mixAmount * (wet - input)) * outputGain, -ceiling, ceiling);
            channels[ch][i] = output + (input - output) * bypassAmount;
        }

        writeIndex = (writeIndex + 1) % size;
        if (++windowPosition >= window)
            windowPosition = 0;
    }
}
}
