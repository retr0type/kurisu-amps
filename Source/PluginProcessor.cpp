#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "BinaryData.h"

#include <NAM/get_dsp.h>
#include <NAM/slimmable.h>
#include <json.hpp>
#include <cmath> // nlohmann/json, vendored flat in the NAM core's Dependencies/nlohmann

//==============================================================================
static juce::AudioParameterFloat* knob (const char* id, const char* name, float def)
{
    return new juce::AudioParameterFloat (juce::ParameterID { id, 1 }, name,
                                          juce::NormalisableRange<float> (0.0f, 10.0f, 0.1f), def);
}

// Fix 20: percentage knobs (0-100), the Gate knob's convention.
static juce::AudioParameterFloat* percentKnob (const char* id, const char* name, float def)
{
    return new juce::AudioParameterFloat (juce::ParameterID { id, 1 }, name,
                                          juce::NormalisableRange<float> (0.0f, 100.0f, 0.5f), def);
}

juce::AudioProcessorValueTreeState::ParameterLayout HaleAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    params.push_back (std::unique_ptr<juce::RangedAudioParameter> (knob ("gain",     "Gain",     kDefaultGain)));
    params.push_back (std::unique_ptr<juce::RangedAudioParameter> (knob ("low",      "Low",      kDefaultLow)));
    params.push_back (std::unique_ptr<juce::RangedAudioParameter> (knob ("mid",      "Mid",      kDefaultMid)));
    params.push_back (std::unique_ptr<juce::RangedAudioParameter> (knob ("high",     "High",     kDefaultHigh)));
    params.push_back (std::unique_ptr<juce::RangedAudioParameter> (knob ("resonance","Resonance",kDefaultResonance)));
    params.push_back (std::unique_ptr<juce::RangedAudioParameter> (knob ("presence", "Presence", kDefaultPresence)));
    params.push_back (std::unique_ptr<juce::RangedAudioParameter> (knob ("master",   "Master",   kDefaultMaster)));
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "iron", 1 }, "IR On", true));
    params.push_back (std::unique_ptr<juce::RangedAudioParameter> (
        new juce::AudioParameterFloat (juce::ParameterID { "gate", 1 }, "Gate",
                                       juce::NormalisableRange<float> (0.0f, 100.0f, 0.5f),
                                       kDefaultGate)));
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "gateon", 1 }, "Gate On", true));
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "booston", 1 }, "Boost", false));
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "power", 1 }, "Power", true));
    // Fix 20 ------------------------------------------------------------------
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "channel", 1 }, "Clean Channel", false));   // false = LEAD, true = CLEAN
    params.push_back (std::unique_ptr<juce::RangedAudioParameter> (
        percentKnob ("reverb", "Reverb", kDefaultReverb)));
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "reverbon", 1 }, "Reverb On", false));
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "doubon", 1 }, "Doubler", false));   // Fix 20.1: doubler OFF by default (Chris)
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "doubtime", 1 }, "Doubler Time",
        juce::NormalisableRange<float> (0.0f, 40.0f, 0.1f), kDefaultDoubTime));
    // Kurisu 1.2: the pedalboard. New parameters are APPENDED (existing
    // IDs/order untouched, so pre-1.2 presets and host automation keep
    // their meaning; preset files simply lack the new PARAM entries,
    // which applyValueTree leaves at defaults). Pedal settings are
    // global to the board — they are NOT part of the per-channel sets.
    auto dbKnob = [] (const char* id, const char* name, float lo, float hi, float def)
    {
        return std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 1 }, name,
            juce::NormalisableRange<float> (lo, hi, 0.1f), def);
    };
    auto unitKnob = [] (const char* id, const char* name, float lo, float hi, float step, float def)
    {
        return std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 1 }, name,
            juce::NormalisableRange<float> (lo, hi, step), def);
    };
    // BOOST pedal (the booston bool above is its stomp switch).
    params.push_back (dbKnob ("boostdrive", "Boost Drive", -12.0f, 12.0f, kDefaultBoostDriveDb));
    params.push_back (unitKnob ("boosttone", "Boost Tone", 0.0f, 10.0f, 0.1f, kDefaultBoostTone));
    params.push_back (dbKnob ("boostlevel", "Boost Level", -12.0f, 18.0f, kDefaultBoostLevelDb));
    // COMP pedal.
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "compon", 1 }, "Comp On", false));
    params.push_back (dbKnob ("compthr", "Comp Threshold", -40.0f, 0.0f, kDefaultCompThrDb));
    params.push_back (unitKnob ("compratio", "Comp Ratio", 1.0f, 20.0f, 0.1f, kDefaultCompRatio));
    {
        auto attackRange = juce::NormalisableRange<float> (0.1f, 300.0f, 0.1f);
        attackRange.skew = 0.4f;
        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { "compattack", 1 }, "Comp Attack", attackRange, kDefaultCompAttackMs));
        auto releaseRange = juce::NormalisableRange<float> (10.0f, 1000.0f, 1.0f);
        releaseRange.skew = 0.5f;
        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { "comprelease", 1 }, "Comp Release", releaseRange, kDefaultCompReleaseMs));
    }
    params.push_back (dbKnob ("compmakeup", "Comp Make-up", 0.0f, 24.0f, kDefaultCompMakeupDb));
    // CHORUS pedal.
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "choruson", 1 }, "Chorus On", false));
    {
        auto rateRange = juce::NormalisableRange<float> (0.1f, 8.0f, 0.01f);
        rateRange.skew = 0.5f;
        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { "chorusrate", 1 }, "Chorus Rate", rateRange, kDefaultChorusRateHz));
    }
    params.push_back (unitKnob ("chorusdepth", "Chorus Depth", 0.0f, 1.0f, 0.01f, kDefaultChorusDepth));
    params.push_back (unitKnob ("chorusmix", "Chorus Mix", 0.0f, 1.0f, 0.01f, kDefaultChorusMix));
    // DELAY pedal.
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "delayon", 1 }, "Delay On", false));
    params.push_back (unitKnob ("delaytime", "Delay Time", 1.0f, 2000.0f, 1.0f, kDefaultDelayTimeMs));
    params.push_back (unitKnob ("delayfb", "Delay Feedback", 0.0f, 0.9f, 0.01f, kDefaultDelayFb));
    params.push_back (unitKnob ("delaymix", "Delay Mix", 0.0f, 1.0f, 0.01f, kDefaultDelayMix));
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "delaysync", 1 }, "Delay Sync", false));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "delaydiv", 1 }, "Delay Division",
        juce::StringArray { "1/4", "1/8", "1/8.", "1/16", "1/2" }, 0));
    // REVERB pedal extras (the reverb / reverbon params above are its
    // Level knob and stomp switch).
    params.push_back (unitKnob ("reverbdecay", "Reverb Decay", 0.0f, 10.0f, 0.1f, kDefaultReverbDecay));
    params.push_back (unitKnob ("reverbtone", "Reverb Tone", 0.0f, 10.0f, 0.1f, kDefaultReverbTone));
    params.push_back (unitKnob ("reverbpredelay", "Reverb Pre-delay", 0.0f, 100.0f, 1.0f, kDefaultReverbPredelayMs));
    return { params.begin(), params.end() };
}

// Forward declarations: the Fix 15 helpers below are also used by the
// constructor (Kurisu 1.2 reverb-source decode).
static bool readAllSamples (juce::AudioFormatReader*, juce::AudioBuffer<float>&, double&);
static float bufferRms (const juce::AudioBuffer<float>&);
static float bufferPeak (const juce::AudioBuffer<float>&);
static juce::String setToString (const float*, int);   // defined with the Fix 20 channel-set helpers

//==============================================================================
HaleAudioProcessor::HaleAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout()),
      presetManager (apvts)
{
    gainParam   = apvts.getRawParameterValue ("gain");
    lowParam    = apvts.getRawParameterValue ("low");
    midParam    = apvts.getRawParameterValue ("mid");
    highParam   = apvts.getRawParameterValue ("high");
    resParam    = apvts.getRawParameterValue ("resonance");
    presParam   = apvts.getRawParameterValue ("presence");
    masterParam = apvts.getRawParameterValue ("master");
    irOnParam   = apvts.getRawParameterValue ("iron");
    gateParam   = apvts.getRawParameterValue ("gate");
    gateOnParam = apvts.getRawParameterValue ("gateon");
    boostOnParam = apvts.getRawParameterValue ("booston");
    powerParam   = apvts.getRawParameterValue ("power");
    channelParam  = apvts.getRawParameterValue ("channel");
    reverbParam   = apvts.getRawParameterValue ("reverb");
    reverbOnParam = apvts.getRawParameterValue ("reverbon");
    doubOnParam   = apvts.getRawParameterValue ("doubon");
    doubTimeParam = apvts.getRawParameterValue ("doubtime");

    // Kurisu 1.2 pedal parameters.
    boostDriveParam = apvts.getRawParameterValue ("boostdrive");
    boostToneParam  = apvts.getRawParameterValue ("boosttone");
    boostLevelParam = apvts.getRawParameterValue ("boostlevel");
    compOnParam     = apvts.getRawParameterValue ("compon");
    compThrParam    = apvts.getRawParameterValue ("compthr");
    compRatioParam  = apvts.getRawParameterValue ("compratio");
    compAttackParam = apvts.getRawParameterValue ("compattack");
    compReleaseParam = apvts.getRawParameterValue ("comprelease");
    compMakeupParam = apvts.getRawParameterValue ("compmakeup");
    chorusOnParam   = apvts.getRawParameterValue ("choruson");
    chorusRateParam = apvts.getRawParameterValue ("chorusrate");
    chorusDepthParam = apvts.getRawParameterValue ("chorusdepth");
    chorusMixParam  = apvts.getRawParameterValue ("chorusmix");
    delayOnParam    = apvts.getRawParameterValue ("delayon");
    delayTimeParam  = apvts.getRawParameterValue ("delaytime");
    delayFbParam    = apvts.getRawParameterValue ("delayfb");
    delayMixParam   = apvts.getRawParameterValue ("delaymix");
    delaySyncParam  = apvts.getRawParameterValue ("delaysync");
    delayDivParam   = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter ("delaydiv"));
    reverbDecayParam = apvts.getRawParameterValue ("reverbdecay");
    reverbToneParam  = apvts.getRawParameterValue ("reverbtone");
    reverbPredelayParam = apvts.getRawParameterValue ("reverbpredelay");

    // Fix 20: per-channel knob sets. Fix 33 (Kurisu 1.3.0): a FRESH
    // instance starts at NOON on both channels (Chris's call — the
    // public default is 12 o'clock, not his capture settings), and
    // the live channel-knob parameters are pushed to noon to match.
    // Anything a host / the standalone restores afterwards
    // (setStateInformation, a saved preset) overwrites this, so
    // existing users' state is untouched; the capture values survive
    // as the APVTS defaults, the EQ centres, and the factory presets.
    static const char* const noonIds[kNumChannelKnobs] = { "gain", "low", "mid", "high",
                                                           "resonance", "presence", "gate" };
    for (int i = 0; i < kNumChannelKnobs; ++i)
    {
        channelSets[0][i] = kNoonSet[i];
        channelSets[1][i] = kNoonSet[i];
        if (auto* p = apvts.getParameter (noonIds[i]))
            p->setValueNotifyingHost (p->convertTo0to1 (kNoonSet[i]));
    }
    knobChannel = 0;

    // Fix 20: presets carry both channels' knob sets via the manager's
    // hooks (old preset files simply lack the properties — see
    // restoreChannelSets for the backward-compatible path).
    presetManager.augmentSave = [this] (juce::ValueTree& tree) { writeChannelProps (tree); };
    presetManager.afterLoad   = [this] (const juce::ValueTree& tree) { restoreChannelSets (tree); };

    loadModel();
    loadBoostModel();
    loadCleanModel();

    applyIR();

    // Fix 20 reverb: Chris's own stereo IR (the 48 kHz resample),
    // loaded unnormalised — the wet level is calibrated by
    // kReverbMaxWet, not by JUCE.
    reverbConv.loadImpulseResponse (BinaryData::Reverb48_wav, (size_t) BinaryData::Reverb48_wavSize,
                                    juce::dsp::Convolution::Stereo::yes,
                                    juce::dsp::Convolution::Trim::yes,
                                    0,
                                    juce::dsp::Convolution::Normalise::no);

    // Kurisu 1.2: decode the embedded reverb IR once, so the Decay
    // knob can rebuild shortened copies of it (refreshReverbIR).
    {
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (
            fm.createReaderFor (std::make_unique<juce::MemoryInputStream> (
                BinaryData::Reverb48_wav, (size_t) BinaryData::Reverb48_wavSize, false)));
        double sr = 48000.0;
        if (readAllSamples (reader.get(), reverbIRSource, sr))
            reverbIRSourceRate = sr;
        lastReverbDecayBuilt = kDefaultReverbDecay;
    }

    // Kurisu 1.0: first-run migration of the HALE standalone's saved
    // state (the preset folders migrate separately, in PresetManager).
    migrateLegacyStandaloneState();

    // Kurisu 1.2: the three factory presets ride along as ordinary
    // deletable preset files (flag-guarded, see the implementation).
    installFactoryPresetsIfNeeded();
}

