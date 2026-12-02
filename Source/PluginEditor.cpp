#include "PluginEditor.h"
#include "BinaryData.h"

using namespace CompManColours;
using CompManGfx::drawScreen;
using CompManGfx::drawGlassReflection;

namespace
{
    float dbToY (float db, float lo, float hi, juce::Rectangle<float> r)
    {
        return juce::jmap (juce::jlimit (lo, hi, db), lo, hi, r.getBottom(), r.getY());
    }

    void drawGrid (juce::Graphics& g, juce::Rectangle<float> r, int nx, int ny)
    {
        g.setColour (deepPurple.withAlpha (0.28f));
        for (int i = 1; i < nx; ++i) g.drawVerticalLine ((int) (r.getX() + r.getWidth() * (float) i / (float) nx), r.getY(), r.getBottom());
        for (int i = 1; i < ny; ++i) g.drawHorizontalLine ((int) (r.getY() + r.getHeight() * (float) i / (float) ny), r.getX(), r.getRight());
    }

    void strokeGlow (juce::Graphics& g, const juce::Path& p, juce::Colour c, float w)
    {
        g.setColour (c.withAlpha (0.12f)); g.strokePath (p, juce::PathStrokeType (w * 5.0f));
        g.setColour (c.withAlpha (0.28f)); g.strokePath (p, juce::PathStrokeType (w * 2.4f));
        g.setColour (c);                   g.strokePath (p, juce::PathStrokeType (w));
    }
}

//==============================================================================
// MorphPad
//==============================================================================
MorphPad::MorphPad (juce::RangedAudioParameter& x, juce::RangedAudioParameter& y)
    : xAttach (x, [this] (float v) { xVal = v; repaint(); }),
      yAttach (y, [this] (float v) { yVal = v; repaint(); })
{
    xAttach.sendInitialUpdate();
    yAttach.sendInitialUpdate();
    setTooltip ("Morph Pad: drag to blend VCA, FET, Opto and Vari-Mu behaviour. Double-click to centre.");
}

juce::Rectangle<float> MorphPad::padArea() const
{
    return getLocalBounds().toFloat().reduced (20.0f).withTrimmedTop (12.0f).withTrimmedBottom (14.0f);
}

void MorphPad::paint (juce::Graphics& g)
{
    const auto glassR = drawScreen (g, getLocalBounds().toFloat(), "CHARACTER MORPH");
    const auto r = padArea();
    drawGrid (g, r, 4, 4);
    g.setColour (purple.withAlpha (0.35f));
    g.drawRect (r, 1.0f);

    g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    auto corner = [&] (const char* name, float cx, float cy)
    {
        const float d = std::hypot (xVal - cx, yVal - cy);
        g.setColour (glow.withAlpha (juce::jlimit (0.3f, 1.0f, 1.05f - d)));
        auto box = juce::Rectangle<float> (70.0f, 13.0f);
        const float px = cx < 0.5f ? r.getX() + 4.0f : r.getRight() - 74.0f;
        const float py = cy < 0.5f ? r.getBottom() - 16.0f : r.getY() + 3.0f;
        g.drawText (name, box.withPosition (px, py), cx < 0.5f ? juce::Justification::left : juce::Justification::right);
    };
    corner ("VCA", 0, 0); corner ("FET", 1, 0); corner ("OPTO", 0, 1); corner ("VARI-MU", 1, 1);

    const juce::Point<float> puck (r.getX() + xVal * r.getWidth(), r.getBottom() - yVal * r.getHeight());
    g.saveState();
    g.reduceClipRegion (glassR.toNearestInt());                  // keep the glow inside the screen
    g.setColour (glow.withAlpha (0.25f));
    g.drawHorizontalLine ((int) puck.y, r.getX(), r.getRight());
    g.drawVerticalLine ((int) puck.x, r.getY(), r.getBottom());
    juce::ColourGradient halo (glow.withAlpha (0.55f), puck, glow.withAlpha (0.0f), puck.translated (55.0f, 0.0f), true);
    g.setGradientFill (halo);
    g.fillEllipse (puck.x - 55.0f, puck.y - 55.0f, 110.0f, 110.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, puck.x, puck.y - 8.0f, purple, puck.x, puck.y + 8.0f, false));
    g.fillEllipse (puck.x - 7.0f, puck.y - 7.0f, 14.0f, 14.0f);
    g.setColour (hotGlow);
    g.drawEllipse (puck.x - 9.0f, puck.y - 9.0f, 18.0f, 18.0f, 1.5f);
    g.restoreState();

    const float w[4] = { (1 - xVal) * (1 - yVal), xVal * (1 - yVal), (1 - xVal) * yVal, xVal * yVal };
    const char* names[4] = { "VCA", "FET", "OPTO", "VARI-MU" };
    int a = 0; for (int i = 1; i < 4; ++i) if (w[i] > w[a]) a = i;
    int b = a == 0 ? 1 : 0; for (int i = 0; i < 4; ++i) if (i != a && w[i] > w[b]) b = i;
    juce::String readout = juce::String (juce::roundToInt (w[a] * 100)) + "% " + names[a];
    if (w[b] > 0.05f) readout << "  /  " << juce::roundToInt (w[b] * 100) << "% " << names[b];
    g.setColour (text);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.drawText (readout, glassR.withTrimmedBottom (2.0f).removeFromBottom (15.0f), juce::Justification::centred);
    drawGlassReflection (g, glassR);
}

void MorphPad::setFromMouse (juce::Point<float> pos)
{
    const auto r = padArea();
    xAttach.setValueAsPartOfGesture (juce::jlimit (0.0f, 1.0f, (pos.x - r.getX()) / r.getWidth()));
    yAttach.setValueAsPartOfGesture (juce::jlimit (0.0f, 1.0f, (r.getBottom() - pos.y) / r.getHeight()));
}

void MorphPad::mouseDown (const juce::MouseEvent& e) { xAttach.beginGesture(); yAttach.beginGesture(); setFromMouse (e.position); }
void MorphPad::mouseDrag (const juce::MouseEvent& e) { setFromMouse (e.position); }
void MorphPad::mouseUp (const juce::MouseEvent&)     { xAttach.endGesture(); yAttach.endGesture(); }
void MorphPad::mouseDoubleClick (const juce::MouseEvent&)
{
    xAttach.setValueAsCompleteGesture (0.5f);
    yAttach.setValueAsCompleteGesture (0.5f);
}

//==============================================================================
// HistoryScope
//==============================================================================
void HistoryScope::paint (juce::Graphics& g)
{
    const auto glassR = drawScreen (g, getLocalBounds().toFloat(), "DYNAMICS HISTORY");
    const auto r = glassR.reduced (10.0f, 8.0f).withTrimmedTop (14.0f);
    drawGrid (g, r, 8, 5);

    g.setFont (juce::FontOptions (10.5f));
    g.setColour (juce::Colour (0xffc9b8e6));
    for (float db : { -12.0f, -24.0f, -36.0f, -48.0f })
        g.drawText (juce::String ((int) db), juce::Rectangle<float> (r.getX() + 2.0f, dbToY (db, -60.0f, 0.0f, r) - 11.0f, 30.0f, 10.0f),
                    juce::Justification::left);

    const int N = CompManAudioProcessor::kHistorySize;
    const int start = proc.historyWrite.load (std::memory_order_acquire);
    juce::Path inFill, outLine, grPath;
    inFill.startNewSubPath (r.getX(), r.getBottom());
    for (int i = 0; i < N; ++i)
    {
        const auto& h = proc.history[(size_t) ((start + i) % N)];
        const float x = r.getX() + r.getWidth() * (float) i / (float) (N - 1);
        inFill.lineTo (x, dbToY (h.inDb, -60.0f, 0.0f, r));
        const float yo = dbToY (h.outDb, -60.0f, 0.0f, r);
        const float yg = juce::jmap (juce::jlimit (0.0f, 24.0f, h.grDb), 0.0f, 24.0f, r.getY(), r.getBottom());
        if (i == 0) { outLine.startNewSubPath (x, yo); grPath.startNewSubPath (x, yg); }
        else        { outLine.lineTo (x, yo);          grPath.lineTo (x, yg); }
    }
    inFill.lineTo (r.getRight(), r.getBottom());
    inFill.closeSubPath();

    g.setGradientFill (juce::ColourGradient (vivid.withAlpha (0.75f), r.getX(), r.getY(),
                                             deepPurple.withAlpha (0.12f), r.getX(), r.getBottom(), false));
    g.fillPath (inFill);
    strokeGlow (g, outLine, glow, 1.3f);
    strokeGlow (g, grPath, grLine, 1.6f);

    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    auto legend = glassR.reduced (10.0f, 6.0f).removeFromTop (13.0f);
    g.setColour (grLine);  g.drawText ("GAIN REDUCTION", legend, juce::Justification::topRight);
    g.setColour (glow);    g.drawText ("OUT        ", legend.withTrimmedRight (118.0f), juce::Justification::topRight);
    drawGlassReflection (g, glassR);
}

//==============================================================================
// TransferCurve
//==============================================================================
void TransferCurve::paint (juce::Graphics& g)
{
    static const char* modeNames[] = { "TRANSFER CURVE  -  COMPRESSOR", "TRANSFER CURVE  -  GATE", "TRANSFER CURVE  -  EXPANDER", "TRANSFER CURVE  -  DE-ESSER" };
    const auto glassR = drawScreen (g, getLocalBounds().toFloat(), modeNames[juce::jlimit (0, 3, (int) proc.apvts.getRawParameterValue (ParamID::mode)->load())]);
    auto r = glassR.reduced (14.0f, 10.0f).withTrimmedTop (14.0f);
    r = r.withSizeKeepingCentre (juce::jmin (r.getWidth(), r.getHeight()), juce::jmin (r.getWidth(), r.getHeight()));
    drawGrid (g, r, 6, 6);

    auto& s = proc.apvts;
    auto v = [&] (const char* id) { return s.getRawParameterValue (id)->load(); };
    const auto c = compman::blendCharacter (v (ParamID::morphX), v (ParamID::morphY));
    const float thr = v (ParamID::threshold), ratio = v (ParamID::ratio), knee = v (ParamID::knee) * c.kneeMul;
    const float range = v (ParamID::range), upward = v (ParamID::upward);

    g.setColour (textDim.withAlpha (0.4f));
    g.drawLine (r.getX(), r.getBottom(), r.getRight(), r.getY(), 1.0f);
    const float tx = juce::jmap (thr, -60.0f, 0.0f, r.getX(), r.getRight());
    g.setColour (purple.withAlpha (0.6f));
    g.drawVerticalLine ((int) tx, r.getY(), r.getBottom());

    juce::Path curvePath;
    for (int i = 0; i <= 120; ++i)
    {
        const float in = -60.0f + 60.0f * (float) i / 120.0f;
        const auto mode = (compman::DynMode) (int) v (ParamID::mode);
        float out = in - compman::computeStaticGrDb (mode, in, thr, ratio, knee, c.variMu, range);
        if (mode == compman::DynMode::Compressor && upward > 0.0f && in < thr)
            out += std::min (12.0f, upward * (thr - in) * 0.5f) * juce::jlimit (0.0f, 1.0f, (in + 70.0f) / 15.0f);
        const float x = juce::jmap (in, -60.0f, 0.0f, r.getX(), r.getRight());
        const float y = dbToY (out, -60.0f, 0.0f, r);
        if (i == 0) curvePath.startNewSubPath (x, y); else curvePath.lineTo (x, y);
    }
    strokeGlow (g, curvePath, glow, 2.0f);

    const float inDb = juce::Decibels::gainToDecibels (proc.engine.meterIn.load(), -100.0f);
    if (inDb > -60.0f)
    {
        const float outDb = inDb - proc.engine.meterGrDb.load();
        const float x = juce::jmap (juce::jmin (inDb, 0.0f), -60.0f, 0.0f, r.getX(), r.getRight());
        const float y = dbToY (outDb, -60.0f, 0.0f, r);
        g.setColour (hotGlow.withAlpha (0.35f)); g.fillEllipse (x - 8.0f, y - 8.0f, 16.0f, 16.0f);
        g.setColour (juce::Colours::white);      g.fillEllipse (x - 3.5f, y - 3.5f, 7.0f, 7.0f);
    }
    drawGlassReflection (g, glassR);
}

//==============================================================================
// Meters: segmented LED ladders
//==============================================================================
void Meters::update()
{
    const float in  = juce::Decibels::gainToDecibels (proc.engine.meterIn.load(),  -100.0f);
    const float out = juce::Decibels::gainToDecibels (proc.engine.meterOut.load(), -100.0f);
    const float gr  = proc.engine.meterGrDb.load();
    inDb  = juce::jmax (in,  inDb  - 1.0f);
    outDb = juce::jmax (out, outDb - 1.0f);
    grDb  = gr > grDb ? gr : grDb + (gr - grDb) * 0.25f;
    if (in  >= inHold)  { inHold = in;   holdIn = 45; }  else if (--holdIn  < 0) inHold  -= 0.8f;
    if (out >= outHold) { outHold = out; holdOut = 45; } else if (--holdOut < 0) outHold -= 0.8f;
}

