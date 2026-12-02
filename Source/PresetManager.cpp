#include "PresetManager.h"

namespace
{
    struct PresetValue
    {
        const char* id;
        float value;
        PresetValue (const char* i, double v) : id (i), value ((float) v) {}   // accepts 2, 0.5f, -14 ... without warnings
    };

    struct FactoryPreset
    {
        const char* name;
        std::vector<PresetValue> values;   // real (not normalised) values; others stay at default
    };

    // Morph: x 0 = VCA/Opto side, 1 = FET/Vari-Mu side; y 0 = VCA/FET, 1 = Opto/Vari-Mu.
    // satMode: 0 Tube, 1 Tape, 2 Diode. stereoMode: 0 Stereo, 1 M/S, 2 Mid only, 3 Side only.
    const std::vector<FactoryPreset>& factory()
    {
        static const std::vector<FactoryPreset> presets {
            { "Init", {} },
            { "Vocal - Smooth Glue",      { { "threshold", -22 }, { "ratio", 3 }, { "attack", 12 }, { "release", 160 },
                                            { "morphX", 0.15f }, { "morphY", 0.85f }, { "phrase", 0.8f }, { "scHpf", 100 } } },
            { "Vocal - Upfront FET",      { { "threshold", -26 }, { "ratio", 6 }, { "attack", 2 }, { "release", 90 },
                                            { "morphX", 0.95f }, { "morphY", 0.1f }, { "drive", 0.2f }, { "phrase", 0.6f },
                                            { "scHpf", 120 }, { "lookahead", 2 } } },
            { "Rap Vocal - Locked In",    { { "threshold", -28 }, { "ratio", 8 }, { "attack", 1.5f }, { "release", 70 },
                                            { "morphX", 0.8f }, { "morphY", 0.2f }, { "phrase", 0.9f }, { "scHpf", 150 },
                                            { "lookahead", 3 }, { "upward", 0.2f } } },
            { "Drum Bus - Punch Keeper",  { { "threshold", -20 }, { "ratio", 4 }, { "attack", 8 }, { "release", 120 },
                                            { "transient", 0.2f }, { "body", 1.5f }, { "morphX", 0.5f }, { "morphY", 0.0f },
                                            { "scHpf", 90 }, { "drive", 0.15f } } },
            { "Drum Bus - Smash",         { { "threshold", -32 }, { "ratio", 12 }, { "attack", 0.3f }, { "release", 60 },
                                            { "morphX", 1.0f }, { "morphY", 0.0f }, { "drive", 0.45f }, { "satMode", 2 },
                                            { "mix", 0.45f }, { "phrase", 0.0f }, { "clip", 1 } } },
            { "Snare - Snap",             { { "threshold", -18 }, { "ratio", 5 }, { "attack", 15 }, { "release", 70 },
                                            { "transient", 0.0f }, { "body", 1.6f }, { "morphX", 0.9f }, { "phrase", 0.0f } } },
            { "Kick - Tamer",             { { "threshold", -14 }, { "ratio", 4 }, { "attack", 5 }, { "release", 80 },
                                            { "lookahead", 2 }, { "phrase", 0.0f }, { "knee", 3 } } },
            { "808 - Leveler",            { { "threshold", -20 }, { "ratio", 4 }, { "attack", 20 }, { "release", 250 },
                                            { "morphX", 0.0f }, { "morphY", 1.0f }, { "lookahead", 5 }, { "hold", 40 },
                                            { "drive", 0.25f }, { "satMode", 1 }, { "clip", 1 }, { "ceiling", -1 } } },
            { "Bass - Opto Smooth",       { { "threshold", -24 }, { "ratio", 4 }, { "attack", 25 }, { "release", 300 },
                                            { "morphX", 0.0f }, { "morphY", 1.0f }, { "phrase", 0.5f } } },
            { "Mix Bus - Vari-Mu Glue",   { { "threshold", -16 }, { "ratio", 2 }, { "attack", 30 }, { "release", 400 },
                                            { "morphX", 1.0f }, { "morphY", 1.0f }, { "knee", 12 }, { "scHpf", 80 },
                                            { "drive", 0.1f }, { "satMode", 1 } } },
            { "Master - Gentle",          { { "threshold", -12 }, { "ratio", 1.5f }, { "attack", 30 }, { "release", 600 },
                                            { "knee", 18 }, { "scHpf", 60 }, { "morphX", 0.3f }, { "morphY", 0.6f },
                                            { "lookahead", 3 }, { "oversampling", 2 }, { "clip", 1 }, { "ceiling", -0.3f } } },
            { "Master - M/S Width Control", { { "threshold", -18 }, { "ratio", 2.5f }, { "attack", 20 }, { "release", 300 },
                                            { "stereoMode", 3 }, { "knee", 10 }, { "autoGain", 0 } } },
            { "Parallel - NY Crush",      { { "threshold", -40 }, { "ratio", 20 }, { "attack", 0.5f }, { "release", 50 },
                                            { "morphX", 1.0f }, { "morphY", 0.0f }, { "drive", 0.4f }, { "mix", 0.35f },
                                            { "phrase", 0.0f } } },
            { "Acoustic - Transparent",   { { "threshold", -20 }, { "ratio", 2.5f }, { "attack", 15 }, { "release", 200 },
                                            { "knee", 12 }, { "morphX", 0.0f }, { "morphY", 0.3f }, { "phrase", 0.7f },
                                            { "lookahead", 2 } } },
            { "Upward - Bring Out Detail", { { "threshold", -24 }, { "ratio", 1.0f }, { "upward", 0.6f },
                                            { "release", 200 }, { "autoGain", 0 } } },
            { "Lo-Fi - Tape Squash",      { { "threshold", -30 }, { "ratio", 8 }, { "attack", 5 }, { "release", 150 },
                                            { "morphX", 0.6f }, { "morphY", 0.7f }, { "drive", 0.7f }, { "satMode", 1 },
                                            { "oversampling", 1 } } },
            // ---- Phase 3: Ghost Duck / Groove Lock (compressor kept transparent) ----
            { "Ghost Duck - Kick vs 808",  { { "threshold", 0 }, { "ratio", 1 }, { "autoGain", 0 },
                                            { "duckOn", 1 }, { "duckSource", 0 }, { "duckDepth", 10 }, { "duckThresh", -30 },
                                            { "duckAttack", 1 }, { "duckRelease", 140 }, { "duckLow", 30 }, { "duckHigh", 120 } } },
            { "Ghost Duck - Vocal Pocket", { { "threshold", 0 }, { "ratio", 1 }, { "autoGain", 0 },
                                            { "duckOn", 1 }, { "duckSource", 0 }, { "duckDepth", 4 }, { "duckThresh", -35 },
                                            { "duckAttack", 5 }, { "duckRelease", 220 }, { "duckLow", 1000 }, { "duckHigh", 5000 } } },
            { "Ghost Duck - Full Sidechain", { { "threshold", 0 }, { "ratio", 1 }, { "autoGain", 0 },
                                            { "duckOn", 1 }, { "duckSource", 0 }, { "duckDepth", 12 }, { "duckThresh", -30 },
                                            { "duckAttack", 1 }, { "duckRelease", 180 } } },
            { "Groove Lock - 1/4 Pump",    { { "threshold", 0 }, { "ratio", 1 }, { "autoGain", 0 },
                                            { "duckOn", 1 }, { "duckSource", 1 }, { "duckDepth", 14 }, { "duckAttack", 8 },
                                            { "duckRelease", 220 }, { "duckCurve", 0.6f }, { "grooveRate", 2 } } },
            { "Groove Lock - Bass Only 1/4", { { "threshold", 0 }, { "ratio", 1 }, { "autoGain", 0 },
                                            { "duckOn", 1 }, { "duckSource", 1 }, { "duckDepth", 18 }, { "duckAttack", 6 },
                                            { "duckRelease", 200 }, { "duckHigh", 180 }, { "grooveRate", 2 } } },
            { "Groove Lock - 1/8 Trance Gate", { { "threshold", 0 }, { "ratio", 1 }, { "autoGain", 0 },
                                            { "duckOn", 1 }, { "duckSource", 1 }, { "duckDepth", 24 }, { "duckAttack", 3 },
                                            { "duckRelease", 110 }, { "duckCurve", 0.2f }, { "grooveRate", 3 } } },
            { "Groove Lock - Glue + Pump", { { "threshold", -20 }, { "ratio", 3 }, { "morphX", 0.3f }, { "morphY", 0.7f },
                                            { "duckOn", 1 }, { "duckSource", 1 }, { "duckDepth", 6 }, { "duckAttack", 10 },
                                            { "duckRelease", 250 }, { "grooveRate", 2 } } },
            { "MIDI Duck - Note Triggered", { { "threshold", 0 }, { "ratio", 1 }, { "autoGain", 0 },
                                            { "duckOn", 1 }, { "duckSource", 2 }, { "duckDepth", 14 }, { "duckAttack", 2 },
                                            { "duckRelease", 180 } } },
        };
        return presets;
    }
}

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& state) : apvts (state)
{
    refreshUserPresets();
}

