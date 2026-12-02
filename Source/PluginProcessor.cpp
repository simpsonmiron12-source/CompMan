#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

CompManAudioProcessor::CompManAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)
                          .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, &undoManager, "CompManState", createParameterLayout())
{
    for (auto* prm : getParameters()) prm->addListener (this);
}

CompManAudioProcessor::~CompManAudioProcessor()
{
    for (auto* prm : getParameters()) prm->removeListener (this);
    cancelJob.store (true);
    if (worker.joinable()) worker.join();
}

APVTS::ParameterLayout CompManAudioProcessor::createParameterLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    auto dB = AudioParameterFloatAttributes()
                  .withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; })
                  .withValueFromStringFunction ([] (const String& s) { return s.getFloatValue(); });
    auto ms = AudioParameterFloatAttributes()
                  .withStringFromValueFunction ([] (float v, int)
                  {
                      if (v < 1.0f)   return String (v, 2) + " ms";
                      if (v < 100.0f) return String (v, 1) + " ms";
                      if (v < 1000.0f) return String (roundToInt (v)) + " ms";
                      return String (v / 1000.0f, 2) + " s";
                  })
                  .withValueFromStringFunction ([] (const String& s)
                  {
                      const float v = s.getFloatValue();
                      return s.containsIgnoreCase ("ms") || ! s.trim().endsWithIgnoreCase ("s") ? v : v * 1000.0f;
                  });
    auto pct = AudioParameterFloatAttributes()
                   .withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + "%"; })
                   .withValueFromStringFunction ([] (const String& s) { return s.getFloatValue() / 100.0f; });

    auto skewed = [] (float lo, float hi, float centre)
    {
        NormalisableRange<float> r (lo, hi);
        r.setSkewForCentre (centre);
        return r;
    };

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::input, 1 },     "Input",     NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f, dB));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::threshold, 1 }, "Threshold", NormalisableRange<float> (-60.0f, 0.0f, 0.01f), -18.0f, dB));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::ratio, 1 },     "Ratio",     skewed (1.0f, 20.0f, 4.0f), 4.0f,
                     AudioParameterFloatAttributes()
                     .withStringFromValueFunction ([] (float v, int) { return String (v, 1) + ":1"; })
                     .withValueFromStringFunction ([] (const String& s) { return s.getFloatValue(); })));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::knee, 1 },      "Knee",      NormalisableRange<float> (0.0f, 24.0f, 0.01f), 6.0f, dB));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::attack, 1 },    "Attack",    skewed (0.05f, 250.0f, 10.0f), 10.0f, ms));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::release, 1 },   "Release",   skewed (5.0f, 2500.0f, 150.0f), 120.0f, ms));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::range, 1 },     "Range",     NormalisableRange<float> (0.0f, 60.0f, 0.01f), 40.0f, dB));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::morphX, 1 },    "Morph X",   NormalisableRange<float> (0.0f, 1.0f), 0.0f, pct));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::morphY, 1 },    "Morph Y",   NormalisableRange<float> (0.0f, 1.0f), 0.0f, pct));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::phrase, 1 },    "Phrase",    NormalisableRange<float> (0.0f, 1.0f), 0.5f, pct));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::transient, 1 }, "Transient", NormalisableRange<float> (0.0f, 2.0f), 1.0f, pct));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::body, 1 },      "Body",      NormalisableRange<float> (0.0f, 2.0f), 1.0f, pct));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::upward, 1 },    "Upward",    NormalisableRange<float> (0.0f, 1.0f), 0.0f, pct));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::drive, 1 },     "Drive",     NormalisableRange<float> (0.0f, 1.0f), 0.0f, pct));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamID::satMode, 1 },  "Saturation", StringArray { "Tube", "Tape", "Diode" }, 0));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::scHpf, 1 },     "SC HPF",    skewed (20.0f, 500.0f, 100.0f), 20.0f,
                     AudioParameterFloatAttributes()
                     .withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " Hz"; })
                     .withValueFromStringFunction ([] (const String& s) { return s.getFloatValue(); })));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::link, 1 },      "Link",      NormalisableRange<float> (0.0f, 1.0f), 1.0f, pct));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::mix, 1 },       "Mix",       NormalisableRange<float> (0.0f, 1.0f), 1.0f, pct));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::output, 1 },    "Output",    NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f, dB));
    p.push_back (std::make_unique<AudioParameterBool>  (ParameterID { ParamID::autoGain, 1 },  "Auto Gain", true));

    // Phase 2
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::lookahead, 1 }, "Lookahead", NormalisableRange<float> (0.0f, 20.0f, 0.01f), 0.0f, ms));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::hold, 1 },      "Hold",      skewed (0.0f, 500.0f, 60.0f), 0.0f, ms));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamID::stereoMode, 1 }, "Stereo Mode",
                     StringArray { "Stereo", "Mid/Side", "Mid only", "Side only" }, 0));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamID::oversampling, 1 }, "Oversampling",
                     StringArray { "OS off", "OS 2x", "OS 4x", "OS 8x" }, 0));
    p.push_back (std::make_unique<AudioParameterBool>  (ParameterID { ParamID::clip, 1 },      "Clipper", false));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::ceiling, 1 },   "Ceiling",   NormalisableRange<float> (-12.0f, 0.0f, 0.01f), -0.3f, dB));
    p.push_back (std::make_unique<AudioParameterBool>  (ParameterID { ParamID::scListen, 1 },  "SC Listen", false));

    // Phase 3: Ghost Duck / Groove Lock
    auto hz = AudioParameterFloatAttributes()
                  .withStringFromValueFunction ([] (float v, int)
                  {
                      if (v < 1000.0f) return String (roundToInt (v)) + " Hz";
                      return String (v / 1000.0f, v < 10000.0f ? 2 : 1) + " kHz";
                  })
                  .withValueFromStringFunction ([] (const String& s)
                  {
                      const float v = s.getFloatValue();
                      return s.containsIgnoreCase ("k") ? v * 1000.0f : v;
                  });
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamID::compKey, 1 }, "Comp Key",
                     StringArray { "Key: Internal", "Key: Sidechain" }, 0));
    p.push_back (std::make_unique<AudioParameterBool>  (ParameterID { ParamID::duckOn, 1 },      "Duck On", false));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamID::duckSource, 1 }, "Duck Source",
                     StringArray { "Sidechain", "Groove Lock", "MIDI notes" }, 0));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::duckDepth, 1 },   "Duck Depth",   NormalisableRange<float> (0.0f, 36.0f, 0.01f), 12.0f, dB));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::duckThresh, 1 },  "Duck Trigger", NormalisableRange<float> (-60.0f, 0.0f, 0.01f), -30.0f, dB));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::duckAttack, 1 },  "Duck Attack",  skewed (0.1f, 50.0f, 5.0f), 5.0f, ms));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::duckRelease, 1 }, "Duck Release", skewed (10.0f, 1000.0f, 150.0f), 150.0f, ms));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::duckLow, 1 },     "Duck Low",     skewed (20.0f, 20000.0f, 632.0f), 20.0f, hz));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::duckHigh, 1 },    "Duck High",    skewed (20.0f, 20000.0f, 632.0f), 20000.0f, hz));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::duckCurve, 1 },   "Duck Curve",   NormalisableRange<float> (0.0f, 1.0f), 0.5f, pct));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamID::grooveRate, 1 }, "Groove Rate",
                     StringArray { "1/1", "1/2", "1/4", "1/8", "1/16", "1/2 T", "1/4 T", "1/8 T", "1/4 .", "1/8 ." }, 2));

    // Phase 6: dynamics mode, sidechain EQ, de-esser
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamID::mode, 1 }, "Mode",
                     StringArray { "Compressor", "Gate", "Expander", "De-esser" }, 0));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::scLpf, 1 },     "SC LPF",     skewed (500.0f, 20000.0f, 4000.0f), 20000.0f, hz));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::scEqFreq, 1 },  "SC EQ Freq", skewed (40.0f, 12000.0f, 1000.0f), 1000.0f, hz));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::scEqGain, 1 },  "SC EQ Gain", NormalisableRange<float> (-12.0f, 12.0f, 0.01f), 0.0f, dB));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::deessFreq, 1 }, "De-ess Freq", skewed (2000.0f, 12000.0f, 6000.0f), 6000.0f, hz));
    p.push_back (std::make_unique<AudioParameterBool>  (ParameterID { ParamID::deessSplit, 1 }, "De-ess Split", true));

    // Phase 7: pro compression stages
    p.push_back (std::make_unique<AudioParameterBool>  (ParameterID { ParamID::dualRelease, 1 }, "Dual Release", false));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::releaseSlow, 1 }, "Slow Release", skewed (100.0f, 5000.0f, 800.0f), 800.0f, ms));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::average, 1 },     "Average",      skewed (10.0f, 1000.0f, 200.0f), 200.0f, ms));
    p.push_back (std::make_unique<AudioParameterBool>  (ParameterID { ParamID::optoOn, 1 },      "Opto Stage", false));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::optoThresh, 1 },  "Opto Threshold", NormalisableRange<float> (-40.0f, 0.0f, 0.01f), -20.0f, dB));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamID::transformer, 1 }, "Transformer",
                     StringArray { "Off", "Nickel", "Iron", "Steel" }, 0));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamID::detTilt, 1 }, "Detector Tilt",
                     StringArray { "Off", "Medium", "Strong" }, 0));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamID::topology, 1 }, "Topology",
                     StringArray { "Auto (Morph)", "Feed-forward", "Feedback" }, 0));
    p.push_back (std::make_unique<AudioParameterBool>  (ParameterID { ParamID::autoThresh, 1 },  "Auto Threshold", false));
    p.push_back (std::make_unique<AudioParameterBool>  (ParameterID { ParamID::delta, 1 },       "Delta Listen", false));

    // Phase 7: 3-band multiband
    p.push_back (std::make_unique<AudioParameterBool>  (ParameterID { ParamID::mbOn, 1 },    "Multiband", false));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::mbXLow, 1 },  "MB Low X",  skewed (40.0f, 1000.0f, 200.0f), 200.0f, hz));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::mbXHigh, 1 }, "MB High X", skewed (1000.0f, 12000.0f, 3000.0f), 3000.0f, hz));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::mbAttack, 1 },  "MB Attack",  skewed (0.5f, 200.0f, 10.0f), 10.0f, ms));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::mbRelease, 1 }, "MB Release", skewed (10.0f, 2000.0f, 150.0f), 120.0f, ms));
    {
        const char* bandName[3] = { "Low", "Mid", "High" };
        for (int b = 0; b < 3; ++b)
        {
            const String n = String ("MB ") + bandName[b];
            p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::mbThr[b], 1 },   n + " Thresh", NormalisableRange<float> (-60.0f, 0.0f, 0.01f), -20.0f, dB));
            p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::mbRatio[b], 1 }, n + " Ratio", skewed (1.0f, 20.0f, 4.0f), 3.0f,
                             AudioParameterFloatAttributes()
                             .withStringFromValueFunction ([] (float v, int) { return String (v, 1) + ":1"; })
                             .withValueFromStringFunction ([] (const String& t) { return t.getFloatValue(); })));
            p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::mbGain[b], 1 },  n + " Gain", NormalisableRange<float> (-12.0f, 12.0f, 0.01f), 0.0f, dB));
        }
    }

    // Phase 7: 4-band EQ
    auto q = AudioParameterFloatAttributes()
                 .withStringFromValueFunction ([] (float v, int) { return "Q " + String (v, 2); })
                 .withValueFromStringFunction ([] (const String& t) { return t.retainCharacters ("0123456789.").getFloatValue(); });
    p.push_back (std::make_unique<AudioParameterBool>  (ParameterID { ParamID::eqOn, 1 },     "EQ", false));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamID::eqPos, 1 },   "EQ Position", StringArray { "Pre", "Post" }, 1));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::eqLowHz, 1 },  "EQ Low Freq",   skewed (20.0f, 1000.0f, 120.0f), 100.0f, hz));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::eqLowDb, 1 },  "EQ Low Gain",   NormalisableRange<float> (-18.0f, 18.0f, 0.01f), 0.0f, dB));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::eqLmHz, 1 },   "EQ LoMid Freq", skewed (60.0f, 4000.0f, 500.0f), 400.0f, hz));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::eqLmDb, 1 },   "EQ LoMid Gain", NormalisableRange<float> (-18.0f, 18.0f, 0.01f), 0.0f, dB));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::eqLmQ, 1 },    "EQ LoMid Q",    skewed (0.2f, 8.0f, 1.0f), 1.0f, q));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::eqHmHz, 1 },   "EQ HiMid Freq", skewed (500.0f, 16000.0f, 3000.0f), 3000.0f, hz));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::eqHmDb, 1 },   "EQ HiMid Gain", NormalisableRange<float> (-18.0f, 18.0f, 0.01f), 0.0f, dB));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::eqHmQ, 1 },    "EQ HiMid Q",    skewed (0.2f, 8.0f, 1.0f), 1.0f, q));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::eqHighHz, 1 }, "EQ High Freq",  skewed (2000.0f, 20000.0f, 8000.0f), 10000.0f, hz));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::eqHighDb, 1 }, "EQ High Gain",  NormalisableRange<float> (-18.0f, 18.0f, 0.01f), 0.0f, dB));

    // Phase 5: loudness target (not automatable - it's a setting, not a sound)
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamID::lufsTarget, 1 }, "Loudness Target",
                     StringArray { "-23 LUFS  Broadcast", "-16 LUFS  Podcast", "-14 LUFS  Streaming", "-11 LUFS  Loud Pop",
                                   "-9 LUFS  Club / Rap", "-7 LUFS  Max Loud" }, 2,
                     AudioParameterChoiceAttributes().withAutomatable (false)));

    return { p.begin(), p.end() };
}

