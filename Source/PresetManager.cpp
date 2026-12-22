#include "PresetManager.h"

const juce::String PresetManager::factoryDefaultName = "Factory Default";

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& apvtsToUse)
    : apvts (apvtsToUse)
{
    migrateLegacyPresets();
    getPresetDirectory().createDirectory();
    migrateFactoryPresets();
}

juce::File PresetManager::getPresetDirectory() const
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
               .getChildFile ("Chris Hale")
               .getChildFile ("Kurisu")
               .getChildFile ("Presets");
}

juce::File PresetManager::getFactoryPresetDirectory() const
{
    return getPresetDirectory().getChildFile ("Factory");
}

juce::StringArray PresetManager::factoryPresetNames()
{
    // Fix 42: the factory set, in one place — Chris's eight presets
    // (his call, 2026-12-22: exactly these, replacing the generated
    // "Factory Clean" / "Factory Lead Chug" pair). The masters live
    // in presets/*.xml, ride inside the binary as Resources, and
    // PluginProcessor's installFactoryPresetsIfNeeded writes exactly
    // these names into Factory/.
    return { "80s Chorus Clean", "Ambient Clean", "Bluesy", "Crunch",
             "Fast Lead", "Glass Clean", "Heavy Rhythm", "Soaring Lead" };
}

juce::StringArray PresetManager::retiredFactoryPresetNames()
{
    // Fix 42: the generated pair the factory install wrote up to
    // Fix 41. Retired — migrateFactoryPresets removes their
    // factory-owned copies (see its provenance rules).
    return { "Factory Clean", "Factory Lead Chug" };
}

void PresetManager::migrateFactoryPresets()
{
    // Fix 41: up to 1.4.0 the factory presets were installed into
    // the presets root, beside the user's own files. They now live
    // in Factory/ so the two classes can coexist under one name.
    // The move is gated on the .factory-installed flag: the flag is
    // what marks root files with factory names as factory-installed
    // rather than user saves — without it, a root file named e.g.
    // "Bluesy" is the user's own preset and stays put.
    const auto dir = getPresetDirectory();
    const auto factoryDir = getFactoryPresetDirectory();

    // Fix 42: the retired pair (the generated "Factory Clean" /
    // "Factory Lead Chug"). Provenance first, deletion second: the
    // root rule below needs to know whether a Factory/ copy existed
    // BEFORE anything is removed.
    //
    // - Factory/ copies are factory-owned, unconditionally: the UI
    //   never writes user files there (saves land in the root).
    // - Root copies are removed only when ALL of these hold: the
    //   .factory-installed flag is present (the flag is what marks
    //   a root file as factory-installed); the one-time Fix 42
    //   migration marker is absent (see below); and no Factory/
    //   copy exists — if one does, the root file can only be a
    //   user shadow saved under Fix 41, the factory original
    //   having already been migrated, so it stays.
    //
    // The marker (.factory-presets-v42) exists because the install
    // itself creates the flag on fresh Fix 42 installs: without a
    // marker, a user whose OWN root "Factory Clean" predates any
    // flag would look exactly like a pre-1.4.1 factory install on
    // the SECOND launch (flag now present, no Factory/ copy) and
    // lose their file. The marker records "this install's flag
    // state has already been through the Fix 42 migration" — the
    // migration writes it after processing a flagged install, and
    // the install writes it alongside any flag it creates.
    const bool flagged = dir.getChildFile (".factory-installed").existsAsFile();
    const auto marker = dir.getChildFile (".factory-presets-v42");
    const bool alreadyMigrated = marker.existsAsFile();
    for (const auto& name : retiredFactoryPresetNames())
    {
        const auto rootFile = fileForPreset (name);
        const auto factoryFile = fileForFactoryPreset (name);
        const bool hadFactoryCopy = factoryFile.existsAsFile();
        if (hadFactoryCopy)
            factoryFile.deleteFile();
        if (flagged && ! alreadyMigrated && rootFile.existsAsFile() && ! hadFactoryCopy)
            rootFile.deleteFile();
    }
    if (flagged && ! alreadyMigrated)
        marker.create();

    // Fix 42: the Fix 41 root -> Factory/ move no longer runs. It
    // existed for the pair, which the pre-1.4.1 install wrote into
    // the root; the retired-pair path above now covers those files.
    // The eight current factory names were NEVER factory-installed
    // into the root, so a root file with one of those names is a
    // user preset (Chris's own originals of these very presets
    // lived there) and stays exactly where it is — shadowing the
    // factory copy under the Fix 41 rules.
}

void PresetManager::migrateLegacyPresets()
{
    // Kurisu 1.0 first-run migration (COPY-ONLY): if the Kurisu
    // presets folder does not exist yet but the HALE one does, copy
    // every preset file across. Nothing in the HALE folder is ever
    // modified or deleted — HALE stays installed side-by-side and
    // keeps reading its own presets (Chris's decision, 2026-12-20).
    const auto newDir = getPresetDirectory();
    if (newDir.exists())
        return;

    const auto oldDir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                            .getChildFile ("Chris Hale")
                            .getChildFile ("HALE")
                            .getChildFile ("Presets");
    if (! oldDir.isDirectory())
        return;

    newDir.createDirectory();
    for (const auto& f : oldDir.findChildFiles (juce::File::findFiles, false))
        f.copyFileTo (newDir.getChildFile (f.getFileName()));
}