juce::File PresetManager::getUserPresetFolder()
{
    auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("OCR Audio").getChildFile ("CompMan").getChildFile ("Presets");
    dir.createDirectory();
    return dir;
}

int PresetManager::getNumFactory() const { return (int) factory().size(); }

juce::String PresetManager::getName (int index) const
{
    if (index < 0) return {};
    if (index < getNumFactory()) return factory()[(size_t) index].name;
    const int u = index - getNumFactory();
    return juce::isPositiveAndBelow (u, userPresets.size()) ? userPresets[u].getFileNameWithoutExtension() : juce::String();
}

void PresetManager::refreshUserPresets()
{
    userPresets = getUserPresetFolder().findChildFiles (juce::File::findFiles, false, "*.compman");
    std::sort (userPresets.begin(), userPresets.end(), [] (const juce::File& a, const juce::File& b)
               { return a.getFileName().compareNatural (b.getFileName()) < 0; });
}

void PresetManager::load (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPresets())) return;
    if (isFactory (index)) loadFactory (index);
    else                   loadUser (userPresets[index - getNumFactory()]);
    currentIndex = index;
    currentName = getName (index);
}

void PresetManager::loadNext()     { load ((currentIndex + 1) % juce::jmax (1, getNumPresets())); }
void PresetManager::loadPrevious() { load ((currentIndex - 1 + getNumPresets()) % juce::jmax (1, getNumPresets())); }

