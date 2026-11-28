#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

namespace
{
constexpr const char* ids[] {"time", "feedback", "mix", "output", "bypass"};
}

juce::AudioProcessorValueTreeState::ParameterLayout VerlineProcessor::layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto add = [&](const char* id, const char* name, float lo, float hi, float interval, float start, float skew = 1.0f) {
        l.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{id, 1}, name,
            juce::NormalisableRange<float>(lo, hi, interval, skew), start));
    };
    add("time", "Reverse time", vl::minTimeMs, vl::maxTimeMs, 1, 420, 0.5f);
    add("feedback", "Feedback", 0, 0.9f, 0.001f, 0.45f);
    add("mix", "Dry / wet", 0, 1, 0.001f, 0.6f);
    add("output", "Output", -24, 6, 0.1f, -2);
    l.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"bypass", 1}, "Bypass", false));
    return l;
}

VerlineProcessor::VerlineProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, "VerlineState", layout())
{
    for (size_t i = 0; i < raw.size(); ++i)
        raw[i] = parameters.getRawParameterValue(ids[i]);
}

void VerlineProcessor::prepareToPlay(double sr, int)
{
    engine.prepare(sr);
    engine.setSettings(settings());
    setLatencySamples(0);
    outputPeak = 0;
    scopeCounter = scopeIndex = 0;
    scopeWrite = 0;
    for (auto& x : scope)
        x.store(0);
}

bool VerlineProcessor::isBusesLayoutSupported(const BusesLayout& b) const
{
    auto out = b.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo())
        && out == b.getMainInputChannelSet();
}

vl::Settings VerlineProcessor::settings() const
{
    vl::Settings s;
    s.timeMs = raw[0]->load();
    s.feedback = raw[1]->load();
    s.mix = raw[2]->load();
    s.outputDb = raw[3]->load();
    s.bypass = raw[4]->load() > 0.5f;
    return s;
}

void VerlineProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals denormals;
    midi.clear();
    const int n = buffer.getNumSamples();
    if (n == 0)
        return;
    for (int ch = getTotalNumInputChannels(); ch < buffer.getNumChannels(); ++ch)
        buffer.clear(ch, 0, n);
    const int channels = std::min(2, getTotalNumInputChannels());

    engine.setSettings(settings());
    engine.process(buffer.getArrayOfWritePointers(), channels, n);

    updateMeters(buffer, channels);
}

void VerlineProcessor::updateMeters(const juce::AudioBuffer<float>& buffer, int channels)
{
    const int n = buffer.getNumSamples();
    const double sampleRate = getSampleRate() > 0.0 ? getSampleRate() : 48000.0;
    float out = 0;
    for (int ch = 0; ch < channels; ++ch)
        out = std::max(out, buffer.getMagnitude(ch, 0, n));

    const float decay = float(std::exp(-double(n) / (sampleRate * 0.25)));
    outputPeak.store(std::max(out, outputPeak.load() * decay));

    if (channels > 0)
    {
        const int stride = std::max(1, int(sampleRate / 1800.0));
        for (int i = 0; i < n; ++i)
        {
            if (++scopeCounter >= stride)
            {
                scopeCounter = 0;
                scope[size_t(scopeIndex)].store(buffer.getSample(0, i), std::memory_order_relaxed);
                scopeIndex = (scopeIndex + 1) % int(scope.size());
            }
        }
    }
    scopeWrite.store(scopeIndex, std::memory_order_release);
}

void VerlineProcessor::processBlockBypassed(juce::AudioBuffer<float>& b, juce::MidiBuffer& m)
{
    // Hosts that bypass through this callback get unmodified, zero-latency audio.
    m.clear();
    const int n = b.getNumSamples();
    if (n == 0)
        return;
    for (int ch = getTotalNumInputChannels(); ch < b.getNumChannels(); ++ch)
        b.clear(ch, 0, n);
    // Keep the meter and trace live so they do not freeze on the last processed block.
    updateMeters(b, std::min(2, getTotalNumInputChannels()));
}

juce::AudioProcessorParameter* VerlineProcessor::getBypassParameter() const
{
    return parameters.getParameter("bypass");
}

float VerlineProcessor::value(const char* id) const
{
    return parameters.getRawParameterValue(id)->load();
}

void VerlineProcessor::setValue(const char* id, float v)
{
    if (auto* p = parameters.getParameter(id))
    {
        // A gesture lets hosts record the change as automation and undo it as one step.
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(v));
        p->endChangeGesture();
    }
}

void VerlineProcessor::getStateInformation(juce::MemoryBlock& data)
{
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary(*xml, data);
}

void VerlineProcessor::setStateInformation(const void* data, int bytes)
{
    if (auto xml = getXmlFromBinary(data, bytes); xml && xml->hasTagName(parameters.state.getType()))
        parameters.replaceState(juce::ValueTree::fromXml(*xml));
}

const juce::StringArray& VerlineProcessor::presetNames()
{
    static const juce::StringArray names{"01  SUBTLE", "02  BACKWARDS", "03  INFINITE"};
    return names;
}

std::array<float, VerlineProcessor::numControls> VerlineProcessor::factoryValues(int index)
{
    struct Preset { float time, feedback, mix, output; };
    static const Preset presets[] {
        {180, 0.25f, 0.35f, -1},
        {420, 0.45f, 0.60f, -2},
        {800, 0.85f, 0.80f, -4}
    };
    const auto& p = presets[std::clamp(index, 0, numPresets - 1)];
    return {p.time, p.feedback, p.mix, p.output};
}

void VerlineProcessor::loadPreset(int index)
{
    const int chosen = std::clamp(index, 0, numPresets - 1);
    const auto values = factoryValues(chosen);
    for (int i = 0; i < numControls; ++i)
        setValue(ids[i], values[size_t(i)]);
    parameters.state.setProperty("startingPreset", chosen, nullptr);
}

juce::AudioProcessorEditor* VerlineProcessor::createEditor()
{
    return new VerlineEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VerlineProcessor();
}
