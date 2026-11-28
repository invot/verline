#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "core/Engine.h"
#include <array>
#include <atomic>

class VerlineProcessor final : public juce::AudioProcessor
{
public:
    static constexpr int numControls = 4;
    static constexpr int numPresets = 3;
    // Matches the engine's -0.2 dBFS sample-peak ceiling.
    static constexpr float outputCeiling = 0.9772372f;

    VerlineProcessor();
    const juce::String getName() const override { return "verline"; }
    void prepareToPlay(double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 12; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;
    juce::AudioProcessorParameter* getBypassParameter() const override;
    float value(const char*) const;
    void setValue(const char*, float);
    void loadPreset(int);
    static const juce::StringArray& presetNames();
    static std::array<float, numControls> factoryValues(int);

    juce::AudioProcessorValueTreeState parameters;
    std::atomic<float> outputPeak{0};
    std::array<std::atomic<float>, 192> scope{};
    std::atomic<int> scopeWrite{0};

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    vl::Settings settings() const;
    void updateMeters(const juce::AudioBuffer<float>&, int channels);
    vl::Engine engine;
    // Cache pointers once: no parameter-tree lookups on the audio thread.
    std::array<std::atomic<float>*, numControls + 1> raw{};
    int scopeCounter = 0, scopeIndex = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VerlineProcessor)
};