void PresetManager::loadFactory (int index)
{
    // Reset everything to defaults, then apply the preset's values.
    for (auto* p : apvts.processor.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            rp->setValueNotifyingHost (rp->getDefaultValue());

    for (const auto& [id, value] : factory()[(size_t) index].values)
        if (auto* rp = apvts.getParameter (id))
            rp->setValueNotifyingHost (rp->convertTo0to1 (value));
}

void PresetManager::loadUser (const juce::File& file)
{
    if (auto xml = juce::parseXML (file))
    {
        auto tree = juce::ValueTree::fromXml (*xml);
        for (auto* p : apvts.processor.getParameters())
        {
            auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p);
            if (rp == nullptr) continue;
            auto child = tree.getChildWithProperty ("id", rp->getParameterID());
            const float v = child.isValid() ? (float) child.getProperty ("value") : rp->convertFrom0to1 (rp->getDefaultValue());
            rp->setValueNotifyingHost (rp->convertTo0to1 (v));
        }
    }
}

bool PresetManager::saveUserPreset (const juce::String& rawName)
{
    const auto name = juce::File::createLegalFileName (rawName.trim());
    if (name.isEmpty()) return false;

    auto state = apvts.copyState();
    for (int i = state.getNumChildren(); --i >= 0;)                 // keep parameters only
        if (! state.getChild (i).hasProperty ("id")) state.removeChild (i, nullptr);

    auto file = getUserPresetFolder().getChildFile (name + ".compman");
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    if (xml == nullptr || ! xml->writeTo (file)) return false;

    refreshUserPresets();
    for (int i = 0; i < userPresets.size(); ++i)
        if (userPresets[i] == file) { currentIndex = getNumFactory() + i; break; }
    currentName = name;
    return true;
}

bool PresetManager::deletePreset (int index)
{
    if (isFactory (index) || ! juce::isPositiveAndBelow (index, getNumPresets())) return false;
    const bool ok = userPresets[index - getNumFactory()].deleteFile();
    refreshUserPresets();
    if (ok) { currentIndex = 0; currentName = "Init"; }
    return ok;
}
