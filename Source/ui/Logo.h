#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace ioline::branding
{
// Approved ioline mark, matching Assets/icon.svg. Parsed once for all paint calls.
inline void drawLogoMark (juce::Graphics& g, juce::Rectangle<float> bounds)
{
    static constexpr char svg[] = R"ioline(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 30 30" color="#ff6fae" role="img" aria-label="verline"><rect x=".6" y=".6" width="28.8" height="28.8" rx="8" fill="#26262a" stroke="#ff6fae" stroke-opacity=".85" stroke-width="1.2"/><g fill="none" stroke="#ff6fae" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round"><path d="M8.6 7.8h12.8"/><path d="M10.2 10.6 15 14l4.8-3.4" opacity=".95"/><path d="M11.2 14.8 15 17.5l3.8-2.7" opacity=".68"/><path d="M12.3 18.6 15 20.6l2.7-2" opacity=".42"/></g></svg>)ioline";
    static const auto drawable = juce::Drawable::createFromImageData (svg, sizeof (svg) - 1);
    if (drawable != nullptr)
        drawable->drawWithin (g, bounds, juce::RectanglePlacement::stretchToFit, 1.0f);
}
} // namespace ioline::branding