float CompManAudioProcessor::targetLufs() const
{
    static constexpr float targets[] = { -23.0f, -16.0f, -14.0f, -11.0f, -9.0f, -7.0f };
    return targets[juce::jlimit (0, 5, (int) get (ParamID::lufsTarget))];
}

compman::DuckParams CompManAudioProcessor::readDuckParams() const
{
    static constexpr double rateBeats[] = { 4.0, 2.0, 1.0, 0.5, 0.25, 4.0 / 3.0, 2.0 / 3.0, 1.0 / 3.0, 1.5, 0.75 };
    compman::DuckParams d;
    d.on            = get (ParamID::duckOn) > 0.5f;
    d.source        = (compman::DuckSource) juce::jlimit (0, 2, (int) get (ParamID::duckSource));
    d.depthDb       = get (ParamID::duckDepth);
    d.thresholdDb   = get (ParamID::duckThresh);
    d.attackMs      = get (ParamID::duckAttack);
    d.releaseMs     = get (ParamID::duckRelease);
    d.lowHz         = get (ParamID::duckLow);
    d.highHz        = get (ParamID::duckHigh);
    d.curve         = get (ParamID::duckCurve);
    d.divisionBeats = rateBeats[juce::jlimit (0, 9, (int) get (ParamID::grooveRate))];
    return d;
}