//==============================================================================
// Fix 15: user-IR level matching. The Fix 12 code loaded user IRs with
// Convolution::Normalise::yes, but JUCE's normalisation scales an IR so
// its TOTAL energy (sum of squares) hits a fixed constant — it knows
// nothing about the level our -13 dB output trim was calibrated against,
// and in practice it left Chris's own IRs near-quiet next to the
// built-in. So now we decode the user file ourselves, measure its RMS,
// and scale it so its RMS equals the built-in IR's RMS before loading
// with Normalise::no. Same RMS into the same convolution = the same
// perceived level as the built-in, deterministically, for any file.
static bool readAllSamples (juce::AudioFormatReader* reader,
                            juce::AudioBuffer<float>& dest, double& sampleRate)
{
    if (reader == nullptr || reader->lengthInSamples <= 0)
        return false;

    sampleRate = reader->sampleRate;
    const int numChannels = juce::jmin ((int) reader->numChannels, 2);
    const int numSamples = (int) reader->lengthInSamples;
    dest.setSize (numChannels, numSamples);
    reader->read (&dest, 0, numSamples, 0, true, numChannels > 1);
    return true;
}

static float bufferRms (const juce::AudioBuffer<float>& buffer)
{
    double sum = 0.0;
    juce::int64 count = 0;
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        const float* d = buffer.getReadPointer (ch);
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            sum += (double) d[i] * (double) d[i];
            ++count;
        }
    }
    return count > 0 ? (float) std::sqrt (sum / (double) count) : 0.0f;
}

static float bufferPeak (const juce::AudioBuffer<float>& buffer)
{
    float peak = 0.0f;
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        const float* d = buffer.getReadPointer (ch);
        for (int i = 0; i < buffer.getNumSamples(); ++i)
            peak = std::max (peak, std::abs (d[i]));
    }
    return peak;
}

void HaleAudioProcessor::computeBuiltinIRStats()
{
    if (builtinIRStatsReady)
        return;
    builtinIRStatsReady = true;

    juce::AudioFormatManager formatManager;
    formatManager.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (
        formatManager.createReaderFor (std::make_unique<juce::MemoryInputStream> (
            BinaryData::IR_wav, (size_t) BinaryData::IR_wavSize, false)));
    juce::AudioBuffer<float> buffer;
    double sampleRate = 0.0;
    if (readAllSamples (reader.get(), buffer, sampleRate))
    {
        builtinIRRms = bufferRms (buffer);
        builtinIRPeak = bufferPeak (buffer);
    }
}

bool HaleAudioProcessor::loadLevelMatchedUserIR (const juce::File& file)
{
    juce::AudioFormatManager formatManager;
    formatManager.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
    juce::AudioBuffer<float> buffer;
    double sampleRate = 0.0;
    if (! readAllSamples (reader.get(), buffer, sampleRate))
        return false;

    // Kurisu 1.2: the IR folder loader accepts files at any sample
    // rate. Resample to the CURRENT rate ourselves (Lagrange
    // interpolation) instead of relying on the convolution's own
    // behaviour, so the level match below is computed on exactly the
    // samples that will be convolved. Stereo files stay stereo.
    if (sampleRate > 0.0 && std::abs (sampleRate - currentSampleRate) > 0.5
        && buffer.getNumSamples() > 0)
    {
        const double ratio = currentSampleRate / sampleRate;
        const int outLen = juce::jmax (1, (int) std::floor (buffer.getNumSamples() * ratio));
        juce::AudioBuffer<float> resampled (buffer.getNumChannels(), outLen);
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        {
            juce::LagrangeInterpolator interp;
            interp.reset();
            interp.process (1.0 / ratio, buffer.getReadPointer (ch),
                            resampled.getWritePointer (ch), outLen);
        }
        buffer = std::move (resampled);
        sampleRate = currentSampleRate;
    }

    computeBuiltinIRStats();
    if (builtinIRRms <= 0.0f && builtinIRPeak <= 0.0f)
        return false;

    const float userRms = bufferRms (buffer);
    const float userPeak = bufferPeak (buffer);
    float gain = 1.0f;
    if (userRms > 1.0e-6f && builtinIRRms > 0.0f)
    {
        gain = builtinIRRms / userRms;              // the normal path: RMS match
    }
    else if (userPeak > 1.0e-6f && builtinIRPeak > 0.0f)
    {
        gain = builtinIRPeak / userPeak;            // near-silent file: peak match instead
    }
    else
    {
        return false;                               // silent file — caller falls back to built-in
    }

    // Guard rail: never apply an absurd boost/cut to a pathological file.
    gain = juce::jlimit (0.05f, 20.0f, gain);
    buffer.applyGain (gain);

    juce::Logger::writeToLog ("Kurisu: user IR '" + file.getFileName()
                              + "' level-matched to the built-in IR (gain "
                              + juce::String (juce::Decibels::gainToDecibels ((double) gain), 1)
                              + " dB)");

    convolution.loadImpulseResponse (std::move (buffer), sampleRate,
                                     juce::dsp::Convolution::Stereo::yes,
                                     juce::dsp::Convolution::Trim::yes,
                                     juce::dsp::Convolution::Normalise::no);
    return true;
}

void HaleAudioProcessor::applyIR()
{
    if (userIRFile.existsAsFile() && loadLevelMatchedUserIR (userIRFile))
    {
        convolution.reset();
        return;
    }

    // Built-in: level is part of the calibration (see kOutputTrimDb),
    // so NO normalisation here — exactly as the capture chain measured.
    // (This is also the fallback when a user IR is missing/unloadable.)
    userIRFile = juce::File{};
    convolution.loadImpulseResponse (BinaryData::IR_wav, (size_t) BinaryData::IR_wavSize,
                                     juce::dsp::Convolution::Stereo::yes,
                                     juce::dsp::Convolution::Trim::yes,
                                     0,
                                     juce::dsp::Convolution::Normalise::no);
    convolution.reset();
}

bool HaleAudioProcessor::loadUserIR (const juce::File& file)
{
    if (! file.existsAsFile())
        return false;
    userIRFile = file;
    applyIR();
    return isUsingUserIR();
}

void HaleAudioProcessor::useDefaultIR()
{
    userIRFile = juce::File{};
    applyIR();
}

//==============================================================================
// Kurisu 1.2: language, IR folder, delay tap/sync helpers, reverb IR
// rebuilds, factory presets.

void HaleAudioProcessor::setLanguageJP (bool jp)
{
    languageJpA.store (jp, std::memory_order_relaxed);
}

void HaleAudioProcessor::setSkin (int skin)
{
    skinA.store (juce::jlimit (0, kNumSkins - 1, skin), std::memory_order_relaxed);
}

// Fix 27: IR selections are top-level file names only (no path
// separators) — a nested 1.2-era selection no longer resolves.
static bool isTopLevelIRPath (const juce::String& relPath)
{
    return relPath.isNotEmpty() && ! relPath.containsChar ('/')
        && ! relPath.containsChar ('\\');
}

void HaleAudioProcessor::setIRFolder (const juce::File& folder)
{
    irFolder = folder;
    // Keep the current selection only if it still resolves inside the
    // new folder; otherwise fall back to the built-in IR.
    if (irSelectedRelPath.isNotEmpty()
        && (! isTopLevelIRPath (irSelectedRelPath)
            || ! irFolder.getChildFile (irSelectedRelPath).existsAsFile()))
    {
        irSelectedRelPath.clear();
        userIRFile = juce::File{};
        applyIR();
    }
}

std::vector<HaleAudioProcessor::IRFolderEntry> HaleAudioProcessor::scanIRFolder() const
{
    std::vector<IRFolderEntry> out;
    if (! irFolder.isDirectory())
        return out;

    juce::Array<juce::File> files;
    // Fix 27 (Chris's call, supersedes the 1.2 recursive design): top
    // level only — his IR library has many subfolders and recursion made
    // the menu slow and deep. folderRel stays empty for every entry.
    irFolder.findChildFiles (files, juce::File::findFiles, false, "*.wav");
    files.sort();
    for (const auto& f : files)
    {
        if ((int) out.size() >= kIRFolderMaxFiles)
            break;
        IRFolderEntry e;
        e.relPath = f.getRelativePathFrom (irFolder);
        e.fileName = f.getFileName();
        const auto parentRel = f.getParentDirectory().getRelativePathFrom (irFolder);
        e.folderRel = (parentRel == "." || parentRel.isEmpty()) ? juce::String() : parentRel;
        out.push_back (e);
    }
    return out;
}

void HaleAudioProcessor::applyIRFolderSelection()
{
    if (irFolder.isDirectory() && isTopLevelIRPath (irSelectedRelPath))
    {
        const auto f = irFolder.getChildFile (irSelectedRelPath);
        if (f.existsAsFile())
        {
            userIRFile = f;
            applyIR();
            return;
        }
    }
    // Selection vanished — fall back to the built-in IR.
    irSelectedRelPath.clear();
    userIRFile = juce::File{};
    applyIR();
}

bool HaleAudioProcessor::loadIRFromFolder (const juce::String& relPath)
{
    if (! irFolder.isDirectory() || ! isTopLevelIRPath (relPath))
        return false;
    const auto f = irFolder.getChildFile (relPath);
    if (! f.existsAsFile())
        return false;
    irSelectedRelPath = relPath;
    userIRFile = f;
    applyIR();
    return isUsingUserIR();
}

void HaleAudioProcessor::tapDelayTempo()
{
    const auto now = juce::Time::currentTimeMillis();
    if (lastTapMs > 0 && now - lastTapMs < 2000)
    {
        const double intervalMs = (double) (now - lastTapMs);
        const double bpm = 60000.0 / intervalMs;
        tapBpmEstimate = tapBpmEstimate > 0.0 ? (tapBpmEstimate * 0.5 + bpm * 0.5) : bpm;
        const double useBpm = juce::jlimit (40.0, 240.0, tapBpmEstimate);

        if (delaySyncParam != nullptr && delaySyncParam->load (std::memory_order_relaxed) > 0.5f)
        {
            // Sync mode standalone locks to the metronome — feed the tap there.
            setMetronomeBpm (useBpm);
        }
        else if (auto* p = apvts.getParameter ("delaytime"))
        {
            const float ms = (float) juce::jlimit (1.0, 2000.0, 60000.0 / useBpm);
            p->setValueNotifyingHost (p->convertTo0to1 (ms));
        }
    }
    else
    {
        tapBpmEstimate = 0.0;
    }
    lastTapMs = now;
}

void HaleAudioProcessor::refreshReverbIR()
{
    if (reverbDecayParam == nullptr || reverbIRSource.getNumSamples() == 0)
        return;

    const float decay = reverbDecayParam->load (std::memory_order_relaxed);
    if (std::abs (decay - lastReverbDecayBuilt) < 0.001f)
        return;
    lastReverbDecayBuilt = decay;

    if (decay >= 9.99f)
    {
        // Full tail: reload the embedded IR exactly as shipped.
        reverbConv.loadImpulseResponse (BinaryData::Reverb48_wav, (size_t) BinaryData::Reverb48_wavSize,
                                        juce::dsp::Convolution::Stereo::yes,
                                        juce::dsp::Convolution::Trim::yes,
                                        0,
                                        juce::dsp::Convolution::Normalise::no);
        reverbConv.reset();
        return;
    }

    // Shorten the tail: apply a (1 - t/T)^p fade, p = (10 - decay) * 1.5.
    // Only the tail shortens — the early reflections keep their level,
    // so the wet calibration (kReverbMaxWet) stays meaningful.
    auto faded = reverbIRSource;
    const int len = faded.getNumSamples();
    const double p = (10.0 - (double) decay) * 1.5;
    for (int ch = 0; ch < faded.getNumChannels(); ++ch)
    {
        auto* d = faded.getWritePointer (ch);
        for (int i = 0; i < len; ++i)
        {
            const double t = (double) i / (double) len;
            d[i] = (float) (d[i] * std::pow (1.0 - t, p));
        }
    }
    reverbConv.loadImpulseResponse (std::move (faded), reverbIRSourceRate,
                                    juce::dsp::Convolution::Stereo::yes,
                                    juce::dsp::Convolution::Trim::yes,
                                    juce::dsp::Convolution::Normalise::no);
    reverbConv.reset();
}

