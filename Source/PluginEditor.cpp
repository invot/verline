#include "PluginEditor.h"
#include "ui/Logo.h"
#include <algorithm>
#include <cmath>

namespace
{
constexpr const char* ids[] {"time", "feedback", "mix", "output"};
const std::array<juce::Colour, VerlineProcessor::numControls> colours{vl::ui::brand, vl::ui::purple, vl::ui::teal, vl::ui::amber};
const char* titles[] {"TIME", "FEEDBACK", "MIX", "OUTPUT"};
const char* descriptions[] {"Length of each reversed piece", "Fold the echo back in", "Dry into reverse", "Final level"};
const char* captions[] {"WINDOW", "REPEATS", "DRY / WET", "TRIM"};
const char* hints[] {
    "How much audio each reversed piece spans. Longer times reach further back.",
    "Feed the reversed echo back into the buffer for more, quieter repeats.",
    "Blend the original signal with the backwards echo.",
    "Final level trim. Active processing has a -0.2 dBFS sample-peak ceiling."
};

constexpr int designWidth = 960, designHeight = 640;
constexpr int cardLeft = 20, cardTop = 286, cardWidth = 215, cardHeight = 236, cardStep = 235;
constexpr int knobLeft = 47, knobTop = 344, knobWidth = 121, knobHeight = 138;
constexpr int presetLeft = 36, presetTop = 566, presetWidth = 118, presetHeight = 30, presetStep = 128;
constexpr int scopeLeft = 20, scopeTop = 130, scopeWidth = 920, scopeHeight = 140;
constexpr int plotLeft = 38, plotTop = 171, plotWidth = 864, plotHeight = 70;
constexpr int plotMiddle = plotTop + plotHeight / 2;
constexpr int footerLeft = 20, footerTop = 538, footerWidth = 920, footerHeight = 70;
constexpr int meterLeft = 726, meterTop = 570, meterWidth = 194, meterAreaLeft = 680;

int cardX(int index) { return cardLeft + index * cardStep; }

juce::String format(const char* id, double v)
{
    const juce::String parameter(id);
    if (parameter == "time")
        return v >= 1000.0 ? juce::String(v / 1000.0, 2) + " s" : juce::String(v, 0) + " ms";
    if (parameter == "feedback" || parameter == "mix")
        return juce::String(int(std::round(v * 100.0))) + "%";
    return juce::String(v, 1) + " dB";
}
}

void VerlineEditor::setup(int index, juce::Colour colour)
{
    auto& s = knobs[size_t(index)];
    const char* id = ids[index];
    canvas.addAndMakeVisible(s);
    s.setName(id);
    s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 100, 22);
    s.setColour(juce::Slider::rotarySliderFillColourId, colour);
    s.setScrollWheelEnabled(false);
    attachments[size_t(index)] = std::make_unique<SliderAttachment>(processor.parameters, id, s);
    s.textFromValueFunction = [id](double v) { return format(id, v); };
    s.valueFromTextFunction = [id](const juce::String& text) {
        double v = text.getDoubleValue();
        const juce::String parameter(id);
        if (parameter == "time" && text.containsIgnoreCase("s") && !text.containsIgnoreCase("ms"))
            v *= 1000.0;
        if (parameter == "feedback" || parameter == "mix")
            v /= 100.0;
        return v;
    };
    s.updateText();
    if (auto* p = processor.parameters.getParameter(id))
        s.setDoubleClickReturnValue(true, p->convertFrom0to1(p->getDefaultValue()));
}