void Meters::paint (juce::Graphics& g)
{
    const auto glassR = drawScreen (g, getLocalBounds().toFloat(), "LEVELS");
    auto r = glassR.reduced (8.0f, 8.0f).withTrimmedTop (14.0f);
    auto labels = r.removeFromBottom (14.0f);
    auto scale = r.removeFromLeft (24.0f);
    const float colW = r.getWidth() / 3.0f;
    constexpr int segs = 30;

    auto ladder = [&] (juce::Rectangle<float> col, float norm, float holdNorm, bool fromTop)
    {
        col = col.reduced (colW * 0.18f, 0.0f);
        const float segH = col.getHeight() / (float) segs;
        for (int i = 0; i < segs; ++i)
        {
            const float t = (float) i / (float) (segs - 1);                      // 0 bottom .. 1 top
            auto seg = juce::Rectangle<float> (col.getX(), fromTop ? col.getY() + segH * (float) i
                                                                   : col.getBottom() - segH * (float) (i + 1),
                                               col.getWidth(), segH).reduced (0.0f, 1.0f);
            const bool lit = (float) (i + 1) / (float) segs <= norm + 0.0001f;
            const bool held = ! fromTop && std::abs ((float) (i + 1) / (float) segs - holdNorm) < 0.5f / (float) segs;
            juce::Colour c = fromTop ? grLine : (t > 0.9f ? grLine : (t > 0.7f ? juce::Colour (0xffd9a8ff) : vivid));
            if (lit || held)
            {
                g.setColour (c.withAlpha (0.30f)); g.fillRoundedRectangle (seg.expanded (2.0f, 1.0f), 2.0f);
                g.setColour (c);                   g.fillRoundedRectangle (seg, 1.5f);
                g.setColour (juce::Colours::white.withAlpha (0.25f)); g.fillRect (seg.withHeight (1.0f));
            }
            else { g.setColour (c.withAlpha (0.10f)); g.fillRoundedRectangle (seg, 1.5f); }
        }
    };

    auto norm = [] (float db) { return juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f); };
    ladder (r.withWidth (colW),                       norm (inDb),  norm (inHold),  false);
    ladder (r.withWidth (colW).translated (colW, 0),  juce::jlimit (0.0f, 1.0f, grDb / 24.0f), 0.0f, true);
    ladder (r.withWidth (colW).translated (colW * 2, 0), norm (outDb), norm (outHold), false);

    g.setFont (juce::FontOptions (10.0f));
    g.setColour (juce::Colour (0xffc9b8e6));
    for (float db : { 0.0f, -6.0f, -12.0f, -24.0f, -36.0f, -48.0f })
        g.drawText (juce::String ((int) db), juce::Rectangle<float> (scale.getX(), dbToY (db, -60.0f, 0.0f, scale) - 5.0f, 22.0f, 10.0f),
                    juce::Justification::right);

    g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    g.setColour (juce::Colour (0xffd9a8ff));
    g.drawText ("IN",  labels.withX (r.getX()).withWidth (colW), juce::Justification::centred);
    g.setColour (grLine);
    g.drawText ("GR",  labels.withX (r.getX() + colW).withWidth (colW), juce::Justification::centred);
    g.setColour (juce::Colour (0xffd9a8ff));
    g.drawText ("OUT", labels.withX (r.getX() + colW * 2).withWidth (colW), juce::Justification::centred);
    drawGlassReflection (g, glassR);
}

//==============================================================================
// DuckView
//==============================================================================
void DuckView::update()
{
    const float d = proc.ducker.meterDuckDb.load();
    duckDb = d > duckDb ? d : duckDb + (d - duckDb) * 0.35f;
    ++frame;
}

void DuckView::paint (juce::Graphics& g)
{
    const auto glassR = drawScreen (g, getLocalBounds().toFloat());
    auto& s = proc.apvts;
    auto v = [&] (const char* id) { return s.getRawParameterValue (id)->load(); };
    const bool on = v (ParamID::duckOn) > 0.5f;
    const int source = (int) v (ParamID::duckSource);
    const float lo = v (ParamID::duckLow), hi = juce::jmax (v (ParamID::duckHigh), lo * 1.25f);
    const float depth = juce::jmax (1.0f, v (ParamID::duckDepth));

    auto r = glassR.reduced (12.0f, 8.0f);
    auto status = r.removeFromTop (16.0f);
    auto axis = r.removeFromBottom (13.0f);
    auto phaseBar = r.removeFromBottom (source == 1 ? 10.0f : 0.0f);
    auto plot = r.reduced (0.0f, 4.0f);
    auto xOf = [&] (float hz) { return plot.getX() + plot.getWidth() * std::log (hz / 20.0f) / std::log (1000.0f); };

    g.setFont (juce::FontOptions (9.0f));
    for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
    {
        const float x = xOf (f);
        g.setColour (deepPurple.withAlpha (0.35f));
        g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
        g.setColour (textDim);
        g.drawText (f >= 1000.0f ? juce::String ((int) (f / 1000.0f)) + "k" : juce::String ((int) f),
                    juce::Rectangle<float> (x - 15.0f, axis.getY(), 30.0f, 12.0f), juce::Justification::centred);
    }

    const float x0 = xOf (juce::jmax (20.0f, lo)), x1 = xOf (juce::jmin (20000.0f, hi));
    const float top = plot.getY() + 6.0f;
    const float dipY = top + (plot.getHeight() - 10.0f) * juce::jlimit (0.0f, 1.0f, duckDb / 36.0f);
    const float idleY = top + (plot.getHeight() - 10.0f) * juce::jlimit (0.0f, 1.0f, depth / 36.0f);
    const float edge = juce::jmin (14.0f, (x1 - x0) * 0.25f);
    const auto active = on ? glow : textDim;

    g.setColour (active.withAlpha (on ? 0.10f : 0.04f));
    g.fillRect (juce::Rectangle<float> (x0, top, x1 - x0, plot.getBottom() - top));
    g.setColour (active.withAlpha (0.3f));
    const float dashes[] = { 3.0f, 3.0f };
    g.drawDashedLine (juce::Line<float> (x0, idleY, x1, idleY), dashes, 2, 1.0f);

    juce::Path ghost;
    ghost.startNewSubPath (plot.getX(), top);
    ghost.lineTo (x0, top);
    ghost.cubicTo (x0 + edge, top, x0 + edge * 0.5f, dipY, x0 + edge, dipY);
    ghost.lineTo (x1 - edge, dipY);
    ghost.cubicTo (x1 - edge * 0.5f, dipY, x1 - edge, top, x1, top);
    ghost.lineTo (plot.getRight(), top);
    juce::Path fillPath (ghost);
    fillPath.lineTo (plot.getRight(), plot.getY()); fillPath.lineTo (plot.getX(), plot.getY()); fillPath.closeSubPath();
    g.setColour (grLine.withAlpha (on ? 0.35f : 0.0f));
    g.fillPath (fillPath);
    strokeGlow (g, ghost, active, 1.8f);

    g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    juce::String left;
    juce::Colour leftColour = textDim;
    if (proc.ducker.learning.load())          { left = (frame / 8) % 2 ? "LEARNING..." : "LISTENING..."; leftColour = glow; }
    else if (! on)                            left = "DUCK OFF";
    else if (source == 0)
    {
        left = proc.sidechainConnected.load() ? "GHOST DUCK  -  SIDECHAIN" : "NO SIDECHAIN ROUTED";
        leftColour = proc.sidechainConnected.load() ? glow : grLine;
    }
    else if (source == 1)
    {
        left = "GROOVE LOCK  " + s.getParameter (ParamID::grooveRate)->getCurrentValueAsText()
             + "  @ " + juce::String (proc.hostBpm.load(), 1) + " BPM" + (proc.hostPlaying.load() ? "" : "  (free run)");
        leftColour = glow;
    }
    else { left = "MIDI TRIGGERED"; leftColour = glow; }
    g.setColour (leftColour);
    g.drawText (left, status, juce::Justification::centredLeft);
    g.setColour (on ? juce::Colours::white : textDim);
    g.drawText (on ? "-" + juce::String (duckDb, 1) + " dB" : juce::String(), status, juce::Justification::centredRight);

    if (source == 1 && on)
    {
        auto bar = phaseBar.reduced (0.0f, 3.0f);
        g.setColour (juce::Colours::black);
        g.fillRoundedRectangle (bar, 2.0f);
        const float ph = proc.ducker.meterPhase.load();
        g.setGradientFill (juce::ColourGradient (deepPurple, bar.getX(), 0, glow, bar.getRight(), 0, false));
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * ph), 2.0f);
    }
    drawGlassReflection (g, glassR);
}

//==============================================================================
// RefView: Reference Match fingerprint display
//==============================================================================
void RefView::updateLive() { proc.analyseLive (yours, result); }

void RefView::paint (juce::Graphics& g)
{
    const auto glassR = drawScreen (g, getLocalBounds().toFloat(), "DYNAMICS FINGERPRINT");
    juce::String refName;
    const auto ref = proc.getReference (&refName);

    auto r = glassR.reduced (12.0f, 8.0f);
    auto head = r.removeFromTop (14.0f);
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    g.setColour (ref.valid ? hotGlow : textDim);
    g.drawText (ref.valid ? "REF: " + refName.toUpperCase() : "NO REFERENCE LOADED", head, juce::Justification::centredRight);

    // status + progress at the bottom
    auto statusRow = r.removeFromBottom (16.0f);
    auto legend = r.removeFromBottom (16.0f);
    r.removeFromTop (6.0f);

    // Match scores on the right
    auto scoreCol = r.removeFromRight (120.0f);
    auto score = [&] (const compman::Fingerprint& f)
    {
        if (! ref.valid || ! f.valid) return -1;
        return juce::roundToInt (100.0f * std::exp (-std::sqrt (compman::fingerprintDistance (f, ref)) / 5.0f));
    };
    const int sIn = score (yours), sOut = score (result);
    {
        auto sc = scoreCol.reduced (8.0f, 0.0f);
        g.setColour (textDim);
        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        g.drawText ("MATCH", sc.removeFromTop (14.0f), juce::Justification::centred);
        juce::GlyphArrangement ga;
        const juce::String big = sOut >= 0 ? juce::String (sOut) + "%" : "--";
        ga.addJustifiedText (juce::Font (juce::FontOptions (34.0f, juce::Font::bold)), big, sc.getX(), sc.getY() + 30.0f,
                             sc.getWidth(), juce::Justification::centred);
        juce::Path p; ga.createPath (p);
        juce::DropShadow (glow.withAlpha (0.8f), 14, {}).drawForPath (g, p);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0, sc.getY(), glow, 0, sc.getY() + 34.0f, false));
        g.fillPath (p);
        sc.removeFromTop (40.0f);
        g.setFont (juce::FontOptions (9.5f));
        g.setColour (textDim);
        g.drawText ("YOUR TRACK IN: " + (sIn >= 0 ? juce::String (sIn) + "%" : juce::String ("--")), sc.removeFromTop (14.0f),
                    juce::Justification::centred);
        g.drawText ("HEARD: " + juce::String (proc.capturedSeconds(), 1) + " s", sc.removeFromTop (14.0f), juce::Justification::centred);
    }

    // Three metric rows, each with REF / YOURS / RESULT bars
    struct Metric { const char* name; float ref, in, out, maxV; };
    const Metric metrics[3] = {
        { "CREST", ref.crestDb, yours.crestDb, result.crestDb, 30.0f },
        { "PUNCH", ref.punchDb, yours.punchDb, result.punchDb, 20.0f },
        { "RANGE", ref.rangeDb, yours.rangeDb, result.rangeDb, 20.0f } };
    const float rowH = r.getHeight() / 3.0f;
    for (int m = 0; m < 3; ++m)
    {
        auto row = r.removeFromTop (rowH).reduced (0.0f, 3.0f);
        auto label = row.removeFromLeft (52.0f);
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.setColour (text);
        g.drawText (metrics[m].name, label, juce::Justification::centredLeft);
        auto values = row.removeFromRight (128.0f);
        const float bh = juce::jmin (6.0f, row.getHeight() / 3.6f);
        const float vals[3] = { metrics[m].ref, metrics[m].in, metrics[m].out };
        const bool valid[3] = { ref.valid, yours.valid, result.valid };
        const juce::Colour cols[3] = { glow, textDim, grLine };
        for (int k = 0; k < 3; ++k)
        {
            auto bar = juce::Rectangle<float> (row.getX(), row.getCentreY() - bh * 1.6f + (float) k * bh * 1.15f, row.getWidth(), bh * 0.85f);
            g.setColour (juce::Colours::black);
            g.fillRoundedRectangle (bar, 2.0f);
            if (valid[k])
            {
                auto fill = bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, vals[k] / metrics[m].maxV));
                g.setColour (cols[k].withAlpha (0.3f)); g.fillRoundedRectangle (fill.expanded (0.0f, 1.5f), 2.0f);
                g.setColour (cols[k]);                  g.fillRoundedRectangle (fill, 2.0f);
            }
        }
        g.setFont (juce::FontOptions (9.5f));
        juce::String txt;
        for (int k = 0; k < 3; ++k) txt << (valid[k] ? juce::String (vals[k], 1) : juce::String ("--")) << (k < 2 ? "  /  " : " dB");
        if (m == 0 && ! result.valid && yours.valid)
        {
            g.setColour (grLine.withAlpha (0.8f));
            g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
            g.drawText ("MEASURING RESULT...", row, juce::Justification::centredRight);
        }
        g.setColour (text);
        g.drawText (txt, values, juce::Justification::centredRight);
    }

    // Legend
    g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
    float lx = legend.getX();
    for (auto [name, col] : { std::pair<const char*, juce::Colour> { "REFERENCE", glow }, { "YOUR TRACK (IN)", textDim }, { "RESULT (OUT)", grLine } })
    {
        g.setColour (col);
        g.fillRoundedRectangle (lx, legend.getCentreY() - 3.0f, 10.0f, 6.0f, 2.0f);
        g.drawText (name, juce::Rectangle<float> (lx + 14.0f, legend.getY(), 120.0f, legend.getHeight()), juce::Justification::centredLeft);
        lx += 130.0f;
    }

    // Status / progress
    const auto state = proc.getJobState();
    if (state != CompManAudioProcessor::JobState::Idle)
    {
        auto bar = statusRow.removeFromRight (180.0f).reduced (0.0f, 4.0f);
        g.setColour (juce::Colours::black);
        g.fillRoundedRectangle (bar, 3.0f);
        auto fill = bar.withWidth (bar.getWidth() * proc.getJobProgress());
        g.setColour (glow.withAlpha (0.3f)); g.fillRoundedRectangle (fill.expanded (0.0f, 2.0f), 3.0f);
        g.setGradientFill (juce::ColourGradient (deepPurple, bar.getX(), 0, glow, bar.getRight(), 0, false));
        g.fillRoundedRectangle (fill, 3.0f);
    }
    g.setColour (hotGlow);
    g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    g.drawText (proc.getStatusMessage(), statusRow, juce::Justification::centredLeft);
    drawGlassReflection (g, glassR);
}

