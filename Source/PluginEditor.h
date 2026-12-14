#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "GUI/BassLookAndFeel.h"
#include "GUI/BassComponents.h"

class BassPanel final : public juce::Component
{
public:
    static constexpr int designWidth  = 1240;
    static constexpr int designHeight = 495;

    explicit BassPanel (BassManProcessor&);
    ~BassPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void tick (float dt);

private:
    struct Knob
    {
        juce::Slider slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        juce::String title;
        std::vector<std::pair<float, juce::String>> scale;   // (position 0..1, label)
        bool manual = false;
    };

    void addKnob (Knob&, const char* paramID, const juce::String& title, const juce::String& tooltip, bool manual);
    void drawKnobLegend (juce::Graphics&, const Knob&, bool dim) const;
    void updateManualState();
    void renderStatic();

    BassManProcessor& processor;
    BassLookAndFeel lookAndFeel;

    Knob input, makeup, output, threshold, ratio, programKnob;
    std::unique_ptr<PushButton> compOn, hpf, meter, knee, attack, release;
    std::unique_ptr<RockerSwitch> power;
    BassVU vu;
    juce::TooltipWindow tooltips { this, 700 };

    bool manualMode = false;
    juce::Image background;
};

class BassManEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit BassManEditor (BassManProcessor&);
    ~BassManEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    BassPanel panel;
    double lastTick = 0.0;
};
