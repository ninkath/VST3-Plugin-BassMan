#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace BassColours
{
    const juce::Colour panelTop    { 0xff19191b };   // black anodised panel
    const juce::Colour panelBottom { 0xff0d0d0e };
    const juce::Colour ink         { 0xffeeeae2 };   // white screen print
    const juce::Colour inkDim      { 0xff77736c };
    const juce::Colour accent      { 0xffff8a2a };   // orange
    const juce::Colour ledAmber    { 0xffffb238 };
    const juce::Colour ledRed      { 0xffff3a28 };

    juce::Font font (float height, bool bold = true);
}

/** Black knurled knobs with an orange pointer line and a satin top. */
class BassLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    BassLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider&) override;

    juce::Font getSliderPopupFont (juce::Slider&) override { return BassColours::font (14.0f); }
};