juce::StringArray PresetManager::getPresetNames() const
{
    // Fix 41: the union of both folders, deduplicated — a name that
    // exists as factory AND user appears once (name-based callers
    // resolve it user-first; see loadPreset).
    juce::StringArray names;
    for (const auto& entry : getPresetEntries())
        names.addIfNotAlreadyThere (entry.name);
    names.sort (true);
    return names;
}

juce::Array<PresetManager::PresetEntry> PresetManager::getPresetEntries() const
{
    juce::Array<PresetEntry> entries;
    auto scan = [&entries] (const juce::File& dir, bool isFactory)
    {
        juce::StringArray names;
        for (const auto& f : dir.findChildFiles (juce::File::findFiles, false, "*.xml"))
            names.add (f.getFileNameWithoutExtension());
        names.sort (true);
        for (const auto& name : names)
            entries.add ({ name, isFactory,
                           dir.getChildFile (juce::File::createLegalFileName (name) + ".xml") });
    };
    scan (getFactoryPresetDirectory(), true);
    scan (getPresetDirectory(), false);
    return entries;
}

juce::File PresetManager::fileForPreset (const juce::String& name) const
{
    auto safe = juce::File::createLegalFileName (name.trim());
    return getPresetDirectory().getChildFile (safe + ".xml");
}

juce::File PresetManager::fileForFactoryPreset (const juce::String& name) const
{
    auto safe = juce::File::createLegalFileName (name.trim());
    return getFactoryPresetDirectory().getChildFile (safe + ".xml");
}

juce::File PresetManager::resolvedFileForPreset (const juce::String& name) const
{
    const auto userFile = fileForPreset (name);
    if (userFile.existsAsFile())
        return userFile;
    const auto factoryFile = fileForFactoryPreset (name);
    if (factoryFile.existsAsFile())
        return factoryFile;
    return userFile;
}

bool PresetManager::savePreset (const juce::String& name)
{
    if (name.trim().isEmpty() || name.trim() == factoryDefaultName)
        return false;

    auto state = apvts.copyState();
    state.setProperty ("presetName", name.trim(), nullptr);
    if (augmentSave)
        augmentSave (state);   // Fix 20: per-channel knob sets ride along
    auto xml = state.createXml();
    if (xml == nullptr)
        return false;

    getPresetDirectory().createDirectory();
    if (! xml->writeTo (fileForPreset (name)))
        return false;

    currentPreset = name.trim();
    currentIsFactory = false;   // a save is always the user copy
    return true;
}

void PresetManager::applyValueTree (const juce::ValueTree& tree)
{
    // Copy parameter values only — never replace the whole state tree, so the
    // host's parameter objects stay intact.
    for (int i = 0; i < tree.getNumChildren(); ++i)
    {
        auto child = tree.getChild (i);
        if (! child.hasType ("PARAM"))
            continue;
        const auto id = child.getProperty ("id").toString();
        if (auto* param = apvts.getParameter (id))
        {
            const float value = (float) child.getProperty ("value", 0.0);
            param->setValueNotifyingHost (param->convertTo0to1 (value));
        }
    }
}

bool PresetManager::loadPresetFile (const juce::File& file, const juce::String& name,
                                    bool isFactory)
{
    if (! file.existsAsFile())
        return false;

    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr)
        return false;

    auto tree = juce::ValueTree::fromXml (*xml);
    applyValueTree (tree);
    currentPreset = name;
    currentIsFactory = isFactory;
    if (afterLoad)
        afterLoad (tree);   // Fix 20: restore the per-channel knob sets
    return true;
}

bool PresetManager::loadPreset (const juce::String& name)
{
    if (name == factoryDefaultName)
    {
        loadFactoryDefault();
        return true;
    }

    // Fix 41: a bare name resolves user-first — the user copy is
    // the tweak of the factory preset, and it is what state
    // restore / Program Change mean by the name.
    const auto userFile = fileForPreset (name);
    if (userFile.existsAsFile())
        return loadPresetFile (userFile, name, false);
    return loadPresetFile (fileForFactoryPreset (name), name, true);
}

bool PresetManager::loadPresetEntry (const PresetEntry& entry)
{
    if (entry.name == factoryDefaultName)
    {
        loadFactoryDefault();
        return true;
    }
    return loadPresetFile (entry.file, entry.name, entry.isFactory);
}

void PresetManager::setCurrentPresetName (const juce::String& n)
{
    currentPreset = n;
    // Resolve the copy the way loadPreset would: the user file
    // when one exists, the factory file otherwise.
    currentIsFactory = n != factoryDefaultName
                       && ! fileForPreset (n).existsAsFile()
                       && fileForFactoryPreset (n).existsAsFile();
}