void HaleAudioProcessor::installFactoryPresetsIfNeeded()
{
    const auto dir = presetManager.getPresetDirectory();
    const auto flag = dir.getChildFile (".factory-installed");
    if (flag.existsAsFile())
        return;

    // Fix 41: the factory files live in Presets/Factory/ now (the
    // flag stays in the root — it is also the marker PresetManager's
    // migration keys on). PresetManager::factoryPresetNames() is
    // the canonical list; the two writes below are exactly it.
    const auto factoryDir = presetManager.getFactoryPresetDirectory();

    auto setParam = [] (juce::ValueTree& tree, const char* id, float value)
    {
        for (int i = 0; i < tree.getNumChildren(); ++i)
        {
            auto child = tree.getChild (i);
            if (child.hasType ("PARAM") && child.getProperty ("id").toString() == id)
            {
                child.setProperty ("value", (double) value, nullptr);
                return;
            }
        }
    };

    const float leadSet[kNumChannelKnobs]  = { kDefaultGain, kDefaultLow, kDefaultMid,
                                               kDefaultHigh, kDefaultResonance,
                                               kDefaultPresence, kDefaultGate };
    const float cleanSet[kNumChannelKnobs] = { kDefaultCleanGain, kDefaultCleanLow, kDefaultCleanMid,
                                               kDefaultCleanHigh, kDefaultCleanResonance,
                                               kDefaultCleanPresence, kDefaultGate };

    auto writeFactory = [&] (const juce::String& name, bool cleanChannel,
                             const std::vector<std::pair<const char*, float>>& overrides)
    {
        if (factoryDir.getChildFile (juce::File::createLegalFileName (name) + ".xml").existsAsFile())
            return;   // never overwrite anything already there
        auto tree = apvts.copyState();
        const float* active = cleanChannel ? cleanSet : leadSet;
        static const char* ids[kNumChannelKnobs] = { "gain", "low", "mid", "high",
                                                     "resonance", "presence", "gate" };
        for (int i = 0; i < kNumChannelKnobs; ++i)
            setParam (tree, ids[i], active[i]);
        setParam (tree, "channel", cleanChannel ? 1.0f : 0.0f);
        for (const auto& kv : overrides)
            setParam (tree, kv.first, kv.second);
        tree.setProperty ("fix20LeadSet",  setToString (leadSet, kNumChannelKnobs), nullptr);
        tree.setProperty ("fix20CleanSet", setToString (cleanSet, kNumChannelKnobs), nullptr);
        presetManager.writeFactoryPresetTree (name, tree);
    };

    writeFactory ("Factory Lead Chug", false, {});
    writeFactory ("Factory Clean", true, {});
    // Fix 29: "Stevie Ray Shreds" removed at Chris's call — his
    // Bluesy preset replaces it. (Installs that already wrote the
    // file keep it as an ordinary user preset; nothing deletes it.)

    // Fix 39: the flag certifies "the factory presets are on disk",
    // so create it only once both files actually are. A failed
    // write (unwritable folder, full disk) must not suppress the
    // retry on the next launch.
    auto factoryFileExists = [&factoryDir] (const juce::String& name)
    {
        return factoryDir.getChildFile (juce::File::createLegalFileName (name) + ".xml").existsAsFile();
    };
    bool allInstalled = true;
    for (const auto& name : PresetManager::factoryPresetNames())
        allInstalled = allInstalled && factoryFileExists (name);
    if (allInstalled)
        flag.create();
}

HaleAudioProcessor::~HaleAudioProcessor()
{
    cancelPendingUpdate();   // Fix 20: AsyncUpdater teardown
}

//==============================================================================
void HaleAudioProcessor::loadModel()
{
    try
    {
        // The .nam file is JSON; the core can build a DSP straight from it.
        auto config = nlohmann::json::parse (std::string (BinaryData::Amp_nam,
                                                          (size_t) BinaryData::Amp_namSize));
        nam::dspData returnedConfig;
        model = nam::get_dsp (config, returnedConfig);

        // SlimmableContainer defaults to its SMALLEST submodel (index 0).
        // Select the full-size submodel (the 8-channel WaveNet) explicitly.
        if (auto* slim = dynamic_cast<nam::SlimmableModel*> (model.get()))
            slim->SetSlimmableSize (1.0);
    }
    catch (const std::exception& e)
    {
        modelLoadError = e.what();
        juce::Logger::writeToLog ("Kurisu: failed to load embedded NAM model: " + modelLoadError);
        DBG ("Kurisu: failed to load embedded NAM model: " << e.what());
        model.reset();
    }
}

void HaleAudioProcessor::loadBoostModel()
{
    try
    {
        auto config = nlohmann::json::parse (std::string (BinaryData::Boost_nam,
                                                          (size_t) BinaryData::Boost_namSize));
        nam::dspData returnedConfig;
        boostModel = nam::get_dsp (config, returnedConfig);

        // Same trap as the amp model: select the full-size submodel.
        if (auto* slim = dynamic_cast<nam::SlimmableModel*> (boostModel.get()))
            slim->SetSlimmableSize (1.0);
    }
    catch (const std::exception& e)
    {
        boostLoadError = e.what();
        juce::Logger::writeToLog ("Kurisu: failed to load embedded Boost model: " + boostLoadError);
        boostModel.reset();
    }
}

void HaleAudioProcessor::loadCleanModel()
{
    try
    {
        // Fix 22: Chris's own Mesa Boogie Mark V clean capture
        // (Channel 1, Fat + Bold, no graphic EQ, 90 W — the settings
        // are the clean defaults in PluginProcessor.h). This replaced
        // the third-party AC30 test capture used through Fixes 20-21;
        // both of Chris's channels are now his own amps.
        auto config = nlohmann::json::parse (std::string (BinaryData::Clean_nam,
                                                          (size_t) BinaryData::Clean_namSize));
        nam::dspData returnedConfig;
        cleanModel = nam::get_dsp (config, returnedConfig);

        // Same SlimmableContainer trap: select the full-size submodel.
        if (auto* slim = dynamic_cast<nam::SlimmableModel*> (cleanModel.get()))
            slim->SetSlimmableSize (1.0);
    }
    catch (const std::exception& e)
    {
        cleanLoadError = e.what();
        juce::Logger::writeToLog ("Kurisu: failed to load clean model: " + cleanLoadError);
        cleanModel.reset();
    }
}

//==============================================================================
// Fix 20: per-channel knob memory. Each channel (LEAD / CLEAN) keeps
// its own Gain/Low/Mid/High/Resonance/Presence/Gate. Flipping the
// CHANNEL switch crossfades the models on the audio thread right
// away; the knob swap is deferred to the message thread
// (handleAsyncUpdate) because it writes parameters.
static const char* const kChannelKnobIds[7] =   // count == kNumChannelKnobs
    { "gain", "low", "mid", "high", "resonance", "presence", "gate" };

void HaleAudioProcessor::captureActiveSet()
{
    for (int i = 0; i < kNumChannelKnobs; ++i)
        if (auto* v = apvts.getRawParameterValue (kChannelKnobIds[i]))
            channelSets[knobChannel][i] = v->load();
}

void HaleAudioProcessor::pushSetToParams (int channel)
{
    for (int i = 0; i < kNumChannelKnobs; ++i)
        if (auto* param = apvts.getParameter (kChannelKnobIds[i]))
            param->setValueNotifyingHost (param->convertTo0to1 (channelSets[channel][i]));
}

static juce::String setToString (const float* set, int n)
{
    juce::StringArray parts;
    for (int i = 0; i < n; ++i)
        parts.add (juce::String (set[i], 3));
    return parts.joinIntoString (",");
}

static bool setFromString (const juce::String& text, float* set, int n)
{
    auto parts = juce::StringArray::fromTokens (text, ",", "");
    if (parts.size() != n)
        return false;
    for (int i = 0; i < n; ++i)
        set[i] = parts[i].getFloatValue();
    return true;
}

void HaleAudioProcessor::writeChannelProps (juce::ValueTree& tree)
{
    captureActiveSet();   // the live params ARE the active channel's set
    tree.setProperty ("fix20LeadSet",  setToString (channelSets[0], kNumChannelKnobs), nullptr);
    tree.setProperty ("fix20CleanSet", setToString (channelSets[1], kNumChannelKnobs), nullptr);
}

void HaleAudioProcessor::restoreChannelSets (const juce::ValueTree& tree)
{
    // (Fix 33: the lead capture defaults are no longer needed here —
    // the Factory Default branch below uses the noon set, and the
    // legacy branch only needs the clean defaults.)
    const float cleanDefaults[kNumChannelKnobs] = { kDefaultCleanGain, kDefaultCleanLow, kDefaultCleanMid,
                                                    kDefaultCleanHigh, kDefaultCleanResonance,
                                                    kDefaultCleanPresence, kDefaultGate };

    if (! tree.isValid())   // Factory Default: reset both sets
    {
        // Fix 33: Factory Default is NOON on both channels (was the
        // capture defaults before 1.3.0). loadFactoryDefault() has
        // already reset every parameter to its APVTS default; the
        // push below lands the noon set on the active channel's knobs.
        for (int i = 0; i < kNumChannelKnobs; ++i)
        {
            channelSets[0][i] = kNoonSet[i];
            channelSets[1][i] = kNoonSet[i];
        }
        knobChannel = (channelParam != nullptr && channelParam->load() > 0.5f) ? 1 : 0;
        pushSetToParams (knobChannel);
        return;
    }

    float lead[kNumChannelKnobs], clean[kNumChannelKnobs];
    const bool hasSets = setFromString (tree.getProperty ("fix20LeadSet", "").toString(), lead, kNumChannelKnobs)
                      && setFromString (tree.getProperty ("fix20CleanSet", "").toString(), clean, kNumChannelKnobs);
    if (hasSets)
    {
        for (int i = 0; i < kNumChannelKnobs; ++i)
        {
            channelSets[0][i] = lead[i];
            channelSets[1][i] = clean[i];
        }
        knobChannel = (channelParam != nullptr && channelParam->load() > 0.5f) ? 1 : 0;
        pushSetToParams (knobChannel);
    }
    else
    {
        // Pre-Fix-20 preset file: it only ever knew the lead channel.
        // Its applied parameter values become the lead set, the clean
        // set resets to the clean defaults, and we land on LEAD.
        for (int i = 0; i < kNumChannelKnobs; ++i)
        {
            channelSets[0][i] = apvts.getRawParameterValue (kChannelKnobIds[i])->load();
            channelSets[1][i] = cleanDefaults[i];
        }
        knobChannel = 0;
        if (auto* param = apvts.getParameter ("channel"))
            param->setValueNotifyingHost (0.0f);
    }
}

void HaleAudioProcessor::handleAsyncUpdate()
{
    if (channelSwapPending.exchange (false))
    {
        const int target = (channelParam != nullptr && channelParam->load() > 0.5f) ? 1 : 0;
        if (target != knobChannel)
        {
            captureActiveSet();
            knobChannel = target;
            pushSetToParams (target);
            // Kurisu 1.0: the live input trim + calibrated flag swap
            // to the newly active channel's slot, with the knobs.
            inputTrimDbA.store (trimSlotsA[target].load (std::memory_order_relaxed),
                                std::memory_order_relaxed);
            calibratedA.store (calibFlagsA[target].load (std::memory_order_relaxed),
                               std::memory_order_relaxed);
        }
    }

    // Fix 21: a MIDI Program Change asked for a preset — loading one
    // reads a file and notifies the host, so it happens here on the
    // message thread, never on the audio thread.
    const int presetIndex = pendingMidiPreset.exchange (-1, std::memory_order_relaxed);
    if (presetIndex >= 0)
        loadPresetByIndex (presetIndex);

    // Fix 39: MIDI CC toggles land here too, under the same Fix 21
    // principle — flipping a parameter notifies the host, so it
    // happens on the message thread, never on the audio thread
    // (handleMidiBuffer only XORs a bit in pendingMidiToggles and
    // posts this update). Each set bit flips its parameter by
    // negating the value the parameter holds NOW, at flip time, so
    // two presses inside one async window cancel out — exactly what
    // two immediate toggles would have done.
    const juce::uint32 toggles = pendingMidiToggles.exchange (0, std::memory_order_relaxed);
    if (toggles != 0)
    {
        static const char* const paramIds[kNumMidiToggles] = { "channel", "reverbon", "booston",
                                                               "compon", "choruson", "delayon" };
        for (int bit = 0; bit < kNumMidiToggles; ++bit)
            if (toggles & (1u << (unsigned) bit))
                toggleBoolParam (paramIds[bit]);
    }
}