compman::Params CompManAudioProcessor::readParams() const
{
    compman::Params p;
    p.inputDb     = get (ParamID::input);
    p.thresholdDb = get (ParamID::threshold);
    p.ratio       = get (ParamID::ratio);
    p.kneeDb      = get (ParamID::knee);
    p.attackMs    = get (ParamID::attack);
    p.releaseMs   = get (ParamID::release);
    p.rangeDb     = get (ParamID::range);
    p.morphX      = get (ParamID::morphX);
    p.morphY      = get (ParamID::morphY);
    p.phrase      = get (ParamID::phrase);
    p.transient   = get (ParamID::transient);
    p.body        = get (ParamID::body);
    p.upward      = get (ParamID::upward);
    p.drive       = get (ParamID::drive);
    p.satMode     = (compman::SatMode) juce::jlimit (0, 2, (int) get (ParamID::satMode));
    p.scHpfHz     = get (ParamID::scHpf);
    p.link        = get (ParamID::link);
    p.mix         = get (ParamID::mix);
    p.outputDb    = get (ParamID::output);
    p.autoGain    = get (ParamID::autoGain) > 0.5f;
    p.lookaheadMs = get (ParamID::lookahead);
    p.holdMs      = get (ParamID::hold);
    p.stereoMode  = (compman::StereoMode) juce::jlimit (0, 3, (int) get (ParamID::stereoMode));
    p.clipOn      = get (ParamID::clip) > 0.5f;
    p.clipCeilingDb = get (ParamID::ceiling);
    p.scListen    = get (ParamID::scListen) > 0.5f;
    p.mode        = (compman::DynMode) juce::jlimit (0, 3, (int) get (ParamID::mode));
    p.scLpfHz     = get (ParamID::scLpf);
    p.scEqFreqHz  = get (ParamID::scEqFreq);
    p.scEqGainDb  = get (ParamID::scEqGain);
    p.deessHz     = get (ParamID::deessFreq);
    p.deessSplit  = get (ParamID::deessSplit) > 0.5f;
    p.dualRelease   = get (ParamID::dualRelease) > 0.5f;
    p.releaseSlowMs = get (ParamID::releaseSlow);
    p.averageMs     = get (ParamID::average);
    p.optoOn        = get (ParamID::optoOn) > 0.5f;
    p.optoThreshDb  = get (ParamID::optoThresh);
    p.transformer   = juce::jlimit (0, 3, (int) get (ParamID::transformer));
    p.detTilt       = juce::jlimit (0, 2, (int) get (ParamID::detTilt));
    p.topology      = juce::jlimit (0, 2, (int) get (ParamID::topology));
    p.autoThresh    = get (ParamID::autoThresh) > 0.5f;
    p.delta         = get (ParamID::delta) > 0.5f;
    return p;
}

