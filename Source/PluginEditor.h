#pragma once
#include "PluginProcessor.h"
#include "ui/Theme.h"
#include <array>
#include <memory>

class VerlineEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VerlineEditor(VerlineProcessor&);
    ~VerlineEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    void timerCallback() override;
    void label(juce::Graphics&, juce::String, juce::Rectangle<int>, float, juce::Colour, bool = false);
    void setup(int index, juce::Colour);
    void loadPreset(int);
    void updatePresetHighlight();
    float scale() const;
    void repaintDesignArea(int x, int y, int w, int h);

    VerlineProcessor& processor;
    vl::ui::Look look;
    juce::Component canvas;
    juce::TextButton bypass{"BYPASS"};
    std::array<juce::TextButton, VerlineProcessor::numPresets> presets;
    std::array<juce::Slider, VerlineProcessor::numControls> knobs;
    std::array<std::unique_ptr<SliderAttachment>, VerlineProcessor::numControls> attachments;
    std::unique_ptr<ButtonAttachment> bypassAttachment;
    juce::TooltipWindow tooltip{this, 700};
    int presetIndex = 1;
    std::array<float, VerlineProcessor::numControls> presetValues {};
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VerlineEditor)
};