//==============================================================================
// Fix 21: MIDI. Everything arrives through processBlock's MidiBuffer —
// in a DAW the host fills it; in the standalone, JUCE's
// StandalonePluginHolder registers its AudioProcessorPlayer as the
// MIDI callback for every enabled input device (and auto-enables new
// ones), and the player drains its collector into the same buffer.
// Opening devices from the processor as well would deliver every
// message TWICE (two toggles = no toggle), so there is deliberately
// no second path.
void HaleAudioProcessor::handleMidiBuffer (const juce::MidiBuffer& midi)
{
    for (const auto metadata : midi)
    {
        const auto m = metadata.getMessage();
        if (m.isController() && m.getControllerValue() >= 64)
        {
            // Momentary footswitch semantics: 127 on press, 0 on
            // release — only the press (>= 64) toggles.
            if (m.getControllerNumber() == kMidiChannelToggleCC)
                queueMidiToggle (kToggleChannel);
            else if (m.getControllerNumber() == kMidiReverbToggleCC)
                queueMidiToggle (kToggleReverb);
            // Kurisu 1.2: pedal stomps. CC20/CC21 never renumbered.
            else if (m.getControllerNumber() == kMidiBoostToggleCC)
                queueMidiToggle (kToggleBoost);
            else if (m.getControllerNumber() == kMidiCompToggleCC)
                queueMidiToggle (kToggleComp);
            else if (m.getControllerNumber() == kMidiChorusToggleCC)
                queueMidiToggle (kToggleChorus);
            else if (m.getControllerNumber() == kMidiDelayToggleCC)
                queueMidiToggle (kToggleDelay);
        }
        else if (m.isProgramChange())
        {
            pendingMidiPreset.store (m.getProgramChangeNumber(), std::memory_order_relaxed);
            triggerAsyncUpdate();
        }
    }
}

void HaleAudioProcessor::queueMidiToggle (int bit)
{
    // Audio thread (Fix 39): record the press and wake the message
    // thread — nothing else. XOR accumulation gives toggle parity
    // for free: an even number of presses before the drain cancels
    // to a no-op, an odd number is exactly one flip, identical to
    // the press-by-press result the old immediate toggles produced.
    pendingMidiToggles.fetch_xor (1u << (unsigned) bit, std::memory_order_relaxed);
    triggerAsyncUpdate();
}

void HaleAudioProcessor::toggleBoolParam (const char* paramId)
{
    // Message thread only (called from handleAsyncUpdate): reads
    // the parameter's current value and writes back its negation.
    if (auto* param = apvts.getParameter (paramId))
        param->setValueNotifyingHost (param->getValue() < 0.5f ? 1.0f : 0.0f);
}

void HaleAudioProcessor::loadPresetByIndex (int index)
{
    // 0 = Factory Default; 1.. = user presets in the manager's
    // (sorted) name order. Out-of-range numbers are ignored.
    if (index == 0)
    {
        presetManager.loadPreset (PresetManager::factoryDefaultName);
        return;
    }
    const auto names = presetManager.getPresetNames();
    if (index >= 1 && index <= names.size())
        presetManager.loadPreset (names[index - 1]);
}

//==============================================================================
// Fix 21: metronome setters (message thread; the audio thread reads
// the atomics).
void HaleAudioProcessor::setMetronomeBpm (double bpm)
{
    metroBpmA.store (juce::jlimit (40.0, 240.0, bpm), std::memory_order_relaxed);
}

void HaleAudioProcessor::setMetronomeBeatsPerBar (int beats)
{
    metroBeatsA.store (juce::jlimit (2, 7, beats), std::memory_order_relaxed);
}

//==============================================================================
// Fix 21: tuner. The raw input (the same loudest-channel tap the
// meter uses, pre-trim / pre-gate / pre-everything) is ring-buffered
// on the audio thread; while the overlay is open, a YIN pitch
// analysis runs on the newest kTunerWindow samples every ~1024
// samples, refined by a fractional-lag correlation search so the
// cents readout is honest (a pure tone's period comes out to about
// a hundredth of a sample).
void HaleAudioProcessor::feedTuner (const float* samples, int numSamples)
{
    if ((int) tunerRing.size() != kTunerRingSize)
        tunerRing.assign ((size_t) kTunerRingSize, 0.0f);
    for (int i = 0; i < numSamples; ++i)
    {
        tunerRing[(size_t) tunerWritePos] = samples[i];
        tunerWritePos = (tunerWritePos + 1) % kTunerRingSize;
    }
    tunerSamplesSinceAnalysis += numSamples;
}

void HaleAudioProcessor::analyseTuner()
{
    if ((int) tunerWindowBuf.size() != kTunerWindow)
        tunerWindowBuf.assign ((size_t) kTunerWindow, 0.0f);

    // Copy the newest kTunerWindow samples out of the ring, oldest first.
    int start = tunerWritePos - kTunerWindow;
    while (start < 0)
        start += kTunerRingSize;
    for (int i = 0; i < kTunerWindow; ++i)
        tunerWindowBuf[(size_t) i] = tunerRing[(size_t) ((start + i) % kTunerRingSize)];

    const float freq = detectPitchHz (tunerWindowBuf.data(), kTunerWindow, currentSampleRate);
    if (freq <= 0.0f)
    {
        tunerHistoryCount = 0;
        tunerFreqA.store (0.0f, std::memory_order_relaxed);
        tunerNoteA.store (-1, std::memory_order_relaxed);
        tunerCentsA.store (0.0f, std::memory_order_relaxed);
        return;
    }

    // Median-of-3 over successive analyses: kills single-frame
    // jitter without lagging a real string change by more than a
    // frame or two.
    tunerHistory[0] = tunerHistory[1];
    tunerHistory[1] = tunerHistory[2];
    tunerHistory[2] = freq;
    tunerHistoryCount = juce::jmin (3, tunerHistoryCount + 1);
    float sorted[3] = { tunerHistory[0], tunerHistory[1], tunerHistory[2] };
    if (tunerHistoryCount == 3)
    {
        if (sorted[0] > sorted[1]) std::swap (sorted[0], sorted[1]);
        if (sorted[1] > sorted[2]) std::swap (sorted[1], sorted[2]);
        if (sorted[0] > sorted[1]) std::swap (sorted[0], sorted[1]);
    }
    const float report = tunerHistoryCount == 3 ? sorted[1] : freq;

    const double noteFloat = 69.0 + 12.0 * std::log2 ((double) report / 440.0);
    const int note = (int) std::lround (noteFloat);
    tunerFreqA.store (report, std::memory_order_relaxed);
    tunerNoteA.store (note, std::memory_order_relaxed);
    tunerCentsA.store ((float) ((noteFloat - (double) note) * 100.0), std::memory_order_relaxed);
}

// YIN pitch detection (de Cheveigné & Kawahara): difference function
// + cumulative-mean normalisation + first-dip threshold, then a
// fractional-lag correlation refinement around the coarse period.
// Range ~45 Hz..~1250 Hz (the low A of a drop-tuned 7-string is
// 55 Hz). Returns 0 when the window has no confident pitch.
float HaleAudioProcessor::detectPitchHz (const float* x, int numSamples, double sampleRate)
{
    const int maxLag = juce::jmin (numSamples / 2, (int) (sampleRate / 45.0));
    const int minLag = juce::jmax (2, (int) (sampleRate / 1250.0));
    const int W = numSamples - maxLag;   // integration length
    if (W < 256 || maxLag <= minLag)
        return 0.0f;

    // Level gate: a window quieter than about -55 dBFS RMS is "no
    // signal", not a pitch.
    double sumSq = 0.0;
    for (int i = 0; i < numSamples; ++i)
        sumSq += (double) x[i] * (double) x[i];
    if (std::sqrt (sumSq / (double) numSamples) < 0.0018)
        return 0.0f;

    // Difference function d(tau) and its cumulative-mean-normalised
    // form. yin[tau] holds the CMND value. (Member scratch buffer —
    // no allocation on the audio thread: the YIN buffer, the tuner
    // ring and the analysis window are ALL born at full size in
    // their member declarations (Fix 39, completing the Fix 38
    // pattern), so the lazy size checks in feedTuner / analyseTuner
    // and below never grow anything, even if processBlock runs
    // before prepareToPlay. The YIN size is provably sufficient:
    // maxLag is capped at numSamples / 2 = kTunerWindow / 2.)
    if ((int) tunerYinBuf.size() < maxLag + 1)
        tunerYinBuf.assign ((size_t) maxLag + 1, 1.0f);
    auto& yin = tunerYinBuf;
    double runningSum = 0.0;
    for (int tau = 1; tau <= maxLag; ++tau)
    {
        double d = 0.0;
        for (int j = 0; j < W; ++j)
        {
            const double diff = (double) x[j] - (double) x[j + tau];
            d += diff * diff;
        }
        runningSum += d;
        yin[(size_t) tau] = runningSum > 0.0 ? (float) (d * (double) tau / runningSum) : 1.0f;
    }

    // First local minimum below the threshold, scanning up from
    // minLag (the smallest plausible period wins — that is what
    // keeps octave-ups out).
    const float threshold = 0.12f;
    int tauEst = -1;
    for (int tau = minLag; tau < maxLag; ++tau)
    {
        if (yin[(size_t) tau] < threshold)
        {
            while (tau + 1 <= maxLag && yin[(size_t) tau + 1] < yin[(size_t) tau])
                ++tau;
            tauEst = tau;
            break;
        }
    }
    if (tauEst < 0)
    {
        // No dip under the threshold: accept the global minimum only
        // if it is still fairly deep, else call it unpitched.
        int best = minLag;
        for (int tau = minLag + 1; tau <= maxLag; ++tau)
            if (yin[(size_t) tau] < yin[(size_t) best])
                best = tau;
        if (yin[(size_t) best] > 0.25f)
            return 0.0f;
        tauEst = best;
    }

    // Fractional-lag refinement: maximise the (unnormalised)
    // correlation around the coarse period on a 0.05-sample grid,
    // using linearly interpolated samples, then a parabolic peak.
    // The window mean is subtracted from both factors: over a
    // non-integer number of periods the leftover DC tilts the
    // correlation peak toward lag 0 and biases the reading sharp
    // (measured +4.3 cents at 82.41 Hz before this fix).
    double meanSum = 0.0;
    for (int i = 0; i < numSamples; ++i)
        meanSum += (double) x[i];
    const double windowMean = meanSum / (double) numSamples;
    auto corrAt = [&x, W, windowMean] (double lag) -> double
    {
        const int base = (int) std::floor (lag);
        const double frac = lag - (double) base;
        double c = 0.0;
        for (int j = 0; j < W; ++j)
        {
            const double s = (double) x[j + base] * (1.0 - frac) + (double) x[j + base + 1] * frac;
            c += ((double) x[j] - windowMean) * (s - windowMean);
        }
        return c;
    };
    double bestLag = (double) tauEst, bestCorr = corrAt (bestLag);
    for (double lag = (double) tauEst - 1.0; lag <= (double) tauEst + 1.0; lag += 0.05)
    {
        if (lag < 2.0)
            continue;
        const double c = corrAt (lag);
        if (c > bestCorr)
        {
            bestCorr = c;
            bestLag = lag;
        }
    }
    {
        const double cm = corrAt (bestLag - 0.05), c0 = bestCorr, cp = corrAt (bestLag + 0.05);
        const double denom = cm - 2.0 * c0 + cp;
        if (std::abs (denom) > 1.0e-12)
        {
            const double shift = 0.5 * (cm - cp) / denom;
            if (std::abs (shift) <= 1.0)
                bestLag += shift * 0.05;
        }
    }

    // Clarity gate: the normalised correlation at the winning lag
    // must be high, or the window is noise / a dying string.
    {
        const int base = (int) std::floor (bestLag);
        const double frac = bestLag - (double) base;
        double xy = 0.0, xx = 0.0, yy = 0.0;
        for (int j = 0; j < W; ++j)
        {
            const double s = (double) x[j + base] * (1.0 - frac) + (double) x[j + base + 1] * frac;
            const double a = (double) x[j] - windowMean;
            const double b = s - windowMean;
            xy += a * b;
            xx += a * a;
            yy += b * b;
        }
        const double clarity = (xx > 0.0 && yy > 0.0) ? xy / std::sqrt (xx * yy) : 0.0;
        if (clarity < 0.75)
            return 0.0f;
    }

    return (float) (sampleRate / bestLag);
}

