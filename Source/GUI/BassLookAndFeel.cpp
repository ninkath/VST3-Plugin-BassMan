#include "BassLookAndFeel.h"

#include <cmath>

using namespace juce;

Font BassColours::font (float height, bool bold)
{
    return Font (FontOptions (height, bold ? Font::bold : Font::plain));
}

BassLookAndFeel::BassLookAndFeel()
{
    setColour (BubbleComponent::backgroundColourId, Colour (0xee1c1c1e));
    setColour (BubbleComponent::outlineColourId, Colour (0xff5a5a5a));
    setColour (TooltipWindow::textColourId, BassColours::ink);
}

static Point<float> polar (Point<float> c, float angle, float r)
{
    return { c.x + r * std::sin (angle), c.y - r * std::cos (angle) };
}

void BassLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int width, int height,
                                        float pos, float startAngle, float endAngle, Slider& slider)
{
    const auto b = Rectangle<int> (x, y, width, height).toFloat().reduced (2.0f);
    const auto c = b.getCentre();
    const float R = jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const float angle = startAngle + pos * (endAngle - startAngle);
    auto circle = [c] (float r) { return Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c); };
    const float alpha = slider.isEnabled() ? 1.0f : 0.45f;

    // Shadow
    {
        Path p; p.addEllipse (circle (R).translated (0.0f, R * 0.08f));
        DropShadow (Colours::black.withAlpha (0.9f * alpha), (int) (R * 0.3f), { 0, (int) (R * 0.1f) }).drawForPath (g, p);
    }

    // Thin bright ring where the knob meets the panel
    g.setColour (Colour (0xff6e6e6e).withAlpha (alpha));
    g.fillEllipse (circle (R));

    // Knurled black body
    const float bodyR = R * 0.95f;
    g.setGradientFill (ColourGradient (Colour (0xff3a3a3c), c.x, c.y - bodyR, Colour (0xff060606), c.x, c.y + bodyR, false));
    g.fillEllipse (circle (bodyR));
    const int ridges = jmax (36, roundToInt (bodyR * 1.4f));
    for (int i = 0; i < ridges; ++i)
    {
        const float a = MathConstants<float>::twoPi * (float) i / (float) ridges;
        const float lit = 0.5f + 0.5f * std::cos (a + 0.5f);
        g.setColour (Colours::white.withAlpha ((0.03f + 0.12f * lit) * alpha));
        g.drawLine (Line<float> (polar (c, a, bodyR * 0.84f), polar (c, a, bodyR * 0.99f)), 1.1f);
    }

    // Satin top with a soft highlight
    const float topR = bodyR * 0.8f;
    g.setGradientFill (ColourGradient (Colour (0xff2c2c2e), c.x - topR * 0.4f, c.y - topR * 0.6f,
                                       Colour (0xff0b0b0c), c.x + topR * 0.5f, c.y + topR * 0.7f, true));
    g.fillEllipse (circle (topR));
    g.setColour (Colours::white.withAlpha (0.10f * alpha));
    g.drawEllipse (circle (topR), 1.0f);

    // Orange pointer line from centre area to the edge
    g.setColour (BassColours::accent.withAlpha (alpha));
    g.drawLine (Line<float> (polar (c, angle, topR * 0.25f), polar (c, angle, bodyR * 0.97f)), jmax (2.2f, R * 0.07f));
}