//==============================================================================
// LoudnessView
//==============================================================================
void LoudnessView::paint (juce::Graphics& g)
{
    const auto glassR = drawScreen (g, getLocalBounds().toFloat(), "LOUDNESS  (EBU R128 / ITU BS.1770)");
    auto& m = proc.loudness;
    const float M = m.momentary.load(), S = m.shortTerm.load(), I = m.integrated.load();
    const float lra = m.loudnessRange.load(), tp = m.truePeakDb.load(), target = proc.targetLufs();

    auto r = glassR.reduced (12.0f, 8.0f).withTrimmedTop (14.0f);
    auto readouts = r.removeFromLeft (360.0f);
    r.removeFromLeft (12.0f);

    auto big = [&] (juce::Rectangle<float> area, const char* label, float value, float size, juce::Colour col)
    {
        g.setColour (juce::Colour (0xffd9cdef));
        g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        g.drawText (label, area.removeFromTop (15.0f), juce::Justification::centred);
        const juce::String txt = value > -70.0f ? juce::String (value, 1) : juce::String ("--.-");
        juce::GlyphArrangement ga;
        ga.addJustifiedText (juce::Font (juce::FontOptions (size, juce::Font::bold)), txt, area.getX(), area.getY() + size * 0.95f,
                             area.getWidth(), juce::Justification::centred);
        juce::Path pth; ga.createPath (pth);
        juce::DropShadow (col.withAlpha (0.7f), 12, {}).drawForPath (g, pth);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0, area.getY(), col, 0, area.getY() + size, false));
        g.fillPath (pth);
        g.setColour (juce::Colour (0xffc9b8e6));
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.drawText ("LUFS", area.withTrimmedTop (size + 6.0f).removeFromTop (13.0f), juce::Justification::centred);
    };
    auto top = readouts.removeFromTop (readouts.getHeight() * 0.62f);
    const float cw = top.getWidth() / 3.0f;
    big (top.removeFromLeft (cw), "MOMENTARY", M, 27.0f, glow);
    big (top.removeFromLeft (cw), "SHORT-TERM", S, 32.0f, hotGlow);
    big (top, "INTEGRATED", I, 27.0f, glow);

    // LRA / true peak / target gap
    auto row = readouts.reduced (0.0f, 4.0f);
    const float w3 = row.getWidth() / 3.0f;
    auto small = [&] (juce::Rectangle<float> a, const char* label, const juce::String& v, juce::Colour col)
    {
        g.setColour (juce::Colours::black); g.fillRoundedRectangle (a.reduced (3.0f, 0.0f), 4.0f);
        g.setColour (juce::Colour (0xffc9b8e6)); g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.drawText (label, a.removeFromTop (a.getHeight() * 0.42f), juce::Justification::centredBottom);
        g.setColour (col); g.setFont (juce::FontOptions (15.5f, juce::Font::bold));
        g.drawText (v, a, juce::Justification::centred);
    };
    small (row.removeFromLeft (w3), "RANGE (LRA)", juce::String (lra, 1) + " LU", text);
    small (row.removeFromLeft (w3), "TRUE PEAK", tp > -99.0f ? juce::String (tp, 1) + " dBTP" : juce::String ("--"),
           tp > -1.0f ? grLine : text);
    const float ref = I > -70.0f && m.integratedSeconds.load() >= 10.0f ? I : S;
    small (row, "TO TARGET", ref > -70.0f ? juce::String (target - ref, 1) + " dB" : juce::String ("--"),
           ref > -70.0f && std::abs (target - ref) <= 1.0f ? juce::Colour (0xff7dffb0) : hotGlow);

    // 60 s short-term graph
    auto graph = r;
    drawGrid (g, graph, 6, 4);
    auto yOf = [&] (float l) { return juce::jmap (juce::jlimit (-40.0f, 0.0f, l), -40.0f, 0.0f, graph.getBottom(), graph.getY()); };
    g.setFont (juce::FontOptions (8.5f));
    g.setColour (textDim);
    for (float l : { -10.0f, -20.0f, -30.0f })
        g.drawText (juce::String ((int) l), juce::Rectangle<float> (graph.getX() + 2.0f, yOf (l) - 10.0f, 30.0f, 10.0f), juce::Justification::left);

    const int N = compman::LoudnessMeter::kHistory;
    const int start = m.historyWrite.load (std::memory_order_acquire);
    juce::Path line, area;
    bool begun = false;
    for (int i = 0; i < N; ++i)
    {
        const float v = m.history[(size_t) ((start + i) % N)];
        if (v <= -70.0f) { begun = false; continue; }
        const float x = graph.getX() + graph.getWidth() * (float) i / (float) (N - 1);
        if (! begun) { line.startNewSubPath (x, yOf (v)); begun = true; } else line.lineTo (x, yOf (v));
    }
    area = line;
    if (! line.isEmpty())
    {
        auto b = line.getBounds();
        area.lineTo (b.getRight(), graph.getBottom()); area.lineTo (b.getX(), graph.getBottom()); area.closeSubPath();
        g.setGradientFill (juce::ColourGradient (purple.withAlpha (0.45f), 0, graph.getY(), deepPurple.withAlpha (0.05f), 0, graph.getBottom(), false));
        g.fillPath (area);
        strokeGlow (g, line, glow, 1.4f);
    }
    const float ty = yOf (target);
    const float dashes[] = { 5.0f, 4.0f };
    g.setColour (juce::Colour (0xff7dffb0).withAlpha (0.85f));
    g.drawDashedLine (juce::Line<float> (graph.getX(), ty, graph.getRight(), ty), dashes, 2, 1.2f);
    g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
    g.drawText ("TARGET " + juce::String ((int) target), juce::Rectangle<float> (graph.getRight() - 90.0f, ty - 13.0f, 88.0f, 12.0f),
                juce::Justification::right);
    g.setColour (textDim);
    g.drawText ("SHORT-TERM  -  LAST 60 s", graph.removeFromBottom (12.0f), juce::Justification::centredRight);
    drawGlassReflection (g, glassR);
}

//==============================================================================
// CoachView
//==============================================================================
CoachView::CoachView()
{
    for (size_t i = 0; i < fixButtons.size(); ++i)
    {
        addChildComponent (fixButtons[i]);
        fixButtons[i].setTooltip ("Apply this fix (one Undo step)");
        fixButtons[i].onClick = [this, i] { if (i < tips.size() && onFix) onFix (tips[i]); };
    }
}

int CoachView::warningCount() const
{
    return (int) std::count_if (tips.begin(), tips.end(), [] (const compman::CoachTip& t) { return t.level == compman::CoachTip::Level::Warn; });
}

void CoachView::setTips (std::vector<compman::CoachTip> newTips)
{
    tips = std::move (newTips);
    for (size_t i = 0; i < fixButtons.size(); ++i)
    {
        const bool show = i < tips.size() && ! tips[i].fix.empty();
        fixButtons[i].setVisible (show);
        if (show) fixButtons[i].setButtonText ("FIX:  " + juce::String (tips[i].fixLabel));
    }
    repaint();
}

juce::Rectangle<float> CoachView::rowArea (int i) const
{
    auto r = getLocalBounds().toFloat().reduced (7.0f).reduced (10.0f, 6.0f).withTrimmedTop (14.0f);
    const float h = r.getHeight() / 4.0f;
    return { r.getX(), r.getY() + h * (float) i, r.getWidth(), h };
}

void CoachView::resized()
{
    for (int i = 0; i < (int) fixButtons.size(); ++i)
    {
        auto row = rowArea (i).reduced (0.0f, 4.0f);
        fixButtons[(size_t) i].setBounds (row.removeFromRight (190.0f).toNearestInt());
    }
}

void CoachView::paint (juce::Graphics& g)
{
    const auto glassR = drawScreen (g, getLocalBounds().toFloat(), "COMP COACH");
    if (tips.empty())
    {
        g.setColour (textDim);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText ("Nothing to fix - CompMan is set transparent.", glassR, juce::Justification::centred);
    }
    for (int i = 0; i < (int) tips.size(); ++i)
    {
        const auto& t = tips[(size_t) i];
        auto row = rowArea (i).reduced (0.0f, 3.0f);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (row, 5.0f);
        const juce::Colour c = t.level == compman::CoachTip::Level::Warn ? grLine
                             : t.level == compman::CoachTip::Level::Good ? juce::Colour (0xff7dffb0) : glow;
        auto led = juce::Rectangle<float> (row.getX() + 10.0f, row.getCentreY() - 5.0f, 10.0f, 10.0f);
        g.setColour (c.withAlpha (0.3f)); g.fillEllipse (led.expanded (5.0f));
        g.setColour (c); g.fillEllipse (led);

        auto textArea = row.withTrimmedLeft (30.0f).withTrimmedRight (t.fix.empty() ? 10.0f : 200.0f);
        g.setColour (c);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText (juce::String (t.title).toUpperCase(), textArea.removeFromLeft (250.0f), juce::Justification::centredLeft);
        g.setColour (text);
        g.setFont (juce::FontOptions (12.5f));
        g.drawFittedText (juce::String (t.text), textArea.toNearestInt(), juce::Justification::centredLeft, 2, 0.95f);
    }
    drawGlassReflection (g, glassR);
}

//==============================================================================
// ScFilterView: what the detector hears
//==============================================================================
void ScFilterView::paint (juce::Graphics& g)
{
    const auto glassR = drawScreen (g, getLocalBounds().toFloat(), "SIDECHAIN EQ  -  WHAT THE DETECTOR HEARS");
    auto r = glassR.reduced (12.0f, 8.0f).withTrimmedTop (14.0f);
    auto axis = r.removeFromBottom (12.0f);
    auto v = [&] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
    const double sr = 48000.0;
    const float hpf = v (ParamID::scHpf), lpf = v (ParamID::scLpf), eqF = v (ParamID::scEqFreq), eqG = v (ParamID::scEqGain);
    const bool deess = (int) v (ParamID::mode) == 3;
    const float dsF = v (ParamID::deessFreq);

    compman::Biquad lp, bell, ds;
    lp.set (compman::Biquad::Type::LowPass, sr, lpf, 0.7071);
    bell.setPeak (sr, eqF, 1.0, eqG);
    ds.set (compman::Biquad::Type::HighPass, sr, dsF, 0.7071);
    const double rc = 1.0 / (2.0 * juce::MathConstants<double>::pi * hpf), a = rc / (rc + 1.0 / sr);

    auto xOf = [&] (float hz) { return r.getX() + r.getWidth() * std::log (hz / 20.0f) / std::log (1000.0f); };
    auto yOf = [&] (float db) { return juce::jmap (juce::jlimit (-30.0f, 15.0f, db), -30.0f, 15.0f, r.getBottom(), r.getY()); };

    g.setFont (juce::FontOptions (9.0f));
    for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
    {
        g.setColour (deepPurple.withAlpha (0.35f));
        g.drawVerticalLine ((int) xOf (f), r.getY(), r.getBottom());
        g.setColour (textDim);
        g.drawText (f >= 1000.0f ? juce::String ((int) (f / 1000.0f)) + "k" : juce::String ((int) f),
                    juce::Rectangle<float> (xOf (f) - 15.0f, axis.getY(), 30.0f, 12.0f), juce::Justification::centred);
    }
    g.setColour (textDim.withAlpha (0.5f));
    g.drawHorizontalLine ((int) yOf (0.0f), r.getX(), r.getRight());

    juce::Path curve;
    for (int i = 0; i <= 200; ++i)
    {
        const float hz = 20.0f * std::pow (1000.0f, (float) i / 200.0f);
        const double w = 2.0 * juce::MathConstants<double>::pi * hz / sr;
        // one-pole high-pass magnitude, applied twice
        const double nr = 1.0 - std::cos (w), ni = std::sin (w), dr = 1.0 - a * std::cos (w), di = a * std::sin (w);
        const double hpMag = a * std::sqrt ((nr * nr + ni * ni) / (dr * dr + di * di));
        float db = (float) (2.0 * 20.0 * std::log10 (std::max (1.0e-9, hpMag)));
        if (lpf < 19500.0f)       db += lp.magnitudeDb (sr, hz);
        if (std::abs (eqG) > 0.05f) db += bell.magnitudeDb (sr, hz);
        if (deess)                db += 2.0f * ds.magnitudeDb (sr, hz);
        const float x = xOf (hz), y = yOf (db);
        if (i == 0) curve.startNewSubPath (x, y); else curve.lineTo (x, y);
    }
    juce::Path fill (curve);
    fill.lineTo (r.getRight(), r.getBottom()); fill.lineTo (r.getX(), r.getBottom()); fill.closeSubPath();
    g.setGradientFill (juce::ColourGradient (purple.withAlpha (0.35f), 0, r.getY(), deepPurple.withAlpha (0.03f), 0, r.getBottom(), false));
    g.fillPath (fill);
    strokeGlow (g, curve, deess ? grLine : glow, 1.8f);

    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    g.setColour (deess ? grLine : hotGlow);
    g.drawText (deess ? "DE-ESSER: LISTENING ABOVE " + juce::String (dsF / 1000.0f, 1) + " kHz" : juce::String ("DETECTOR FILTER"),
                glassR.reduced (10.0f, 6.0f).removeFromTop (12.0f), juce::Justification::topRight);
    drawGlassReflection (g, glassR);
}

