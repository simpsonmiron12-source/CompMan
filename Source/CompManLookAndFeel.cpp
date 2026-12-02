#include "CompManLookAndFeel.h"

using namespace CompManColours;

//==============================================================================
// Shared hardware drawing
//==============================================================================
namespace CompManGfx
{
juce::Rectangle<float> drawScreen (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title)
{
    // Soft purple bloom around the whole display
    {
        juce::Path outer; outer.addRoundedRectangle (r.reduced (2.0f), 9.0f);
        juce::DropShadow (vivid.withAlpha (0.22f), 14, {}).drawForPath (g, outer);
    }
    // Outer bezel: machined edge, light from above
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2c2436), r.getX(), r.getY(),
                                             juce::Colour (0xff09070d), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, 9.0f);
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.drawRoundedRectangle (r.reduced (0.5f), 9.0f, 1.0f);

    // Recess shadow
    auto well = r.reduced (5.0f);
    g.setColour (juce::Colours::black);
    g.fillRoundedRectangle (well, 6.0f);

    // Glass with a faint purple bloom from the bottom
    auto glassR = well.reduced (2.0f);
    g.setGradientFill (juce::ColourGradient (glass, glassR.getX(), glassR.getY(),
                                             juce::Colour (0xff150a24), glassR.getX(), glassR.getBottom(), false));
    g.fillRoundedRectangle (glassR, 5.0f);
    juce::ColourGradient bloom (deepPurple.withAlpha (0.18f), glassR.getCentreX(), glassR.getBottom(),
                                deepPurple.withAlpha (0.0f), glassR.getCentreX(), glassR.getY() + glassR.getHeight() * 0.3f, true);
    g.setGradientFill (bloom);
    g.fillRoundedRectangle (glassR, 5.0f);

    // Inner top shadow (depth)
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.6f), glassR.getX(), glassR.getY(),
                                             juce::Colours::transparentBlack, glassR.getX(), glassR.getY() + 10.0f, false));
    g.fillRoundedRectangle (glassR.withHeight (12.0f), 5.0f);

    // Purple rim light around the glass
    g.setColour (vivid.withAlpha (0.18f));
    g.drawRoundedRectangle (glassR.expanded (1.5f), 6.0f, 3.0f);
    g.setColour (vivid.withAlpha (0.55f));
    g.drawRoundedRectangle (glassR, 5.0f, 1.0f);

    if (title.isNotEmpty())
    {
        auto t = glassR.reduced (10.0f, 6.0f).removeFromTop (14.0f);
        g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        g.setColour (vivid.withAlpha (0.45f));
        g.drawText (title, t.translated (0.0f, 0.5f), juce::Justification::topLeft);
        g.setColour (juce::Colour (0xffd9a8ff));
        g.drawText (title, t, juce::Justification::topLeft);
    }
    return glassR;
}

void drawGlassReflection (juce::Graphics& g, juce::Rectangle<float> glassR)
{
    juce::Path sheen;
    sheen.startNewSubPath (glassR.getX(), glassR.getY());
    sheen.lineTo (glassR.getRight(), glassR.getY());
    sheen.lineTo (glassR.getRight(), glassR.getY() + glassR.getHeight() * 0.18f);
    sheen.quadraticTo (glassR.getCentreX(), glassR.getY() + glassR.getHeight() * 0.42f,
                       glassR.getX(), glassR.getY() + glassR.getHeight() * 0.30f);
    sheen.closeSubPath();
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.045f), glassR.getX(), glassR.getY(),
                                             juce::Colours::white.withAlpha (0.0f), glassR.getX(), glassR.getY() + glassR.getHeight() * 0.4f, false));
    g.fillPath (sheen);
}

