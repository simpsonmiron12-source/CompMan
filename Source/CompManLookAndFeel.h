#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// OCR Audio hardware palette: black anodised metal with deep purple illumination.
namespace CompManColours
{
    const juce::Colour background   { 0xff07060b };
    const juce::Colour panel        { 0xff120c1c };
    const juce::Colour panelEdge    { 0xff2a1940 };
    const juce::Colour deepPurple   { 0xff4a148c };
    const juce::Colour purple       { 0xff7b2cbf };
    const juce::Colour glow         { 0xffc77dff };
    const juce::Colour hotGlow      { 0xffe4b8ff };
    const juce::Colour text         { 0xfff3eeff };   // near-white, high contrast like hardware legends
    const juce::Colour vivid        { 0xffa855ff };   // saturated violet for arcs, LEDs, rims
    const juce::Colour textDim      { 0xffa596c2 };
    const juce::Colour grLine       { 0xffff5fd2 };
    const juce::Colour metalHi      { 0xff3a3046 };
    const juce::Colour metalLo      { 0xff0e0b13 };
    const juce::Colour glass        { 0xff05040a };
}

// Shared drawing for the hardware look.
namespace CompManGfx
{
    // Recessed display with bezel, glass and reflection. Returns the inner glass area.
    juce::Rectangle<float> drawScreen (juce::Graphics&, juce::Rectangle<float> bounds, const juce::String& title = {});
    void drawGlassReflection (juce::Graphics&, juce::Rectangle<float> glassArea);   // call last, over the content

    // Raised machined plate with an engraved title. Returns the area below the title.
    juce::Rectangle<float> drawPlate (juce::Graphics&, juce::Rectangle<float> bounds, const juce::String& title = {});

    void drawScrew (juce::Graphics&, juce::Point<float> centre, float radius, float angle);
    void drawEngravedText (juce::Graphics&, const juce::String&, juce::Rectangle<float>, juce::Justification, float size);
    void drawGlowLine (juce::Graphics&, juce::Line<float>, juce::Colour, float thickness);
    juce::Image makeBrushedMetal (int width, int height);
}

class CompManLookAndFeel : public juce::LookAndFeel_V4
{
public:
    CompManLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider&) override;

    void drawToggleButton (juce::Graphics&, juce::ToggleButton&,
                           bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;

    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;

    juce::Label* createSliderTextBox (juce::Slider&) override;
};
