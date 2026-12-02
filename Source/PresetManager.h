#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// Factory presets (built in) + user presets (XML files in the user's app-data folder).
class PresetManager
{
public:
    explicit PresetManager (juce::AudioProcessorValueTreeState& state);

    static juce::File getUserPresetFolder();

    int getNumFactory() const;
    int getNumPresets() const { return getNumFactory() + userPresets.size(); }
    juce::String getName (int index) const;
    bool isFactory (int index) const { return index < getNumFactory(); }

    void load (int index);
    void loadNext();
    void loadPrevious();
    bool saveUserPreset (const juce::String& name);   // overwrites a user preset with the same name
    bool deletePreset (int index);                    // user presets only
    void refreshUserPresets();

    int getCurrentIndex() const { return currentIndex; }
    juce::String getCurrentName() const { return currentName; }
    void setCurrentName (const juce::String& n, int index) { currentName = n; currentIndex = index; }

private:
    void loadFactory (int index);
    void loadUser (const juce::File& file);

    juce::AudioProcessorValueTreeState& apvts;
    juce::Array<juce::File> userPresets;
    int currentIndex = 0;
    juce::String currentName { "Init" };
};