//==============================================================================
// Fix 21: the practice stages, applied at the very end of the chain
// (after Master, and on the power-bypass path too — the metronome is
// a practice tool, not part of the amp): the metronome click is added
// at its own fixed level, then the tuner mute, when engaged,
// silences the whole output bus.
void HaleAudioProcessor::renderPracticeStages (juce::AudioBuffer<float>& buffer, int numSamples)
{
    const bool running = metroRunningA.load (std::memory_order_relaxed);
    if (running && ! metroWasRunning)
    {
        // Fresh start: beat 1 lands on the first sample of this block.
        metroBeatIdx = 0;
        metroCountdown = 0.0;
        clickSamplesLeft = 0;
    }
    metroWasRunning = running;

    if (running)
    {
        const double samplesPerBeat = 60.0 * currentSampleRate
                                    / metroBpmA.load (std::memory_order_relaxed);
        const int beatsPerBar = metroBeatsA.load (std::memory_order_relaxed);
        const bool accentOn = metroAccentA.load (std::memory_order_relaxed);
        const float clickDecay = std::exp (-1.0f / (0.005f * (float) currentSampleRate));   // ~5 ms tau
        const int clickLength = (int) (0.060 * currentSampleRate);
        const int numCh = buffer.getNumChannels();

        for (int i = 0; i < numSamples; ++i)
        {
            metroCountdown -= 1.0;
            if (metroCountdown <= 0.0)
            {
                metroCountdown += samplesPerBeat;
                const bool accent = accentOn && metroBeatIdx == 0;
                clickFreq = accent ? 2500.0f : 1700.0f;
                clickEnv = accent ? 0.60f : 0.45f;
                clickPhase = 0.0f;
                clickSamplesLeft = clickLength;
                metroBeatA.store (metroBeatIdx, std::memory_order_relaxed);
                metroBeatCountA.fetch_add (1, std::memory_order_relaxed);
                metroBeatIdx = (metroBeatIdx + 1) % juce::jmax (1, beatsPerBar);
            }
            if (clickSamplesLeft > 0)
            {
                clickPhase += juce::MathConstants<float>::twoPi * clickFreq / (float) currentSampleRate;
                const float click = clickEnv * std::sin (clickPhase);
                clickEnv *= clickDecay;
                --clickSamplesLeft;
                for (int ch = 0; ch < numCh; ++ch)
                    buffer.getWritePointer (ch)[i] += click;
            }
        }
    }

    if (tunerActiveA.load (std::memory_order_relaxed)
        && tunerMutedA.load (std::memory_order_relaxed))
        buffer.clear();
}

//==============================================================================
// Fix 20: input calibration. The editor calls startCalibration(); the
// audio thread counts ~5 s of RAW input (pre-trim, pre-gate), tracking
// the peak and any clipping, then sets the trim so the hardest peaks
// land at kCalibTargetDb. (Fix 23: calibration no longer feeds a
// dynamics reference — that stage is gone; the trim is the point.)
// Kurisu 1.0: the calibration is PER-CHANNEL. startCalibration
// captures the active channel; finishCalibration writes THAT
// channel's slot (and the live trim only if it is still active).
// Lead's statistic is the raw peak (hardest palm mutes); Clean's is
// the 95th-percentile block peak (strummed chords — the percentile
// ignores the pick-rake spike and levels the chord body instead).
int HaleAudioProcessor::getActiveChannelIndex() const
{
    return (channelParam != nullptr && channelParam->load() > 0.5f) ? 1 : 0;
}

void HaleAudioProcessor::startCalibration()
{
    calibTargetChannel = getActiveChannelIndex();
    calibPeakLin = 0.0f;
    calibBlockCount = 0;
    calibSawClip = false;
    calibSamplesTotal = (int) (5.0 * currentSampleRate);
    calibProgress.store (0.0f, std::memory_order_relaxed);
    calibStatus.store (1, std::memory_order_relaxed);
    calibSamplesLeft.store (calibSamplesTotal, std::memory_order_release);
}

void HaleAudioProcessor::setInputTrimDb (float db)
{
    // Manual nudge: writes the ACTIVE channel's slot and counts as a
    // deliberate calibration of that channel (Kurisu 1.0).
    const float clamped = juce::jlimit (-24.0f, 24.0f, db);
    const int channel = getActiveChannelIndex();
    inputTrimDbA.store (clamped, std::memory_order_relaxed);
    trimSlotsA[channel].store (clamped, std::memory_order_relaxed);
    calibFlagsA[channel].store (true, std::memory_order_relaxed);
    calibratedA.store (true, std::memory_order_relaxed);
}

// Runs on the audio thread when the calibration window closes.
void HaleAudioProcessor::finishCalibration()
{
    calibProgress.store (0.0f, std::memory_order_relaxed);
    if (calibSawClip)
    {
        calibStatus.store (4, std::memory_order_relaxed);   // clipped — trim unchanged
        return;
    }
    if (calibPeakLin < 0.001f)   // -60 dBFS: effectively silence
    {
        calibStatus.store (3, std::memory_order_relaxed);   // no signal — trim unchanged
        return;
    }

    const int target = juce::jlimit (0, 1, calibTargetChannel);
    const float statLin = target == 1
        ? CalibrationMath::percentile (calibBlockPeaks, calibBlockCount,
                                       CalibrationMath::kCleanPercentile)
        : calibPeakLin;
    const float peakDb = juce::Decibels::gainToDecibels (statLin, -100.0f);
    const float newTrim = juce::jlimit (-24.0f, 24.0f, kCalibTargetDb - peakDb);
    trimSlotsA[target].store (newTrim, std::memory_order_relaxed);
    calibFlagsA[target].store (true, std::memory_order_relaxed);
    if (getActiveChannelIndex() == target)
    {
        inputTrimDbA.store (newTrim, std::memory_order_relaxed);
        calibratedA.store (true, std::memory_order_relaxed);
    }

    calibStatus.store (2, std::memory_order_relaxed);
}

//==============================================================================
void HaleAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;

    // Fix 38: size the audio-thread scratch ONCE, here — never in
    // processBlock. The capacity carries generous headroom over the
    // host's promised block (floor of kScratchMinCapacity = 8192).
    // The processing PASS size stays samplesPerBlock: that is the
    // size the NAM models were Reset for and the juce::dsp stages
    // were prepared with, and several of them keep internal buffers
    // sized by exactly it — so processBlock chunks an oversized
    // host block at the prepared size, never above it.
    preparedBlockSize = samplesPerBlock;
    scratchCapacity = juce::jmax (samplesPerBlock, kScratchMinCapacity);

    // The model was trained at 48 kHz. The core's Reset() is told the real
    // host rate; architectures that support arbitrary rates adapt internally,
    // others (incl. this WaveNet) run at the host rate with a slight tonal
    // shift — the same caveat the official NAM plugin has. 48 kHz sessions
    // are exact. See README.md.
    if (model != nullptr)
        model->Reset (sampleRate, samplesPerBlock);
    if (boostModel != nullptr)
        boostModel->Reset (sampleRate, samplesPerBlock);
    if (cleanModel != nullptr)
        cleanModel->Reset (sampleRate, samplesPerBlock);
    gateEnv = 0.0f;
    gateGain = 1.0f;

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, 2 };
    for (auto& band : bands)
    {
        band.prepare (spec);
        band.reset();
    }
    applyIR();   // make sure the active IR (user or built-in) is loaded at this rate
    convolution.prepare (spec);

    // Fix 20 stages ------------------------------------------------------
    reverbConv.prepare (spec);
    reverbConv.reset();
    reverbScratch.setSize (2, scratchCapacity);   // Fix 38: capacity, not the promised block

    doublerBuf.assign ((size_t) (0.09 * sampleRate) + (size_t) scratchCapacity + 64, 0.0f);
    doublerWritePos = 0;
    doublerPhase = 0.0f;

    namIn .assign ((size_t) scratchCapacity, 0.0);
    namOut.assign ((size_t) scratchCapacity, 0.0);
    boostIn .assign ((size_t) scratchCapacity, 0.0);
    boostOut.assign ((size_t) scratchCapacity, 0.0);
    fadeIn .assign ((size_t) scratchCapacity, 0.0);
    fadeOut.assign ((size_t) scratchCapacity, 0.0);

    // Kurisu 1.2 pedal stages ------------------------------------------
    boostTiltLow.prepare (spec);
    boostTiltHigh.prepare (spec);
    boostTiltLow.reset();
    boostTiltHigh.reset();
    lastBoostTone = -1.0f;   // force a coefficient update
    compEnv = 0.0f;
    compGainSmooth = 1.0f;

    chorusFx.prepare (spec);
    chorusFx.reset();

    // Delay lines: 2.6 s per channel covers the 2 s max time plus the
    // interpolation read behind the write head. (Fix 38: the slack
    // term is the scratch capacity — a ring's length never changes
    // the values read from it, only how much history it can hold,
    // and both lengths stay well above the max read-back distance.)
    const int delayLen = (int) (2.6 * sampleRate) + scratchCapacity + 64;
    delayBuf[0].assign ((size_t) delayLen, 0.0f);
    delayBuf[1].assign ((size_t) delayLen, 0.0f);
    delayWritePos = 0;

    // Reverb pre-delay line: 150 ms per channel (max setting 100 ms).
    const int predelayLen = (int) (0.15 * sampleRate) + scratchCapacity + 64;
    predelayBuf[0].assign ((size_t) predelayLen, 0.0f);
    predelayBuf[1].assign ((size_t) predelayLen, 0.0f);
    predelayWritePos = 0;
    reverbToneState[0] = reverbToneState[1] = 0.0f;
    lastReverbTone = -1.0f;
    lastReverbDecayBuilt = -1.0f;   // refreshReverbIR re-syncs on the next editor poll
    refreshReverbIR();

    // Snap to the channel the parameter asks for (no fade on (re)start).
    modelChannel = (channelParam != nullptr && channelParam->load() > 0.5f
                    && cleanModel != nullptr) ? 1 : 0;
    fadeLen = 0; fadePos = 0; fadeFromModel = nullptr;

    // A device restart cancels any calibration in flight.
    calibSamplesLeft.store (0, std::memory_order_relaxed);
    if (calibStatus.load (std::memory_order_relaxed) == 1)
        calibStatus.store (0, std::memory_order_relaxed);

    // Fix 21: practice-stage state restarts clean with the device.
    metroWasRunning = false;
    metroBeatIdx = 0;
    metroCountdown = 0.0;
    clickSamplesLeft = 0;
    tunerRing.assign ((size_t) kTunerRingSize, 0.0f);
    tunerWindowBuf.assign ((size_t) kTunerWindow, 0.0f);
    tunerWritePos = 0;
    tunerSamplesSinceAnalysis = 0;
    tunerHistoryCount = 0;

    lastLow = lastMid = lastHigh = lastRes = lastPres = -1.0f; // force filter update
    lastCentreChannel = -1;   // Fix 24: ...on the snapped channel's centres too
    updateFilters();
}

// Fix 38: the live capacities of every scratch buffer processChunk
// can touch, in a fixed order (namIn, namOut, boostIn, boostOut,
// fadeIn, fadeOut, doublerBuf, reverbScratch). The harness asserts
// these are unchanged across an oversized processBlock call — the
// observable half of the no-allocation invariant (the other half is
// that no resize path exists in the code at all any more).
std::array<size_t, 8> HaleAudioProcessor::getScratchCapacities() const
{
    return { namIn.capacity(), namOut.capacity(),
             boostIn.capacity(), boostOut.capacity(),
             fadeIn.capacity(), fadeOut.capacity(),
             doublerBuf.capacity(),
             (size_t) reverbScratch.getNumSamples() };
}

// Fix 39: the tuner scratch capacities (ring, window, YIN), in
// that order. Born at full size in the member declarations, so
// these read identically before and after prepareToPlay — the
// harness asserts exactly that across a pre-prepare processBlock.
std::array<size_t, 3> HaleAudioProcessor::getTunerBufferCapacities() const
{
    return { tunerRing.capacity(), tunerWindowBuf.capacity(), tunerYinBuf.capacity() };
}

void HaleAudioProcessor::releaseResources() {}

bool HaleAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in  = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo())
        return false;
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

//==============================================================================
// Offset EQ: each band's gain in dB is (knob - centre) * dB-per-unit,
// so at the centre settings every band is at exactly 0 dB (flat).
// Fix 24: the centre is the ACTIVE channel's own capture settings
// (kLeadCentre* / kCleanCentre*) — through Fix 23 both channels were
// centred on the lead capture, so the clean channel at its defaults
// was NOT the raw Mark V capture. The channel used here is
// modelChannel, which processBlock's channel bookkeeping updates as
// the ~10 ms model crossfade lands: the coefficients re-centre in the
// same block the fade completes, and a channel change forces a
// recompute even when no knob moved (lastCentreChannel).
static float offsetDb (float value, float centre) { return (value - centre) * 1.5f; }