juce::Rectangle<float> drawPlate (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title)
{
    // Drop shadow under the plate
    juce::Path shape; shape.addRoundedRectangle (r, 10.0f);
    juce::DropShadow (juce::Colours::black.withAlpha (0.7f), 14, { 0, 5 }).drawForPath (g, shape);

    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1c1625), r.getX(), r.getY(),
                                             juce::Colour (0xff0c0910), r.getX(), r.getBottom(), false));
    g.fillPath (shape);

    // Bevel: bright top edge, dark bottom edge
    {
        juce::ColourGradient rim (vivid.withAlpha (0.05f), r.getX(), 0, vivid.withAlpha (0.05f), r.getRight(), 0, false);
        rim.addColour (0.5, vivid.withAlpha (0.45f));
        g.setGradientFill (rim);
        g.fillRect (juce::Rectangle<float> (r.getX() + 10.0f, r.getY() + 0.5f, r.getWidth() - 20.0f, 1.2f));
    }
    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.drawHorizontalLine ((int) r.getBottom() - 1, r.getX() + 8.0f, r.getRight() - 8.0f);
    g.setColour (juce::Colour (0xff2e2238));
    g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.0f);

    auto inner = r.reduced (12.0f, 8.0f);
    if (title.isNotEmpty())
    {
        auto t = inner.removeFromTop (15.0f);
        drawEngravedText (g, title, t, juce::Justification::centredLeft, 12.5f);
        // accent hairline after the title
        juce::GlyphArrangement ga;
        ga.addLineOfText (juce::Font (juce::FontOptions (12.5f, juce::Font::bold)), title, 0, 0);
        const float tw = ga.getBoundingBox (0, -1, true).getWidth();
        g.setGradientFill (juce::ColourGradient (purple.withAlpha (0.6f), t.getX() + tw + 10.0f, 0,
                                                 purple.withAlpha (0.0f), t.getRight(), 0, false));
        g.fillRect (juce::Rectangle<float> (t.getX() + tw + 10.0f, t.getCentreY(), t.getWidth() - tw - 10.0f, 1.0f));
    }
    return inner;
}

void drawScrew (juce::Graphics& g, juce::Point<float> c, float rad, float angle)
{
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.fillEllipse (c.x - rad - 1.0f, c.y - rad + 0.5f, (rad + 1.0f) * 2.0f, (rad + 1.0f) * 2.0f);
    juce::ColourGradient head (juce::Colour (0xff6a6274), c.x - rad * 0.6f, c.y - rad * 0.7f,
                               juce::Colour (0xff17131c), c.x + rad * 0.7f, c.y + rad, true);
    g.setGradientFill (head);
    g.fillEllipse (c.x - rad, c.y - rad, rad * 2.0f, rad * 2.0f);
    juce::Path slot;
    slot.addRectangle (-rad * 0.75f, -rad * 0.14f, rad * 1.5f, rad * 0.28f);
    slot.addRectangle (-rad * 0.14f, -rad * 0.75f, rad * 0.28f, rad * 1.5f);
    g.setColour (juce::Colour (0xff0a080d));
    g.fillPath (slot, juce::AffineTransform::rotation (angle).translated (c));
}

void drawEngravedText (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, juce::Justification j, float size)
{
    g.setFont (juce::FontOptions (size, juce::Font::bold));
    g.setColour (juce::Colours::black.withAlpha (0.9f));
    g.drawText (s, r.translated (0.0f, 1.0f), j);
    g.setColour (juce::Colour (0xfff0eaff));
    g.drawText (s, r, j);
}

void drawGlowLine (juce::Graphics& g, juce::Line<float> l, juce::Colour c, float thickness)
{
    g.setColour (c.withAlpha (0.12f)); g.drawLine (l, thickness * 5.0f);
    g.setColour (c.withAlpha (0.25f)); g.drawLine (l, thickness * 2.5f);
    g.setColour (c);                   g.drawLine (l, thickness);
}

juce::Image makeBrushedMetal (int w, int h)
{
    juce::Image img (juce::Image::RGB, w, h, true);
    juce::Graphics g (img);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1a1520), 0, 0, juce::Colour (0xff0a080d), 0, (float) h, false));
    g.fillAll();

    juce::Random rng (0x0C2A);                      // fixed seed: same texture every time
    for (int y = 0; y < h; ++y)
    {
        int x = 0;
        while (x < w)
        {
            const int len = 30 + rng.nextInt (360);
            const float a = rng.nextFloat() * 0.035f;
            g.setColour ((rng.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (a));
            g.drawHorizontalLine (y, (float) x, (float) juce::jmin (w, x + len));
            x += len;
        }
    }
    // soft vignette
    juce::ColourGradient vig (juce::Colours::transparentBlack, w * 0.5f, h * 0.4f,
                              juce::Colours::black.withAlpha (0.55f), 0.0f, (float) h, true);
    g.setGradientFill (vig);
    g.fillAll();
    return img;
}
} // namespace CompManGfx