VerlineEditor::VerlineEditor(VerlineProcessor& p): AudioProcessorEditor(p), processor(p)
{
    setLookAndFeel(&look);
    addAndMakeVisible(canvas);
    setResizable(true, true);
    setResizeLimits(designWidth * 3 / 4, designHeight * 3 / 4, designWidth * 3 / 2, designHeight * 3 / 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio(double(designWidth) / double(designHeight));
    setSize(designWidth, designHeight);

    canvas.addAndMakeVisible(bypass);
    bypass.setClickingTogglesState(true);
    bypass.setTooltip("Pass the original audio through. All echo settings are retained.");
    bypassAttachment = std::make_unique<ButtonAttachment>(processor.parameters, "bypass", bypass);

    const auto& names = VerlineProcessor::presetNames();
    for (int i = 0; i < VerlineProcessor::numPresets; ++i)
    {
        auto& b = presets[size_t(i)];
        canvas.addAndMakeVisible(b);
        b.setButtonText(names[i]);
        b.setTooltip("Load a starting sound. Your adjustments are saved in the DAW project.");
        b.onClick = [this, i] { loadPreset(i); };
    }

    for (int i = 0; i < VerlineProcessor::numControls; ++i)
    {
        setup(i, colours[size_t(i)]);
        knobs[size_t(i)].setTooltip(hints[i]);
    }

    presetValues = VerlineProcessor::factoryValues(presetIndex);
    updatePresetHighlight();
    startTimerHz(30);
}

VerlineEditor::~VerlineEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void VerlineEditor::loadPreset(int index)
{
    // The processor stores the choice in its state, so the highlight survives
    // reopening the editor and reloading the project.
    processor.loadPreset(index);
    updatePresetHighlight();
}

void VerlineEditor::updatePresetHighlight()
{
    // Re-read each time: the host can restore a different state while the editor is open.
    const int stored = juce::jlimit(0, VerlineProcessor::numPresets - 1,
        int(processor.parameters.state.getProperty("startingPreset", 1)));
    if (stored != presetIndex)
    {
        presetIndex = stored;
        presetValues = VerlineProcessor::factoryValues(presetIndex);
    }
    bool modified = false;
    for (int i = 0; i < VerlineProcessor::numControls; ++i)
        modified = modified || std::abs(processor.value(ids[i]) - presetValues[size_t(i)]) > 0.0001f;
    for (int i = 0; i < VerlineProcessor::numPresets; ++i)
        presets[size_t(i)].setToggleState(!modified && i == presetIndex, juce::dontSendNotification);
}

float VerlineEditor::scale() const
{
    // Fit inside the window even if a host ignores the fixed aspect ratio.
    return std::min(float(getWidth()) / float(designWidth), float(getHeight()) / float(designHeight));
}

void VerlineEditor::repaintDesignArea(int x, int y, int w, int h)
{
    // Areas are in design units; the window may be scaled.
    const auto area = juce::Rectangle<int>(x, y, w, h).toFloat().transformedBy(juce::AffineTransform::scale(scale()));
    repaint(area.getSmallestIntegerContainer().expanded(1));
}

void VerlineEditor::resized()
{
    canvas.setBounds(0, 0, designWidth, designHeight);
    canvas.setTransform(juce::AffineTransform::scale(scale()));
    bypass.setBounds(designWidth - 112, 24, 92, 32);
    for (int i = 0; i < VerlineProcessor::numPresets; ++i)
        presets[size_t(i)].setBounds(presetLeft + i * presetStep, presetTop, presetWidth, presetHeight);
    for (int i = 0; i < VerlineProcessor::numControls; ++i)
        knobs[size_t(i)].setBounds(cardX(i) + knobLeft, knobTop, knobWidth, knobHeight);
}

void VerlineEditor::label(juce::Graphics& g, juce::String text, juce::Rectangle<int> r, float size, juce::Colour c, bool bold)
{
    vl::ui::font(g, size, bold);
    g.setColour(c);
    g.drawText(text, r, juce::Justification::centredLeft);
}

void VerlineEditor::paint(juce::Graphics& g)
{
    using namespace vl::ui;
    g.fillAll(bg);
    g.addTransform(juce::AffineTransform::scale(scale()));

    ioline::branding::drawLogoMark(g, {20, 20, 40, 40});
    label(g, "verline", {74, 18, 220, 30}, 25, ink, true);
    label(g, "echo, backwards", {75, 49, 240, 16}, 11, muted);
    g.setColour(line);
    g.drawHorizontalLine(80, float(cardLeft), float(designWidth - cardLeft));

    label(g, "REVERSE / ECHO", {20, 94, 260, 20}, 11, brand, true);
    label(g, "A delay that plays its repeats backwards.", {520, 94, 420, 20}, 13, muted);

    const juce::Rectangle<float> scopeBounds(scopeLeft, scopeTop, scopeWidth, scopeHeight);
    g.setColour(juce::Colour(0xff15171a));
    g.fillRoundedRectangle(scopeBounds, 12);
    g.setColour(line);
    g.drawRoundedRectangle(scopeBounds, 12, 1);
    label(g, "REVERSE TRACE", {38, 141, 200, 18}, 10, muted, true);

    const bool bypassed = processor.value("bypass") > .5f;
    label(g, bypassed ? "BYPASSED" : "REVERSED  /  ZERO LATENCY", {660, 141, 262, 18}, 10, bypassed ? muted : brand, true);

    g.saveState();
    g.reduceClipRegion(plotLeft, plotTop, plotWidth, plotHeight);
    g.setColour(line.withAlpha(.5f));
    g.drawHorizontalLine(plotMiddle, float(plotLeft), float(plotLeft + plotWidth));
    for (int i = 1; i < 16; ++i)
        g.drawVerticalLine(plotLeft + i * plotWidth / 16, float(plotTop + 3), float(plotTop + plotHeight - 1));

    juce::Path trace;
    float peak = 0;
    const int start = processor.scopeWrite.load(std::memory_order_acquire);
    const int count = int(processor.scope.size());
    for (int i = 0; i < count; ++i)
    {
        // Newest audio on the left: the trace runs mirror to real time.
        const float v = processor.scope[size_t((start - 1 - i + 2 * count) % count)].load(std::memory_order_relaxed);
        peak = std::max(peak, std::abs(v));
        const float x = float(plotLeft) + float(i) * float(plotWidth) / float(count - 1);
        const float y = float(plotMiddle) - std::clamp(v, -1.0f, 1.0f) * 33.0f;
        if (i == 0)
            trace.startNewSubPath(x, y);
        else
            trace.lineTo(x, y);
    }
    g.setColour(brand.withAlpha(.12f));
    g.strokePath(trace, juce::PathStrokeType(7));
    g.setColour(brand);
    g.strokePath(trace, juce::PathStrokeType(1.6f));
    g.restoreState();

    if (peak < .0001f)
        label(g, "Send audio to hear it backwards", {370, 190, 340, 25}, 13, muted);

    label(g, "newest audio on the left", {plotLeft, 246, 240, 16}, 9, muted, true);
    const int arrowRight = plotLeft + plotWidth - 6, arrowLeft = arrowRight - 30, arrowY = plotTop + plotHeight + 11;
    juce::Path arrow;
    arrow.startNewSubPath(float(arrowRight), float(arrowY));
    arrow.lineTo(float(arrowLeft), float(arrowY));
    arrow.startNewSubPath(float(arrowLeft + 7), float(arrowY - 7));
    arrow.lineTo(float(arrowLeft), float(arrowY));
    arrow.lineTo(float(arrowLeft + 7), float(arrowY + 7));
    g.setColour(muted);
    g.strokePath(arrow, juce::PathStrokeType(1.4f));

    for (int i = 0; i < VerlineProcessor::numControls; ++i)
    {
        const int x = cardX(i);
        const juce::Rectangle<float> r {float(x), float(cardTop), float(cardWidth), float(cardHeight)};
        g.setColour(panel);
        g.fillRoundedRectangle(r, 12);
        g.setColour(line);
        g.drawRoundedRectangle(r, 12, 1);
        g.setColour(colours[size_t(i)]);
        g.fillEllipse(float(x + 16), float(cardTop + 15), 5, 5);
        label(g, titles[i], {x + 29, cardTop + 6, 150, 24}, 14, ink, true);
        label(g, descriptions[i], {x + 16, cardTop + 38, 194, 30}, 10.5f, muted);
        label(g, captions[i], {x + 16, cardTop + 198, 183, 16}, 9, colours[size_t(i)], true);
    }

    g.setColour(panel);
    g.fillRoundedRectangle(float(footerLeft), float(footerTop), float(footerWidth), float(footerHeight), 12);
    g.setColour(line);
    g.drawRoundedRectangle(float(footerLeft), float(footerTop), float(footerWidth), float(footerHeight), 12, 1);
    label(g, "STARTING POINTS", {36, 545, 200, 16}, 9, muted, true);

    label(g, "OUT", {690, 564, 30, 18}, 9, muted, true);
    g.setColour(line);
    g.fillRoundedRectangle(float(meterLeft), float(meterTop), float(meterWidth), 5, 2.5f);
    const float level = processor.outputPeak.load();
    const float db = juce::Decibels::gainToDecibels(level, -60.0f);
    // Amber once the output reaches the sample-peak ceiling.
    g.setColour(level >= VerlineProcessor::outputCeiling - 0.0005f ? amber : brand);
    g.fillRoundedRectangle(float(meterLeft), float(meterTop), float(meterWidth) * juce::jlimit(0.0f, 1.0f, (db + 60) / 60), 5, 2.5f);
    label(g, "BYPASS PASSES THE DRY SIGNAL", {690, 583, 250, 16}, 9, muted, true);

    label(g, "Drag to shape  /  double-click to reset  /  click a value to type", {20, 618, 710, 18}, 10, muted);
    label(g, juce::String("verline  /  " JucePlugin_VersionString), {816, 618, 124, 18}, 10, muted);
}

void VerlineEditor::timerCallback()
{
    updatePresetHighlight();
    repaintDesignArea(scopeLeft, scopeTop, scopeWidth, scopeHeight);
    repaintDesignArea(meterAreaLeft, footerTop, designWidth - cardLeft - meterAreaLeft, footerHeight);
}