void HaleAudioProcessor::updateFilters()
{
    const float low = lowParam->load(), mid = midParam->load(), high = highParam->load();
    const float res = resParam->load(), pres = presParam->load();
    const int centreChannel = modelChannel;
    if (low == lastLow && mid == lastMid && high == lastHigh && res == lastRes && pres == lastPres
        && centreChannel == lastCentreChannel)
        return;
    lastLow = low; lastMid = mid; lastHigh = high; lastRes = res; lastPres = pres;
    lastCentreChannel = centreChannel;

    const float cLow  = centreChannel == 1 ? kCleanCentreLow       : kLeadCentreLow;
    const float cMid  = centreChannel == 1 ? kCleanCentreMid       : kLeadCentreMid;
    const float cHigh = centreChannel == 1 ? kCleanCentreHigh      : kLeadCentreHigh;
    const float cRes  = centreChannel == 1 ? kCleanCentreResonance : kLeadCentreResonance;
    const float cPres = centreChannel == 1 ? kCleanCentrePresence  : kLeadCentrePresence;

    const double sr = currentSampleRate;
    *bands[0].state = *FilterCoeffs::makeLowShelf  (sr, 200.0,  0.707, juce::Decibels::decibelsToGain (offsetDb (low,  cLow)));
    *bands[1].state = *FilterCoeffs::makePeakFilter (sr, 800.0,  0.9,   juce::Decibels::decibelsToGain (offsetDb (mid,  cMid)));
    *bands[2].state = *FilterCoeffs::makeHighShelf (sr, 3200.0, 0.707, juce::Decibels::decibelsToGain (offsetDb (high, cHigh)));
    *bands[3].state = *FilterCoeffs::makeLowShelf  (sr, 120.0,  0.707, juce::Decibels::decibelsToGain (offsetDb (res,  cRes)));
    *bands[4].state = *FilterCoeffs::makeHighShelf (sr, 4500.0, 0.707, juce::Decibels::decibelsToGain (offsetDb (pres, cPres)));
}

//==============================================================================
void HaleAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();

    // Fix 21 + 39: MIDI (CC toggles and Program Changes alike only
    // post deferred message-thread work — see handleMidiBuffer).
    handleMidiBuffer (midiMessages);

    if (model == nullptr || numSamples == 0)
    {
        inputPeakLevel.store (0.0f, std::memory_order_relaxed);
        outputPeakLevel.store (0.0f, std::memory_order_relaxed);
        buffer.clear();
        return;
    }

    // Fix 38: the audio thread NEVER allocates, and the models are
    // never Reset mid-stream. Before this fix, a host block larger
    // than the size promised in prepareToPlay made processBlock
    // RESIZE all six NAM scratch vectors, grow the reverb scratch
    // and the doubler ring, and Reset all three models — on the
    // audio thread. Now the scratch is sized once in prepareToPlay
    // (capacity max(promised, 8192)) and an oversized block is
    // processed in passes of preparedBlockSize — the size the
    // models were Reset for and the juce::dsp stages were prepared
    // with (several keep internal buffers sized by exactly it, so a
    // bigger pass would overrun them, not just the vectors). Every
    // stage's state simply continues across passes, so a chunked
    // block is sample-identical to the same audio arriving as
    // several well-behaved blocks. The pass is additionally capped
    // by the scratch size itself, so a pass can never exceed the
    // scratch even if processBlock were called before prepareToPlay
    // (the scratch is born at kScratchMinCapacity).
    int passSize = (int) namIn.size();
    if (preparedBlockSize > 0)
        passSize = juce::jmin (passSize, preparedBlockSize);
    passSize = juce::jmax (1, passSize);

    if (numSamples <= passSize)
    {
        processChunk (buffer, numSamples);
        return;
    }

    int offset = 0;
    while (offset < numSamples)
    {
        const int chunk = juce::jmin (passSize, numSamples - offset);
        juce::AudioBuffer<float> pass (buffer.getArrayOfWritePointers(),
                                       buffer.getNumChannels(), offset, chunk);
        processChunk (pass, chunk);
        offset += chunk;
    }
}