compman::EQParams CompManAudioProcessor::readEqParams() const
{
    compman::EQParams e;
    e.on     = get (ParamID::eqOn) > 0.5f;
    e.lowHz  = get (ParamID::eqLowHz);  e.lowDb  = get (ParamID::eqLowDb);
    e.lmHz   = get (ParamID::eqLmHz);   e.lmDb   = get (ParamID::eqLmDb);   e.lmQ = get (ParamID::eqLmQ);
    e.hmHz   = get (ParamID::eqHmHz);   e.hmDb   = get (ParamID::eqHmDb);   e.hmQ = get (ParamID::eqHmQ);
    e.highHz = get (ParamID::eqHighHz); e.highDb = get (ParamID::eqHighDb);
    return e;
}

compman::MBParams CompManAudioProcessor::readMbParams() const
{
    compman::MBParams m;
    m.on        = get (ParamID::mbOn) > 0.5f;
    m.xLowHz    = get (ParamID::mbXLow);
    m.xHighHz   = std::max (get (ParamID::mbXHigh), m.xLowHz * 1.5f);
    m.attackMs  = get (ParamID::mbAttack);
    m.releaseMs = get (ParamID::mbRelease);
    for (int b = 0; b < 3; ++b)
    {
        m.thresholdDb[(size_t) b] = get (ParamID::mbThr[b]);
        m.ratio[(size_t) b]       = get (ParamID::mbRatio[b]);
        m.gainDb[(size_t) b]      = get (ParamID::mbGain[b]);
    }
    return m;
}

ocr::LicenseConfig CompManAudioProcessor::makeLicenseConfig()
{
    ocr::LicenseConfig c;
    c.productId   = "compman";
    c.productName = "CompMan";
    c.trialDays   = 30;
    return c;
}

void CompManAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    preparedBlock = juce::jmax (32, samplesPerBlock);
    scratch.setSize (4, preparedBlock);
    engine.prepare (sampleRate, preparedBlock);
    engine.setParams (readParams());
    ducker.setParams (readDuckParams());
    ducker.prepare (sampleRate);
    loudness.prepare (sampleRate);
    multiband.setParams (readMbParams());
    multiband.prepare (sampleRate);
    for (auto* eq : { &eqPre, &eqPostWet, &eqPostDry }) { eq->setParams (readEqParams()); eq->prepare (sampleRate); }

    for (int k = 1; k < (int) oversamplers.size(); ++k)
    {
        oversamplers[(size_t) k] = std::make_unique<juce::dsp::Oversampling<float>> (
            4, (size_t) k, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
        oversamplers[(size_t) k]->initProcessing ((size_t) preparedBlock);
    }
    for (int k = 0; k < (int) finishers.size(); ++k)
        finishers[(size_t) k].prepare (sampleRate * (double) (1 << k));

    lastOsIndex = -1;
    const int os = juce::jlimit (0, 3, (int) get (ParamID::oversampling));
    lastLatency = engine.getLatencySamples()
                + (os > 0 ? (int) std::lround (oversamplers[(size_t) os]->getLatencyInSamples()) : 0);
    setLatencySamples (lastLatency);

    historyInterval = juce::jmax (64, (int) (sampleRate * 6.0 / kHistorySize)); // ~6 seconds on screen
    samplesSinceHistory = 0;

    // Reference Match capture buffers (allocated here, never on the audio thread)
    const size_t capSize = (size_t) (sampleRate * kCaptureSeconds);
    if (captureIn.size() != capSize || std::abs (captureRate - sampleRate) > 0.5)
    {
        captureIn.assign (capSize, 0.0f); captureOut.assign (capSize, 0.0f);
        captureWrite.store (0); captureHeard.store (0);
    }
    captureRate = sampleRate;
}

bool CompManAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto mainOut = layouts.getMainOutputChannelSet();
    const auto mainIn  = layouts.getMainInputChannelSet();

    if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
        return false;
    if (mainIn != mainOut)
        return false;

    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != juce::AudioChannelSet::mono() && sc != juce::AudioChannelSet::stereo())
            return false;
    }
    return true;
}

void CompManAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    auto mainOut = getBusBuffer (buffer, false, 0);
    for (int ch = mainOut.getNumChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    const float* sc[2] = { nullptr, nullptr };
    int numSc = 0;
    if (getBusCount (true) > 1 && getBus (true, 1) != nullptr && getBus (true, 1)->isEnabled())
    {
        auto scBuf = getBusBuffer (buffer, true, 1);
        numSc = juce::jmin (2, scBuf.getNumChannels());
        for (int i = 0; i < numSc; ++i) sc[i] = scBuf.getReadPointer (i);
    }

    const auto params = readParams();
    engine.setParams (params);
    const auto eqParams = readEqParams();
    const bool eqPost = get (ParamID::eqPos) > 0.5f;
    for (auto* eq : { &eqPre, &eqPostWet, &eqPostDry }) eq->setParams (eqParams);
    multiband.setParams (readMbParams());
    sidechainConnected.store (numSc > 0);
    const bool compUsesSidechain = (int) get (ParamID::compKey) == 1;

    // Ghost Duck / Groove Lock: tempo, MIDI triggers, learn
    compman::Transport transport;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm())         { transport.bpm = *bpm; transport.valid = true; }
            if (auto ppq = pos->getPpqPosition()) transport.ppq = *ppq;
            transport.playing = pos->getIsPlaying();
        }
    hostBpm.store ((float) transport.bpm);
    hostTempoKnown.store (transport.valid);
    hostPlaying.store (transport.playing);
    ducker.setParams (readDuckParams());
    ducker.beginBlock (transport, buffer.getNumSamples());
    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        if (msg.isNoteOn()) ducker.addTrigger (meta.samplePosition, msg.getFloatVelocity());
    }
    if (learnRequest.exchange (false)) ducker.startLearn (3.0);

    // Oversampling choice and latency reporting
    const int os = juce::jlimit (0, 3, (int) get (ParamID::oversampling));
    if (os != lastOsIndex)
    {
        if (os > 0) oversamplers[(size_t) os]->reset();
        finishers[(size_t) os].prepare (getSampleRate() * (double) (1 << os));
        lastOsIndex = os;
    }
    const int latency = engine.getLatencySamples()
                      + (os > 0 ? (int) std::lround (oversamplers[(size_t) os]->getLatencyInSamples()) : 0);
    if (latency != lastLatency) { lastLatency = latency; setLatencySamples (latency); }

    auto& finisher = finishers[(size_t) os];
    finisher.setParams (params, engine.colourAmount());

    const int numCh = juce::jmin (2, mainOut.getNumChannels());
    const int total = mainOut.getNumSamples();
    float outPeak = 0.0f;

    // Reference Match: remember what your track sounds like going in
    const int capStart = captureWrite.load (std::memory_order_relaxed);
    const int capSize = (int) captureIn.size();
    if (capSize > 0 && numCh > 0)
    {
        long heard = 0;
        for (int i = 0; i < total; ++i)
        {
            float m = 0.0f;
            for (int ch = 0; ch < numCh; ++ch) m += mainOut.getSample (ch, i);
            m /= (float) numCh;
            captureIn[(size_t) ((capStart + i) % capSize)] = m;
            if (std::abs (m) > 0.001f) ++heard;
        }
        captureHeard.store (std::min<long> (captureHeard.load() + heard, (long) capSize));
    }

    for (int pos = 0; pos < total; pos += preparedBlock)
    {
        const int n = juce::jmin (preparedBlock, total - pos);
        for (int ch = 0; ch < 4; ++ch) scratch.clear (ch, 0, n);
        for (int ch = 0; ch < numCh; ++ch) scratch.copyFrom (ch, 0, mainOut, ch, pos, n);

        float* wet[2] = { scratch.getWritePointer (0), scratch.getWritePointer (1) };
        float* dry[2] = { scratch.getWritePointer (2), scratch.getWritePointer (3) };
        const float* scChunk[2] = { sc[0] != nullptr ? sc[0] + pos : nullptr, sc[1] != nullptr ? sc[1] + pos : nullptr };

        if (eqParams.on && ! eqPost) eqPre.process (wet, numCh, n);
        engine.processDynamics (wet, dry, numCh, n, (compUsesSidechain && numSc > 0) ? scChunk : nullptr,
                                compUsesSidechain ? numSc : 0);
        multiband.process (wet, dry, numCh, n);
        if (eqParams.on && eqPost) { eqPostWet.process (wet, numCh, n); eqPostDry.process (dry, numCh, n); }
        ducker.process (wet, dry, numCh, n, pos, numSc > 0 ? scChunk : nullptr, numSc);

        if (os == 0)
        {
            outPeak = juce::jmax (outPeak, finisher.process (wet, dry, numCh, n));
        }
        else
        {
            juce::dsp::AudioBlock<float> block (scratch.getArrayOfWritePointers(), 4, 0, (size_t) n);
            auto up = oversamplers[(size_t) os]->processSamplesUp (block);
            float* upWet[2] = { up.getChannelPointer (0), up.getChannelPointer (1) };
            float* upDry[2] = { up.getChannelPointer (2), up.getChannelPointer (3) };
            outPeak = juce::jmax (outPeak, finisher.process (upWet, upDry, numCh, (int) up.getNumSamples()));
            oversamplers[(size_t) os]->processSamplesDown (block);
        }

        for (int ch = 0; ch < numCh; ++ch) mainOut.copyFrom (ch, pos, scratch, ch, 0, n);
    }
    // Trial over and not activated: fade to silence (20 ms) and stay silent until a license is entered.
    {
        const float target = license.shouldSilence() ? 0.0f : 1.0f;
        if (target < 0.5f || licenseGain < 1.0f)
        {
            const float step = (float) (1.0 / (0.02 * juce::jmax (1.0, captureRate)));
            for (int i = 0; i < total; ++i)
            {
                licenseGain = target > licenseGain ? juce::jmin (target, licenseGain + step) : juce::jmax (target, licenseGain - step);
                for (int ch = 0; ch < numCh; ++ch) mainOut.setSample (ch, i, mainOut.getSample (ch, i) * licenseGain);
            }
            if (licenseGain <= 0.0f) outPeak = 0.0f;
        }
    }

    engine.meterOut.store (outPeak);
    if (numCh > 0) loudness.process (mainOut.getArrayOfReadPointers(), numCh, total);

    if (capSize > 0 && numCh > 0)
    {
        for (int i = 0; i < total; ++i)
        {
            float m = 0.0f;
            for (int ch = 0; ch < numCh; ++ch) m += mainOut.getSample (ch, i);
            captureOut[(size_t) ((capStart + i) % capSize)] = m / (float) numCh;
        }
        captureWrite.store ((capStart + total) % capSize, std::memory_order_release);
        if (settingsChanged.exchange (false)) outputSettled.store (0);
        else outputSettled.store (std::min<long> (outputSettled.load() + (long) total, (long) capSize));
    }

    // Feed the scrolling history display
    histIn  = juce::jmax (histIn,  engine.meterIn.load());
    histOut = juce::jmax (histOut, outPeak);
    histGr  = juce::jmax (histGr,  engine.meterGrDb.load());
    samplesSinceHistory += buffer.getNumSamples();
    while (samplesSinceHistory >= historyInterval)
    {
        samplesSinceHistory -= historyInterval;
        const int w = historyWrite.load (std::memory_order_relaxed);
        history[(size_t) w] = { juce::Decibels::gainToDecibels (histIn, -100.0f),
                                juce::Decibels::gainToDecibels (histOut, -100.0f), histGr };
        historyWrite.store ((w + 1) % kHistorySize, std::memory_order_release);
        histIn = histOut = histGr = 0.0f;
    }
}

//==============================================================================
// Reference Match
void CompManAudioProcessor::runJob (std::function<void()> job)
{
    cancelJob.store (true);
    if (worker.joinable()) worker.join();
    cancelJob.store (false);
    worker = std::thread (std::move (job));
}

