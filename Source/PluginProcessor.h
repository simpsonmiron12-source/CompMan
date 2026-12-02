#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "dsp/CompManEngine.h"
#include "dsp/Ducker.h"
#include "dsp/RefMatch.h"
#include "dsp/Loudness.h"
#include "dsp/Coach.h"
#include "PresetManager.h"
#include "dsp/ProStages.h"
#include "ocr_licensing/OCRLicensing.h"

#include <array>
#include <atomic>
#include <mutex>
#include <thread>

namespace ParamID
{
    inline constexpr const char* input        = "input";
    inline constexpr const char* threshold    = "threshold";
    inline constexpr const char* ratio        = "ratio";
    inline constexpr const char* knee         = "knee";
    inline constexpr const char* attack       = "attack";
    inline constexpr const char* release      = "release";
    inline constexpr const char* range        = "range";
    inline constexpr const char* morphX       = "morphX";
    inline constexpr const char* morphY       = "morphY";
    inline constexpr const char* phrase       = "phrase";
    inline constexpr const char* transient    = "transient";
    inline constexpr const char* body         = "body";
    inline constexpr const char* upward       = "upward";
    inline constexpr const char* drive        = "drive";
    inline constexpr const char* satMode      = "satMode";
    inline constexpr const char* scHpf        = "scHpf";
    inline constexpr const char* link         = "link";
    inline constexpr const char* mix          = "mix";
    inline constexpr const char* output       = "output";
    inline constexpr const char* autoGain     = "autoGain";
    // Phase 2
    inline constexpr const char* lookahead    = "lookahead";
    inline constexpr const char* hold         = "hold";
    inline constexpr const char* stereoMode   = "stereoMode";
    inline constexpr const char* oversampling = "oversampling";
    inline constexpr const char* clip         = "clip";
    inline constexpr const char* ceiling      = "ceiling";
    inline constexpr const char* scListen     = "scListen";
    // Phase 3: Ghost Duck / Groove Lock
    inline constexpr const char* compKey      = "compKey";
    inline constexpr const char* duckOn       = "duckOn";
    inline constexpr const char* duckSource   = "duckSource";
    inline constexpr const char* duckDepth    = "duckDepth";
    inline constexpr const char* duckThresh   = "duckThresh";
    inline constexpr const char* duckAttack   = "duckAttack";
    inline constexpr const char* duckRelease  = "duckRelease";
    inline constexpr const char* duckLow      = "duckLow";
    inline constexpr const char* duckHigh     = "duckHigh";
    inline constexpr const char* duckCurve    = "duckCurve";
    inline constexpr const char* grooveRate   = "grooveRate";
    // Phase 5
    inline constexpr const char* lufsTarget   = "lufsTarget";
    // Phase 6
    inline constexpr const char* mode         = "mode";
    inline constexpr const char* scLpf        = "scLpf";
    inline constexpr const char* scEqFreq     = "scEqFreq";
    inline constexpr const char* scEqGain     = "scEqGain";
    inline constexpr const char* deessFreq    = "deessFreq";
    inline constexpr const char* deessSplit   = "deessSplit";
    // Phase 7: pro compression
    inline constexpr const char* dualRelease  = "dualRelease";
    inline constexpr const char* releaseSlow  = "releaseSlow";
    inline constexpr const char* average      = "average";
    inline constexpr const char* optoOn       = "optoOn";
    inline constexpr const char* optoThresh   = "optoThresh";
    inline constexpr const char* transformer  = "transformer";
    inline constexpr const char* detTilt      = "detTilt";
    inline constexpr const char* topology     = "topology";
    inline constexpr const char* autoThresh   = "autoThresh";
    inline constexpr const char* delta        = "delta";
    // Phase 7: multiband
    inline constexpr const char* mbOn         = "mbOn";
    inline constexpr const char* mbXLow       = "mbXLow";
    inline constexpr const char* mbXHigh      = "mbXHigh";
    inline constexpr const char* mbAttack     = "mbAttack";
    inline constexpr const char* mbRelease    = "mbRelease";
    inline const char* const mbThr[3]   = { "mbThr1", "mbThr2", "mbThr3" };
    inline const char* const mbRatio[3] = { "mbRatio1", "mbRatio2", "mbRatio3" };
    inline const char* const mbGain[3]  = { "mbGain1", "mbGain2", "mbGain3" };
    // Phase 7: 4-band EQ
    inline constexpr const char* eqOn         = "eqOn";
    inline constexpr const char* eqPos        = "eqPos";
    inline constexpr const char* eqLowHz      = "eqLowHz";
    inline constexpr const char* eqLowDb      = "eqLowDb";
    inline constexpr const char* eqLmHz       = "eqLmHz";
    inline constexpr const char* eqLmDb       = "eqLmDb";
    inline constexpr const char* eqLmQ        = "eqLmQ";
    inline constexpr const char* eqHmHz       = "eqHmHz";
    inline constexpr const char* eqHmDb       = "eqHmDb";
    inline constexpr const char* eqHmQ        = "eqHmQ";
    inline constexpr const char* eqHighHz     = "eqHighHz";
    inline constexpr const char* eqHighDb     = "eqHighDb";
}

