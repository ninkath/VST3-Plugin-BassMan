#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "BassLookAndFeel.h"

/*  Wide cream VU meter showing OUTPUT or GAIN REDUCTION.
    Needle ballistics follow IEC 60268-17 (99 % in 300 ms, ~1.3 % overshoot); 0 VU = -18 dBFS. */
class BassVU final : public juce::Component
{
public:
    void update (bool showGainReduction, float rectifiedLevel, float grDb, float dt);
    void paint (juce::Graphics&) override;
    void resized() override { face = {}; }

private:
    juce::Rectangle<float> faceArea() const;
    juce::Point<float> pivot() const;
    float radius() const;
    static float positionForVU (float vu);
    static float angleFor (float position);
    void renderStatic();

    juce::Image face;
    bool grMode = false;
    float pos = 0.0f, vel = 0.0f;
};

/*  Round push button with a status LED above and its legends below.
    Two-state choice parameters show both legends, the active one lit.
    On/off parameters show one legend and light the LED when on. */
class PushButton final : public juce::Component, public juce::SettableTooltipClient
{
public:
    PushButton (juce::RangedAudioParameter& param, juce::StringArray legends);

    bool isOn() const noexcept { return on; }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    std::function<void()> onChange;

private:
    juce::ParameterAttachment attachment;
    juce::StringArray legends;
    bool on = false, pressed = false;
};

/** Square rocker power switch, O / I. */
class RockerSwitch final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit RockerSwitch (juce::RangedAudioParameter& bypassParam);

    bool isPowered() const noexcept { return powered; }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

    std::function<void()> onChange;

private:
    juce::ParameterAttachment attachment;
    bool powered = true;
};