// One processing pass of at most preparedBlockSize samples: the
// whole per-sample chain, exactly as processBlock ran it before
// Fix 38 split the two functions.
void HaleAudioProcessor::processChunk (juce::AudioBuffer<float>& buffer, int numSamples)
{
    const int numOutCh = buffer.getNumChannels();

    // Fix 20 channel bookkeeping: the knob-set swap is deferred to the
    // message thread (AsyncUpdater); the model crossfade happens below.
    const int paramChannel = channelParam->load() > 0.5f ? 1 : 0;
    if (paramChannel != knobChannel && ! channelSwapPending.load (std::memory_order_relaxed))
    {
        channelSwapPending.store (true, std::memory_order_relaxed);
        triggerAsyncUpdate();
    }
    const int wantChannel = (paramChannel == 1 && cleanModel != nullptr) ? 1 : 0;

    // --- Gain: drive into the model. 6.2 (the captured Pre-Gain) = unity;
    //     +/-3 dB per knob unit away from it. The gain PARAM is always
    //     the active channel's (per-channel knob memory), so this is
    //     correct for whichever channel is sounding.
    const float driveDb = (gainParam->load() - kDefaultGain) * 3.0f;
    const double drive = juce::Decibels::decibelsToGain (driveDb);

    // Mono input selection: a guitar is usually on ONE interface input
    // (Chris's is input 2 of his MOTU M4 = buffer channel 1). Reading only
    // channel 0 processed silence for him. Scan ALL input channels the host
    // gives us and use the loudest one for this block as the mono source —
    // so the guitar is found on any input of any interface, not just 1 or 2.
    const float* inCh = buffer.getReadPointer (0);
    bool blockClip = false;   // Fix 20: any input sample at/above -0.3 dBFS
    {
        float bestPeak = 0.0f;
        for (int i = 0; i < numSamples; ++i)
        {
            const float a = std::abs (inCh[i]);
            bestPeak = std::max (bestPeak, a);
            blockClip = blockClip || a >= 0.9663f;
        }
        for (int ch = 1; ch < buffer.getNumChannels(); ++ch)
        {
            const float* cand = buffer.getReadPointer (ch);
            float peak = 0.0f;
            bool clip = false;
            for (int i = 0; i < numSamples; ++i)
            {
                const float a = std::abs (cand[i]);
                peak = std::max (peak, a);
                clip = clip || a >= 0.9663f;
            }
            blockClip = blockClip || clip;
            if (peak > bestPeak)
            {
                bestPeak = peak;
                inCh = cand;
            }
        }
        inputPeakLevel.store (bestPeak, std::memory_order_relaxed);   // Fix 13 metering (raw input)

        // Fix 21: the meter strip's peak-hold — the exact running
        // maximum of the RAW input peak (same pre-trim, pre-gate
        // tap), so a transient between two editor polls still counts.
        float held = meterPeakHoldA.load (std::memory_order_relaxed);
        if (bestPeak > held)
            meterPeakHoldA.store (bestPeak, std::memory_order_relaxed);
    }
    for (int i = 0; i < numSamples; ++i)
        namIn[(size_t) i] = (double) inCh[i];

    // --- Fix 21 tuner: buffer the RAW input and, while the tuner
    //     overlay is open, analyse roughly every 1024 samples.
    feedTuner (inCh, numSamples);
    if (tunerActiveA.load (std::memory_order_relaxed)
        && tunerSamplesSinceAnalysis >= 1024)
    {
        tunerSamplesSinceAnalysis = 0;
        analyseTuner();
    }

    // --- Fix 20 calibration: watch the RAW input (pre-trim, pre-gate)
    //     for the ~5 s window. Peak/clip bookkeeping is per-block, which
    //     is exact for peaks; the window length is counted in samples.
    //     Runs before the power branch: the input level is the input
    //     level whether the amp is on or not.
    {
        int left = calibSamplesLeft.load (std::memory_order_relaxed);
        if (left > 0)
        {
            const float blockPeak = inputPeakLevel.load (std::memory_order_relaxed);
            calibPeakLin = std::max (calibPeakLin, blockPeak);
            // Kurisu 1.0: keep every block peak for the Clean
            // channel's percentile statistic (Lead uses the max).
            if (calibBlockCount < kCalibHistMax)
                calibBlockPeaks[calibBlockCount++] = blockPeak;
            calibSawClip = calibSawClip || blockClip;
            left -= numSamples;
            calibSamplesLeft.store (juce::jmax (0, left), std::memory_order_relaxed);
            calibProgress.store (calibSamplesTotal > 0
                                     ? 1.0f - (float) juce::jmax (0, left) / (float) calibSamplesTotal
                                     : 1.0f,
                                 std::memory_order_relaxed);
            if (left <= 0)
                finishCalibration();
        }
    }

    // --- Power rocker off = bypass: dry source straight to every output
    //     (namIn already holds a private copy, so in-place writes are safe).
    if (powerParam->load() < 0.5f)
    {
        for (int ch = 0; ch < numOutCh; ++ch)
        {
            float* outCh = buffer.getWritePointer (ch);
            for (int i = 0; i < numSamples; ++i)
                outCh[i] = (float) namIn[(size_t) i];
        }
        // Fix 21: the practice stages ride the bypass path too (the
        // metronome is not part of the amp; the tuner mute still
        // silences the bus while tuning).
        renderPracticeStages (buffer, numSamples);
        float bypassPeak = 0.0f;
        for (int ch = 0; ch < numOutCh; ++ch)
        {
            const float* d = buffer.getReadPointer (ch);
            for (int i = 0; i < numSamples; ++i)
                bypassPeak = std::max (bypassPeak, std::abs (d[i]));
        }
        outputPeakLevel.store (bypassPeak, std::memory_order_relaxed);
        return;
    }

    // --- Fix 20 input trim: the calibrated (or hand-set) trim sits at
    //     the very head of the chain, before the gate, so gate
    //     thresholds and the model both see the level the captures
    //     expect. (The power-bypass path above stays the RAW input —
    //     bypass means bypass.)
    {
        const float trimDb = inputTrimDbA.load (std::memory_order_relaxed);
        if (trimDb != 0.0f)
        {
            const double trim = juce::Decibels::decibelsToGain ((double) trimDb);
            for (int i = 0; i < numSamples; ++i)
                namIn[(size_t) i] *= trim;
        }
    }

    // --- Noise gate (input side, before everything): peak-envelope follower
    //     with a 30 ms envelope hold, a ~0.5 ms open and a ~10 ms close, so
    //     palm-mute chugs don't chatter (Fix 6 timings, unchanged since).
    //     Fix 18 sweep: the knob percentage maps to a -80..-45 dB threshold
    //     (was -75..-20, whose top half ate note tails), and the knob at
    //     exactly 0 % is a TRUE BYPASS — gate fully open regardless of the
    //     GATE toggle, so feedback swells that start below any threshold
    //     can still grow. The toggle remains the master on/off.
    const float gatePct = gateParam->load();
    if (gateOnParam->load() > 0.5f && gatePct > 0.0f)
    {
        const float thrDb = -80.0f + gatePct * 0.35f;
        const float thr = juce::Decibels::decibelsToGain (thrDb);
        const float envDecay = std::exp (-1.0f / (0.030f * (float) currentSampleRate)); // 30 ms envelope hold (was 150 — the squeal window)
        const float kAttack  = 1.0f - std::exp (-1.0f / (0.0005f * (float) currentSampleRate)); // ~0.5 ms open
        const float kRelease = 1.0f - std::exp (-1.0f / (0.010f * (float) currentSampleRate));  // ~10 ms close (was 60)
        for (int i = 0; i < numSamples; ++i)
        {
            const float x = (float) namIn[(size_t) i];
            const float ax = std::abs (x);
            gateEnv = std::max (ax, gateEnv * envDecay);
            const float target = gateEnv >= thr ? 1.0f : 0.0f;
            gateGain += (target - gateGain) * (target > gateGain ? kAttack : kRelease);
            namIn[(size_t) i] = (double) (x * gateGain);
        }
    }
    else
    {
        // Toggle off OR knob at 0 % (Fix 18 true bypass): gate fully open.
        gateGain = 1.0f;   // no pop when re-enabled mid-note
        gateEnv = 0.0f;
    }

    // --- Boost pedal (Kurisu 1.2): the OD808 NAM capture in front of
    //     the amp, now with Drive (input gain into the capture), Tone
    //     (tilt EQ after it) and Level (output gain). Through Fix 26
    //     the output side was the fixed kBoostMakeupDb (+9 dB); the
    //     Level knob REPLACES it, and its default is exactly +9 dB —
    //     with Drive 0 dB and Tone centred (tilt bypassed) the pedal
    //     is bit-identical to the fixed path.
    if (boostOnParam->load() > 0.5f && boostModel != nullptr)
    {
        std::copy (namIn.begin(), namIn.begin() + numSamples, boostIn.begin());

        const float driveDb = boostDriveParam->load();
        if (driveDb != 0.0f)
        {
            const double g = juce::Decibels::decibelsToGain ((double) driveDb);
            for (int i = 0; i < numSamples; ++i)
                boostIn[(size_t) i] *= g;
        }

        double* bIn = boostIn.data();
        double* bOut = boostOut.data();
        boostModel->process (&bIn, &bOut, numSamples);

        const float tone = boostToneParam->load();
        if (tone != kDefaultBoostTone)
        {
            if (tone != lastBoostTone)
            {
                lastBoostTone = tone;
                const double tilt = (double) (tone - kDefaultBoostTone);   // -5..+5
                *boostTiltLow.coefficients  = *juce::dsp::IIR::Coefficients<double>::makeLowShelf (
                    currentSampleRate, 250.0, 0.7, juce::Decibels::decibelsToGain (-tilt * 1.0));
                *boostTiltHigh.coefficients = *juce::dsp::IIR::Coefficients<double>::makeHighShelf (
                    currentSampleRate, 2500.0, 0.7, juce::Decibels::decibelsToGain (tilt * 1.0));
            }
            for (int i = 0; i < numSamples; ++i)
                boostOut[(size_t) i] = boostTiltHigh.processSample (
                    boostTiltLow.processSample (boostOut[(size_t) i]));
        }

        const double level = juce::Decibels::decibelsToGain ((double) boostLevelParam->load());
        for (int i = 0; i < numSamples; ++i)
            namIn[(size_t) i] = boostOut[(size_t) i] * level;
    }

    // --- Comp pedal (Kurisu 1.2): feedforward compressor after the
    //     boost, before the amp drive. The detector is the gate's
    //     follower shape — a one-pole follower on |x| — with the
    //     pedal's own attack/release times; the gain computer is a
    //     static hard-knee threshold + ratio curve and the computed
    //     gain is itself smoothed with the same times. At
    //     ratio 1:1 the gain is exactly 1.0 at every sample, so the
    //     pedal nulls bit-exactly (verified in the harness).
    if (compOnParam->load() > 0.5f)
    {
        const float thrDb = compThrParam->load();
        const float ratio = juce::jmax (1.0f, compRatioParam->load());
        const float makeup = (float) juce::Decibels::decibelsToGain ((double) compMakeupParam->load());
        const float attCoeff  = 1.0f - std::exp (-1.0f / (juce::jmax (0.1f, compAttackParam->load()) * 0.001f
                                                  * (float) currentSampleRate));
        const float relCoeff  = 1.0f - std::exp (-1.0f / (juce::jmax (10.0f, compReleaseParam->load()) * 0.001f
                                                  * (float) currentSampleRate));
        for (int i = 0; i < numSamples; ++i)
        {
            const float x = (float) namIn[(size_t) i];
            const float ax = std::abs (x);
            compEnv += (ax - compEnv) * (ax > compEnv ? attCoeff : relCoeff);
            const float envDb = juce::Decibels::gainToDecibels ((double) juce::jmax (compEnv, 1.0e-6f));
            float target = 1.0f;
            if (envDb > thrDb && ratio > 1.0f)
                target = (float) juce::Decibels::decibelsToGain (
                    (double) ((thrDb + (envDb - thrDb) / ratio) - envDb));
            compGainSmooth += (target - compGainSmooth) * (target < compGainSmooth ? attCoeff : relCoeff);
            namIn[(size_t) i] = (double) (x * compGainSmooth * makeup);
        }
    }

    // --- Drive into the amp model
    for (int i = 0; i < numSamples; ++i)
        namIn[(size_t) i] *= drive;

    // --- NAM model (mono). NAM_SAMPLE is double in this core build.
    //     Fix 20 channel switch: a ~10 ms crossfade between the
    //     outgoing and incoming models; in steady state only the
    //     active model processes. The clean model carries its
    //     level-match trim (kCleanTrimDb) so switching channels does
    //     not jump in volume.
    {
        const float cleanTrim = juce::Decibels::decibelsToGain (kCleanTrimDb);

        if (wantChannel != modelChannel && fadeLen == 0)
        {
            fadeFromModel = modelChannel == 1 ? cleanModel.get() : model.get();
            fadeFromTrim = modelChannel == 1 ? cleanTrim : 1.0f;
            fadeTarget = wantChannel;
            fadePos = 0;
            fadeLen = juce::jmax (1, (int) (0.010 * currentSampleRate));
        }

        // While a fade runs, the incoming model is the fade TARGET —
        // even if the switch flipped again mid-fade (the flip back
        // gets its own fade once this one lands).
        const int activeChannel = fadeLen > 0 ? fadeTarget : modelChannel;
        nam::DSP* activeModel = activeChannel == 1 ? cleanModel.get() : model.get();
        const float activeTrim = activeChannel == 1 ? cleanTrim : 1.0f;

        double* inPtr = namIn.data();
        double* outPtr = namOut.data();
        activeModel->process (&inPtr, &outPtr, numSamples);
        if (activeTrim != 1.0f)
            for (int i = 0; i < numSamples; ++i)
                namOut[(size_t) i] *= (double) activeTrim;

        if (fadeLen > 0 && fadeFromModel != nullptr)
        {
            std::copy (namIn.begin(), namIn.begin() + numSamples, fadeIn.begin());
            double* fIn = fadeIn.data();
            double* fOut = fadeOut.data();
            fadeFromModel->process (&fIn, &fOut, numSamples);
            for (int i = 0; i < numSamples; ++i)
            {
                const double g = (double) (fadePos + 1) / (double) fadeLen;   // 0 -> 1 across the fade
                namOut[(size_t) i] = namOut[(size_t) i] * g
                                   + fadeOut[(size_t) i] * (double) fadeFromTrim * (1.0 - g);
                if (++fadePos >= fadeLen)
                {
                    fadeLen = 0;
                    fadePos = 0;
                    modelChannel = fadeTarget;   // complete to the fade's
                    break;                       // target, even if the switch
                }                                // flipped again mid-fade
            }
            // If the block ended mid-fade, modelChannel catches up
            // when the fade completes in a later block.
        }
        else
        {
            modelChannel = activeChannel;
        }
    }

    for (int ch = 0; ch < numOutCh; ++ch)
    {
        float* outCh = buffer.getWritePointer (ch);
        for (int i = 0; i < numSamples; ++i)
            outCh[i] = (float) namOut[(size_t) i];
    }

    // --- Offset EQ + Presence/Resonance
    updateFilters();
    juce::dsp::AudioBlock<float> block (buffer);
    juce::dsp::ProcessContextReplacing<float> ctx (block);
    for (auto& band : bands)
        band.process (ctx);

    // --- IR (bypassable)
    if (irOnParam->load() > 0.5f)
        convolution.process (ctx);

    // --- Fix 20 doubler: the chain becomes stereo here. Left stays
    //     dry (zero added latency); right is the same signal delayed
    //     by the Doubler Time, with a fixed whisper of modulation
    //     (+/-0.25 ms at 0.13 Hz) so held chords don't feel frozen.
    //     Effective only in Stereo mode — in Mono it never runs,
    //     whatever a preset stored (see DESIGN.md).
    if (stereoModeA.load (std::memory_order_relaxed)
        && doubOnParam->load() > 0.5f && numOutCh >= 2)
    {
        float* left = buffer.getWritePointer (0);
        float* right = buffer.getWritePointer (1);
        const int sz = (int) doublerBuf.size();
        const float baseDelay = doubTimeParam->load() * 0.001f * (float) currentSampleRate;
        const float modDepth = 0.25f * 0.001f * (float) currentSampleRate;
        const float lfoInc = juce::MathConstants<float>::twoPi * 0.13f / (float) currentSampleRate;
        for (int i = 0; i < numSamples; ++i)
        {
            doublerBuf[(size_t) doublerWritePos] = left[i];
            doublerPhase += lfoInc;
            if (doublerPhase > juce::MathConstants<float>::twoPi)
                doublerPhase -= juce::MathConstants<float>::twoPi;
            float rp = (float) doublerWritePos - (baseDelay + modDepth * std::sin (doublerPhase));
            while (rp < 0.0f)
                rp += (float) sz;
            const int i0 = (int) rp;
            const float frac = rp - (float) i0;
            const int i1 = (i0 + 1) % sz;
            right[i] = doublerBuf[(size_t) i0] * (1.0f - frac) + doublerBuf[(size_t) i1] * frac;
            doublerWritePos = (doublerWritePos + 1) % sz;
        }
    }

    // --- Chorus pedal (Kurisu 1.2): JUCE dsp::Chorus, post-cab. At
    //     Mix 0 the stage is skipped entirely, so an on-but-zero-mix
    //     chorus is bit-exact dry (harness-checked).
    if (chorusOnParam->load() > 0.5f && chorusMixParam->load() > 0.0f)
    {
        chorusFx.setRate (chorusRateParam->load());
        chorusFx.setDepth (chorusDepthParam->load());
        chorusFx.setMix (chorusMixParam->load());
        chorusFx.setCentreDelay (7.0f);
        chorusFx.setFeedback (0.0f);
        juce::dsp::AudioBlock<float> chorusBlock (buffer);
        juce::dsp::ProcessContextReplacing<float> chorusCtx (chorusBlock);
        chorusFx.process (chorusCtx);
    }

    // --- Delay pedal (Kurisu 1.2): stereo feedback delay. Time comes
    //     from the Time knob, or — with SYNC on — from the host tempo
    //     (AudioPlayHead) in the chosen musical division; with no
    //     host tempo (the standalone) it falls back to the metronome
    //     BPM. The dry path is never scaled: out = dry + mix * wet,
    //     so Mix 0 is bit-exact.
    {
        float effMs = delayTimeParam->load();
        bool usingHost = false;
        if (delaySyncParam->load() > 0.5f)
        {
            double bpm = 0.0;
            if (auto* playHead = getPlayHead())
            {
                if (auto pos = playHead->getPosition())
                    if (auto b = pos->getBpm(); b.hasValue() && *b > 0.0)
                        bpm = *b;
            }
            if (bpm > 0.0)
            {
                hostBpmA.store (bpm, std::memory_order_relaxed);
                usingHost = true;
            }
            else
            {
                bpm = metroBpmA.load (std::memory_order_relaxed);
            }
            static constexpr double kDivBeats[5] = { 1.0, 0.5, 0.75, 0.25, 2.0 };   // 1/4, 1/8, 1/8., 1/16, 1/2
            const int divIdx = delayDivParam != nullptr ? delayDivParam->getIndex() : 0;
            effMs = (float) juce::jlimit (1.0, 2000.0, 60000.0 / bpm * kDivBeats[juce::jlimit (0, 4, divIdx)]);
        }
        effectiveDelayMsA.store (effMs, std::memory_order_relaxed);
        delaySyncHostA.store (usingHost, std::memory_order_relaxed);

        if (! delayBuf[0].empty())
        {
            // The lines keep running while the pedal is off (only the
            // wet add is gated), so re-enabling never bursts out stale
            // audio. Off, the output samples are not touched at all.
            const bool delayOn = delayOnParam->load() > 0.5f;
            const float fb = delayFbParam->load();
            const float mix = delayMixParam->load();
            const float delaySamples = effMs * 0.001f * (float) currentSampleRate;
            const int len = (int) delayBuf[0].size();
            for (int chIdx = 0; chIdx < numOutCh; ++chIdx)
            {
                float* d = buffer.getWritePointer (chIdx);
                auto& line = delayBuf[juce::jmin (chIdx, 1)];
                int wp = delayWritePos;
                for (int i = 0; i < numSamples; ++i)
                {
                    float rp = (float) wp - delaySamples;
                    while (rp < 0.0f)
                        rp += (float) len;
                    const int i0 = (int) rp;
                    const float frac = rp - (float) i0;
                    const int i1 = (i0 + 1) % len;
                    const float wetS = line[(size_t) i0] * (1.0f - frac) + line[(size_t) i1] * frac;
                    const float in = d[i];
                    line[(size_t) wp] = in + fb * wetS;
                    if (delayOn)
                        d[i] = in + mix * wetS;
                    wp = (wp + 1) % len;
                }
            }
            delayWritePos = (delayWritePos + numSamples) % len;
        }
    }

    // --- Fix 20 reverb: convolution with Chris's own stereo IR, wet
    //     path in parallel AFTER the doubler, dry stays unity. 100 %
    //     on the knob = kReverbMaxWet (wet RMS ~= dry RMS, harness-set).
    //     Kurisu 1.2 pedal extras: Pre-delay delays the WET feed,
    //     Tone is a one-pole lowpass on the wet return (bypassed at
    //     10 = fully open), Decay shortens the IR itself
    //     (refreshReverbIR). All three default to inert.
    if (reverbOnParam->load() > 0.5f && reverbParam->load() > 0.0f)
    {
        reverbScratch.copyFrom (0, 0, buffer, 0, 0, numSamples);
        if (numOutCh > 1)
            reverbScratch.copyFrom (1, 0, buffer, 1, 0, numSamples);
        else
            reverbScratch.copyFrom (1, 0, buffer, 0, 0, numSamples);

        const float predelayMs = reverbPredelayParam->load();
        if (predelayMs > 0.0f && ! predelayBuf[0].empty())
        {
            const float pdSamples = predelayMs * 0.001f * (float) currentSampleRate;
            const int pdLen = (int) predelayBuf[0].size();
            for (int chIdx = 0; chIdx < 2; ++chIdx)
            {
                float* d = reverbScratch.getWritePointer (chIdx);
                auto& line = predelayBuf[chIdx];
                int wp = predelayWritePos;
                for (int i = 0; i < numSamples; ++i)
                {
                    const float in = d[i];
                    float rp = (float) wp - pdSamples;
                    while (rp < 0.0f)
                        rp += (float) pdLen;
                    const int i0 = (int) rp;
                    const float frac = rp - (float) i0;
                    const int i1 = (i0 + 1) % pdLen;
                    d[i] = line[(size_t) i0] * (1.0f - frac) + line[(size_t) i1] * frac;
                    line[(size_t) wp] = in;
                    wp = (wp + 1) % pdLen;
                }
            }
            predelayWritePos = (predelayWritePos + numSamples) % pdLen;
        }

        // Fix 38: the scratch is CAPACITY-sized now (prepareToPlay),
        // so the convolution must be handed only this pass's samples
        // — it was prepared for the prepared block size, and a
        // whole-buffer block would overrun it. (Before the capacity
        // change the buffer WAS the block, so the whole-buffer form
        // was correct; the invariant is now explicit.)
        juce::dsp::AudioBlock<float> wetBlock =
            juce::dsp::AudioBlock<float> (reverbScratch).getSubBlock (0, (size_t) numSamples);
        juce::dsp::ProcessContextReplacing<float> wetCtx (wetBlock);
        reverbConv.process (wetCtx);

        const float tone = reverbToneParam->load();
        if (tone < kDefaultReverbTone)
        {
            if (tone != lastReverbTone)
            {
                lastReverbTone = tone;
                const double cutoff = 800.0 * std::pow (18000.0 / 800.0, (double) tone / 10.0);
                reverbToneCoeff = (float) (1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi
                                                           * cutoff / currentSampleRate));
            }
            for (int chIdx = 0; chIdx < 2; ++chIdx)
            {
                float* d = reverbScratch.getWritePointer (chIdx);
                float s = reverbToneState[chIdx];
                for (int i = 0; i < numSamples; ++i)
                {
                    s += reverbToneCoeff * (d[i] - s);
                    d[i] = s;
                }
                reverbToneState[chIdx] = s;
            }
        }

        const float wet = kReverbMaxWet * reverbParam->load() * 0.01f;
        buffer.addFrom (0, 0, reverbScratch, 0, 0, numSamples, wet);
        if (numOutCh > 1)
            buffer.addFrom (1, 0, reverbScratch, 1, 0, numSamples, wet);
    }

    // --- Fix 20 Mono mode: collapse to a true mono output (L == R) —
    //     the reverb's stereo tail sums here with level compensation,
    //     and no doubler comb filtering can survive into a mono mix.
    if (! stereoModeA.load (std::memory_order_relaxed) && numOutCh >= 2)
    {
        float* left = buffer.getWritePointer (0);
        float* right = buffer.getWritePointer (1);
        for (int i = 0; i < numSamples; ++i)
        {
            const float mono = 0.5f * (left[i] + right[i]);
            left[i] = mono;
            right[i] = mono;
        }
    }

    // --- Master: 0-10 knob, normalised so 5 is the reference (unity after
    //     the fixed output trim). Squared taper: 0 = silence, 5 = 1.0x,
    //     10 = 4x (+12 dB) for quiet sources. The trim (kOutputTrimDb) is
    //     what stops the hot IR stage clipping at the default.
    const float m = masterParam->load();
    const float masterGain = (m / kDefaultMaster) * (m / kDefaultMaster)
                           * juce::Decibels::decibelsToGain (kOutputTrimDb);
    buffer.applyGain (masterGain);

    // Fix 21: metronome click (post-Master, own level) + tuner mute.
    renderPracticeStages (buffer, numSamples);

    // Fix 13 metering: final output peak.
    float outPeak = 0.0f;
    for (int ch = 0; ch < numOutCh; ++ch)
    {
        const float* d = buffer.getReadPointer (ch);
        for (int i = 0; i < numSamples; ++i)
            outPeak = std::max (outPeak, std::abs (d[i]));
    }
    outputPeakLevel.store (outPeak, std::memory_order_relaxed);
}