//==============================================================================
// PRO page: signal chain
//==============================================================================
void ChainView::paint (juce::Graphics& g)
{
    const auto glassR = drawScreen (g, getLocalBounds().toFloat(), "SIGNAL CHAIN");
    auto r = glassR.reduced (10.0f, 8.0f).withTrimmedTop (16.0f);
    auto v = [&] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
    const bool eqOn = v (ParamID::eqOn) > 0.5f, eqPost = v (ParamID::eqPos) > 0.5f;
    const char* transformers[4] = { "", "NICKEL", "IRON", "STEEL" };
    const char* topo[3] = { "MORPH", "FEED-FWD", "FEEDBACK" };
    const int tr = (int) v (ParamID::transformer);

    struct Stage { juce::String name, sub; bool on; };
    std::vector<Stage> stages {
        { "EQ", "PRE", eqOn && ! eqPost },
        { "OPTO", "2:1", v (ParamID::optoOn) > 0.5f },
        { "COMP", topo[juce::jlimit (0, 2, (int) v (ParamID::topology))], true },
        { "M-BAND", "3 BAND", v (ParamID::mbOn) > 0.5f },
        { "EQ", "POST", eqOn && eqPost },
        { "XFMR", tr > 0 ? transformers[tr] : "OFF", tr > 0 },
        { "OUT", v (ParamID::clip) > 0.5f ? "CLIP" : "", true } };

    auto row = r.removeFromTop (r.getHeight() * 0.62f);
    const float w = row.getWidth() / (float) stages.size();
    for (size_t i = 0; i < stages.size(); ++i)
    {
        auto box = juce::Rectangle<float> (row.getX() + w * (float) i, row.getY(), w, row.getHeight()).reduced (4.0f, 6.0f);
        const auto& s = stages[i];
        if (s.on)
        {
            g.setColour (vivid.withAlpha (0.18f)); g.fillRoundedRectangle (box.expanded (2.0f), 6.0f);
            g.setGradientFill (juce::ColourGradient (purple.withAlpha (0.85f), box.getX(), box.getY(),
                                                     deepPurple.withAlpha (0.7f), box.getX(), box.getBottom(), false));
        }
        else g.setColour (panel);
        g.fillRoundedRectangle (box, 5.0f);
        g.setColour (s.on ? glow : panelEdge); g.drawRoundedRectangle (box, 5.0f, s.on ? 1.4f : 1.0f);
        g.setColour (s.on ? text : textDim.withAlpha (0.6f));
        g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        g.drawText (s.name, box.withTrimmedBottom (box.getHeight() * 0.45f), juce::Justification::centredBottom);
        g.setFont (juce::FontOptions (8.5f, juce::Font::bold));
        g.drawText (s.sub, box.withTrimmedTop (box.getHeight() * 0.58f), juce::Justification::centredTop);
        if (i + 1 < stages.size())
        {
            g.setColour (textDim);
            const float y = box.getCentreY(), x = box.getRight() + 1.0f;
            g.drawArrow (juce::Line<float> (x, y, x + 6.0f, y), 1.0f, 5.0f, 5.0f);
        }
    }

    // Opto gain-reduction bar + active extras
    optoGr = juce::jmax (proc.engine.meterOptoGr.load(), optoGr * 0.85f);
    r.removeFromTop (4.0f);
    auto bar = r.removeFromTop (12.0f);
    g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
    g.setColour (textDim); g.drawText ("OPTO GR", bar.removeFromLeft (56.0f), juce::Justification::centredLeft);
    auto track = bar.reduced (0.0f, 2.0f);
    g.setColour (panel); g.fillRoundedRectangle (track, 3.0f);
    g.setColour (grLine); g.fillRoundedRectangle (track.withWidth (track.getWidth() * juce::jlimit (0.0f, 1.0f, optoGr / 12.0f)), 3.0f);
    r.removeFromTop (4.0f);

    juce::StringArray extras;
    if (v (ParamID::dualRelease) > 0.5f) extras.add ("DUAL RELEASE");
    if (v (ParamID::autoThresh) > 0.5f)  extras.add ("AUTO THRESHOLD");
    const int tilt = (int) v (ParamID::detTilt);
    if (tilt > 0) extras.add (tilt == 1 ? "TILT MED" : "TILT STRONG");
    if (v (ParamID::delta) > 0.5f)      extras.add ("DELTA - HEARING ONLY WHAT'S REMOVED");
    g.setColour (v (ParamID::delta) > 0.5f ? grLine : hotGlow);
    g.drawFittedText (extras.isEmpty() ? juce::String ("CLASSIC SINGLE-STAGE") : extras.joinIntoString ("  /  "),
                      r.toNearestInt(), juce::Justification::centredLeft, 1);
    drawGlassReflection (g, glassR);
}

//==============================================================================
// EQ page
//==============================================================================
namespace
{
    struct EqBand { const char* hz; const char* db; const char* q; };
    const EqBand eqBands[4] = { { ParamID::eqLowHz, ParamID::eqLowDb, nullptr }, { ParamID::eqLmHz, ParamID::eqLmDb, ParamID::eqLmQ },
                                { ParamID::eqHmHz, ParamID::eqHmDb, ParamID::eqHmQ }, { ParamID::eqHighHz, ParamID::eqHighDb, nullptr } };
    constexpr float eqRangeDb = 18.0f;
}

juce::Rectangle<float> EqView::plotArea() const
{
    return getLocalBounds().toFloat().reduced (10.0f, 8.0f).withTrimmedTop (18.0f).withTrimmedBottom (12.0f);
}
float EqView::xOf (float hz) const  { auto r = plotArea(); return r.getX() + r.getWidth() * std::log (hz / 20.0f) / std::log (1000.0f); }
float EqView::hzOf (float x) const  { auto r = plotArea(); return 20.0f * std::pow (1000.0f, juce::jlimit (0.0f, 1.0f, (x - r.getX()) / r.getWidth())); }
float EqView::yOf (float db) const  { auto r = plotArea(); return juce::jmap (juce::jlimit (-eqRangeDb, eqRangeDb, db), -eqRangeDb, eqRangeDb, r.getBottom(), r.getY()); }
float EqView::dbOf (float y) const  { auto r = plotArea(); return juce::jmap (y, r.getBottom(), r.getY(), -eqRangeDb, eqRangeDb); }

juce::Point<float> EqView::nodePos (int b) const
{
    auto v = [&] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
    return { xOf (v (eqBands[b].hz)), yOf (v (eqBands[b].db)) };
}

int EqView::nodeAt (juce::Point<float> p) const
{
    int best = -1; float bestD = 16.0f;
    for (int b = 0; b < 4; ++b)
        if (const float d = nodePos (b).getDistanceFrom (p); d < bestD) { bestD = d; best = b; }
    return best;
}

void EqView::setParam (const char* id, float value)
{
    auto* prm = proc.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

void EqView::mouseDown (const juce::MouseEvent& e)
{
    dragging = nodeAt (e.position);
    if (dragging < 0) return;
    proc.undoManager.beginNewTransaction ("EQ band");
    for (auto* id : { eqBands[dragging].hz, eqBands[dragging].db }) proc.apvts.getParameter (id)->beginChangeGesture();
    if (proc.apvts.getRawParameterValue (ParamID::eqOn)->load() < 0.5f) setParam (ParamID::eqOn, 1.0f);   // grabbing a node turns the EQ on
}

void EqView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0) return;
    setParam (eqBands[dragging].hz, hzOf (e.position.x));
    setParam (eqBands[dragging].db, dbOf (e.position.y));
    repaint();
}

void EqView::mouseUp (const juce::MouseEvent&)
{
    if (dragging >= 0)
        for (auto* id : { eqBands[dragging].hz, eqBands[dragging].db }) proc.apvts.getParameter (id)->endChangeGesture();
    dragging = -1;
}

void EqView::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (const int b = nodeAt (e.position); b >= 0) { proc.undoManager.beginNewTransaction ("EQ band reset"); setParam (eqBands[b].db, 0.0f); repaint(); }
}

void EqView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const int b = nodeAt (e.position);
    if (b < 0 || eqBands[b].q == nullptr) return;
    const float q = proc.apvts.getRawParameterValue (eqBands[b].q)->load();
    setParam (eqBands[b].q, juce::jlimit (0.2f, 8.0f, q * std::pow (1.25f, w.deltaY * 4.0f)));
    repaint();
}

void EqView::paint (juce::Graphics& g)
{
    const auto glassR = drawScreen (g, getLocalBounds().toFloat(), "4-BAND EQ  -  DRAG THE NODES, WHEEL = Q");
    const auto r = plotArea();
    const auto eq = proc.currentEqParams();

    g.setFont (juce::FontOptions (9.0f));
    for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
    {
        g.setColour (deepPurple.withAlpha (0.35f));
        g.drawVerticalLine ((int) xOf (f), r.getY(), r.getBottom());
        g.setColour (textDim);
        g.drawText (f >= 1000.0f ? juce::String ((int) (f / 1000.0f)) + "k" : juce::String ((int) f),
                    juce::Rectangle<float> (xOf (f) - 15.0f, r.getBottom() + 1.0f, 30.0f, 11.0f), juce::Justification::centred);
    }
    for (float db : { -12.0f, -6.0f, 6.0f, 12.0f })
    {
        g.setColour (deepPurple.withAlpha (0.25f));
        g.drawHorizontalLine ((int) yOf (db), r.getX(), r.getRight());
    }
    g.setColour (textDim.withAlpha (0.6f));
    g.drawHorizontalLine ((int) yOf (0.0f), r.getX(), r.getRight());

    juce::Path curve;
    for (int i = 0; i <= 240; ++i)
    {
        const float hz = 20.0f * std::pow (1000.0f, (float) i / 240.0f);
        const float x = xOf (hz), y = yOf (compman::FourBandEQ::responseDb (eq, 48000.0, hz));
        if (i == 0) curve.startNewSubPath (x, y); else curve.lineTo (x, y);
    }
    juce::Path fill (curve);
    fill.lineTo (r.getRight(), yOf (0.0f)); fill.lineTo (r.getX(), yOf (0.0f)); fill.closeSubPath();
    g.setColour (purple.withAlpha (eq.on ? 0.28f : 0.08f)); g.fillPath (fill);
    strokeGlow (g, curve, eq.on ? glow : textDim.withAlpha (0.5f), 1.8f);

    const char* names[4] = { "LO", "LM", "HM", "HI" };
    for (int b = 0; b < 4; ++b)
    {
        const auto p = nodePos (b);
        g.setColour ((eq.on ? vivid : textDim).withAlpha (0.25f)); g.fillEllipse (juce::Rectangle<float> (18.0f, 18.0f).withCentre (p));
        g.setColour (eq.on ? hotGlow : textDim);                  g.fillEllipse (juce::Rectangle<float> (10.0f, 10.0f).withCentre (p));
        g.setColour (background); g.setFont (juce::FontOptions (6.5f, juce::Font::bold));
        g.drawText (juce::String (b + 1), juce::Rectangle<float> (10.0f, 10.0f).withCentre (p), juce::Justification::centred);
        g.setColour (eq.on ? text : textDim); g.setFont (juce::FontOptions (8.5f, juce::Font::bold));
        g.drawText (names[b], juce::Rectangle<float> (24.0f, 10.0f).withCentre (p.translated (0.0f, p.y < r.getCentreY() ? 13.0f : -13.0f)),
                    juce::Justification::centred);
    }
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    g.setColour (eq.on ? hotGlow : textDim);
    g.drawText (eq.on ? (proc.eqIsPost() ? "POST-COMPRESSOR" : "PRE-COMPRESSOR") : "BYPASSED",
                glassR.reduced (10.0f, 6.0f).removeFromTop (12.0f), juce::Justification::topRight);
    drawGlassReflection (g, glassR);
}

//==============================================================================
// MULTIBAND page
//==============================================================================
void MultibandView::update()
{
    for (int b = 0; b < 3; ++b)
    {
        const float target = proc.multiband.meterGr[(size_t) b].load();
        gr[(size_t) b] = target > gr[(size_t) b] ? target : gr[(size_t) b] * 0.9f + target * 0.1f;
    }
}

