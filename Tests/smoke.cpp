#include "PluginProcessor.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include <cstdio>
#include <memory>

namespace
{
int failures = 0;
void check(bool ok, const char* s)
{
    std::printf("%s %s\n", ok ? "[ok]" : "[FAIL]", s);
    if (!ok)
        ++failures;
}

juce::Slider* findSlider(juce::Component& root, const juce::String& name)
{
    for (auto* child : root.getChildren())
    {
        if (auto* slider = dynamic_cast<juce::Slider*>(child); slider && slider->getName() == name)
            return slider;
        if (auto* found = findSlider(*child, name))
            return found;
    }
    return nullptr;
}

juce::Button* findButton(juce::Component& root, const juce::String& text)
{
    for (auto* child : root.getChildren())
    {
        if (auto* button = dynamic_cast<juce::Button*>(child); button && button->getButtonText() == text)
            return button;
        if (auto* found = findButton(*child, text))
            return found;
    }
    return nullptr;
}
}

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    VerlineProcessor p;
    p.setValue("time", 731);
    p.setValue("feedback", 0.62f);
    p.setValue("output", -6.5f);
    juce::MemoryBlock state;
    p.getStateInformation(state);
    p.loadPreset(2);
    p.setStateInformation(state.getData(), int(state.getSize()));
    check(std::abs(p.value("time") - 731) < 0.01f && std::abs(p.value("feedback") - 0.62f) < 0.001f
              && std::abs(p.value("output") + 6.5f) < 0.01f,
          "host state restores every control");

    p.loadPreset(2);
    p.getStateInformation(state);
    p.loadPreset(0);
    p.setStateInformation(state.getData(), int(state.getSize()));
    check(int(p.parameters.state.getProperty("startingPreset")) == 2, "starting preset survives host state recall");
    p.setStateInformation("garbage", 7);
    check(std::abs(p.value("time") - 800) < 0.01f, "invalid state leaves settings intact");

    for (int channels : {1, 2})
        for (int preset = 0; preset < 3; ++preset)
        {
            p.loadPreset(preset);
            p.setPlayConfigDetails(channels, channels, 48000, 256);
            p.prepareToPlay(48000, 256);
            juce::AudioBuffer<float> b(channels, 256);
            juce::MidiBuffer m;
            bool finite = true;
            float limit = 0;
            for (int block = 0; block < 80; ++block)
            {
                for (int ch = 0; ch < channels; ++ch)
                    for (int i = 0; i < 256; ++i)
                        b.setSample(ch, i, .25f * std::sin(float((block * 256 + i) * .061)));
                p.processBlock(b, m);
                for (int ch = 0; ch < channels; ++ch)
                    for (int i = 0; i < 256; ++i)
                    {
                        const float x = b.getSample(ch, i);
                        finite = finite && std::isfinite(x);
                        limit = std::max(limit, std::abs(x));
                    }
            }
            check(finite && limit > .001f && limit <= .977238f, "factory preset renders audible finite mono/stereo audio");
            p.releaseResources();
        }

    check(p.getLatencySamples() == 0, "plugin reports zero latency");
    p.loadPreset(1);
    std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditor());
    check(editor && editor->getWidth() == 960, "editor opens at intended size");
    if (auto* slider = findSlider(*editor, "time"))
    {
        check(slider->getTextFromValue(420) == "420 ms" && std::abs(slider->getValueFromText("250 ms") - 250) < .01,
              "time field formats and parses milliseconds");
        check(slider->getTextFromValue(1500) == "1.50 s" && std::abs(slider->getValueFromText("1.2 s") - 1200) < .01,
              "time field formats and parses seconds");
        slider->setValue(300, juce::sendNotificationSync);
        check(std::abs(p.value("time") - 300) < .01f, "editor slider updates the processor parameter");
    }
    else
        check(false, "time control exists");

    if (auto* slider = findSlider(*editor, "feedback"))
        check(slider->getTextFromValue(.45) == "45%" && std::abs(slider->getValueFromText("25%") - .25) < .001,
              "feedback field formats and parses percentages");
    else
        check(false, "feedback control exists");

    if (auto* subtle = findButton(*editor, "01  SUBTLE"))
    {
        if (subtle->onClick)
            subtle->onClick();
        check(int(p.parameters.state.getProperty("startingPreset")) == 0 && std::abs(p.value("time") - 180) < .01f,
              "editor preset button loads and stores the starting preset");
        editor.reset();
        editor.reset(p.createEditor());
        auto* reopened = findButton(*editor, "01  SUBTLE");
        check(reopened && reopened->getToggleState(), "reopened editor highlights the stored starting preset");
    }
    else
        check(false, "preset buttons exist");

    p.loadPreset(1);
    editor.reset();
    editor.reset(p.createEditor());
    juce::String snapshot;
    for (int i = 1; i < argc - 1; ++i)
        if (juce::String(argv[i]) == "--snapshot")
            snapshot = juce::String::fromUTF8(argv[i + 1]);
    if (snapshot.isNotEmpty())
    {
        juce::File file(snapshot);
        file.getParentDirectory().createDirectory();
        auto save = [&](juce::AudioProcessorEditor& e, juce::File target, const char* what) {
            target.deleteFile();
            juce::FileOutputStream out(target);
            check(out.openedOk() && juce::PNGImageFormat().writeImageToStream(e.createComponentSnapshot(e.getLocalBounds()), out), what);
        };
        save(*editor, file, "editor screenshot saved");
        editor->setSize(720, 480);
        save(*editor, file.getSiblingFile("verline-small.png"), "smallest editor screenshot saved");
    }

    juce::AudioBuffer<float> bypassed(2, 32);
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < 32; ++i)
            bypassed.setSample(ch, i, 1.2f);
    juce::MidiBuffer midi;
    p.processBlockBypassed(bypassed, midi);
    check(bypassed.getSample(0, 0) == 1.2f, "host bypass passes audio unchanged");

    std::printf("%d smoke failures\n", failures);
    return failures ? 1 : 0;
}