bool PresetManager::deletePreset (const juce::String& name)
{
    if (name == factoryDefaultName)
        return false;

    // User presets only: fileForPreset is the user folder, so a
    // factory original can never be deleted from here (Fix 41 made
    // that structural — before, the factory files shared the folder
    // and this happily deleted them).
    auto file = fileForPreset (name);
    if (! file.existsAsFile() || ! file.deleteFile())
        return false;

    // Reset to Factory Default only when the deleted copy is the
    // one loaded; deleting a user shadow while its factory original
    // is loaded must not change the sound.
    if (currentPreset == name && ! currentIsFactory)
    {
        currentPreset = factoryDefaultName;
        currentIsFactory = false;
    }
    return true;
}

void PresetManager::loadFactoryDefault()
{
    for (auto* param : apvts.processor.getParameters())
        param->setValueNotifyingHost (param->getDefaultValue());

    currentPreset = factoryDefaultName;
    currentIsFactory = false;
    if (afterLoad)
        afterLoad (juce::ValueTree{});   // Fix 20: empty tree = reset both channel sets
}

//==============================================================================
// Kurisu 1.2: import / export

bool PresetManager::validatePresetFile (const juce::File& file, juce::String& outName) const
{
    outName.clear();
    if (! file.existsAsFile() || file.getSize() == 0 || file.getSize() > 1024 * 1024)
        return false;

    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr)
        return false;

    auto tree = juce::ValueTree::fromXml (*xml);
    if (! tree.isValid() || tree.getType() != apvts.state.getType())
        return false;

    int params = 0;
    for (int i = 0; i < tree.getNumChildren(); ++i)
        if (tree.getChild (i).hasType ("PARAM"))
            ++params;
    if (params == 0)
        return false;

    outName = tree.getProperty ("presetName", juce::var()).toString().trim();
    if (outName.isEmpty())
        outName = file.getFileNameWithoutExtension().trim();
    return outName.isNotEmpty() && outName != factoryDefaultName;
}

bool PresetManager::writePresetTree (const juce::String& name, juce::ValueTree tree)
{
    if (name.trim().isEmpty() || name.trim() == factoryDefaultName || ! tree.isValid())
        return false;

    tree.setProperty ("presetName", name.trim(), nullptr);
    auto xml = tree.createXml();
    if (xml == nullptr)
        return false;

    getPresetDirectory().createDirectory();
    return xml->writeTo (fileForPreset (name));
}

bool PresetManager::writeFactoryPresetTree (const juce::String& name, juce::ValueTree tree)
{
    if (name.trim().isEmpty() || name.trim() == factoryDefaultName || ! tree.isValid())
        return false;

    tree.setProperty ("presetName", name.trim(), nullptr);
    auto xml = tree.createXml();
    if (xml == nullptr)
        return false;

    getFactoryPresetDirectory().createDirectory();
    return xml->writeTo (fileForFactoryPreset (name));
}

PresetManager::ImportResult PresetManager::importPreset (const juce::File& file,
                                                         bool renameOnCollision,
                                                         juce::String& outImportedName)
{
    juce::String name;
    if (! validatePresetFile (file, name))
        return ImportResult::invalidFile;

    auto targetName = name;
    if (fileForPreset (targetName).existsAsFile())
    {
        if (! renameOnCollision)
            return ImportResult::nameCollision;

        int suffix = 2;
        do
            targetName = name + " (" + juce::String (suffix++) + ")";
        while (fileForPreset (targetName).existsAsFile() && suffix < 1000);
    }

    // If the name had to change, rewrite the stored presetName so the
    // file is self-consistent.
    if (targetName != name)
    {
        auto xml = juce::XmlDocument::parse (file);
        if (xml == nullptr)
            return ImportResult::invalidFile;
        auto tree = juce::ValueTree::fromXml (*xml);
        if (! writePresetTree (targetName, tree))
            return ImportResult::ioError;
    }
    else if (! file.copyFileTo (fileForPreset (targetName)))
    {
        return ImportResult::ioError;
    }

    outImportedName = targetName;
    return ImportResult::ok;
}

bool PresetManager::exportPreset (const juce::String& name, const juce::File& destFile) const
{
    // Fix 41: export what the name resolves to (user copy first).
    auto src = resolvedFileForPreset (name);
    if (! src.existsAsFile())
        return false;
    if (destFile.existsAsFile())
        destFile.deleteFile();
    return src.copyFileTo (destFile);
}

int PresetManager::exportAllPresets (const juce::File& destDir) const
{
    if (! destDir.createDirectory() && ! destDir.isDirectory())
        return 0;

    // One file per (deduplicated) name — the resolved copy, so a
    // shadowed factory preset exports as its user tweak.
    int copied = 0;
    for (const auto& name : getPresetNames())
    {
        auto src = resolvedFileForPreset (name);
        auto dest = destDir.getChildFile (src.getFileName());
        if (dest.existsAsFile())
            dest.deleteFile();
        if (src.copyFileTo (dest))
            ++copied;
    }
    return copied;
}
