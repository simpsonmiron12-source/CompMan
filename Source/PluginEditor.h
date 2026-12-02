#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "CompManLookAndFeel.h"

// XY pad that morphs between VCA / FET / Opto / Vari-Mu characters.
class MorphPad : public juce::Component, public juce::SettableTooltipClient
{
public:
    MorphPad (juce::RangedAudioParameter& x, juce::RangedAudioParameter& y);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> padArea() const;
    void setFromMouse (juce::Point<float>);

    float xVal = 0.0f, yVal = 0.0f;
    juce::ParameterAttachment xAttach, yAttach;
};

// Scrolling display of input level, output level and gain reduction over ~6 seconds.
class HistoryScope : public juce::Component
{
public:
    explicit HistoryScope (CompManAudioProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    CompManAudioProcessor& proc;
};

// Static input -> output curve, drawn from the exact engine gain computer.
class TransferCurve : public juce::Component
{
public:
    explicit TransferCurve (CompManAudioProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    CompManAudioProcessor& proc;
};

// IN / GR / OUT segmented LED ladders with peak hold.
class Meters : public juce::Component
{
public:
    explicit Meters (CompManAudioProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void update();
private:
    CompManAudioProcessor& proc;
    float inDb = -100.0f, outDb = -100.0f, grDb = 0.0f;
    float inHold = -100.0f, outHold = -100.0f; int holdIn = 0, holdOut = 0;
};

// Ghost Duck / Groove Lock display: ducked band on a frequency axis, live depth, beat phase.
class DuckView : public juce::Component
{
public:
    explicit DuckView (CompManAudioProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void update();
private:
    CompManAudioProcessor& proc;
    float duckDb = 0.0f;
    int frame = 0;
};

// Reference Match display: crest / punch / range for reference, your track and the result.
class RefView : public juce::Component
{
public:
    explicit RefView (CompManAudioProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void updateLive();               // re-analyse the live capture (called ~once a second)
private:
    CompManAudioProcessor& proc;
    compman::Fingerprint yours, result;
};

// Loudness page: BS.1770 readouts + 60 s short-term graph with the target line.
class LoudnessView : public juce::Component
{
public:
    explicit LoudnessView (CompManAudioProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    CompManAudioProcessor& proc;
};

// Comp Coach page: up to 4 tips, each with a one-click FIX button.
class CoachView : public juce::Component
{
public:
    CoachView();
    void paint (juce::Graphics&) override;
    void resized() override;
    void setTips (std::vector<compman::CoachTip> newTips);
    std::function<void (const compman::CoachTip&)> onFix;
    int warningCount() const;
private:
    std::vector<compman::CoachTip> tips;
    std::array<juce::TextButton, 4> fixButtons;
    juce::Rectangle<float> rowArea (int i) const;
};

// Sidechain page: the detector's filter response (HPF, LPF, bell, de-ess band).
class ScFilterView : public juce::Component
{
public:
    explicit ScFilterView (CompManAudioProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    CompManAudioProcessor& proc;
};

// PRO page: the signal chain with every stage lit when it's active, plus the opto stage's own GR.
class ChainView : public juce::Component
{
public:
    explicit ChainView (CompManAudioProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    CompManAudioProcessor& proc;
    float optoGr = 0.0f;
};

// EQ page: response curve with four draggable nodes (drag = freq/gain, wheel = Q, double-click = 0 dB).
class EqView : public juce::Component
{
public:
    explicit EqView (CompManAudioProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
private:
    juce::Rectangle<float> plotArea() const;
    float xOf (float hz) const;
    float hzOf (float x) const;
    float yOf (float db) const;
    float dbOf (float y) const;
    juce::Point<float> nodePos (int band) const;
    int nodeAt (juce::Point<float>) const;
    void setParam (const char* id, float value);
    CompManAudioProcessor& proc;
    int dragging = -1;
};

// MULTIBAND page: the three bands on a frequency axis with live gain reduction.
class MultibandView : public juce::Component
{
public:
    explicit MultibandView (CompManAudioProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void update();
private:
    CompManAudioProcessor& proc;
    std::array<float, 3> gr {};
};

// Shown over the screens when the 30-day trial has ended.
class TrialOverlay : public juce::Component
{
public:
    TrialOverlay();
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::TextButton activate { "ENTER LICENSE KEY" }, getKey { "GET A FREE KEY" };
};

// Everything you see, laid out at a fixed base size. The editor scales it for resizing.
class MainPanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int kWidth = 1200, kHeight = 800;

    explicit MainPanel (CompManAudioProcessor&);
    ~MainPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    struct Knob
    {
        juce::Slider slider;
        juce::Label  label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        void setVisible (bool v) { slider.setVisible (v); label.setVisible (v); }
    };
    using ButtonAttach = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAttach  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    void addKnob (Knob&, const char* paramID, const juce::String& name, const juce::String& tooltip);
    void addCombo (juce::ComboBox&, std::unique_ptr<ComboAttach>&, const char* paramID, const juce::String& tooltip);
    void addToggle (juce::ToggleButton&, std::unique_ptr<ButtonAttach>&, const char* paramID, const juce::String& tooltip);
    void addTextButton (juce::TextButton&, const juce::String& tooltip, std::function<void()> onClick);
    static void placeKnobs (juce::Rectangle<int> area, std::initializer_list<Knob*> knobs, int slots);

    void setPage (int page);
    void rebuildPresetList();
    void showSaveDialog();
    void confirmDelete();
    void loadPreset (int index);
    void chooseReference();
    void applyMatch (const compman::MatchResult&);

    CompManAudioProcessor& proc;
    CompManLookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Image metal, logo;
    int page = 0;

