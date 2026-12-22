#pragma once

#include <JuceHeader.h>
#include <functional>

//==============================================================================
/** User presets for Kurisu (HALE before the Kurisu 1.0 rename).

    A preset is the full APVTS state stored as an XML file named after the
    preset, in a cross-platform location:

        <user application data>/Chris Hale/Kurisu/Presets/<name>.xml

    (macOS: ~/Library/Chris Hale/Kurisu/Presets — JUCE's
     userApplicationDataDirectory; Windows: %APPDATA%/Chris Hale/Kurisu/Presets.
     The XML format is identical on both, so presets can be copied between
     Chris's Mac and his brother's Windows machine.)

    Kurisu 1.0 migration: on first run the old HALE presets folder is
    COPIED across (see the constructor) — the HALE originals are never
    modified or deleted, so HALE keeps working side-by-side.

    "Factory Default" is virtual: it is not a file, it resets every parameter
    to its default (the capture settings) and turns the IR on.

    Fix 41 (Kurisu 1.4.1): factory and user presets live in separate
    folders, mirroring the preset dropdown's two sections:

        <user application data>/Chris Hale/Kurisu/Presets/Factory/<name>.xml
        <user application data>/Chris Hale/Kurisu/Presets/<name>.xml   (user)

    Up to 1.4.0 the factory files sat in the root beside the user's;
    the constructor moved them into Factory/ on installs that carry
    the .factory-installed flag (see migrateFactoryPresets).

    Fix 42 (Kurisu 1.4.1): the factory set is Chris's eight presets
    (80s Chorus Clean, Ambient Clean, Bluesy, Crunch, Fast Lead,
    Glass Clean, Heavy Rhythm, Soaring Lead), embedded in the
    binary and written byte-identical into Factory/. The generated
    pair they replace is retired: the migration removes its
    factory-owned copies (Factory/ copies always; root copies only
    under the flag, only when no Factory/ copy marks the root
    file as a Fix 41 user shadow, and only on the one-time pass
    recorded by the .factory-presets-v42 marker — a flag created
    by the Fix 42 install itself never condemns a user's file).
    The install no longer trusts the flag alone — any missing
    factory file is rewritten on launch (self-heal); existing
    files are never overwritten.

    A user preset may share a name with a factory preset — saving
    under a factory name is how a factory preset gets tweaked. The
    two files coexist; name-based loads (state restore, Program
    Change) resolve USER FIRST, so the tweak is what a bare name
    means, while the dropdown's per-entry load can still reach the
    factory original.
*/
class PresetManager
{
public:
    explicit PresetManager (juce::AudioProcessorValueTreeState& apvtsToUse);

    static const juce::String factoryDefaultName;

    /** The presets the processor's factory install writes — the
        single source of truth for the factory set (the install in
        PluginProcessor.cpp writes exactly these names). Fix 42:
        Chris's eight presets, embedded in the binary from
        presets/*.xml. */
    static juce::StringArray factoryPresetNames();

    /** Fix 42: the generated pair ("Factory Clean" / "Factory
        Lead Chug") the install wrote up to Fix 41, retired in
        favour of the eight. migrateFactoryPresets removes their
        factory-owned copies; user saves under those names are
        never touched. */
    static juce::StringArray retiredFactoryPresetNames();

    /** One classified preset file, as the dropdown lists it. */
    struct PresetEntry
    {
        juce::String name;
        bool isFactory = false;
        juce::File file;
    };

    juce::File getPresetDirectory() const;         // user presets (the root)
    juce::File getFactoryPresetDirectory() const;  // <Presets>/Factory
    juce::StringArray getPresetNames() const;      // union of both folders,
                                                   // deduplicated, sorted
    /** Factory entries first, then user entries, each group sorted
        by name. A shadowed name appears twice (once per folder). */
    juce::Array<PresetEntry> getPresetEntries() const;

    bool savePreset (const juce::String& name);        // false if name invalid
    /** Name-based load: Factory Default, else the USER copy when
        one exists, else the factory copy (user shadows factory). */
    bool loadPreset (const juce::String& name);
    /** Loads one specific classified entry — the dropdown's pick,
        so a factory preset and its user shadow each load their own
        file even though they share a name. */
    bool loadPresetEntry (const PresetEntry& entry);
    bool deletePreset (const juce::String& name);      // user presets only
    void loadFactoryDefault();

    juce::String getCurrentPresetName() const { return currentPreset; }
    void setCurrentPresetName (const juce::String& n);
    /** Fix 41: which copy the current name refers to. A name alone
        is ambiguous once a user save shadows a factory preset, and
        the dropdown's selection must point at the copy that is
        actually loaded — ComboBox::setText() selects the FIRST
        item with matching text, which would silently re-point the
        selection at the factory entry after loading the user one.
        Loads and saves maintain this; setCurrentPresetName
        resolves it the way loadPreset would (user first). */
    bool currentPresetIsFactory() const { return currentIsFactory; }

    // Kurisu 1.2: preset import / export. Presets are plain .xml
    // files, so export is a file copy and import is validate + copy.
    // A preset carries knob/channel settings ONLY — IR selection and
    // calibration are global and never travel with a preset.
    enum class ImportResult { ok, invalidFile, nameCollision, ioError };

    /** Parses a candidate preset file; on success returns true and
        the preset's own name (its presetName property, falling back
        to the file name). */
    bool validatePresetFile (const juce::File& file, juce::String& outName) const;

    /** Copies a validated preset file into the preset folder. On a
        name collision: renameOnCollision=false reports it;
        =true imports as "Name (2)", "Name (3)", ... (the stored
        presetName is updated to match). Never silently overwrites. */
    ImportResult importPreset (const juce::File& file, bool renameOnCollision,
                               juce::String& outImportedName);

    bool exportPreset (const juce::String& name, const juce::File& destFile) const;
    int exportAllPresets (const juce::File& destDir) const;   // returns count copied

    /** Writes an already-built state tree as a preset file WITHOUT
        changing currentPreset (used for the factory presets). */
    bool writePresetTree (const juce::String& name, juce::ValueTree tree);

    /** writePresetTree into the Factory folder (the processor's
        factory install). Never overwrites an existing factory file
        is the CALLER's rule, not this method's. */
    bool writeFactoryPresetTree (const juce::String& name, juce::ValueTree tree);

    // Fix 20: optional hooks the processor installs so presets can carry
    // more than the raw APVTS parameters — the per-channel knob sets.
    // augmentSave runs on the state tree just before it is written to
    // disk; afterLoad runs after a preset's parameters have been applied
    // (with an empty tree for Factory Default, meaning "reset").
    std::function<void (juce::ValueTree&)> augmentSave;
    std::function<void (const juce::ValueTree&)> afterLoad;

private:
    juce::File fileForPreset (const juce::String& name) const;         // user folder
    juce::File fileForFactoryPreset (const juce::String& name) const;  // Factory folder
    /** The file a bare name means: the user copy when it exists,
        else the factory copy, else (neither) the user path. */
    juce::File resolvedFileForPreset (const juce::String& name) const;
    bool loadPresetFile (const juce::File& file, const juce::String& name, bool isFactory);
    void applyValueTree (const juce::ValueTree& tree);
    void migrateLegacyPresets();   // Kurisu 1.0: copy-only HALE -> Kurisu
    void migrateFactoryPresets();  // Fix 41: root -> Factory/ on flagged installs;
                                   // Fix 42: retired-pair cleanup (see the .cpp)

    juce::AudioProcessorValueTreeState& apvts;
    juce::String currentPreset { factoryDefaultName };
    bool currentIsFactory = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PresetManager)
};