class CompManAudioProcessor : public juce::AudioProcessor, private juce::AudioProcessorParameter::Listener
{
public:
    CompManAudioProcessor();
    ~CompManAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return true; }    // MIDI notes can trigger the duck
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    // Factory presets are also exposed as host "programs" (FL Studio, Reaper, Cubase show these)
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    // ---- A/B snapshots -------------------------------------------------------
    int  getCurrentSlot() const { return currentSlot; }
    void switchToSlot (int slot);          // 0 = A, 1 = B
    void copyCurrentToOtherSlot();

    juce::UndoManager undoManager;
    juce::AudioProcessorValueTreeState apvts;
    PresetManager presets { apvts };
    compman::Engine engine;
    compman::Ducker ducker;
    compman::LoudnessMeter loudness;                      // measures CompMan's output
    compman::MultibandComp multiband;
    compman::FourBandEQ eqPre, eqPostWet, eqPostDry;
    ocr::LicenseClient license { makeLicenseConfig() };
    static ocr::LicenseConfig makeLicenseConfig();

    compman::EQParams currentEqParams() const { return readEqParams(); }
    compman::MBParams currentMbParams() const { return readMbParams(); }
    bool eqIsPost() const { return get (ParamID::eqPos) > 0.5f; }

    compman::Params currentParams() const { return readParams(); }
    compman::DuckParams currentDuckParams() const { return readDuckParams(); }
    float targetLufs() const;
    std::atomic<bool> hostTempoKnown { false };

    // Ghost Duck helpers for the GUI
    void requestLearn() { learnRequest.store (true); }
    std::atomic<bool>  sidechainConnected { false };
    std::atomic<float> hostBpm { 120.0f };
    std::atomic<bool>  hostPlaying { false };

    // GR / level history for the scrolling display (written by audio thread, read by GUI)
    static constexpr int kHistorySize = 512;
    struct HistoryPoint { float inDb = -100.0f, outDb = -100.0f, grDb = 0.0f; };
    std::array<HistoryPoint, kHistorySize> history {};
    std::atomic<int> historyWrite { 0 };

    // Editor size + page, remembered with the session
    int savedEditorWidth = 0;
    int savedPage = 0;

    // ---- Reference Match -------------------------------------------------------
    enum class JobState { Idle, LoadingReference, Matching };
    void loadReference (const juce::File& file);         // analyses on a background thread
    void clearReference();
    void startMatch();                                    // searches settings on a background thread
    JobState getJobState() const { return jobState.load(); }
    float getJobProgress() const { return jobProgress.load(); }
    juce::String getStatusMessage() const { std::lock_guard<std::mutex> l (refLock); return statusMessage; }
    compman::Fingerprint getReference (juce::String* name = nullptr) const
    {
        std::lock_guard<std::mutex> l (refLock);
        if (name) *name = referenceName;
        return reference;
    }
    float capturedSeconds() const;                        // how much of your track has been heard
    void analyseLive (compman::Fingerprint& yours, compman::Fingerprint& result) const;
    bool takeMatchResult (compman::MatchResult& out);     // true once per finished match


private:
    compman::Params readParams() const;
    compman::DuckParams readDuckParams() const;
    compman::EQParams readEqParams() const;
    compman::MBParams readMbParams() const;
    std::atomic<bool> learnRequest { false };

    // Reference Match internals
    void parameterValueChanged (int, float) override { settingsChanged.store (true); }
    void parameterGestureChanged (int, bool) override {}
    std::atomic<bool> settingsChanged { true };
    std::atomic<long> outputSettled { 0 };               // samples processed since the last settings change
    void runJob (std::function<void()> job);
    std::vector<float> snapshot (const std::vector<float>& ring, int seconds) const;
    static constexpr int kCaptureSeconds = 10;
    std::vector<float> captureIn, captureOut;            // rolling mono capture of input / output
    std::atomic<int> captureWrite { 0 };
    std::atomic<long> captureHeard { 0 };                // samples of non-silent input heard
    double captureRate = 44100.0;

    mutable std::mutex refLock;
    compman::Fingerprint reference;
    juce::String referenceName, statusMessage { "Load a reference track to begin" };
    compman::MatchResult pendingMatch;
    bool matchReady = false;
    std::thread worker;
    std::atomic<bool> cancelJob { false };
    std::atomic<JobState> jobState { JobState::Idle };
    std::atomic<float> jobProgress { 0.0f };
    float get (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    // Oversampling: index 0 = off, 1 = 2x, 2 = 4x, 3 = 8x. 4 channels = wet L/R + dry L/R.
    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 4> oversamplers;
    std::array<compman::Finisher, 4> finishers;
    juce::AudioBuffer<float> scratch;     // ch 0-1 wet, ch 2-3 dry
    int preparedBlock = 0, lastOsIndex = -1, lastLatency = -1;

    std::array<juce::ValueTree, 2> slots;
    int currentSlot = 0;

    float licenseGain = 1.0f;                              // fades to silence when the trial has ended

    int samplesSinceHistory = 0, historyInterval = 512;
    float histIn = 0.0f, histOut = 0.0f, histGr = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CompManAudioProcessor)
};