//==============================================================================
// LookAndFeel
//==============================================================================
CompManLookAndFeel::CompManLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, background);
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, text);
    setColour (juce::ComboBox::backgroundColourId, glass);
    setColour (juce::ComboBox::outlineColourId, panelEdge);
    setColour (juce::ComboBox::textColourId, hotGlow);
    setColour (juce::ComboBox::arrowColourId, glow);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff0d0913));
    setColour (juce::PopupMenu::highlightedBackgroundColourId, deepPurple);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::headerTextColourId, glow);
    setColour (juce::ToggleButton::textColourId, text);
    setColour (juce::TextButton::buttonColourId, panel);
    setColour (juce::TextButton::buttonOnColourId, deepPurple);
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    setColour (juce::AlertWindow::backgroundColourId, panel);
    setColour (juce::AlertWindow::textColourId, text);
    setColour (juce::AlertWindow::outlineColourId, glow);
    setColour (juce::TextEditor::backgroundColourId, glass);
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::TextEditor::outlineColourId, panelEdge);
    setColour (juce::TextEditor::focusedOutlineColourId, glow);
    setColour (juce::TextEditor::highlightColourId, deepPurple);
    setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff120c1c));
    setColour (juce::TooltipWindow::textColourId, text);
    setColour (juce::TooltipWindow::outlineColourId, purple);
}

void CompManLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                           float pos, float startAngle, float endAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (4.0f);
    const float R = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    const bool hover = slider.isMouseOverOrDragging();
    const bool enabled = slider.isEnabled();
    const float alpha = enabled ? 1.0f : 0.35f;

    // --- scale ticks around the knob
    for (int i = 0; i <= 10; ++i)
    {
        const float a = startAngle + (endAngle - startAngle) * (float) i / 10.0f;
        const float r0 = R * 0.97f, r1 = R * (i % 5 == 0 ? 0.86f : 0.90f);
        const juce::Point<float> p0 (c.x + r0 * std::sin (a), c.y - r0 * std::cos (a));
        const juce::Point<float> p1 (c.x + r1 * std::sin (a), c.y - r1 * std::cos (a));
        g.setColour (juce::Colours::white.withAlpha ((i % 5 == 0 ? 0.75f : 0.45f) * alpha));
        g.drawLine ({ p0, p1 }, i % 5 == 0 ? 1.6f : 1.0f);
    }

    // --- recessed ring well
    const float ringR = R * 0.80f, ringW = R * 0.14f;
    juce::Path track;
    track.addCentredArc (c.x, c.y, ringR, ringR, 0.0f, startAngle, endAngle, true);
    g.setColour (juce::Colours::black);
    g.strokePath (track, juce::PathStrokeType (ringW + 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (juce::Colour (0xff1b1424));
    g.strokePath (track, juce::PathStrokeType (ringW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // --- glowing value arc (bloom + gradient core + hot centre line)
    if (pos > 0.001f)
    {
        juce::Path value;
        value.addCentredArc (c.x, c.y, ringR, ringR, 0.0f, startAngle, angle, true);
        const float boost = hover ? 1.4f : 1.0f;
        g.setColour (vivid.withAlpha (0.14f * boost * alpha));
        g.strokePath (value, juce::PathStrokeType (ringW * 3.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (vivid.withAlpha (0.30f * boost * alpha));
        g.strokePath (value, juce::PathStrokeType (ringW * 1.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        juce::ColourGradient arc (juce::Colour (0xff6a1fd1).withAlpha (alpha), c.x - R, c.y + R,
                                  juce::Colour (0xffd59cff).withAlpha (alpha), c.x + R, c.y - R, false);
        arc.addColour (0.6, vivid.withAlpha (alpha));
        g.setGradientFill (arc);
        g.strokePath (value, juce::PathStrokeType (ringW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (hotGlow.withAlpha (0.55f * alpha));
        g.strokePath (value, juce::PathStrokeType (ringW * 0.25f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // --- knob body: drop shadow, knurled skirt, machined cap
    const float skirtR = R * 0.64f, capR = R * 0.50f;
    {
        juce::Path body; body.addEllipse (c.x - skirtR, c.y - skirtR, skirtR * 2.0f, skirtR * 2.0f);
        juce::DropShadow (juce::Colours::black.withAlpha (0.85f), juce::roundToInt (R * 0.28f), { 0, juce::roundToInt (R * 0.10f) })
            .drawForPath (g, body);
    }
    juce::ColourGradient skirt (metalHi, c.x - skirtR, c.y - skirtR, metalLo, c.x + skirtR * 0.6f, c.y + skirtR, false);
    g.setGradientFill (skirt);
    g.fillEllipse (c.x - skirtR, c.y - skirtR, skirtR * 2.0f, skirtR * 2.0f);

    // knurling (grip ridges) that turn with the knob
    const int ridges = 40;
    for (int i = 0; i < ridges; ++i)
    {
        const float a = angle + juce::MathConstants<float>::twoPi * (float) i / (float) ridges;
        const float light = 0.5f + 0.5f * std::cos (a + 0.8f);            // lit from top-left
        const juce::Point<float> p0 (c.x + capR * 1.04f * std::sin (a), c.y - capR * 1.04f * std::cos (a));
        const juce::Point<float> p1 (c.x + skirtR * 0.97f * std::sin (a), c.y - skirtR * 0.97f * std::cos (a));
        g.setColour (juce::Colours::white.withAlpha ((0.03f + 0.10f * light) * alpha));
        g.drawLine ({ p0, p1 }, 1.0f);
    }
    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.drawEllipse (c.x - skirtR, c.y - skirtR, skirtR * 2.0f, skirtR * 2.0f, 1.0f);

    // cap: convex machined top with concentric "lathe" rings
    juce::ColourGradient cap (juce::Colour (0xff2c2633), c.x, c.y - capR, juce::Colour (0xff050407), c.x, c.y + capR, false);
    g.setGradientFill (cap);
    g.fillEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f);
    for (float k = 0.35f; k < 1.0f; k += 0.16f)
    {
        g.setColour (juce::Colours::white.withAlpha (0.025f));
        g.drawEllipse (c.x - capR * k, c.y - capR * k, capR * 2.0f * k, capR * 2.0f * k, 0.8f);
    }
    juce::ColourGradient spec (juce::Colours::white.withAlpha (0.22f), c.x - capR * 0.35f, c.y - capR * 0.55f,
                               juce::Colours::white.withAlpha (0.0f), c.x - capR * 0.35f + capR * 0.9f, c.y - capR * 0.55f, true);
    g.setGradientFill (spec);
    g.fillEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f);
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.drawEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f, 0.8f);

    // --- illuminated pointer
    const juce::Point<float> tip  (c.x + capR * 0.86f * std::sin (angle), c.y - capR * 0.86f * std::cos (angle));
    const juce::Point<float> tail (c.x + capR * 0.30f * std::sin (angle), c.y - capR * 0.30f * std::cos (angle));
    CompManGfx::drawGlowLine (g, { tail, tip }, (hover ? hotGlow : glow).withAlpha (alpha), juce::jmax (2.0f, R * 0.05f));
    g.setColour (juce::Colours::white.withAlpha (alpha));
    g.fillEllipse (tip.x - 1.6f, tip.y - 1.6f, 3.2f, 3.2f);
}

void CompManLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.5f);
    const bool on = b.getToggleState();
    drawButtonBackground (g, b, {}, highlighted, down);

    // LED
    const float d = juce::jmin (9.0f, r.getHeight() * 0.36f);
    const juce::Rectangle<float> led (r.getX() + 9.0f, r.getCentreY() - d * 0.5f, d, d);
    if (on)
    {
        g.setColour (grLine.withAlpha (0.25f)); g.fillEllipse (led.expanded (5.0f));
        g.setColour (grLine.withAlpha (0.45f)); g.fillEllipse (led.expanded (2.0f));
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, led.getCentreX(), led.getY(),
                                                 grLine, led.getCentreX(), led.getBottom(), false));
    }
    else g.setColour (juce::Colour (0xff2a1d33));
    g.fillEllipse (led);
    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.drawEllipse (led, 0.8f);

    g.setColour (on ? juce::Colours::white : juce::Colour (0xffcdc2e0));
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText (b.getButtonText(), r.withTrimmedLeft (d + 14.0f).withTrimmedRight (4.0f), juce::Justification::centred);
}

void CompManLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                                               bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.5f);
    const bool on = b.getToggleState();
    const float cr = 5.0f;

    juce::Path shape; shape.addRoundedRectangle (r, cr);
    if (! down) juce::DropShadow (juce::Colours::black.withAlpha (0.8f), 6, { 0, 2 }).drawForPath (g, shape);
    if (on) juce::DropShadow (vivid.withAlpha (0.75f), 14, {}).drawForPath (g, shape);

    juce::ColourGradient body = on
        ? juce::ColourGradient (juce::Colour (0xff8a3df0), r.getX(), r.getY(), juce::Colour (0xff3a0f78), r.getX(), r.getBottom(), false)
        : juce::ColourGradient (juce::Colour (0xff2e2637), r.getX(), r.getY(), juce::Colour (0xff121016), r.getX(), r.getBottom(), false);
    if (down) body = juce::ColourGradient (body.getColour (1), r.getX(), r.getY(), body.getColour (0), r.getX(), r.getBottom(), false);
    g.setGradientFill (body);
    g.fillPath (shape);

    if (highlighted && ! on) { g.setColour (purple.withAlpha (0.18f)); g.fillPath (shape); }

    g.setColour (juce::Colours::white.withAlpha (on ? 0.25f : 0.10f));   // top bevel
    g.drawHorizontalLine ((int) r.getY() + 1, r.getX() + cr, r.getRight() - cr);
    g.setColour (on ? juce::Colour (0xffd9a8ff) : juce::Colour (0xff3a3046));
    g.strokePath (shape, juce::PathStrokeType (on ? 1.4f : 1.0f));
    if (! b.isEnabled()) { g.setColour (juce::Colours::black.withAlpha (0.45f)); g.fillPath (shape); }
}

void CompManLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool down)
{
    const bool on = b.getToggleState();
    auto r = b.getLocalBounds().toFloat().translated (0.0f, down ? 1.0f : 0.0f);
    g.setFont (juce::FontOptions (juce::jmin (14.0f, r.getHeight() * 0.5f), juce::Font::bold));
    g.setColour ((on ? juce::Colours::white : text).withAlpha (b.isEnabled() ? 1.0f : 0.35f));
    g.drawText (b.getButtonText(), r, juce::Justification::centred);
}

void CompManLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool,
                                       int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0, 0, (float) width, (float) height).reduced (1.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff27202f), r.getX(), r.getY(),
                                             juce::Colour (0xff0a080d), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, 5.0f);
    auto lcd = r.reduced (2.5f);
    g.setColour (glass);
    g.fillRoundedRectangle (lcd, 3.5f);
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.7f), lcd.getX(), lcd.getY(),
                                             juce::Colours::transparentBlack, lcd.getX(), lcd.getY() + 6.0f, false));
    g.fillRoundedRectangle (lcd, 3.5f);
    g.setColour (box.hasKeyboardFocus (true) || box.isMouseOver (true) ? vivid : juce::Colour (0xff3a2e48));
    g.drawRoundedRectangle (lcd, 3.5f, 1.0f);

    // chevron
    const float ax = lcd.getRight() - 14.0f, ay = lcd.getCentreY();
    juce::Path arrow;
    arrow.startNewSubPath (ax - 4.0f, ay - 2.0f); arrow.lineTo (ax, ay + 2.5f); arrow.lineTo (ax + 4.0f, ay - 2.0f);
    g.setColour (glow.withAlpha (box.isEnabled() ? 1.0f : 0.3f));
    g.strokePath (arrow, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void CompManLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (8, 1, box.getWidth() - 28, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
    label.setColour (juce::Label::textColourId, box.isEnabled() ? text : textDim);
}

juce::Font CompManLookAndFeel::getComboBoxFont (juce::ComboBox& box)
{
    return juce::Font (juce::FontOptions (juce::jmin (14.5f, (float) box.getHeight() * 0.55f), juce::Font::bold));
}

juce::Label* CompManLookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (juce::FontOptions (13.5f, juce::Font::bold));
    l->setColour (juce::Label::textColourId, text);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::textWhenEditingColourId, juce::Colours::white);
    l->setColour (juce::Label::backgroundWhenEditingColourId, glass);
    l->setColour (juce::Label::outlineWhenEditingColourId, glow);
    return l;
}