void MultibandView::paint (juce::Graphics& g)
{
    const auto glassR = drawScreen (g, getLocalBounds().toFloat(), "3-BAND  -  GAIN REDUCTION PER BAND");
    auto r = glassR.reduced (10.0f, 8.0f).withTrimmedTop (16.0f);
    auto axis = r.removeFromBottom (12.0f);
    const auto mb = proc.currentMbParams();
    auto xOf = [&] (float hz) { return r.getX() + r.getWidth() * std::log (hz / 20.0f) / std::log (1000.0f); };

    g.setFont (juce::FontOptions (9.0f));
    for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
    {
        g.setColour (deepPurple.withAlpha (0.3f));
        g.drawVerticalLine ((int) xOf (f), r.getY(), r.getBottom());
        g.setColour (textDim);
        g.drawText (f >= 1000.0f ? juce::String ((int) (f / 1000.0f)) + "k" : juce::String ((int) f),
                    juce::Rectangle<float> (xOf (f) - 15.0f, axis.getY(), 30.0f, 12.0f), juce::Justification::centred);
    }

    const float edges[4] = { r.getX(), xOf (mb.xLowHz), xOf (mb.xHighHz), r.getRight() };
    const char* names[3] = { "LOW", "MID", "HIGH" };
    for (int b = 0; b < 3; ++b)
    {
        auto band = juce::Rectangle<float> (edges[b], r.getY(), edges[b + 1] - edges[b], r.getHeight()).reduced (3.0f, 0.0f);
        const float depth = juce::jlimit (0.0f, 1.0f, gr[(size_t) b] / 18.0f);
        g.setColour (purple.withAlpha (mb.on ? 0.16f : 0.05f)); g.fillRoundedRectangle (band, 4.0f);
        if (mb.on && depth > 0.001f)
        {
            auto grBar = band.withHeight (band.getHeight() * depth);
            g.setGradientFill (juce::ColourGradient (grLine.withAlpha (0.85f), 0, grBar.getY(), grLine.withAlpha (0.25f), 0, grBar.getBottom(), false));
            g.fillRoundedRectangle (grBar, 4.0f);
        }
        g.setColour (mb.on ? text : textDim);
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.drawText (names[b], band.removeFromBottom (30.0f), juce::Justification::centred);
        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        g.setColour (mb.on ? hotGlow : textDim);
        g.drawText (mb.on ? "-" + juce::String (gr[(size_t) b], 1) + " dB" : juce::String ("--"),
                    band.removeFromBottom (14.0f), juce::Justification::centred);
    }
    for (int k = 1; k <= 2; ++k)
    {
        g.setColour (mb.on ? glow : textDim.withAlpha (0.5f));
        g.drawVerticalLine ((int) edges[k], r.getY(), r.getBottom());
    }
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    g.setColour (mb.on ? hotGlow : textDim);
    g.drawText (mb.on ? "ACTIVE" : "BYPASSED", glassR.reduced (10.0f, 6.0f).removeFromTop (12.0f), juce::Justification::topRight);
    drawGlassReflection (g, glassR);
}

//==============================================================================
// Trial ended overlay
//==============================================================================
TrialOverlay::TrialOverlay()
{
    addAndMakeVisible (activate);
    addAndMakeVisible (getKey);
    activate.setToggleState (true, juce::dontSendNotification);
}

void TrialOverlay::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xf41a0b2e), r.getCentreX(), r.getY(),
                                             background.withAlpha (0.96f), r.getCentreX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (vivid.withAlpha (0.25f));      g.drawRoundedRectangle (r.reduced (2.0f), 10.0f, 6.0f);
    g.setColour (glow);                         g.drawRoundedRectangle (r.reduced (1.0f), 10.0f, 1.5f);
    auto t = r.reduced (20.0f).withTrimmedBottom (70.0f);
    g.setColour (text);
    g.setFont (juce::FontOptions (32.0f, juce::Font::bold));
    g.drawText ("YOUR 30-DAY TRIAL HAS ENDED", t.removeFromTop (t.getHeight() * 0.58f), juce::Justification::centredBottom);
    t.removeFromTop (8.0f);
    g.setColour (hotGlow);
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    g.drawFittedText ("CompMan is muted. Enter your free OCR Audio license key to unlock it forever on this computer.",
                      t.toNearestInt(), juce::Justification::centredTop, 2);
}

void TrialOverlay::resized()
{
    auto r = getLocalBounds().reduced (20).removeFromBottom (54).withSizeKeepingCentre (500, 44);
    activate.setBounds (r.removeFromLeft (240));
    r.removeFromLeft (20);
    getKey.setBounds (r);
}

//==============================================================================
// MainPanel
//==============================================================================
MainPanel::MainPanel (CompManAudioProcessor& p)
    : proc (p), chainView (p), eqView (p), mbView (p), duckView (p), refView (p), loudView (p), scView (p),
      morphPad (*p.apvts.getParameter (ParamID::morphX), *p.apvts.getParameter (ParamID::morphY)),
      scope (p), curve (p), meters (p)
{
    setLookAndFeel (&lnf);
    metal = CompManGfx::makeBrushedMetal (kWidth, kHeight);
    logo = juce::ImageCache::getFromMemory (BinaryData::ocr_crown_purple_png, BinaryData::ocr_crown_purple_pngSize);

    // Dynamics
    addKnob (input,     ParamID::input,     "INPUT",     "Gain into the compressor");
    addKnob (threshold, ParamID::threshold, "THRESHOLD", "Level where compression starts");
    addKnob (ratio,     ParamID::ratio,     "RATIO",     "How hard it compresses above the threshold");
    addKnob (knee,      ParamID::knee,      "KNEE",      "Softness of the transition into compression");
    addKnob (attack,    ParamID::attack,    "ATTACK",    "How fast it clamps down");
    addKnob (hold,      ParamID::hold,      "HOLD",      "Keeps the gain reduction this long before releasing");
    addKnob (release,   ParamID::release,   "RELEASE",   "How fast it lets go");
    addKnob (lookahead, ParamID::lookahead, "LOOKAHEAD", "Sees peaks coming so it can catch them cleanly (adds this much latency)");
    addKnob (range,     ParamID::range,     "RANGE",     "Maximum gain reduction allowed");
    addKnob (output,    ParamID::output,    "OUTPUT",    "Final output level");

    // Character page
    addKnob (phrase,    ParamID::phrase,    "PHRASE",    "Phrase-Aware Release: holds steady inside a musical phrase, lets go fast in the gaps");
    addKnob (transient, ParamID::transient, "TRANSIENT", "How much the attack of each hit is compressed (0% = hits untouched)");
    addKnob (body,      ParamID::body,      "BODY",      "How much the sustain/tail is compressed");
    addKnob (upward,    ParamID::upward,    "UPWARD",    "Lifts quiet details up toward the threshold");
    addKnob (drive,     ParamID::drive,     "DRIVE",     "Analog-style saturation after compression");
    addKnob (link,      ParamID::link,      "LINK",      "Stereo link: 100% = both sides compress together");
    addKnob (mix,       ParamID::mix,       "MIX",       "Parallel compression: blend dry and compressed");
    addKnob (ceiling,   ParamID::ceiling,   "CEILING",   "Clipper ceiling: the output never goes above this when CLIPPER is on");

    // Sidechain page
    addKnob (scHpf,     ParamID::scHpf,     "SC HPF",    "Stops low end (kick/bass) from triggering the detector");
    addKnob (scLpf,     ParamID::scLpf,     "SC LPF",    "Stops cymbals / hiss from triggering the detector");
    addKnob (scEqFreq,  ParamID::scEqFreq,  "EQ FREQ",   "Frequency of the sidechain bell");
    addKnob (scEqGain,  ParamID::scEqGain,  "EQ GAIN",   "Boost: react MORE to this frequency. Cut: react LESS (e.g. cut the kick, boost the vocal)");
    addKnob (deessFreq, ParamID::deessFreq, "DE-ESS FREQ", "De-esser mode: the S / T band starts here (sibilance lives around 5-9 kHz)");
    addToggle (deessSplit, deessSplitAttachment, ParamID::deessSplit, "De-esser mode: ON = turn down only the highs, OFF = turn down the whole signal");
    addAndMakeVisible (scView);
    addCombo (modeBox, modeAttachment, ParamID::mode, "What CompMan is: Compressor, Gate, Expander or De-esser");

    // Licensing badge
    licenseBadge.setTooltip ("Licence / activation");
    addTextButton (licenseBadge, "Licence / activation", [this] { showLicenseDialog(); });
    addTextButton (manualButton, "Open the CompMan manual in your browser", []
    {
        auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("CompMan-Manual.html");
        f.replaceWithData (BinaryData::CompManManual_html, (size_t) BinaryData::CompManManual_htmlSize);
        f.startAsProcess();
    });

    // Trial-ended overlay
    trialOverlay.activate.setTooltip ("Paste the key from your download email");
    trialOverlay.activate.onClick = [this] { showLicenseDialog(); };
    trialOverlay.getKey.setTooltip ("Opens the OCR Audio website - the free download page gives you a key");
    trialOverlay.getKey.onClick = [this] { juce::URL (proc.license.getConfig().websiteUrl).launchInDefaultBrowser(); };
    addChildComponent (trialOverlay);

    // PRO page
    addToggle (optoOn,      optoOnAttachment,      ParamID::optoOn,      "Optical pre-stage (2:1, program-dependent two-stage release) gently levels before the main compressor - the 'two compressors in one box' sound");
    addToggle (dualRelease, dualReleaseAttachment, ParamID::dualRelease, "Two release stages: fast for short peaks, slow for sustained compression - transparent and pump-free on mixes");
    addToggle (autoThresh,  autoThreshAttachment,  ParamID::autoThresh,  "Threshold follows the input level, so the amount of compression stays the same when the input gets louder or quieter");
    addToggle (delta,       deltaAttachment,       ParamID::delta,       "Hear only what the compressor is taking away - great for setting attack and release");
    addKnob (optoThresh,  ParamID::optoThresh,  "OPTO THRESH", "Where the opto stage starts levelling");
    addKnob (releaseSlow, ParamID::releaseSlow, "SLOW REL",    "Dual release: how slowly the sustained part of the gain reduction recovers");
    addKnob (average,     ParamID::average,     "AVERAGE",     "Dual release: how long a peak must last before the slow release takes over");
    addCombo (topologyBox,    topologyAttachment,    ParamID::topology,    "Auto follows the Morph pad. Feed-forward = precise modern control; Feedback = smooth vintage behaviour");
    addCombo (tiltBox,        tiltAttachment,        ParamID::detTilt,     "Detector tilt: makes the detector less sensitive to bass and more to mids/highs, so the low end stays big");
    addCombo (transformerBox, transformerAttachment, ParamID::transformer, "Output transformer colour: Nickel = clean and open, Iron = warm low-mid weight, Steel = big lows, crisp top");
    addSmallLabel (topologyLabel, "TOPOLOGY");
    addSmallLabel (tiltLabel, "DETECTOR TILT");
    addSmallLabel (transformerLabel, "TRANSFORMER");
    addAndMakeVisible (chainView);

    // EQ page
    addToggle (eqOn, eqOnAttachment, ParamID::eqOn, "Turn the 4-band EQ on");
    addCombo (eqPosBox, eqPosAttachment, ParamID::eqPos, "Pre = EQ what goes into the compressor (changes how it reacts). Post = EQ the final sound");
    addKnob (eqLowHz,  ParamID::eqLowHz,  "LOW HZ",  "Low shelf frequency");
    addKnob (eqLowDb,  ParamID::eqLowDb,  "LOW dB",  "Low shelf boost / cut");
    addKnob (eqLmHz,   ParamID::eqLmHz,   "LO-MID HZ", "Low-mid bell frequency");
    addKnob (eqLmDb,   ParamID::eqLmDb,   "LO-MID dB", "Low-mid bell boost / cut");
    addKnob (eqLmQ,    ParamID::eqLmQ,    "LO-MID Q",  "Low-mid bell width (higher = narrower)");
    addKnob (eqHmHz,   ParamID::eqHmHz,   "HI-MID HZ", "High-mid bell frequency");
    addKnob (eqHmDb,   ParamID::eqHmDb,   "HI-MID dB", "High-mid bell boost / cut");
    addKnob (eqHmQ,    ParamID::eqHmQ,    "HI-MID Q",  "High-mid bell width (higher = narrower)");
    addKnob (eqHighHz, ParamID::eqHighHz, "HIGH HZ", "High shelf frequency");
    addKnob (eqHighDb, ParamID::eqHighDb, "HIGH dB", "High shelf boost / cut");
    addAndMakeVisible (eqView);

    // MULTIBAND page
    addToggle (mbOn, mbOnAttachment, ParamID::mbOn, "Split the compressed signal into 3 bands, each with its own compressor (after the main compressor)");
    addKnob (mbXLow,    ParamID::mbXLow,    "LOW / MID",  "Crossover between the low and mid bands");
    addKnob (mbXHigh,   ParamID::mbXHigh,   "MID / HIGH", "Crossover between the mid and high bands");
    addKnob (mbAttack,  ParamID::mbAttack,  "MB ATTACK",  "Attack for all three bands");
    addKnob (mbRelease, ParamID::mbRelease, "MB RELEASE", "Release for all three bands");
    {
        const char* bn[3] = { "LOW", "MID", "HIGH" };
        for (int b = 0; b < 3; ++b)
        {
            addKnob (mbThr[(size_t) b],   ParamID::mbThr[b],   juce::String (bn[b]) + " THR",   juce::String (bn[b]) + " band threshold");
            addKnob (mbRatio[(size_t) b], ParamID::mbRatio[b], juce::String (bn[b]) + " RATIO", juce::String (bn[b]) + " band ratio");
            addKnob (mbGain[(size_t) b],  ParamID::mbGain[b],  juce::String (bn[b]) + " GAIN",  juce::String (bn[b]) + " band output level");
        }
    }
    addAndMakeVisible (mbView);

    // Ghost Duck page
    addKnob (duckDepth,   ParamID::duckDepth,   "DEPTH",   "How far the band is ducked");
    addKnob (duckThresh,  ParamID::duckThresh,  "TRIGGER", "Sidechain level that starts the duck (Sidechain source)");
    addKnob (duckAttack,  ParamID::duckAttack,  "ATTACK",  "How fast it ducks. In Groove Lock this is how early it starts BEFORE the beat");
    addKnob (duckRelease, ParamID::duckRelease, "RELEASE", "How fast the band comes back");
    addKnob (duckLow,     ParamID::duckLow,     "LOW",     "Bottom of the ducked band (all the way down = everything below HIGH)");
    addKnob (duckHigh,    ParamID::duckHigh,    "HIGH",    "Top of the ducked band (all the way up = everything above LOW)");
    addKnob (duckCurve,   ParamID::duckCurve,   "CURVE",   "Shape of the recovery: 0% smooth, 100% snappy pump");
    addToggle (duckOn, duckOnAttachment, ParamID::duckOn, "Turn on Ghost Duck / Groove Lock");
    addCombo (duckSource, duckSourceAttachment, ParamID::duckSource,
              "What triggers the duck: Sidechain audio (Ghost Duck), your DAW tempo (Groove Lock), or MIDI notes");
    addCombo (grooveRate, grooveRateAttachment, ParamID::grooveRate, "Groove Lock rate (T = triplet, . = dotted)");
    addTextButton (learn, "Learn: play your sidechain (or track) for 3 seconds and CompMan finds the band to duck",
                   [this] { proc.requestLearn(); });
    addAndMakeVisible (duckView);

    // Reference Match page
    addTextButton (loadRef, "Pick a finished song whose punch and density you love (WAV, AIFF, FLAC, OGG, MP3)",
                   [this] { chooseReference(); });
    addTextButton (matchButton, "Play your track for a few seconds, then press MATCH", [this] { proc.startMatch(); });
    addTextButton (clearRef, "Forget the reference", [this] { proc.clearReference(); });
    addAndMakeVisible (refView);

    // Loudness page
    addCombo (lufsTargetBox, lufsTargetAttachment, ParamID::lufsTarget, "Where your track is going - sets the target line and MATCH LOUDNESS");
    addTextButton (matchLoudness, "Set the OUTPUT so CompMan's output lands on the target loudness", [this]
    {
        auto& m = proc.loudness;
        const float I = m.integrated.load(), S = m.shortTerm.load();
        const float cur = I > -70.0f && m.integratedSeconds.load() >= 10.0f ? I : S;
        if (cur <= -70.0f) return;
        auto* out = proc.apvts.getParameter (ParamID::output);
        const float newOut = juce::jlimit (-24.0f, 24.0f, out->convertFrom0to1 (out->getValue()) + (proc.targetLufs() - cur));
        proc.undoManager.beginNewTransaction ("Match loudness");
        out->setValueNotifyingHost (out->convertTo0to1 (newOut));
        proc.loudness.requestReset();
    });
    addTextButton (resetLoudness, "Start measuring again (integrated, range and true peak)", [this] { proc.loudness.requestReset(); });
    addAndMakeVisible (loudView);

    // Comp Coach page
    coachView.onFix = [this] (const compman::CoachTip& t) { applyFix (t); };
    addAndMakeVisible (coachView);

    // Toolbar
    addToggle (autoGain, autoGainAttachment, ParamID::autoGain, "Automatic make-up gain");
    addToggle (clip,     clipAttachment,     ParamID::clip,     "Soft clipper on the output - catches any peak above the ceiling");
    addToggle (scListen, scListenAttachment, ParamID::scListen, "Hear exactly what the detector hears (after the SC HPF)");
    addCombo (stereoMode,   stereoModeAttachment,   ParamID::stereoMode,   "Stereo, Mid/Side, or compress only the Mid or only the Side");
    addCombo (oversampling, oversamplingAttachment, ParamID::oversampling, "Oversampling for cleaner saturation and clipping (adds latency and CPU)");
    addCombo (satMode,      satModeAttachment,      ParamID::satMode,      "Saturation flavour");
    addCombo (compKey,      compKeyAttachment,      ParamID::compKey,
              "What the main compressor listens to. Keep Internal when the sidechain is only for Ghost Duck");
    latencyLabel.setJustificationType (juce::Justification::centred);
    latencyLabel.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    latencyLabel.setColour (juce::Label::textColourId, text);
    addAndMakeVisible (latencyLabel);

    // Header: presets, undo, A/B
    presetBox.setTooltip ("Presets");
    presetBox.setTextWhenNothingSelected ("Init");
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id > 0 && id - 1 != proc.presets.getCurrentIndex()) loadPreset (id - 1);
    };
    addAndMakeVisible (presetBox);
    addTextButton (prevPreset,   "Previous preset", [this] { loadPreset ((proc.presets.getCurrentIndex() - 1 + proc.presets.getNumPresets()) % proc.presets.getNumPresets()); });
    addTextButton (nextPreset,   "Next preset",     [this] { loadPreset ((proc.presets.getCurrentIndex() + 1) % proc.presets.getNumPresets()); });
    addTextButton (savePreset,   "Save your own preset", [this] { showSaveDialog(); });
    addTextButton (deletePreset, "Delete this user preset", [this] { confirmDelete(); });
    slotA.setClickingTogglesState (true); slotB.setClickingTogglesState (true);
    slotA.setRadioGroupId (1001);         slotB.setRadioGroupId (1001);
    addTextButton (slotA, "Settings A", [this] { proc.switchToSlot (0); });
    addTextButton (slotB, "Settings B - compare two versions instantly", [this] { proc.switchToSlot (1); });
    addTextButton (copySlot, "Copy the current settings to the other slot", [this] { proc.copyCurrentToOtherSlot(); });
    addTextButton (undo, "Undo", [this] { proc.undoManager.undo(); });
    addTextButton (redo, "Redo", [this] { proc.undoManager.redo(); });

    // Page selector
    int idx = 0;
    for (auto* b : pageButtons())
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (2002);
        const int pageIndex = idx++;
        addTextButton (*b, "Show this section", [this, pageIndex] { setPage (pageIndex); });
    }

    addAndMakeVisible (scope);
    addAndMakeVisible (morphPad);
    addAndMakeVisible (curve);
    addAndMakeVisible (meters);
    trialOverlay.toFront (false);

    rebuildPresetList();
    setSize (kWidth, kHeight);
    setPage (proc.savedPage);
    startTimerHz (30);
}