std::vector<float> CompManAudioProcessor::snapshot (const std::vector<float>& ring, int seconds) const
{
    const int size = (int) ring.size();
    if (size == 0) return {};
    const int n = juce::jmin (size, (int) (captureRate * seconds));
    const int end = captureWrite.load (std::memory_order_acquire);
    std::vector<float> out ((size_t) n);
    for (int i = 0; i < n; ++i) out[(size_t) i] = ring[(size_t) ((end - n + i + size) % size)];
    return out;
}

float CompManAudioProcessor::capturedSeconds() const
{
    return (float) (captureHeard.load() / juce::jmax (1.0, captureRate));
}

void CompManAudioProcessor::analyseLive (compman::Fingerprint& yours, compman::Fingerprint& result) const
{
    // Only measure output made with the CURRENT settings (mixing old + new audio would lie).
    const int settledSecs = (int) (outputSettled.load() / juce::jmax (1.0, captureRate));
    const int secs = juce::jmin (8, settledSecs);
    const auto in = snapshot (captureIn, juce::jmax (secs, 3));
    yours = compman::analyse (in.data(), (int) in.size(), captureRate);
    if (secs >= 3)
    {
        const auto out = snapshot (captureOut, secs);
        result = compman::analyse (out.data(), (int) out.size(), captureRate);
    }
    else result = {};
}

void CompManAudioProcessor::loadReference (const juce::File& file)
{
    jobState.store (JobState::LoadingReference);
    jobProgress.store (0.0f);
    { std::lock_guard<std::mutex> l (refLock); statusMessage = "Analysing " + file.getFileName() + " ..."; }

    runJob ([this, file]
    {
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
        juce::String message;
        compman::Fingerprint fp;

        if (reader == nullptr)
            message = "Couldn't open " + file.getFileName() + " (use WAV, AIFF, FLAC, OGG or MP3)";
        else
        {
            const double sr = reader->sampleRate;
            const auto total = (juce::int64) std::min<double> ((double) reader->lengthInSamples, sr * 600.0); // up to 10 min
            std::vector<float> mono ((size_t) total, 0.0f);
            juce::AudioBuffer<float> chunk ((int) juce::jmax (1u, reader->numChannels), 65536);
            for (juce::int64 pos = 0; pos < total && ! cancelJob.load(); pos += 65536)
            {
                const int n = (int) std::min<juce::int64> (65536, total - pos);
                reader->read (&chunk, 0, n, pos, true, true);
                for (int i = 0; i < n; ++i)
                {
                    float m = 0.0f;
                    for (int c = 0; c < chunk.getNumChannels(); ++c) m += chunk.getSample (c, i);
                    mono[(size_t) (pos + i)] = m / (float) chunk.getNumChannels();
                }
                jobProgress.store (0.8f * (float) (pos + n) / (float) total);
            }
            if (! cancelJob.load()) fp = compman::analyse (mono.data(), (int) mono.size(), sr);
            message = fp.valid ? "Reference loaded. Play your track, then press MATCH"
                               : "That file is too short or too quiet to analyse";
        }

        {
            std::lock_guard<std::mutex> l (refLock);
            if (fp.valid) { reference = fp; referenceName = file.getFileNameWithoutExtension(); }
            statusMessage = message;
        }
        jobProgress.store (1.0f);
        jobState.store (JobState::Idle);
    });
}

void CompManAudioProcessor::clearReference()
{
    std::lock_guard<std::mutex> l (refLock);
    reference = {};
    referenceName = {};
    statusMessage = "Load a reference track to begin";
}

void CompManAudioProcessor::startMatch()
{
    const auto target = getReference();
    if (! target.valid) { std::lock_guard<std::mutex> l (refLock); statusMessage = "Load a reference track first"; return; }
    if (capturedSeconds() < 4.0f)
    {
        std::lock_guard<std::mutex> l (refLock);
        statusMessage = "Play your track for a few seconds first (" + juce::String (capturedSeconds(), 1) + " s heard)";
        return;
    }

    auto audio = snapshot (captureIn, 8);
    const auto base = readParams();
    const double sr = captureRate;
    jobState.store (JobState::Matching);
    jobProgress.store (0.0f);
    { std::lock_guard<std::mutex> l (refLock); statusMessage = "Matching... CompMan is trying settings on your track"; }

    runJob ([this, audio = std::move (audio), base, sr, target]
    {
        const auto result = compman::match (audio, sr, target, base, [this] (float prog)
        {
            jobProgress.store (prog);
            return ! cancelJob.load();
        });
        {
            std::lock_guard<std::mutex> l (refLock);
            if (result.ok)
            {
                pendingMatch = result;
                matchReady = true;
                const float closer = result.errorBefore > 0 ? 100.0f * (1.0f - result.errorAfter / result.errorBefore) : 100.0f;
                statusMessage = result.params.ratio <= 1.0f
                    ? juce::String ("Your track already matches the reference - no compression needed")
                    : "Matched! " + juce::String (juce::roundToInt (closer)) + "% closer to the reference (Undo to go back)";
            }
            else if (! cancelJob.load())
                statusMessage = "Couldn't match - play a louder / longer part of your track";
        }
        jobState.store (JobState::Idle);
    });
}

