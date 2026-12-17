#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace aptum
{

/** Patches as small, human-readable XML files (.aptpreset):

        <AptumPreset name="Acid Squelch" category="Bass" author="Aptum Factory">
          <Description>...</Description>
          <Param id="filter1_type" value="LP 18"/>
          <Param id="filter1_cutoff" value="380"/>
        </AptumPreset>

    Only parameters that differ from their default need to be listed: loading resets everything
    else first. Values are plain (Hz, ms, semitones ...); choices may be given by name ("MG LP 24",
    "Env 2", "Filter 1 Cutoff") and booleans as on / off. See docs/PRESETS.md. */
class PresetManager
{
public:
    static constexpr const char* extension = ".aptpreset";
    static constexpr const char* rootTag   = "AptumPreset";

    explicit PresetManager (juce::AudioProcessorValueTreeState& state) : apvts (state) {}

    /** Where patches live: macOS ~/Library/Audio/Presets/Gargoyle/Aptum,
        Windows Documents/Gargoyle/Aptum/Presets, Linux ~/.local/share/Gargoyle/Aptum/Presets.
        Sub-folders are categories. */
    static juce::File userPresetDirectory();

    struct Entry { juce::String category, name; juce::File file; };

    /** All patches below `root` (default: the user folder), sorted by category then name. */
    static std::vector<Entry> scan (const juce::File& root = userPresetDirectory());

    void resetToDefaults();

    /** Loads a patch. Unknown IDs / unparsable values are skipped and reported in `problems`. */
    bool load (const juce::File&, juce::StringArray* problems = nullptr);
    bool loadXml (const juce::XmlElement&, juce::StringArray* problems = nullptr);

    /** Current state as a patch (only non-default parameters, choices by name). */
    std::unique_ptr<juce::XmlElement> createXml (const juce::String& name, const juce::String& category) const;
    bool save (const juce::File&, const juce::String& name, const juce::String& category);

    /** Macro knob labels (kept in the plugin state and in patches: <Macro index="1" name="Cutoff"/>). */
    juce::String getMacroName (int macro) const;
    void setMacroName (int macro, const juce::String& name);
    static juce::String defaultMacroName (int macro) { return "Macro " + juce::String (macro + 1); }

    /** Name of the last loaded / saved patch (kept in the plugin state). */
    juce::String getCurrentName() const;

    /** Parses one value for a parameter (plain number, choice name, on / off). */
    static std::optional<float> parseValue (const juce::RangedAudioParameter&, const juce::String& text);

private:
    juce::AudioProcessorValueTreeState& apvts;
};

} // namespace aptum