MainPanel::~MainPanel()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void MainPanel::addKnob (Knob& k, const char* paramID, const juce::String& name, const juce::String& tooltip)
{
    addAndMakeVisible (k.slider);   // add first so the text box is built with the CompMan look
    k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 18);
    k.slider.setTooltip (tooltip);
    auto* param = proc.apvts.getParameter (paramID);
    k.slider.setDoubleClickReturnValue (true, (double) param->convertFrom0to1 (param->getDefaultValue()));

    k.label.setText (name, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setFont (juce::FontOptions (12.5f, juce::Font::bold));
    k.label.setColour (juce::Label::textColourId, text);
    addAndMakeVisible (k.label);

    k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, paramID, k.slider);
}

void MainPanel::addCombo (juce::ComboBox& box, std::unique_ptr<ComboAttach>& att, const char* paramID, const juce::String& tooltip)
{
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (paramID)))
        box.addItemList (choice->choices, 1);
    box.setTooltip (tooltip);
    addAndMakeVisible (box);
    att = std::make_unique<ComboAttach> (proc.apvts, paramID, box);
}

void MainPanel::addToggle (juce::ToggleButton& b, std::unique_ptr<ButtonAttach>& att, const char* paramID, const juce::String& tooltip)
{
    b.setTooltip (tooltip);
    addAndMakeVisible (b);
    att = std::make_unique<ButtonAttach> (proc.apvts, paramID, b);
}

void MainPanel::addTextButton (juce::TextButton& b, const juce::String& tooltip, std::function<void()> onClick)
{
    b.setTooltip (tooltip);
    b.onClick = std::move (onClick);
    addAndMakeVisible (b);
}

void MainPanel::addSmallLabel (juce::Label& l, const juce::String& t)
{
    l.setText (t, juce::dontSendNotification);
    l.setJustificationType (juce::Justification::centredLeft);
    l.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    l.setColour (juce::Label::textColourId, textDim);
    addAndMakeVisible (l);
}

// Smaller knobs for two-row pages: label on top, value under the knob
void MainPanel::placeKnobRow (juce::Rectangle<int> area, std::initializer_list<Knob*> knobs, int slots)
{
    const int w = area.getWidth() / slots;
    area = area.withSizeKeepingCentre (w * (int) knobs.size(), area.getHeight());
    for (auto* k : knobs)
    {
        auto cell = area.removeFromLeft (w);
        k->label.setBounds (cell.removeFromTop (13));
        k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::jmin (84, w - 4), 15);
        k->slider.setBounds (cell.reduced (2, 0));
    }
}

void MainPanel::placeKnobs (juce::Rectangle<int> area, std::initializer_list<Knob*> knobs, int slots)
{
    const int w = area.getWidth() / slots;
    area = area.withSizeKeepingCentre (w * (int) knobs.size(), area.getHeight());
    for (auto* k : knobs)
    {
        auto cell = area.removeFromLeft (w);
        k->label.setBounds (cell.removeFromTop (16));
        k->slider.setBounds (cell.reduced (2, 0));
    }
}

//------------------------------------------------------------------------------
void MainPanel::setPage (int newPage)
{
    // 0 Character, 1 Sidechain, 2 Ghost Duck, 3 Reference Match, 4 Loudness, 5 Coach, 6 Pro, 7 EQ, 8 Multiband
    page = juce::jlimit (0, kNumPages - 1, newPage);
    proc.savedPage = page;
    int i = 0;
    for (auto* b : pageButtons())
        b->setToggleState (page == i++, juce::dontSendNotification);

    for (auto* k : { &optoThresh, &releaseSlow, &average }) k->setVisible (page == 6);
    for (juce::Component* c : { (juce::Component*) &optoOn, (juce::Component*) &dualRelease, (juce::Component*) &autoThresh,
                                (juce::Component*) &delta, (juce::Component*) &topologyBox, (juce::Component*) &tiltBox,
                                (juce::Component*) &transformerBox, (juce::Component*) &topologyLabel, (juce::Component*) &tiltLabel,
                                (juce::Component*) &transformerLabel, (juce::Component*) &chainView })
        c->setVisible (page == 6);
    for (auto* k : { &eqLowHz, &eqLowDb, &eqLmHz, &eqLmDb, &eqLmQ, &eqHmHz, &eqHmDb, &eqHmQ, &eqHighHz, &eqHighDb }) k->setVisible (page == 7);
    for (juce::Component* c : { (juce::Component*) &eqOn, (juce::Component*) &eqPosBox, (juce::Component*) &eqView }) c->setVisible (page == 7);
    for (auto* k : { &mbXLow, &mbXHigh, &mbAttack, &mbRelease }) k->setVisible (page == 8);
    for (int b = 0; b < 3; ++b) { mbThr[(size_t) b].setVisible (page == 8); mbRatio[(size_t) b].setVisible (page == 8); mbGain[(size_t) b].setVisible (page == 8); }
    for (juce::Component* c : { (juce::Component*) &mbOn, (juce::Component*) &mbView }) c->setVisible (page == 8);

    for (auto* k : { &phrase, &transient, &body, &upward, &drive, &link, &mix, &ceiling }) k->setVisible (page == 0);
    for (auto* k : { &scHpf, &scLpf, &scEqFreq, &scEqGain, &deessFreq }) k->setVisible (page == 1);
    scView.setVisible (page == 1); deessSplit.setVisible (page == 1);
    for (auto* k : { &duckDepth, &duckThresh, &duckAttack, &duckRelease, &duckLow, &duckHigh, &duckCurve }) k->setVisible (page == 2);
    for (juce::Component* c : { (juce::Component*) &duckView, (juce::Component*) &duckOn, (juce::Component*) &duckSource,
                                (juce::Component*) &grooveRate, (juce::Component*) &learn })
        c->setVisible (page == 2);
    for (juce::Component* c : { (juce::Component*) &refView, (juce::Component*) &loadRef,
                                (juce::Component*) &matchButton, (juce::Component*) &clearRef })
        c->setVisible (page == 3);
    for (juce::Component* c : { (juce::Component*) &loudView, (juce::Component*) &lufsTargetBox,
                                (juce::Component*) &matchLoudness, (juce::Component*) &resetLoudness })
        c->setVisible (page == 4);
    coachView.setVisible (page == 5);
    if (page == 3) refView.updateLive();
    if (page == 5) updateCoach();
    repaint();
}

void MainPanel::rebuildPresetList()
{
    auto& pm = proc.presets;
    pm.refreshUserPresets();
    presetBox.clear (juce::dontSendNotification);
    presetBox.addSectionHeading ("FACTORY");
    for (int i = 0; i < pm.getNumFactory(); ++i)
        presetBox.addItem (pm.getName (i), i + 1);
    if (pm.getNumPresets() > pm.getNumFactory())
    {
        presetBox.addSeparator();
        presetBox.addSectionHeading ("YOUR PRESETS");
        for (int i = pm.getNumFactory(); i < pm.getNumPresets(); ++i)
            presetBox.addItem (pm.getName (i), i + 1);
    }
    shownPresetIndex = -2;
}

void MainPanel::loadPreset (int index)
{
    proc.undoManager.beginNewTransaction ("Load preset");
    proc.presets.load (index);
}

void MainPanel::showSaveDialog()
{
    auto* w = new juce::AlertWindow ("Save preset", "Give your preset a name:", juce::MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel (&lnf);
    const auto current = proc.presets.getCurrentName();
    w->addTextEditor ("name", proc.presets.isFactory (proc.presets.getCurrentIndex()) ? current + " (mine)" : current);
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    juce::Component::SafePointer<MainPanel> safeThis (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safeThis, w] (int result)
    {
        if (result == 1 && safeThis != nullptr)
            if (safeThis->proc.presets.saveUserPreset (w->getTextEditorContents ("name")))
                safeThis->rebuildPresetList();
    }), true);
}

void MainPanel::confirmDelete()
{
    auto& pm = proc.presets;
    const int index = pm.getCurrentIndex();
    if (pm.isFactory (index))
    {
        juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("Factory preset")
                                          .withMessage ("Factory presets can't be deleted. Only your own presets can.")
                                          .withButton ("OK").withAssociatedComponent (this), nullptr);
        return;
    }
    juce::Component::SafePointer<MainPanel> safeThis (this);
    juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("Delete preset")
                                      .withMessage ("Delete \"" + pm.getName (index) + "\"? This can't be undone.")
                                      .withButton ("Delete").withButton ("Cancel").withAssociatedComponent (this),
                                  [safeThis, index] (int result)
                                  {
                                      if (result == 1 && safeThis != nullptr && safeThis->proc.presets.deletePreset (index))
                                          safeThis->rebuildPresetList();
                                  });
}

