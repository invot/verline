#include "core/Engine.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>
#include <vector>

namespace
{
int failures = 0;
void check(bool ok, const char* name)
{
    std::printf("%s %s\n", ok ? "[ok]" : "[FAIL]", name);
    if (!ok)
        ++failures;
}

struct Rendered { std::vector<float> left, right; };

Rendered render(vl::Settings settings, double sr = 48000, int block = 257, int channels = 2,
                const std::vector<float>* input = nullptr, double seconds = 1.6,
                const std::vector<float>* rightInput = nullptr)
{
    vl::Engine engine;
    engine.prepare(sr);
    engine.setSettings(settings);
    const int total = int(sr * seconds);
    Rendered result;
    result.left.assign(size_t(total), 0.0f);
    result.right.assign(size_t(total), 0.0f);
    const auto blockSize = size_t(block);
    std::vector<float> l(blockSize, 0.0f), r(blockSize, 0.0f);
    float* data[] {l.data(), r.data()};
    for (int offset = 0; offset < total; offset += block)
    {
        const int n = std::min(block, total - offset);
        for (int i = 0; i < n; ++i)
        {
            const size_t index = size_t(offset + i);
            float x;
            if (input != nullptr)
                x = index < input->size() ? (*input)[index] : 0.0f;
            else
                x = 0.3f * std::sin(float(double(index) * 6.283185307179586 * 220.0 / sr));
            l[size_t(i)] = x;
            r[size_t(i)] = rightInput != nullptr && index < rightInput->size() ? (*rightInput)[index] : x;
        }
        engine.process(data, channels, n);
        std::copy(l.begin(), l.begin() + n, result.left.begin() + offset);
        std::copy(r.begin(), r.begin() + n, result.right.begin() + offset);
    }
    return result;
}

double mean(const std::vector<float>& v, int start, int end)
{
    double sum = 0;
    for (int i = start; i < end; ++i)
        sum += v[size_t(i)];
    return sum / double(end - start);
}

float peak(const std::vector<float>& v, int start, int end)
{
    float p = 0;
    for (int i = start; i < end; ++i)
        p = std::max(p, std::abs(v[size_t(i)]));
    return p;
}

float difference(const std::vector<float>& a, const std::vector<float>& b)
{
    double sum = 0;
    const auto n = std::min(a.size(), b.size());
    for (size_t i = 0; i < n; ++i)
        sum += std::abs(a[i] - b[i]);
    return float(sum / double(std::max<size_t>(1, n)));
}
}