//==============================================================================
void HaleAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("currentPreset", presetManager.getCurrentPresetName(), nullptr);
    state.setProperty ("irFile", userIRFile.getFullPathName(), nullptr);
    // Fix 20: per-channel knob sets + the global rig settings.
    writeChannelProps (state);
    state.setProperty ("globalInputTrimDb", (double) inputTrimDbA.load (std::memory_order_relaxed), nullptr);
    state.setProperty ("globalCalibrated", calibratedA.load (std::memory_order_relaxed), nullptr);
    // Kurisu 1.0: the per-channel calibration slots (the two legacy
    // properties above stay as the active channel's mirror, so a
    // HALE-era reader still sees a sane single trim).
    state.setProperty ("globalInputTrimLeadDb",  (double) trimSlotsA[0].load (std::memory_order_relaxed), nullptr);
    state.setProperty ("globalInputTrimCleanDb", (double) trimSlotsA[1].load (std::memory_order_relaxed), nullptr);
    state.setProperty ("globalCalibratedLead",  calibFlagsA[0].load (std::memory_order_relaxed), nullptr);
    state.setProperty ("globalCalibratedClean", calibFlagsA[1].load (std::memory_order_relaxed), nullptr);
    state.setProperty ("globalStereoMode", stereoModeA.load (std::memory_order_relaxed), nullptr);
    // Kurisu 1.2: language + IR folder globals.
    state.setProperty ("globalLanguageJP", languageJpA.load (std::memory_order_relaxed), nullptr);
    // Kurisu 1.4: the faceplate skin rides the same property bag.
    state.setProperty ("globalSkin", skinA.load (std::memory_order_relaxed), nullptr);
    state.setProperty ("irFolderPath", irFolder.getFullPathName(), nullptr);
    state.setProperty ("irSelectedRelPath", irSelectedRelPath, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void HaleAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        auto tree = juce::ValueTree::fromXml (*xml);
        if (tree.isValid() && tree.hasType (apvts.state.getType()))
        {
            apvts.replaceState (tree);
            presetManager.setCurrentPresetName (
                tree.getProperty ("currentPreset", "Factory Default").toString());
            // Restore the custom IR choice; applyIR falls back to the
            // built-in IR if the file has moved or been deleted.
            userIRFile = juce::File (tree.getProperty ("irFile", "").toString());
            applyIR();
            // Fix 20: channel sets + globals (absent in pre-Fix-20
            // state: restoreChannelSets then takes its old-file path).
            restoreChannelSets (tree);
            // Kurisu 1.0: per-channel calibration slots. State saved
            // by Kurisu carries all four properties; HALE-era state
            // carries only the single global trim + flag, which seed
            // BOTH slots (the trim Chris calibrated under HALE stays
            // in force on both channels until he calibrates Clean),
            // with the Lead flag inheriting the old calibrated flag
            // and Clean starting uncalibrated.
            if (tree.hasProperty ("globalInputTrimLeadDb"))
            {
                trimSlotsA[0].store (juce::jlimit (-24.0f, 24.0f,
                                     (float) (double) tree.getProperty ("globalInputTrimLeadDb", 0.0)),
                                     std::memory_order_relaxed);
                trimSlotsA[1].store (juce::jlimit (-24.0f, 24.0f,
                                     (float) (double) tree.getProperty ("globalInputTrimCleanDb", 0.0)),
                                     std::memory_order_relaxed);
                calibFlagsA[0].store ((bool) tree.getProperty ("globalCalibratedLead", false),
                                      std::memory_order_relaxed);
                calibFlagsA[1].store ((bool) tree.getProperty ("globalCalibratedClean", false),
                                      std::memory_order_relaxed);
            }
            else
            {
                const float legacyTrim = juce::jlimit (-24.0f, 24.0f,
                                         (float) (double) tree.getProperty ("globalInputTrimDb", 0.0));
                trimSlotsA[0].store (legacyTrim, std::memory_order_relaxed);
                trimSlotsA[1].store (legacyTrim, std::memory_order_relaxed);
                calibFlagsA[0].store ((bool) tree.getProperty ("globalCalibrated", false),
                                      std::memory_order_relaxed);
                calibFlagsA[1].store (false, std::memory_order_relaxed);
            }
            // The live trim + flag mirror the ACTIVE channel's slot.
            {
                const int active = getActiveChannelIndex();
                inputTrimDbA.store (trimSlotsA[active].load (std::memory_order_relaxed),
                                    std::memory_order_relaxed);
                calibratedA.store (calibFlagsA[active].load (std::memory_order_relaxed),
                                   std::memory_order_relaxed);
            }
            stereoModeA.store ((bool) tree.getProperty ("globalStereoMode", false),   // Fix 20.1: Mono default
                               std::memory_order_relaxed);
            // Kurisu 1.2: language + IR folder globals (absent in
            // older state: English + the single-file irFile path
            // restored above stays in force).
            languageJpA.store ((bool) tree.getProperty ("globalLanguageJP", false),
                               std::memory_order_relaxed);
            // Kurisu 1.4: skin (absent in pre-1.4 state -> Blackout,
            // the default; clamped so a corrupt value can never
            // index past the plate array).
            skinA.store (juce::jlimit (0, kNumSkins - 1,
                                       (int) tree.getProperty ("globalSkin", kSkinBlackout)),
                         std::memory_order_relaxed);
            irFolder = juce::File (tree.getProperty ("irFolderPath", "").toString());
            irSelectedRelPath = tree.getProperty ("irSelectedRelPath", "").toString();
            // Fix 39: only a TOP-LEVEL selection engages the folder
            // mechanism on restore. A legacy (1.2-era) state can
            // carry a nested irSelectedRelPath; applyIRFolderSelection
            // would reject it (Fix 27) and clear the user IR that the
            // irFile property restored just above — the restored
            // file wins, the nested selection simply stays dormant.
            if (irFolder.isDirectory() && irSelectedRelPath.isNotEmpty()
                && isTopLevelIRPath (irSelectedRelPath)
                && irFolder.getChildFile (irSelectedRelPath).existsAsFile())
                applyIRFolderSelection();
        }
    }
}

//==============================================================================
// Kurisu 1.0: first-run migration of the HALE STANDALONE's saved
// state. The JUCE standalone wrapper persists the plugin state
// (filterState: parameters + IR choice + trims + mode) in a
// PropertiesFile named after the plugin — HALE.settings under HALE's
// folder, Kurisu.settings under Kurisu's — so a renamed standalone
// would otherwise start from defaults. The preset folders migrate
// separately (PresetManager); DAWs are untouched by this (the host
// owns plugin state there, and this only runs in the standalone).
void HaleAudioProcessor::migrateLegacyStandaloneState()
{
    if (wrapperType != wrapperType_Standalone)
        return;

    // The exact options the JUCE standalone app builds its settings
    // file with (juce_audio_plugin_client_Standalone.cpp).
    auto settingsFileFor = [] (const juce::String& appName)
    {
        juce::PropertiesFile::Options options;
        options.applicationName     = appName;
        options.filenameSuffix      = ".settings";
        options.osxLibrarySubFolder = "Application Support";
       #if JUCE_LINUX || JUCE_BSD
        options.folderName          = "~/.config";
       #else
        options.folderName          = "";
       #endif
        return options.getDefaultFile();
    };

    const auto newFile = settingsFileFor ("Kurisu");
    const auto oldFile = settingsFileFor ("HALE");
    if (newFile.existsAsFile() || ! oldFile.existsAsFile())
        return;

    // COPY-ONLY: HALE's file is never modified or deleted.
    newFile.getParentDirectory().createDirectory();
    if (! oldFile.copyFileTo (newFile))
        return;

    // The app's own PropertiesFile object was created before this
    // copy and cached an empty value set, so the wrapper will not
    // restore anything this run — apply the copied state directly.
    // On later runs the wrapper finds Kurisu.settings itself.
    juce::PropertiesFile props (newFile, juce::PropertiesFile::Options{});
    juce::MemoryBlock data;
    if (data.fromBase64Encoding (props.getValue ("filterState")) && data.getSize() > 0)
        setStateInformation (data.getData(), (int) data.getSize());
}

//==============================================================================
juce::AudioProcessorEditor* HaleAudioProcessor::createEditor()
{
    return new HaleAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new HaleAudioProcessor();
}