void MainPanel::chooseReference()
{
    fileChooser = std::make_unique<juce::FileChooser> ("Choose a reference track",
                                                       juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                                                       "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
    juce::Component::SafePointer<MainPanel> safeThis (this);
    fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [safeThis] (const juce::FileChooser& fc)
                              {
                                  if (safeThis != nullptr && fc.getResult().existsAsFile())
                                      safeThis->proc.loadReference (fc.getResult());
                              });
}

void MainPanel::applyMatch (const compman::MatchResult& r)
{
    if (r.params.ratio <= 1.0f) return;
    proc.undoManager.beginNewTransaction ("Reference Match");
    auto setParam = [this] (const char* id, float v)
    {
        auto* prm = proc.apvts.getParameter (id);
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
    };
    setParam (ParamID::mode, 0.0f);   // Reference Match works in Compressor mode
    setParam (ParamID::threshold, r.params.thresholdDb);
    setParam (ParamID::ratio,     r.params.ratio);
    setParam (ParamID::attack,    r.params.attackMs);
    setParam (ParamID::release,   r.params.releaseMs);
    setParam (ParamID::transient, r.params.transient);
    setParam (ParamID::body,      r.params.body);
    setParam (ParamID::drive,     r.params.drive);
    setParam (ParamID::clip,      r.params.clipOn ? 1.0f : 0.0f);
    setParam (ParamID::ceiling,   r.params.clipCeilingDb);
    setParam (ParamID::autoGain,  1.0f);
}

void MainPanel::updateCoach()
{
    compman::CoachInput ci;
    ci.params = proc.currentParams();
    ci.duck = proc.currentDuckParams();

    // Last ~3 s of the dynamics history
    const int N = CompManAudioProcessor::kHistorySize, span = 256;
    const int end = proc.historyWrite.load (std::memory_order_acquire);
    float grSum = 0, grMax = 0, grMin = 1.0e9f, inSum = 0; int inCount = 0;
    for (int i = 0; i < span; ++i)
    {
        const auto& h = proc.history[(size_t) ((end - 1 - i + N) % N)];
        grSum += h.grDb; grMax = juce::jmax (grMax, h.grDb); grMin = juce::jmin (grMin, h.grDb);
        if (h.inDb > -80.0f) { inSum += h.inDb; ++inCount; }
    }
    ci.signalPresent = inCount > span / 3;
    ci.grAvg = grSum / (float) span; ci.grMax = grMax; ci.grMin = grMin;
    ci.inputPeakDb = inCount > 0 ? inSum / (float) inCount : -100.0f;

    proc.analyseLive (ci.in, ci.out);
    ci.inputRmsDb = ci.in.valid ? ci.in.rmsDb : -100.0f;
    ci.outputRmsDb = ci.out.valid ? ci.out.rmsDb : ci.inputRmsDb;

    auto& m = proc.loudness;
    ci.truePeakDb = m.truePeakDb.load();
    ci.lufsShort = m.shortTerm.load();
    ci.lufsIntegrated = m.integrated.load();
    ci.integratedSeconds = m.integratedSeconds.load();
    ci.targetLufs = proc.targetLufs();
    ci.bpm = proc.hostBpm.load();
    ci.tempoKnown = proc.hostTempoKnown.load();
    ci.sidechainConnected = proc.sidechainConnected.load();
    ci.oversamplingIndex = (int) proc.apvts.getRawParameterValue (ParamID::oversampling)->load();

    coachView.setTips (compman::coach (ci));
    const int warnings = coachView.warningCount();
    pageCoach.setButtonText (warnings > 0 ? "COACH  (" + juce::String (warnings) + ")" : juce::String ("COACH"));
}

void MainPanel::applyFix (const compman::CoachTip& t)
{
    proc.undoManager.beginNewTransaction ("Coach: " + juce::String (t.title));
    for (const auto& [id, value] : t.fix)
        if (auto* prm = proc.apvts.getParameter (juce::String (id)))
            prm->setValueNotifyingHost (prm->convertTo0to1 (value));
    proc.loudness.requestReset();          // measure fresh with the new settings
    coachTick = 0;
}

void MainPanel::showLicenseDialog()
{
    using State = ocr::LicenseClient::State;
    auto& lic = proc.license;
    juce::Component::SafePointer<MainPanel> safeThis (this);

    if (lic.getState() == State::DeveloperBuild)
    {
        juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("Developer build")
            .withMessage ("Licensing isn't connected in this build, so everything works with no limits.\n\n"
                          "To switch it on: open website/OCR-License-Keys.html, make your keys, put the downloaded LicenseServerConfig.h "
                          "in Source/ocr_licensing/ and rebuild. That enables the 30-day trial and your OCRA license keys.")
            .withButton ("OK").withAssociatedComponent (this), nullptr);
        return;
    }

    if (lic.getState() == State::Licensed)
    {
        juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("CompMan is activated")
            .withMessage ("Licensed to " + lic.getLicensedTo() + "\nKey: " + lic.getLicenseKey()
                          + "\n\nUnlocked forever on this computer - and so is every other OCR Audio plugin. Thank you for supporting OCR Audio!"
                          + "\n\n(Moving to a new computer? Contact OCR Audio support and we'll free your key.)")
            .withButton ("Remove from this computer").withButton ("OK").withAssociatedComponent (this),
            [safeThis] (int r) { if (r == 1 && safeThis != nullptr) safeThis->proc.license.removeFromThisComputer(); });   // Esc / OK = 0
        return;
    }

    const auto intro = lic.getState() == State::TrialExpired
        ? juce::String ("Your 30-day trial has ended and CompMan is muted.\nPaste your free license key to unlock it forever on this computer.")
        : "Trial: " + juce::String (lic.trialDaysLeft()) + " days left, everything unlocked.\nPaste your free license key to unlock CompMan forever on this computer.";
    auto* w = new juce::AlertWindow ("Activate CompMan", intro, juce::MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel (&lnf);
    w->addTextEditor ("key", "", "License key (OCRA-XXXX-XXXX-XXXX)");
    w->addButton ("Activate", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Get a free key", 2);
    w->addButton ("Later", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safeThis, w] (int result)
    {
        if (safeThis == nullptr) return;
        if (result == 2) { juce::URL (safeThis->proc.license.getConfig().websiteUrl).launchInDefaultBrowser(); return; }
        if (result == 1) safeThis->startActivation (w->getTextEditorContents ("key"));
    }), true);
}

void MainPanel::startActivation (const juce::String& key)
{
    juce::Component::SafePointer<MainPanel> safeThis (this);
    if (! ocr::LicenseClient::looksLikeKey (key))
    {
        juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("That doesn't look like a key")
            .withMessage ("License keys look like  OCRA-XXXX-XXXX-XXXX.  Copy it from your download email or the download page.")
            .withButton ("Try again").withAssociatedComponent (this),
            [safeThis] (int) { if (safeThis != nullptr) safeThis->showLicenseDialog(); });
        return;
    }

    auto* busy = new juce::AlertWindow ("Activating CompMan", "Contacting the OCR Audio license server...",
                                        juce::MessageBoxIconType::NoIcon, this);
    busy->setLookAndFeel (&lnf);
    busy->enterModalState (true, nullptr, true);
    juce::Component::SafePointer<juce::AlertWindow> busySafe (busy);

    proc.license.activateAsync (key, [safeThis, busySafe] (ocr::LicenseClient::ActivationResult r)
    {
        if (busySafe != nullptr) busySafe->exitModalState (0);
        if (safeThis == nullptr) return;
        juce::AlertWindow::showAsync (juce::MessageBoxOptions()
            .withTitle (r.ok ? "Activated - thank you!" : "Activation didn't work")
            .withMessage (r.ok ? juce::String ("CompMan - and every OCR Audio plugin - is now unlocked forever on this computer.") : r.message)
            .withButton ("OK").withAssociatedComponent (safeThis.getComponent()), nullptr);
        safeThis->repaint();
    });
}

//------------------------------------------------------------------------------
void MainPanel::paint (juce::Graphics& g)
{
    g.drawImageAt (metal, 0, 0);
    const float W = (float) getWidth(), H = (float) getHeight();

    // Rack ears with screws
    for (float x : { 0.0f, W - 30.0f })
    {
        auto ear = juce::Rectangle<float> (x, 0.0f, 30.0f, H);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1d1823), ear.getX(), 0, juce::Colour (0xff0b090e), ear.getRight(), 0, false));
        g.fillRect (ear);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawVerticalLine ((int) (x < 1.0f ? ear.getRight() - 2.0f : ear.getX() + 1.0f), 0.0f, H);
        g.setColour (juce::Colours::black.withAlpha (0.8f));
        g.drawVerticalLine ((int) (x < 1.0f ? ear.getRight() - 1.0f : ear.getX()), 0.0f, H);
        CompManGfx::drawScrew (g, { ear.getCentreX(), 42.0f }, 6.0f, x < 1.0f ? 0.3f : 1.1f);
        CompManGfx::drawScrew (g, { ear.getCentreX(), H - 42.0f }, 6.0f, x < 1.0f ? 0.9f : 0.2f);
    }

    // ---- Header: logo + brand
    {
        const juce::Rectangle<float> logoArea (44.0f, 8.0f, 72.0f, 72.0f);
        if (logo.isValid())
        {
            auto small = logo.rescaled (72, 72, juce::Graphics::highResamplingQuality);
            g.saveState();
            g.addTransform (juce::AffineTransform::translation (logoArea.getX(), logoArea.getY()));
            juce::DropShadow (vivid.withAlpha (1.0f), 26, {}).drawForImage (g, small);
            g.restoreState();
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.drawImage (logo, logoArea, juce::RectanglePlacement::centred);
        }

        g.setFont (juce::Font (juce::FontOptions (13.5f, juce::Font::bold)).withExtraKerningFactor (0.42f));
        g.setColour (juce::Colour (0xffd9a8ff));
        g.drawText ("OCR AUDIO", juce::Rectangle<float> (126.0f, 10.0f, 230.0f, 16.0f), juce::Justification::centredLeft);

        juce::GlyphArrangement ga;
        ga.addLineOfText (juce::Font (juce::FontOptions (44.0f, juce::Font::bold)), "CompMan", 123.0f, 62.0f);
        juce::Path word; ga.createPath (word);
        juce::DropShadow (vivid.withAlpha (1.0f), 22, {}).drawForPath (g, word);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0.0f, 26.0f, juce::Colour (0xffc98bff), 0.0f, 64.0f, false));
        g.fillPath (word);

        g.setFont (juce::Font (juce::FontOptions (10.5f, juce::Font::bold)).withExtraKerningFactor (0.08f));
        g.setColour (juce::Colour (0xffc9b8e6));
        g.drawText ("DYNAMICS PROCESSOR  v" JucePlugin_VersionString, juce::Rectangle<float> (126.0f, 67.0f, 240.0f, 13.0f),
                    juce::Justification::centredLeft);
    }

    // Glowing accent line under the header
    {
        const float y = 86.0f, x0 = 44.0f, x1 = W - 44.0f;
        juce::ColourGradient line (purple.withAlpha (0.0f), x0, y, purple.withAlpha (0.0f), x1, y, false);
        line.addColour (0.2, vivid); line.addColour (0.5, juce::Colour (0xffe0b0ff)); line.addColour (0.8, vivid);
        for (auto [th, a] : { std::pair<float, float> { 7.0f, 0.10f }, { 3.0f, 0.3f }, { 1.0f, 1.0f } })
        {
            g.setGradientFill (line);
            g.setOpacity (a);
            g.fillRect (juce::Rectangle<float> (x0, y - th * 0.5f, x1 - x0, th));
        }
        g.setOpacity (1.0f);
    }

    // Toolbar plate + latency LCD
    CompManGfx::drawPlate (g, toolbarArea.toFloat());
    {
        auto lcd = latencyLabel.getBounds().toFloat().expanded (2.0f, 1.0f);
        g.setColour (glass); g.fillRoundedRectangle (lcd, 4.0f);
        g.setColour (juce::Colour (0xff2a2033)); g.drawRoundedRectangle (lcd, 4.0f, 0.8f);
    }

    CompManGfx::drawPlate (g, dynamicsPlate.toFloat(), "DYNAMICS");
    const char* titles[kNumPages] = { "CHARACTER  /  PHRASE  /  TRANSIENT  /  OUTPUT", "SIDECHAIN EQ  /  DE-ESSER", "GHOST DUCK  /  GROOVE LOCK",
                              "REFERENCE MATCH", "LOUDNESS", "COMP COACH  -  PLAIN-ENGLISH FEEDBACK, ONE-CLICK FIXES",
                              "PRO STAGES  -  OPTO  /  DUAL RELEASE  /  TOPOLOGY  /  TRANSFORMER", "4-BAND EQ", "3-BAND MULTIBAND COMPRESSOR" };
    CompManGfx::drawPlate (g, pagePlate.toFloat(), titles[page]);

    if (page == 3)
    {
        auto info = pagePlate.toFloat().reduced (14.0f, 10.0f).withTrimmedTop (22.0f);
        info = info.withTrimmedLeft (refView.getRight() - pagePlate.getX() + 200.0f - 14.0f);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        const char* steps[4] = { "1   LOAD REFERENCE - a finished song whose punch and density you love",
                                 "2   PLAY YOUR TRACK through CompMan for a few seconds",
                                 "3   MATCH - CompMan tests ~150 settings on your audio and keeps the closest",
                                 "     UNDO puts everything back exactly as it was" };
        for (int i = 0; i < 4; ++i)
        {
            g.setColour (i < 3 ? text : textDim);
            g.drawFittedText (steps[i], info.removeFromTop (34.0f).toNearestInt(), juce::Justification::centredLeft, 2);
        }
    }
}

