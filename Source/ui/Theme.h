#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>

namespace vl::ui
{
inline const juce::Colour bg{0xff101113}, panel{0xff1c1e22}, line{0xff33363d}, ink{0xffeeeff2}, muted{0xff9399a4};
inline const juce::Colour brand{0xffff6fae}, purple{0xffb29aff}, teal{0xff56dfce}, amber{0xffedba75};

inline void font(juce::Graphics& g, float size, bool bold = false)
{
    g.setFont(juce::Font(juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain)));
}

class Look final : public juce::LookAndFeel_V4
{
public:
    Look()
    {
        setColour(juce::Slider::textBoxTextColourId, ink);
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour(juce::TextButton::buttonColourId, juce::Colour(0xff272a30));
        setColour(juce::TextButton::textColourOffId, ink);
        setColour(juce::TextButton::textColourOnId, bg);
        setColour(juce::TextButton::buttonOnColourId, brand);
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos,
                          float start, float end, juce::Slider& s) override
    {
        auto b = juce::Rectangle<float>(float(x), float(y), float(w), float(h)).withSizeKeepingCentre(108, 108).reduced(6);
        auto centre = b.getCentre();
        auto radius = b.getWidth() * 0.5f;
        g.setColour(juce::Colour(0xff24272d));
        g.fillEllipse(b.reduced(9));
        juce::Path track, arc;
        track.addCentredArc(centre.x, centre.y, radius, radius, 0, start, end, true);
        g.setColour(line);
        g.strokePath(track, juce::PathStrokeType(4, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        arc.addCentredArc(centre.x, centre.y, radius, radius, 0, start, start + pos * (end - start), true);
        auto colour = s.findColour(juce::Slider::rotarySliderFillColourId);
        g.setColour(colour);
        g.strokePath(arc, juce::PathStrokeType(4, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        const float angle = start + pos * (end - start);
        g.drawLine(centre.x + std::sin(angle) * 27, centre.y - std::cos(angle) * 27,
                   centre.x + std::sin(angle) * 36, centre.y - std::cos(angle) * 36, 2);
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hover, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced(.5f);
        const auto base = b.findColour(juce::TextButton::buttonColourId);
        const auto on = b.findColour(juce::TextButton::buttonOnColourId);
        g.setColour(b.getToggleState() ? on : (hover || down ? base.brighter(0.12f) : base));
        g.fillRoundedRectangle(r, 6);
        g.setColour(line);
        g.drawRoundedRectangle(r, 6, 1);
    }
};
}