bool CompManAudioProcessor::takeMatchResult (compman::MatchResult& out)
{
    std::lock_guard<std::mutex> l (refLock);
    if (! matchReady) return false;
    matchReady = false;
    out = pendingMatch;
    return true;
}

juce::AudioProcessorEditor* CompManAudioProcessor::createEditor()
{
    return new CompManAudioProcessorEditor (*this);
}

//==============================================================================
// Programs = factory presets
int CompManAudioProcessor::getNumPrograms() { return presets.getNumFactory(); }

int CompManAudioProcessor::getCurrentProgram()
{
    return presets.isFactory (presets.getCurrentIndex()) ? presets.getCurrentIndex() : 0;
}

void CompManAudioProcessor::setCurrentProgram (int index)
{
    if (juce::isPositiveAndBelow (index, presets.getNumFactory()) && index != presets.getCurrentIndex())
        presets.load (index);
}

const juce::String CompManAudioProcessor::getProgramName (int index) { return presets.getName (index); }

//==============================================================================
// A/B snapshots
void CompManAudioProcessor::switchToSlot (int slot)
{
    slot = juce::jlimit (0, 1, slot);
    if (slot == currentSlot) return;
    slots[(size_t) currentSlot] = apvts.copyState();
    currentSlot = slot;
    if (slots[(size_t) slot].isValid())
        apvts.replaceState (slots[(size_t) slot].createCopy());
    else
        slots[(size_t) slot] = apvts.copyState();     // first visit: B starts as a copy of A
}

void CompManAudioProcessor::copyCurrentToOtherSlot()
{
    slots[(size_t) (1 - currentSlot)] = apvts.copyState();
}

//==============================================================================
// Session state: parameters + A/B slots + preset name + editor size
void CompManAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    juce::ValueTree extra ("CompManExtra");
    extra.setProperty ("slot", currentSlot, nullptr);
    extra.setProperty ("presetName", presets.getCurrentName(), nullptr);
    extra.setProperty ("presetIndex", presets.getCurrentIndex(), nullptr);
    extra.setProperty ("uiWidth", savedEditorWidth, nullptr);
    extra.setProperty ("page", savedPage, nullptr);
    {
        std::lock_guard<std::mutex> l (refLock);
        if (reference.valid)
        {
            extra.setProperty ("refName", referenceName, nullptr);
            extra.setProperty ("refCrest", reference.crestDb, nullptr);
            extra.setProperty ("refPunch", reference.punchDb, nullptr);
            extra.setProperty ("refRange", reference.rangeDb, nullptr);
            extra.setProperty ("refRms", reference.rmsDb, nullptr);
        }
    }
    for (int i = 0; i < 2; ++i)
    {
        auto tree = (i == currentSlot) ? juce::ValueTree() : slots[(size_t) i];
        if (tree.isValid())
        {
            juce::ValueTree holder (i == 0 ? "SlotA" : "SlotB");
            holder.appendChild (tree.createCopy(), nullptr);
            extra.appendChild (holder, nullptr);
        }
    }
    state.appendChild (extra, nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void CompManAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;

    auto tree = juce::ValueTree::fromXml (*xml);
    auto extra = tree.getChildWithName ("CompManExtra");
    if (extra.isValid())
    {
        tree.removeChild (extra, nullptr);
        currentSlot = juce::jlimit (0, 1, (int) extra.getProperty ("slot", 0));
        presets.setCurrentName (extra.getProperty ("presetName", "Init").toString(),
                                (int) extra.getProperty ("presetIndex", 0));
        savedEditorWidth = (int) extra.getProperty ("uiWidth", 0);
        savedPage = (int) extra.getProperty ("page", 0);
        if (extra.hasProperty ("refCrest"))
        {
            std::lock_guard<std::mutex> l (refLock);
            reference.crestDb = (float) extra.getProperty ("refCrest");
            reference.punchDb = (float) extra.getProperty ("refPunch");
            reference.rangeDb = (float) extra.getProperty ("refRange");
            reference.rmsDb   = (float) extra.getProperty ("refRms", -20.0f);
            reference.valid = true;
            referenceName = extra.getProperty ("refName").toString();
            statusMessage = "Reference: " + referenceName;
        }
        for (int i = 0; i < 2; ++i)
        {
            auto holder = extra.getChildWithName (i == 0 ? "SlotA" : "SlotB");
            slots[(size_t) i] = holder.isValid() && holder.getNumChildren() > 0 ? holder.getChild (0).createCopy()
                                                                                : juce::ValueTree();
        }
    }
    apvts.replaceState (tree);

    // Push every saved value into its parameter explicitly. replaceState() skips parameters whose
    // cached value already matches, which can leave an on/off or choice parameter sitting at an
    // in-between value a host sent earlier (e.g. 0.76 on a switch).
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
        {
            auto child = tree.getChildWithProperty ("id", rp->getParameterID());
            if (child.isValid() && child.hasProperty ("value"))
                rp->setValueNotifyingHost (rp->convertTo0to1 ((float) child.getProperty ("value")));
        }
    undoManager.clearUndoHistory();
}

// This creates new instances of the plugin.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new CompManAudioProcessor();
}