void MainPanel::resized()
{
    const int x0 = 44, x1 = kWidth - 44, cw = x1 - x0;

    // Header
    headerArea = { x0, 12, cw, 64 };
    {
        auto row = juce::Rectangle<int> (x0, 26, cw, 30);
        auto right = row.removeFromRight (292);
        copySlot.setBounds (right.removeFromRight (62)); right.removeFromRight (4);
        slotB.setBounds (right.removeFromRight (38));    right.removeFromRight (4);
        slotA.setBounds (right.removeFromRight (38));    right.removeFromRight (14);
        redo.setBounds (right.removeFromRight (62));     right.removeFromRight (4);
        undo.setBounds (right.removeFromRight (62));

        row.removeFromRight (26);
        deletePreset.setBounds (row.removeFromRight (50)); row.removeFromRight (4);
        savePreset.setBounds (row.removeFromRight (58));   row.removeFromRight (8);
        nextPreset.setBounds (row.removeFromRight (32));   row.removeFromRight (4);
        presetBox.setBounds (row.removeFromRight (270));   row.removeFromRight (4);
        prevPreset.setBounds (row.removeFromRight (32));
        licenseBadge.setBounds (x1 - 220, 60, 220, 20);
        manualButton.setBounds (x1 - 292, 60, 66, 20);
    }

    // Toolbar
    toolbarArea = { x0, 96, cw, 42 };
    {
        auto t = toolbarArea.reduced (12, 7);
        modeBox.setBounds (t.removeFromLeft (128));      t.removeFromLeft (8);
        stereoMode.setBounds (t.removeFromLeft (106));   t.removeFromLeft (8);
        oversampling.setBounds (t.removeFromLeft (90));  t.removeFromLeft (8);
        satMode.setBounds (t.removeFromLeft (84));       t.removeFromLeft (8);
        compKey.setBounds (t.removeFromLeft (128));
        scListen.setBounds (t.removeFromRight (112));    t.removeFromRight (8);
        clip.setBounds (t.removeFromRight (104));        t.removeFromRight (8);
        autoGain.setBounds (t.removeFromRight (112));
        latencyLabel.setBounds (t.reduced (10, 1));
    }

    // Screens
    {
        auto s = juce::Rectangle<int> (x0, 148, cw, 228);
        meters.setBounds (s.removeFromRight (190)); s.removeFromRight (14);
        curve.setBounds (s.removeFromRight (236));  s.removeFromRight (14);
        morphPad.setBounds (s.removeFromRight (236)); s.removeFromRight (14);
        scope.setBounds (s);
    }

    // Dynamics plate
    dynamicsPlate = { x0, 388, cw, 158 };
    placeKnobs (dynamicsPlate.reduced (10, 8).withTrimmedTop (18),
                { &input, &threshold, &ratio, &knee, &attack, &hold, &release, &lookahead, &range, &output }, 10);

    // Page selector
    tabsArea = { x0, 558, cw, 30 };
    {
        auto t = tabsArea;
        const std::pair<juce::TextButton*, int> order[] = { { &pageChar, 120 }, { &pagePro, 76 }, { &pageEq, 64 }, { &pageMb, 116 },
                                                            { &pageSc, 112 }, { &pageDuck, 142 }, { &pageRef, 160 },
                                                            { &pageLoud, 108 }, { &pageCoach, 116 } };
        for (auto& [b, w] : order) { b->setBounds (t.removeFromLeft (w)); t.removeFromLeft (8); }
    }

    // Page plate
    pagePlate = { x0, 596, cw, 190 };
    auto inner = pagePlate.reduced (12, 8).withTrimmedTop (18);

    placeKnobs (inner, { &phrase, &transient, &body, &upward, &drive, &link, &mix, &ceiling }, 9);

    {
        auto c = inner;
        scView.setBounds (c.removeFromLeft (470));
        c.removeFromLeft (14);
        auto col = c.removeFromLeft (130).withTrimmedTop (50);
        deessSplit.setBounds (col.removeFromTop (30));
        c.removeFromLeft (6);
        placeKnobs (c, { &scHpf, &scLpf, &scEqFreq, &scEqGain, &deessFreq }, 5);
    }

    {
        auto c = inner;
        duckView.setBounds (c.removeFromLeft (340));
        c.removeFromLeft (14);
        auto col = c.removeFromLeft (136).withTrimmedTop (4);
        duckOn.setBounds (col.removeFromTop (30));     col.removeFromTop (8);
        duckSource.setBounds (col.removeFromTop (28)); col.removeFromTop (8);
        grooveRate.setBounds (col.removeFromTop (28)); col.removeFromTop (8);
        learn.setBounds (col.removeFromTop (30));
        c.removeFromLeft (6);
        placeKnobs (c, { &duckDepth, &duckThresh, &duckAttack, &duckRelease, &duckLow, &duckHigh, &duckCurve }, 7);
    }

    {
        auto c = inner;
        refView.setBounds (c.removeFromLeft (600));
        c.removeFromLeft (16);
        auto col = c.removeFromLeft (170).withTrimmedTop (6);
        loadRef.setBounds (col.removeFromTop (36));     col.removeFromTop (10);
        matchButton.setBounds (col.removeFromTop (44)); col.removeFromTop (10);
        clearRef.setBounds (col.removeFromTop (30));
    }

    {
        auto c = inner;
        auto col = c.removeFromRight (190).withTrimmedTop (6);
        c.removeFromRight (16);
        loudView.setBounds (c);
        lufsTargetBox.setBounds (col.removeFromTop (30)); col.removeFromTop (12);
        matchLoudness.setBounds (col.removeFromTop (44)); col.removeFromTop (12);
        resetLoudness.setBounds (col.removeFromTop (32));
    }

    coachView.setBounds (inner);

    {   // PRO
        auto c = inner;
        chainView.setBounds (c.removeFromLeft (430));
        c.removeFromLeft (16);
        auto col = c.removeFromLeft (156).withTrimmedTop (2);
        for (auto* b : { &optoOn, &dualRelease, &autoThresh, &delta }) { b->setBounds (col.removeFromTop (30)); col.removeFromTop (6); }
        c.removeFromLeft (12);
        auto col2 = c.removeFromLeft (150).withTrimmedTop (2);
        const std::pair<juce::Label*, juce::ComboBox*> combos[] = { { &topologyLabel, &topologyBox }, { &tiltLabel, &tiltBox }, { &transformerLabel, &transformerBox } };
        for (auto& [l, box] : combos) { l->setBounds (col2.removeFromTop (15)); box->setBounds (col2.removeFromTop (28)); col2.removeFromTop (8); }
        c.removeFromLeft (8);
        placeKnobs (c, { &optoThresh, &releaseSlow, &average }, 3);
    }

    {   // EQ
        auto c = inner;
        eqView.setBounds (c.removeFromLeft (470));
        c.removeFromLeft (14);
        auto col = c.removeFromLeft (110).withTrimmedTop (30);
        eqOn.setBounds (col.removeFromTop (30)); col.removeFromTop (10);
        eqPosBox.setBounds (col.removeFromTop (28));
        c.removeFromLeft (6);
        auto top = c.removeFromTop (c.getHeight() / 2 - 3); c.removeFromTop (6);
        placeKnobRow (top, { &eqLowHz, &eqLmHz, &eqHmHz, &eqHighHz, &eqLmQ }, 5);
        placeKnobRow (c,   { &eqLowDb, &eqLmDb, &eqHmDb, &eqHighDb, &eqHmQ }, 5);
    }

    {   // MULTIBAND
        auto c = inner;
        mbView.setBounds (c.removeFromLeft (330));
        c.removeFromLeft (14);
        auto top = c.removeFromTop (c.getHeight() / 2 - 3); c.removeFromTop (6);
        placeKnobRow (top, { &mbThr[0], &mbRatio[0], &mbGain[0], &mbThr[1], &mbRatio[1], &mbGain[1], &mbThr[2], &mbRatio[2], &mbGain[2] }, 9);
        auto col = c.removeFromLeft (150).withSizeKeepingCentre (140, 30);
        mbOn.setBounds (col);
        placeKnobRow (c, { &mbXLow, &mbXHigh, &mbAttack, &mbRelease }, 6);
    }

    trialOverlay.setBounds (juce::Rectangle<int> (x0, 148, cw, 228));
}

void MainPanel::timerCallback()
{
    duckView.update();
    if (page == 2) duckView.repaint();

    if (proc.ducker.learnReady.exchange (false))
    {
        proc.undoManager.beginNewTransaction ("Learn duck band");
        auto setParam = [this] (const char* id, float v)
        {
            auto* prm = proc.apvts.getParameter (id);
            prm->setValueNotifyingHost (prm->convertTo0to1 (v));
        };
        setParam (ParamID::duckLow,  proc.ducker.learnedLowHz.load());
        setParam (ParamID::duckHigh, proc.ducker.learnedHighHz.load());
        setParam (ParamID::duckOn, 1.0f);
    }
    {
        const int src = (int) proc.apvts.getRawParameterValue (ParamID::duckSource)->load();
        grooveRate.setEnabled (src == 1);
        duckThresh.slider.setEnabled (src == 0);
        learn.setButtonText (proc.ducker.learning.load() ? "LISTENING" : "LEARN");
    }

    // Reference Match
    {
        compman::MatchResult r;
        if (proc.takeMatchResult (r)) { applyMatch (r); liveTick = 1000; }
        const bool busy = proc.getJobState() != CompManAudioProcessor::JobState::Idle;
        const bool matching = proc.getJobState() == CompManAudioProcessor::JobState::Matching;
        matchButton.setButtonText (matching ? "MATCHING " + juce::String (juce::roundToInt (proc.getJobProgress() * 100)) + "%" : "MATCH");
        matchButton.setEnabled (! busy && proc.getReference().valid);
        matchButton.setToggleState (matchButton.isEnabled() || matching, juce::dontSendNotification);   // lit = ready
        loadRef.setEnabled (! busy);
        clearRef.setEnabled (! busy && proc.getReference().valid);
        if (page == 3)
        {
            if (++liveTick >= 30) { liveTick = 0; refView.updateLive(); }
            refView.repaint();
        }
    }

    if (page == 4) loudView.repaint();
    if (page == 6) chainView.repaint();
    if (page == 7) eqView.repaint();
    mbView.update();
    if (page == 8) mbView.repaint();
    trialOverlay.setVisible (proc.license.shouldSilence());
    if (page == 1) scView.repaint();
    if (++coachTick >= 30) { coachTick = 0; updateCoach(); }

    {
        const int mode = (int) proc.apvts.getRawParameterValue (ParamID::mode)->load();
        const bool comp = mode == 0;
        ratio.slider.setEnabled (mode != 1);                       // a gate has no ratio
        for (auto* k : { &phrase, &transient, &body, &upward }) k->slider.setEnabled (comp);
        deessFreq.slider.setEnabled (mode == 3);
        deessSplit.setEnabled (mode == 3);
        range.label.setText (mode == 1 ? "FLOOR" : "RANGE", juce::dontSendNotification);
        const auto badge = proc.license.describe();
        if (licenseBadge.getButtonText() != badge) licenseBadge.setButtonText (badge);
        licenseBadge.setToggleState (proc.license.shouldSilence(), juce::dontSendNotification);
    }

    meters.update();
    scope.repaint();
    curve.repaint();
    meters.repaint();

    auto& pm = proc.presets;
    if (pm.getCurrentIndex() != shownPresetIndex)
    {
        shownPresetIndex = pm.getCurrentIndex();
        if (pm.getName (shownPresetIndex) == pm.getCurrentName())
            presetBox.setSelectedId (shownPresetIndex + 1, juce::dontSendNotification);
        else
            presetBox.setText (pm.getCurrentName(), juce::dontSendNotification);
        deletePreset.setEnabled (! pm.isFactory (shownPresetIndex));
    }

    slotA.setToggleState (proc.getCurrentSlot() == 0, juce::dontSendNotification);
    slotB.setToggleState (proc.getCurrentSlot() == 1, juce::dontSendNotification);
    undo.setEnabled (proc.undoManager.canUndo());
    redo.setEnabled (proc.undoManager.canRedo());

    const double sr = proc.getSampleRate() > 0 ? proc.getSampleRate() : 44100.0;
    const int lat = proc.getLatencySamples();
    latencyLabel.setText (lat == 0 ? juce::String ("ZERO LATENCY")
                                   : "LATENCY  " + juce::String (1000.0 * lat / sr, 1) + " ms",
                          juce::dontSendNotification);
}

//==============================================================================
// Editor: hosts the panel and scales it when the window is resized
//==============================================================================
CompManAudioProcessorEditor::CompManAudioProcessorEditor (CompManAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p), panel (p)
{
    addAndMakeVisible (panel);
    setResizable (true, true);
    setResizeLimits (MainPanel::kWidth * 55 / 100, MainPanel::kHeight * 55 / 100,
                     MainPanel::kWidth * 2,        MainPanel::kHeight * 2);
    getConstrainer()->setFixedAspectRatio ((double) MainPanel::kWidth / (double) MainPanel::kHeight);

    const int w = p.savedEditorWidth > 0 ? juce::jlimit (MainPanel::kWidth * 55 / 100, MainPanel::kWidth * 2, p.savedEditorWidth)
                                         : MainPanel::kWidth;
    setSize (w, juce::roundToInt (w * (double) MainPanel::kHeight / MainPanel::kWidth));
}

void CompManAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);
}

void CompManAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) MainPanel::kWidth;
    panel.setBounds (0, 0, MainPanel::kWidth, MainPanel::kHeight);
    panel.setTransform (juce::AffineTransform::scale (scale));
    proc.savedEditorWidth = getWidth();
}