int main()
{
    vl::Settings clean;
    clean.mix = 0.0f;
    clean.feedback = 0.0f;
    clean.outputDb = 0.0f;

    // Dry path must be untouched when the echo is fully out of the mix.
    const auto dry = render(clean);
    bool exact = true;
    for (size_t i = 0; i < dry.left.size(); ++i)
        exact = exact && std::abs(dry.left[i] - 0.3f * std::sin(float(double(i) * 6.283185307179586 * 220.0 / 48000.0))) < 1e-6;
    check(exact, "dry path is transparent at zero mix");

    // A step must come back descending: only a reversed read turns it around.
    const double sr = 48000.0;
    const int window = int(0.1 * sr);
    std::vector<float> step(size_t(sr * 1.6), 1.0f);
    std::fill(step.begin(), step.begin() + 7 * window / 2, 0.0f);
    vl::Settings reverse;
    reverse.timeMs = 100.0f;
    reverse.feedback = 0.0f;
    reverse.mix = 1.0f;
    reverse.outputDb = 0.0f;
    const auto reversed = render(reverse, sr, 257, 1, &step);
    const int stepWindow = 4 * window;
    const double early = mean(reversed.left, stepWindow + window / 5, stepWindow + 2 * window / 5);
    const double late = mean(reversed.left, stepWindow + 3 * window / 5, stepWindow + 4 * window / 5);
    check(early > late + 0.5, "wet output runs backwards");

    // Within one window the later transient is heard first.
    std::vector<float> impulses(size_t(sr * 1.6), 0.0f);
    impulses[size_t(0.9 * window)] = 1.0f;
    impulses[size_t(0.1 * window)] = 0.5f;
    const auto flipped = render(reverse, sr, 257, 1, &impulses);
    const float first = peak(flipped.left, window + window / 20, window + window / 4);
    const float second = peak(flipped.left, window + 3 * window / 4, window + 19 * window / 20);
    check(first > 1.5f * second, "later transients are heard before earlier ones");

    // RVRSE defines reversal as an exact whole-buffer std::reverse. Our wet
    // window must match that definition sample for sample in its interior.
    std::vector<float> chunk(size_t(window), 0.0f);
    for (int i = 0; i < window; ++i)
        chunk[size_t(i)] = 0.4f * std::sin(float(i) * 0.031f) + 0.08f * float(i % 11) / 11.0f;
    std::vector<float> captured(size_t(5 * window), 0.0f);
    std::copy(chunk.begin(), chunk.end(), captured.begin() + 3 * window);
    const auto wetChunk = render(reverse, sr, 257, 1, &captured);
    const int edge = window / 20;
    bool exactReversal = true;
    for (int i = edge; i < window - edge; ++i)
        exactReversal = exactReversal
            && std::abs(wetChunk.left[size_t(4 * window + i)] - chunk[size_t(window - 1 - i)]) < 1e-5f;
    check(exactReversal, "wet window matches a plain reversed capture sample for sample");

    // RVRSE reverses each channel independently. Ours must too.
    std::vector<float> chunkRight(size_t(window), 0.0f);
    for (int i = 0; i < window; ++i)
        chunkRight[size_t(i)] = 0.3f * std::cos(float(i) * 0.021f) - 0.06f * float(i % 5) / 5.0f;
    std::vector<float> capturedRight(size_t(5 * window), 0.0f);
    std::copy(chunkRight.begin(), chunkRight.end(), capturedRight.begin() + 3 * window);
    const auto wetStereo = render(reverse, sr, 257, 2, &captured, 1.6, &capturedRight);
    bool independent = true;
    for (int i = edge; i < window - edge; ++i)
    {
        independent = independent
            && std::abs(wetStereo.left[size_t(4 * window + i)] - chunk[size_t(window - 1 - i)]) < 1e-5f
            && std::abs(wetStereo.right[size_t(4 * window + i)] - chunkRight[size_t(window - 1 - i)]) < 1e-5f;
    }
    check(independent, "stereo channels reverse independently");

    // Feedback should keep reversed repeats alive past the first window.
    auto echoed = reverse;
    echoed.feedback = 0.6f;
    const auto fed = render(echoed, sr, 257, 1, &impulses);
    const float tail = peak(fed.left, 3 * window, 4 * window);
    const float dryTail = peak(flipped.left, 3 * window, 4 * window);
    check(tail > 0.01f && tail > 4.0f * dryTail, "feedback produces further reversed repeats");

    // Host block size must not change the result.
    const auto small = render(echoed, sr, 1);
    const auto large = render(echoed, sr, 511);
    check(difference(small.left, large.left) < 1e-7f, "DSP is invariant to host block size");

    // Silence stays silent, even with feedback up.
    auto silentSettings = echoed;
    silentSettings.bypass = false;
    const std::vector<float> silence(size_t(sr), 0.0f);
    const auto silent = render(silentSettings, sr, 257, 1, &silence, 0.8);
    check(peak(silent.left, 0, int(silent.left.size())) == 0.0f, "silence stays silent");

    // Stereo stays coherent.
    const auto stereo = render(echoed, sr, 257, 2, &impulses);
    check(stereo.left == stereo.right, "identical channels stay phase coherent");

    // Extreme settings remain finite and sample-peak bounded at every rate.
    auto extreme = echoed;
    extreme.timeMs = vl::maxTimeMs;
    extreme.feedback = 0.9f;
    extreme.mix = 1.0f;
    extreme.outputDb = 6.0f;
    for (double rate : {22050.0, 44100.0, 48000.0, 96000.0, 192000.0})
    {
        const auto loud = render(extreme, rate, 333);
        bool ok = true;
        for (float x : loud.left)
            ok = ok && std::isfinite(x) && std::abs(x) <= 0.977238f;
        check(ok, "extreme settings stay finite and bounded");
    }

    // Non-finite controls and audio are contained.
    vl::Engine engine;
    engine.prepare(sr);
    auto bad = extreme;
    bad.timeMs = std::numeric_limits<float>::quiet_NaN();
    bad.feedback = std::numeric_limits<float>::infinity();
    bad.outputDb = bad.timeMs;
    engine.setSettings(bad);
    std::array<float, 1024> l {}, r {};
    float* data[] {l.data(), r.data()};
    l[0] = std::numeric_limits<float>::quiet_NaN();
    r[0] = std::numeric_limits<float>::infinity();
    engine.process(data, 2, 1024);
    bool finite = true;
    for (float x : l)
        finite = finite && std::isfinite(x);
    check(finite, "non-finite controls and audio are contained");
    engine.process(data, 0, 0);
    engine.process(data, 2, 0);

    // Time automation moves smoothly and still produces finite audio.
    vl::Engine moving;
    moving.prepare(sr);
    auto settings = echoed;
    moving.setSettings(settings);
    l.fill(0.2f);
    r.fill(0.2f);
    moving.process(data, 2, 1024);
    settings.timeMs = 30.0f;
    moving.setSettings(settings);
    l.fill(0.2f);
    r.fill(0.2f);
    moving.process(data, 2, 1024);
    finite = true;
    for (float x : l)
        finite = finite && std::isfinite(x);
    check(finite, "time automation stays finite");

    // Changing Time mid-window must not click: the window length waits for the
    // next window start, so the fade envelope never jumps under the read head.
    for (auto [from, to] : {std::pair{30.0f, 2000.0f}, std::pair{2000.0f, 30.0f}, std::pair{420.0f, 180.0f}})
    {
        vl::Engine sweeping;
        sweeping.prepare(sr);
        auto change = reverse;
        change.timeMs = from;
        sweeping.setSettings(change);
        std::array<float, 64> block {};
        float* mono[] {block.data()};
        float previous = 0.0f, steadyStep = 0.0f, changeStep = 0.0f;
        const int changeAt = int(4 * sr) + 37 * 64;
        for (int done = 0; done < int(7 * sr); done += 64)
        {
            if (done == changeAt)
            {
                change.timeMs = to;
                sweeping.setSettings(change);
            }
            block.fill(0.5f);
            sweeping.process(mono, 1, 64);
            for (int i = 0; i < 64; ++i)
            {
                const float step = std::abs(block[size_t(i)] - previous);
                previous = block[size_t(i)];
                const int at = done + i;
                if (at > int(2 * sr) && at < changeAt)
                    steadyStep = std::max(steadyStep, step);
                else if (at >= changeAt)
                    changeStep = std::max(changeStep, step);
            }
        }
        check(changeStep < 1.5f * steadyStep, "time changes mid-window do not click");
    }

    // Bypass returns the input, including peaks above 0 dBFS.
    auto bypassed = extreme;
    bypassed.bypass = true;
    const std::vector<float> loudInput(size_t(sr), 1.2f);
    const auto bypass = render(bypassed, sr, 128, 2, &loudInput);
    check(std::abs(bypass.left[100] - 1.2f) < 1e-7f, "bypass passes the input unchanged");

    std::printf("%d DSP failures\n", failures);
    return failures ? 1 : 0;
}