    // Dynamics (always visible)
    Knob input, threshold, ratio, knee, attack, hold, release, lookahead, range, output;
    // Page 0: character
    Knob phrase, transient, body, upward, drive, link, mix, ceiling;
    // Sidechain page
    Knob scHpf, scLpf, scEqFreq, scEqGain, deessFreq;
    juce::ToggleButton deessSplit { "SPLIT BAND" };
    std::unique_ptr<ButtonAttach> deessSplitAttachment;
    juce::ComboBox modeBox;
    std::unique_ptr<ComboAttach> modeAttachment;
    // Licensing
    juce::TextButton licenseBadge, manualButton { "MANUAL" };
    void showLicenseDialog();
    void startActivation (const juce::String& key);
    TrialOverlay trialOverlay;
    // PRO page
    Knob optoThresh, releaseSlow, average;
    juce::ToggleButton optoOn { "OPTO STAGE" }, dualRelease { "DUAL RELEASE" }, autoThresh { "AUTO THRESHOLD" }, delta { "DELTA LISTEN" };
    std::unique_ptr<ButtonAttach> optoOnAttachment, dualReleaseAttachment, autoThreshAttachment, deltaAttachment;
    juce::ComboBox topologyBox, tiltBox, transformerBox;
    std::unique_ptr<ComboAttach> topologyAttachment, tiltAttachment, transformerAttachment;
    juce::Label topologyLabel, tiltLabel, transformerLabel;
    ChainView chainView;
    // EQ page
    Knob eqLowHz, eqLowDb, eqLmHz, eqLmDb, eqLmQ, eqHmHz, eqHmDb, eqHmQ, eqHighHz, eqHighDb;
    juce::ToggleButton eqOn { "EQ ON" };
    std::unique_ptr<ButtonAttach> eqOnAttachment;
    juce::ComboBox eqPosBox;
    std::unique_ptr<ComboAttach> eqPosAttachment;
    EqView eqView;
    // MULTIBAND page
    Knob mbXLow, mbXHigh, mbAttack, mbRelease;
    std::array<Knob, 3> mbThr, mbRatio, mbGain;
    juce::ToggleButton mbOn { "MULTIBAND ON" };
    std::unique_ptr<ButtonAttach> mbOnAttachment;
    MultibandView mbView;
    void addSmallLabel (juce::Label&, const juce::String&);
    static void placeKnobRow (juce::Rectangle<int> area, std::initializer_list<Knob*> knobs, int slots);
    // Page 1: Ghost Duck / Groove Lock
    Knob duckDepth, duckThresh, duckAttack, duckRelease, duckLow, duckHigh, duckCurve;
    juce::ToggleButton duckOn { "DUCK ON" };
    std::unique_ptr<ButtonAttach> duckOnAttachment;
    juce::ComboBox duckSource, grooveRate;
    std::unique_ptr<ComboAttach> duckSourceAttachment, grooveRateAttachment;
    juce::TextButton learn { "LEARN" };
    // Page 2: Reference Match
    juce::TextButton loadRef { "LOAD REFERENCE" }, matchButton { "MATCH" }, clearRef { "CLEAR" };
    std::unique_ptr<juce::FileChooser> fileChooser;
    // Page 3: Loudness
    juce::ComboBox lufsTargetBox;
    std::unique_ptr<ComboAttach> lufsTargetAttachment;
    juce::TextButton matchLoudness { "MATCH LOUDNESS" }, resetLoudness { "RESET METER" };
    // Page 4: Comp Coach
    void updateCoach();
    void applyFix (const compman::CoachTip&);

    // Toolbar
    juce::ToggleButton autoGain { "AUTO GAIN" }, clip { "CLIPPER" }, scListen { "SC LISTEN" };
    std::unique_ptr<ButtonAttach> autoGainAttachment, clipAttachment, scListenAttachment;
    juce::ComboBox satMode, stereoMode, oversampling, compKey;
    std::unique_ptr<ComboAttach> satModeAttachment, stereoModeAttachment, oversamplingAttachment, compKeyAttachment;
    juce::Label latencyLabel;

    // Header
    juce::ComboBox presetBox;
    juce::TextButton prevPreset { "<" }, nextPreset { ">" }, savePreset { "SAVE" }, deletePreset { "DEL" };
    juce::TextButton slotA { "A" }, slotB { "B" }, copySlot { "COPY" }, undo { "UNDO" }, redo { "REDO" };
    int shownPresetIndex = -2;

    // Page selector
    juce::TextButton pageChar { "CHARACTER" }, pageSc { "SIDECHAIN" }, pageDuck { "DUCK / GROOVE" },
                     pageRef { "REFERENCE MATCH" }, pageLoud { "LOUDNESS" }, pageCoach { "COACH" },
                     pagePro { "PRO" }, pageEq { "EQ" }, pageMb { "MULTIBAND" };
    static constexpr int kNumPages = 9;
    std::array<juce::TextButton*, kNumPages> pageButtons() { return { &pageChar, &pageSc, &pageDuck, &pageRef, &pageLoud, &pageCoach, &pagePro, &pageEq, &pageMb }; }

    DuckView duckView;
    RefView refView;
    LoudnessView loudView;
    ScFilterView scView;
    CoachView coachView;
    int coachTick = 0;
    MorphPad morphPad;
    HistoryScope scope;
    TransferCurve curve;
    Meters meters;

    juce::Rectangle<int> headerArea, toolbarArea, dynamicsPlate, pagePlate, tabsArea;
    int liveTick = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainPanel)
};

class CompManAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit CompManAudioProcessorEditor (CompManAudioProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    CompManAudioProcessor& proc;
    MainPanel panel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CompManAudioProcessorEditor)
};
