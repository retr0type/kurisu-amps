#pragma once

#include <JuceHeader.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <memory>
#include <vector>

#include "PresetManager.h"

namespace nam { class DSP; }

//==============================================================================
/** Fix 26: display-side smoothing for the tuner overlay.

    The processor publishes the raw YIN reading (note + cents) at the
    analysis cadence (~47 Hz) and the overlay polls it at 30 Hz;
    painting that raw value made the needle twitch a few cents between
    frames and blink to "no pitch" on any single dropped analysis
    (Chris's report, 2026-12-19: "very skippy, not very smooth").
    This filter sits between the published reading and the paint —
    the DETECTION is untouched — and calms the whole display at once,
    because the needle, the numeric readout and the band colour all
    consume its output:

      - one-pole smoothing in the continuous note domain
        (note + cents/100) with a 90 ms time constant: steady-string
        jitter settles, a deliberate peg turn is still followed
        promptly (a semitone step settles within ~5 cents in
        ~3 time constants, ~270 ms);
      - note-name hysteresis: the displayed note only changes once
        the smoothed pitch sits at least 3 cents inside the new
        note's territory, so it can't flicker between adjacent notes
        on a wobbling string;
      - dropout hold: a lost reading is held for 250 ms before the
        display dims to no-signal, so a decaying string doesn't blink.

    Pure std arithmetic (no JUCE) so the verification harness can
    drive it directly with synthetic poll sequences.
*/
struct TunerDisplayFilter
{
    static constexpr double kTauSeconds      = 0.090;  // one-pole time constant
    static constexpr double kHoldSeconds     = 0.250;  // dropout hold
    static constexpr double kNoteMarginSemis = 0.03;   // 3 cents past the boundary

    void reset()
    {
        hasReading = false;
        smoothedNote = 0.0;
        displayedNote = -1;
        dropoutSeconds = 0.0;
    }

    /** Feed one overlay poll. rawNote < 0 means "no pitch right now"
        (the processor's convention); rawCents is then ignored.
        dtSeconds is the time since the previous poll. */
    void update (int rawNote, float rawCents, double dtSeconds)
    {
        const double dt = std::clamp (dtSeconds, 0.0, 0.25);

        if (rawNote < 0)
        {
            dropoutSeconds += dt;
            if (dropoutSeconds >= kHoldSeconds)
                reset();
            return;
        }

        dropoutSeconds = 0.0;
        const double raw = (double) rawNote + (double) rawCents / 100.0;

        if (! hasReading)
        {
            // Fresh acquisition snaps — no gliding in from a stale
            // reading (or from wherever a previous string left off).
            hasReading = true;
            smoothedNote = raw;
            displayedNote = rawNote;
            return;
        }

        const double alpha = 1.0 - std::exp (-dt / kTauSeconds);
        smoothedNote += alpha * (raw - smoothedNote);

        const int candidate = (int) std::lround (smoothedNote);
        if (candidate != displayedNote
            && std::abs (smoothedNote - (double) candidate) <= 0.5 - kNoteMarginSemis)
            displayedNote = candidate;
    }

    bool has() const { return hasReading; }
    int note() const { return displayedNote; }
    float cents() const
    {
        if (! hasReading)
            return 0.0f;
        return (float) std::clamp ((smoothedNote - (double) displayedNote) * 100.0,
                                   -50.0, 50.0);
    }

private:
    bool hasReading = false;
    double smoothedNote = 0.0;
    int displayedNote = -1;
    double dropoutSeconds = 0.0;
};

//==============================================================================
/** Kurisu 1.0: calibration statistics.

    The Lead channel calibrates on the raw PEAK of the hardest palm
    mutes (the original Fix 20 algorithm). The Clean channel
    calibrates on strummed chords, whose loudest instant is the pick
    raking the strings — a spike well above the chord's body — so the
    Clean statistic is a HIGH-PERCENTILE block peak: the level the
    strums consistently reach, ignoring the single hottest rake.
    Pure std arithmetic (no JUCE) so the verification harness can
    drive it directly, like TunerDisplayFilter.
*/
struct CalibrationMath
{
    /** The p-th percentile (0..1) of the given values, nearest-rank.
        Returns 0 for an empty set. Sorts a copy — the caller's data
        is untouched. */
    static float percentile (const float* values, int count, float p)
    {
        if (values == nullptr || count <= 0)
            return 0.0f;
        std::vector<float> sorted (values, values + count);
        std::sort (sorted.begin(), sorted.end());
        const float rank = std::clamp (p, 0.0f, 1.0f) * (float) (count - 1);
        const int idx = std::clamp ((int) std::lround (rank), 0, count - 1);
        return sorted[(size_t) idx];
    }

    static constexpr float kCleanPercentile = 0.95f;
};

//==============================================================================
/** Kurisu 1.0: input-meter display ballistics.

    The meter BAR gets near-instant attack and a smooth one-pole
    release (tau = 110 ms: ~250 ms to fall 20 dB, the way real
    PPM-style meters are read). Display only, like the tuner filter:
    the peak-hold marker, the numeric PEAK readout and the CLIP
    indicator never pass through this — they read the processor's
    raw values directly. Pure std arithmetic for the harness.
*/
struct MeterBallistics
{
    static constexpr double kReleaseTauSeconds = 0.110;

    float update (float rawLin, double dtSeconds)
    {
        const double dt = std::clamp (dtSeconds, 0.0, 0.25);
        if (rawLin >= displayed)
            displayed = rawLin;                       // near-instant attack
        else
            displayed *= (float) std::exp (-dt / kReleaseTauSeconds);
        return displayed;
    }

    void reset() { displayed = 0.0f; }
    float value() const { return displayed; }

private:
    float displayed = 0.0f;
};

//==============================================================================
/** Fix 27: input-meter colour state, derived from the peak-HOLD value.

    - peak >= -0.3 dBFS (the clip threshold)  -> Clip (red). Because the
      state reads the hold, the red LATCHES until the hold is reset by
      clicking the meter readout (resetMeterPeakHold) — no extra flag.
    - peak within -9..-3 dB (the -6 dB target +/- 3) -> InWindow (green).
    - anything else -> Normal (palette colours).

    Pure function of the hold value so the harness can verify the state
    machine directly. The bar's ballistics and the raw peak are untouched;
    only colours are new.
*/
enum class MeterColourState { Normal, InWindow, Clip };

inline MeterColourState meterColourStateForPeakHold (float holdLin)
{
    if (holdLin >= 0.9663f)                                   // -0.3 dBFS
        return MeterColourState::Clip;
    if (holdLin > 0.0f)
    {
        const float db = juce::Decibels::gainToDecibels (holdLin, -100.0f);
        if (db >= -9.0f && db <= -3.0f)
            return MeterColourState::InWindow;
    }
    return MeterColourState::Normal;
}

//==============================================================================
/** Kurisu amp sim (HALE before the 1.0 rename).

    Signal chain:
      input -> [Fix 20 input trim] -> Noise gate -> Boost (OD808 NAM capture, toggle)
            -> Gain (drive) -> NAM model (Lead 6505+ capture, or the Clean
               channel's model — Fix 20 channel switch with crossfade)
            -> Low/Mid/High EQ (offsets around the captured settings)
            -> Resonance/Presence shelves (same offset principle)
            -> IR convolution (embedded IR.wav, bypassable)
            -> [Fix 20 doubler]
            -> [Fix 20 reverb, parallel wet] -> Master output
            -> [Mono collapse when the rig is in Mono mode]

    All tone controls are 0-10 "amp knob" scales whose DEFAULTS are the exact
    settings the amp was captured at, so at default every EQ band contributes
    0 dB and the plugin sounds like the raw capture. Since Fix 24 that holds
    per channel: the EQ offsets centre on the ACTIVE channel's own capture
    settings (see the per-channel centre constants below).

    Fix 20 adds: a switchable Clean channel (Chris's Mesa Mark V
    capture since Fix 22 — see loadCleanModel), per-channel knob
    memory, convolution reverb from Chris's own IR, input
    calibration, a Haas doubler, and a global Mono/Stereo rig mode.
    Fix 23 removes the Fix 20 speaker-dynamics stage entirely
    (Chris's verdict: fizzy at any amount over 0) — the chain above
    is the true chain. See FIX-23-NOTES.md and DESIGN.md.
*/
class HaleAudioProcessor : public juce::AudioProcessor,
                           private juce::AsyncUpdater
{
public:
    HaleAudioProcessor();
    ~HaleAudioProcessor() override;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    // Fix 38: audio-thread scratch bookkeeping. The scratch is sized
    // ONCE in prepareToPlay to getScratchCapacity() and processBlock
    // never resizes it (oversized host blocks are processed in
    // passes of the prepared block size instead — see processBlock).
    // Public so the verification harness can assert the invariant.
    int getPreparedBlockSize() const { return preparedBlockSize; }
    int getScratchCapacity() const { return scratchCapacity; }
    std::array<size_t, 8> getScratchCapacities() const;   // the buffers' live capacities
    std::array<size_t, 3> getTunerBufferCapacities() const;   // Fix 39: tuner ring/window/YIN capacities (harness)

    //==========================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    // Fix 21: MIDI in — CC toggles + Program Change preset selection
    // (see handleMidiBuffer). The JUCE standalone holder routes every
    // enabled MIDI input device into processBlock's buffer, so this
    // one path covers DAW and standalone alike.
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    // Fix 20: the reverb IR rings for ~1.9 s; report it so hosts keep
    // the tail when rendering/bouncing. (Was 0.0 before the reverb
    // existed.)
    double getTailLengthSeconds() const override { return 1.9; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    //==========================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState apvts;
    PresetManager presetManager;

    bool modelLoaded() const { return model != nullptr; }
    juce::String getModelLoadError() const { return modelLoadError; }
    bool boostLoaded() const { return boostModel != nullptr; }
    juce::String getBoostLoadError() const { return boostLoadError; }
    bool cleanLoaded() const { return cleanModel != nullptr; }
    juce::String getCleanLoadError() const { return cleanLoadError; }

    //==========================================================================
    // Fix 20: input calibration + global rig settings. The trim, the
    // calibrated flag and the Mono/Stereo mode are GLOBAL (they
    // describe Chris's rig, not a sound): they persist in the plugin
    // state (getStateInformation), never in presets.
    // Kurisu 1.0: calibration is PER-CHANNEL — two trim slots and two
    // calibrated flags (Chris's finding, 2026-12-20: a trim calibrated
    // on Clean over-drove the Lead channel into feedback, because the
    // trim sits ahead of the channel split). The channel switch swaps
    // the live trim to the newly active channel's slot. Lead
    // calibrates on palm-mute peaks; Clean on a high-percentile strum
    // peak (see CalibrationMath). getInputTrimDb()/isCalibrated()
    // always describe the ACTIVE channel.
    void startCalibration();                       // message thread; ~5 s window
    int getCalibrationStatus() const               // 0 idle, 1 running, 2 ok,
    { return calibStatus.load (std::memory_order_relaxed); }   // 3 no signal, 4 clipped
    float getCalibrationProgress() const
    { return calibProgress.load (std::memory_order_relaxed); }
    int getActiveChannelIndex() const;             // 0 = LEAD, 1 = CLEAN
    float getInputTrimDb() const { return inputTrimDbA.load (std::memory_order_relaxed); }
    float getChannelInputTrimDb (int channel) const
    { return trimSlotsA[juce::jlimit (0, 1, channel)].load (std::memory_order_relaxed); }
    void setInputTrimDb (float db);                // manual nudge, clamped +/-24 dB;
                                                   // writes the ACTIVE channel's slot
                                                   // and marks that channel calibrated
    bool isCalibrated() const { return calibratedA.load (std::memory_order_relaxed); }
    bool isChannelCalibrated (int channel) const
    { return calibFlagsA[juce::jlimit (0, 1, channel)].load (std::memory_order_relaxed); }
    bool isStereoMode() const { return stereoModeA.load (std::memory_order_relaxed); }
    void setStereoMode (bool stereo) { stereoModeA.store (stereo, std::memory_order_relaxed); }

    // Custom IR (Fix 12): load a user .wav as the cabinet IR, or revert
    // to the embedded built-in IR. The choice persists in the plugin
    // state (see getStateInformation). Call from the message thread.
    // Fix 15: user IRs are RMS-matched to the built-in IR's level before
    // loading (see loadLevelMatchedUserIR) — JUCE's own Normalise scaled
    // them to a fixed total energy unrelated to our calibrated output
    // trim, which left typical user IRs far quieter than the built-in.
    bool loadUserIR (const juce::File& file);
    void useDefaultIR();
    // Level metering (Fix 13): peak levels for the editor's tube glow and
    // LED ladder. Written on the audio thread in processBlock, read by the
    // editor's timer. Input = raw selected input channel (pre-gate/drive).
    float getInputPeakLevel() const  { return inputPeakLevel.load (std::memory_order_relaxed); }
    float getOutputPeakLevel() const { return outputPeakLevel.load (std::memory_order_relaxed); }

    //==========================================================================
    // Fix 21: tuner. The editor opens the tuner overlay ->
    // setTunerActive (true); the audio thread then pitch-detects the
    // RAW input (pre-trim, pre-gate — the same tap the meter and the
    // calibration use) and, while the overlay is open and the mute
    // toggle is on (its default), silences the output bus. Detection
    // results are published through these accessors; frequency 0 /
    // note -1 means "no pitch right now".
    void setTunerActive (bool active) { tunerActiveA.store (active, std::memory_order_relaxed); }
    bool isTunerActive() const { return tunerActiveA.load (std::memory_order_relaxed); }
    void setTunerMuted (bool muted) { tunerMutedA.store (muted, std::memory_order_relaxed); }
    bool isTunerMuted() const { return tunerMutedA.load (std::memory_order_relaxed); }
    float getTunerFrequency() const { return tunerFreqA.load (std::memory_order_relaxed); }
    int getTunerNoteNumber() const { return tunerNoteA.load (std::memory_order_relaxed); }
    float getTunerCents() const { return tunerCentsA.load (std::memory_order_relaxed); }

    // Fix 21: metronome. Editor-owned controls write these atomics;
    // the audio thread schedules clicks sample-accurately from them.
    // The click has its own fixed output level and is added AFTER the
    // Master gain — it is a monitoring aid, independent of the amp.
    void setMetronomeBpm (double bpm);
    double getMetronomeBpm() const { return metroBpmA.load (std::memory_order_relaxed); }
    void setMetronomeBeatsPerBar (int beats);
    int getMetronomeBeatsPerBar() const { return metroBeatsA.load (std::memory_order_relaxed); }
    void setMetronomeRunning (bool running) { metroRunningA.store (running, std::memory_order_relaxed); }
    bool isMetronomeRunning() const { return metroRunningA.load (std::memory_order_relaxed); }
    void setMetronomeAccent (bool accent) { metroAccentA.store (accent, std::memory_order_relaxed); }
    bool getMetronomeAccent() const { return metroAccentA.load (std::memory_order_relaxed); }
    int getMetronomeBeat() const { return metroBeatA.load (std::memory_order_relaxed); }
    juce::uint32 getMetronomeBeatCount() const { return metroBeatCountA.load (std::memory_order_relaxed); }

    // Fix 21: meter peak-hold — the exact maximum RAW input peak
    // (linear) since the last reset, tracked on the audio thread so
    // the editor's 30 Hz poll can never miss a transient between
    // polls the way the per-block peak can. The editor's click on
    // the meter strip calls resetMeterPeakHold().
    float getMeterPeakHold() const { return meterPeakHoldA.load (std::memory_order_relaxed); }
    void resetMeterPeakHold() { meterPeakHoldA.store (0.0f, std::memory_order_relaxed); }

    // Fix 21: the fixed MIDI map. A CC value >= 64 toggles (a
    // momentary footswitch sends 127 on press, 0 on release — only
    // the press counts); values < 64 are ignored. Program Change n
    // (0-based as received) selects preset n: 0 = Factory Default,
    // 1.. = user presets in name order — i.e. "PC 1 = first preset"
    // on a controller that displays 1-based numbers.
    static constexpr int kMidiChannelToggleCC = 20;
    static constexpr int kMidiReverbToggleCC  = 21;
    // Kurisu 1.2: pedal stomps. CC20/CC21 are NEVER renumbered.
    static constexpr int kMidiBoostToggleCC   = 22;
    static constexpr int kMidiCompToggleCC    = 23;
    static constexpr int kMidiChorusToggleCC  = 24;
    static constexpr int kMidiDelayToggleCC   = 25;

    bool isUsingUserIR() const { return userIRFile.existsAsFile(); }
    juce::String getActiveIRName() const
    {
        return userIRFile.existsAsFile() ? userIRFile.getFileName() : juce::String ("Built-in");
    }

    // Kurisu 1.2 ----------------------------------------------------------------
    // EN/JP language toggle: localises SENTENCES only (Lang.h); labels
    // stay English in both languages. Global, not per-preset.
    bool isLanguageJP() const { return languageJpA.load (std::memory_order_relaxed); }
    void setLanguageJP (bool jp);

    // Kurisu 1.4 ----------------------------------------------------------------
    // Faceplate skin, chosen on the About page. Persisted exactly
    // like the language toggle (a "globalSkin" property in
    // getStateInformation, which the standalone wrapper also carries
    // in its .settings file — the app has no separate global
    // settings store of its own, so state IS the global home in the
    // standalone and per-project in a DAW, same as language).
    // Ids, in picker display order: 0 = Stealth Blackout (the
    // DEFAULT — a fresh processor with no saved value wears it),
    // 1 = Seigaiha Indigo, 2 = Classic (the original plate).
    static constexpr int kNumSkins = 3;
    static constexpr int kSkinBlackout = 0, kSkinSeigaiha = 1, kSkinClassic = 2;
    int getSkin() const { return skinA.load (std::memory_order_relaxed); }
    void setSkin (int skin);

    // IR folder loader. The user points at a FOLDER; the folder's .wav
    // files (recursively) become the Select-IR menu. Folder + selection
    // are global state (they persist in getStateInformation), exactly
    // like the single-file user IR before them — IRs never travel with
    // presets. Non-48 kHz files are resampled to the current rate
    // before the Fix 15 RMS match (deterministic; JUCE Convolution is
    // not relied on to resample); stereo files stay stereo (the
    // convolution is Stereo::yes), mono files load as-is.
    struct IRFolderEntry
    {
        juce::String relPath;      // path relative to the IR folder
        juce::String fileName;     // e.g. "SM57.wav"
        juce::String folderRel;    // containing subfolder, relative ("" = root)
    };
    juce::File getIRFolder() const { return irFolder; }
    juce::String getIRSelectedRelPath() const { return irSelectedRelPath; }
    void setIRFolder (const juce::File& folder);              // persists; keeps selection if still inside
    std::vector<IRFolderEntry> scanIRFolder() const;          // recursive, sorted, capped
    bool loadIRFromFolder (const juce::String& relPath);      // false = fell back to built-in
    static constexpr int kIRFolderMaxFiles = 512;

    // Delay: the effective time the audio thread is using (host sync /
    // metronome fallback resolved), for the pedalboard readout.
    float getEffectiveDelayMs() const { return effectiveDelayMsA.load (std::memory_order_relaxed); }
    bool delaySyncUsingHost() const { return delaySyncHostA.load (std::memory_order_relaxed); }
    void tapDelayTempo();   // message thread: tap button on the DELAY pedal

    // Reverb pedal: rebuild the (possibly decay-shortened) reverb IR.
    // Called by the editor when the Decay knob moves; no-op at 10.
    void refreshReverbIR();

    // Factory presets: Fix 42 replaced the generated pair with
    // Chris's eight presets, embedded in the binary and written
    // into the preset folder's Factory/ subfolder. Runs every
    // launch and rewrites any missing file (self-heal — the flag
    // alone is no longer trusted); existing files are never
    // overwritten, and the .factory-installed flag in the root is
    // (re)created only once the full set is on disk.
    void installFactoryPresetsIfNeeded();

    // Capture settings (also the parameter defaults) — see DESIGN.md
    static constexpr float kDefaultGain = 6.2f;
    static constexpr float kDefaultLow = 5.9f;
    static constexpr float kDefaultMid = 3.7f;
    static constexpr float kDefaultHigh = 5.9f;
    static constexpr float kDefaultResonance = 8.2f;
    static constexpr float kDefaultPresence = 8.3f;
    static constexpr float kDefaultMaster = 5.0f;
    // Fix 33 (Kurisu 1.3.0): the NOON set — 12 o'clock on every amp
    // knob, gate at 50 %. This is the Factory Default state, the
    // fresh-instance starting point on BOTH channels, and the
    // double-click return for the amp knobs. It deliberately does NOT
    // replace the capture defaults above: those still define the
    // APVTS parameter defaults and the Fix 24 EQ centres. (Up to
    // Fix 41 they also defined the generated Factory Lead Chug /
    // Factory Clean presets; Fix 42 retired that pair in favour
    // of Chris's eight embedded presets.)
    static constexpr float kNoonKnob = 5.0f;
    static constexpr float kNoonGate = 50.0f;
    // (kNoonSet itself is declared beside kNumChannelKnobs below —
    // an array bound cannot see a constant declared later in the class.)
    static constexpr float kDefaultGate = 54.0f;      // percent (Fix 18: was 25 under the old
                                                      // -75..-20 dB sweep; 54 under the new
                                                      // -80..-45 dB sweep = -61.1 dB, the same
                                                      // threshold Chris's default always had)
    // Fixed output trim: the IR convolution stage runs HOT (measured +6 dBFS
    // peaks on test bursts; Chris's real playing peaked ~+10 dBFS pre-master,
    // clipping from Master 1.7 on the old taper). -13 dB puts typical peaks
    // around -3 dBFS at the new Master default of 5. See FIX-5-NOTES.md.
    static constexpr float kOutputTrimDb = -13.0f;
    // The Boost capture's raw output measures ~7.5 dB BELOW the DI fed into
    // it (its loudness metadata is -26.2), so without make-up the "boost"
    // would turn him DOWN. +9 dB restores slightly-above-unity throughput so
    // it pushes the amp like the real pedal set as a boost.
    static constexpr float kBoostMakeupDb = 9.0f;

    // Fix 20 ------------------------------------------------------------------
    // Clean channel defaults (Fix 22): the clean model is Chris's own
    // Mesa Boogie Mark V capture (Channel 1, FAT voicing, Bold switch
    // on, graphic EQ off, 90 W), and these defaults ARE the settings
    // he captured it at, noted at capture time (2026-12-19) and
    // converted from o'clock positions on the standard 7-to-5 sweep:
    //   Gain 11 o'clock, Bass 10, Mid 9, Treble 2, Presence 10.
    // (The capture's Master — 9 o'clock — is baked into the model
    // itself; HALE's Master knob is a shared output trim, NOT a
    // per-channel default, so there is no kDefaultCleanMaster.)
    // Resonance has no Mark V counterpart (the amp has no resonance
    // control): 5.0 is a neutral value chosen by Yuki,
    // flagged in FIX-22-NOTES.md for Chris to veto.
    static constexpr float kDefaultCleanGain = 4.0f;      // 11 o'clock
    static constexpr float kDefaultCleanLow = 3.0f;       // Bass, 10 o'clock
    static constexpr float kDefaultCleanMid = 2.0f;       // Mid, 9 o'clock
    static constexpr float kDefaultCleanHigh = 7.0f;      // Treble, 2 o'clock
    static constexpr float kDefaultCleanResonance = 5.0f; // no amp counterpart — neutral
    static constexpr float kDefaultCleanPresence = 3.0f;  // Presence, 10 o'clock
    // Fix 24 ------------------------------------------------------------------
    // Per-channel EQ offset centres. The Low/Mid/High/Resonance/
    // Presence offsets are (knob - centre) x dB-per-unit, and since
    // Fix 24 the centre is the ACTIVE channel's own capture settings
    // — through Fix 23 both channels were centred on the LEAD
    // capture, so the clean channel at its defaults carried offset EQ
    // against its own capture (Presence -7.95 dB; see FIX-22-NOTES).
    // Now each channel at its defaults applies exactly 0 dB on every
    // band: clean-at-defaults is the raw Mark V capture exactly as
    // lead-at-defaults is the raw 6505+ capture. The centres ARE the
    // channels' defaults above, aliased here so the two concepts
    // (where the knobs sit / what the offsets reference) stay visibly
    // the same numbers. Gain is NOT an offset (absolute per-channel
    // drive) and the Gate is not an offset either — neither uses these.
    static constexpr float kLeadCentreLow       = kDefaultLow;
    static constexpr float kLeadCentreMid       = kDefaultMid;
    static constexpr float kLeadCentreHigh      = kDefaultHigh;
    static constexpr float kLeadCentreResonance = kDefaultResonance;
    static constexpr float kLeadCentrePresence  = kDefaultPresence;
    static constexpr float kCleanCentreLow       = kDefaultCleanLow;
    static constexpr float kCleanCentreMid       = kDefaultCleanMid;
    static constexpr float kCleanCentreHigh      = kDefaultCleanHigh;
    static constexpr float kCleanCentreResonance = kDefaultCleanResonance;
    static constexpr float kCleanCentrePresence  = kDefaultCleanPresence;
    static constexpr float kDefaultReverb = 35.0f;     // percent; toggle defaults OFF (35 set by Chris, Fix 20.1)
    static constexpr float kDefaultDoubTime = 7.0f;    // ms (Chris's default, Fix 20.1; doubler toggle defaults OFF)
    // Clean-channel level-match trim, applied to the clean model's
    // output so channel switching does not jump in level. Fix 24
    // re-measured it with the full-processor harness (noise +
    // palm-mute chugs, post-cab-IR heard level, each channel at its
    // own defaults — full table in FIX-24-NOTES.md) AFTER the
    // per-channel EQ centres landed: removing the old lead-centred
    // offsets raised the clean-at-defaults level by ~2 dB, so the
    // Fix 22 trim (+12.2 dB, measured with those offsets in place)
    // overshot. The two test signals still genuinely disagree for
    // these two captures (the models' nonlinear responses differ):
    // at trim 0 the clean now sits -7.84 dB (noise) / -10.18 dB
    // (chugs) under the lead, so no constant can match both. The
    // trim matches the CHUGS — the played-riff case a channel
    // switch is actually judged on, and the same signal Chris's
    // input calibration targets (hardest chug peaks at -6 dBFS).
    // Residual on sustained noise-like content: the clean runs
    // ~2.4 dB OVER the lead there, documented in FIX-24-NOTES.md.
    static constexpr float kCleanTrimDb = 10.2f;
    // Reverb 100 % calibration: the wet gain at 100 % on the knob.
    // Chosen so the wet path's RMS equals the dry signal's RMS for a
    // sustained input: 1 / sqrt(sum of squares of Reverb48.wav) =
    // 1 / sqrt(26.556) = 0.194 (harness-measured, FIX-20-NOTES.md).
    // Linear taper: wet gain = kReverbMaxWet * pct / 100.
    static constexpr float kReverbMaxWet = 0.194f;
    // Calibration target: after calibration, the hardest input peaks
    // (his palm-mute chugs) sit at this level — hot enough to drive
    // the captures the way they were made (the lead capture's metadata
    // input level is +12.2 dBu), with headroom below clipping.
    static constexpr float kCalibTargetDb = -6.0f;
    // The knobs with per-channel memory: gain, low, mid, high,
    // resonance, presence, gate.
    static constexpr int kNumChannelKnobs = 7;
    // Fix 33: the noon set, in channel-knob order (gain, low, mid,
    // high, resonance, presence, gate).
    static constexpr float kNoonSet[kNumChannelKnobs] = { kNoonKnob, kNoonKnob, kNoonKnob,
                                                          kNoonKnob, kNoonKnob, kNoonKnob,
                                                          kNoonGate };

    // Kurisu 1.2 pedal defaults. The BOOST pedal's Level default IS
    // the old fixed make-up (kBoostMakeupDb, +9 dB): at its defaults
    // (Drive 0 dB, Tone centred, Level +9) the pedal passes the
    // capture exactly as the fixed path did, so pre-1.2 presets keep
    // their sound. Chorus/Delay/Reverb-pedal defaults are inert
    // (pedals default OFF; reverb Decay/Tone at their open ends).
    static constexpr float kDefaultBoostDriveDb = 0.0f;
    static constexpr float kDefaultBoostTone    = 5.0f;    // centre of 0..10 = tilt bypassed
    static constexpr float kDefaultBoostLevelDb = kBoostMakeupDb;
    static constexpr float kDefaultCompThrDb    = -18.0f;
    static constexpr float kDefaultCompRatio    = 3.0f;
    static constexpr float kDefaultCompAttackMs = 10.0f;
    static constexpr float kDefaultCompReleaseMs = 120.0f;
    static constexpr float kDefaultCompMakeupDb = 0.0f;
    static constexpr float kDefaultChorusRateHz = 0.6f;
    static constexpr float kDefaultChorusDepth  = 0.25f;   // 0..1
    static constexpr float kDefaultChorusMix    = 0.30f;   // 0..1
    static constexpr float kDefaultDelayTimeMs  = 375.0f;
    static constexpr float kDefaultDelayFb      = 0.30f;   // 0..0.9
    static constexpr float kDefaultDelayMix     = 0.25f;   // 0..1
    static constexpr float kDefaultReverbDecay  = 10.0f;   // 10 = full 1.9 s tail
    static constexpr float kDefaultReverbTone   = 10.0f;   // 10 = fully open (bypassed)
    static constexpr float kDefaultReverbPredelayMs = 0.0f;

private:
    void loadModel();
    void loadBoostModel();
    void loadCleanModel();

    // Fix 20: per-channel knob memory. channelSets[0] = LEAD,
    // channelSets[1] = CLEAN. The swap itself is deferred to the
    // message thread (handleAsyncUpdate) because it writes parameters.
    void captureActiveSet();
    void pushSetToParams (int channel);
    void writeChannelProps (juce::ValueTree& tree);
    void restoreChannelSets (const juce::ValueTree& tree);
    void handleAsyncUpdate() override;
    void finishCalibration();   // audio thread, when the window closes
    void migrateLegacyStandaloneState();   // Kurisu 1.0: first-run copy of
                                           // the HALE standalone's saved
                                           // state (see PluginProcessor.cpp)

    // Fix 21 ------------------------------------------------------------------
    void handleMidiBuffer (const juce::MidiBuffer& midi);   // audio thread
    // Fix 38: one processing pass of at most preparedBlockSize
    // samples (the whole per-sample chain). processBlock splits an
    // oversized host block into passes rather than resizing the
    // scratch on the audio thread.
    void processChunk (juce::AudioBuffer<float>& buffer, int numSamples);   // audio thread
    // Fix 39: MIDI CC toggles are deferred to the message thread,
    // exactly like Program Change preset loads (Fix 21) — the audio
    // thread only XORs a bit in pendingMidiToggles and posts an
    // async update; handleAsyncUpdate performs the actual parameter
    // write (setValueNotifyingHost notifies the host and can call
    // back into it, so it must never run on the audio thread).
    // Bit per toggleable parameter, in CC-map order (channel,
    // reverb, then the 1.2 pedal stomps).
    enum MidiToggleBit { kToggleChannel = 0, kToggleReverb, kToggleBoost,
                         kToggleComp, kToggleChorus, kToggleDelay, kNumMidiToggles };
    void queueMidiToggle (int bit);                         // audio thread
    void toggleBoolParam (const char* paramId);             // message thread (handleAsyncUpdate)
    void loadPresetByIndex (int index);                     // message thread (AsyncUpdate)
    void feedTuner (const float* samples, int numSamples);  // audio thread
    void analyseTuner();                                    // audio thread
    float detectPitchHz (const float* samples, int numSamples, double sampleRate);
    void renderPracticeStages (juce::AudioBuffer<float>& buffer, int numSamples);   // metronome + tuner mute, audio thread
    void updateFilters();
    void applyIR();   // (re)loads userIRFile into the convolution, or the built-in IR when unset/missing

    // Fix 15: decode a user IR file ourselves, scale it so its RMS
    // equals the built-in IR's RMS, and hand it to the convolution
    // unnormalised (Normalise::no). Returns false on any failure —
    // applyIR then falls back to the built-in IR.
    bool loadLevelMatchedUserIR (const juce::File& file);
    void computeBuiltinIRStats();   // one-time RMS/peak of the embedded IR

    juce::File userIRFile;   // empty = built-in embedded IR
    float builtinIRRms = 0.0f, builtinIRPeak = 0.0f;   // Fix 15 reference levels
    bool builtinIRStatsReady = false;

    // Fix 38: the floor for the audio-thread scratch capacity —
    // generous headroom over any sane host block (hosts promise
    // 512–2048; 8192 covers those several times over). The scratch
    // vectors below are BORN at this size so processBlock cannot
    // allocate even if it were called before prepareToPlay.
    static constexpr int kScratchMinCapacity = 8192;

    std::unique_ptr<nam::DSP> model;
    std::unique_ptr<nam::DSP> boostModel;
    std::unique_ptr<nam::DSP> cleanModel;     // Fix 22: Chris's Mesa Mark V clean capture
    juce::String modelLoadError;          // NAM_SAMPLE is double in the core
    juce::String boostLoadError;
    juce::String cleanLoadError;
    juce::dsp::Convolution convolution;       // embedded IR
    juce::dsp::Convolution reverbConv;        // Fix 20: Chris's stereo reverb IR
    // Fix 38: the wet-path scratch is born at the scratch floor size
    // (below) and re-sized only in prepareToPlay — never in
    // processBlock.
    juce::AudioBuffer<float> reverbScratch { 2, kScratchMinCapacity };   // Fix 20: wet-path scratch (stereo)

    using Filter = juce::dsp::IIR::Filter<float>;
    using FilterCoeffs = juce::dsp::IIR::Coefficients<float>;
    // Per-channel chains: [0]=Low shelf [1]=Mid peak [2]=High shelf
    //                     [3]=Resonance low shelf [4]=Presence high shelf
    static constexpr int kNumBands = 5;
    juce::dsp::ProcessorDuplicator<Filter, FilterCoeffs> bands[kNumBands];

    double currentSampleRate = 48000.0;
    // Fix 38: scratch sizing state. prepareToPlay sets
    // preparedBlockSize to the host's promised maximum block and
    // scratchCapacity to max (promised, kScratchMinCapacity), then
    // sizes every scratch buffer to scratchCapacity ONCE.
    // processBlock never resizes them: a host block larger than the
    // prepared size is processed in passes of preparedBlockSize
    // (see processBlock), so the audio thread never allocates and
    // the models are never Reset mid-stream.
    int preparedBlockSize = 0;                        // 0 until prepareToPlay
    int scratchCapacity = kScratchMinCapacity;
    std::vector<double> namIn    = std::vector<double> ((size_t) kScratchMinCapacity, 0.0);   // mono scratch buffers for the model
    std::vector<double> namOut   = std::vector<double> ((size_t) kScratchMinCapacity, 0.0);
    std::vector<double> boostIn  = std::vector<double> ((size_t) kScratchMinCapacity, 0.0);   // mono scratch buffers for the boost
    std::vector<double> boostOut = std::vector<double> ((size_t) kScratchMinCapacity, 0.0);
    std::vector<double> fadeIn   = std::vector<double> ((size_t) kScratchMinCapacity, 0.0);   // Fix 20: channel-crossfade scratch
    std::vector<double> fadeOut  = std::vector<double> ((size_t) kScratchMinCapacity, 0.0);
    float gateEnv = 0.0f, gateGain = 1.0f;    // noise gate state
    float lastLow = -1.0f, lastMid = -1.0f, lastHigh = -1.0f;
    float lastRes = -1.0f, lastPres = -1.0f;
    int lastCentreChannel = -1;   // Fix 24: channel the live filter
                                  // coefficients were centred on

    // Fix 20: channel state. modelChannel = the model actually
    // sounding (audio thread); knobChannel = the channel whose knob
    // set the parameters currently hold (message thread swaps it).
    int modelChannel = 0, knobChannel = 0;
    float channelSets[2][kNumChannelKnobs] = {};
    std::atomic<bool> channelSwapPending { false };
    nam::DSP* fadeFromModel = nullptr;        // crossfade source (audio thread)
    float fadeFromTrim = 1.0f;
    int fadePos = 0, fadeLen = 0, fadeTarget = 0;

    // Fix 20: calibration + globals (atomics: written from both threads)
    std::atomic<float> inputTrimDbA { 0.0f };   // the LIVE trim (active channel's)
    std::atomic<bool> calibratedA { false };    // the ACTIVE channel's flag
    // Kurisu 1.0: per-channel trim slots + calibrated flags. The live
    // atomics above mirror the active channel's slot; the swap happens
    // in handleAsyncUpdate alongside the knob-set swap.
    std::atomic<float> trimSlotsA[2] { 0.0f, 0.0f };
    std::atomic<bool> calibFlagsA[2] { false, false };
    std::atomic<bool> stereoModeA { false };   // Fix 20.1: Mono is the default mode (Chris)
    std::atomic<int> calibStatus { 0 };
    std::atomic<float> calibProgress { 0.0f };
    std::atomic<int> calibSamplesLeft { 0 };
    int calibSamplesTotal = 0;
    int calibTargetChannel = 0;   // channel the running calibration writes to
                                  // (captured in startCalibration; same
                                  // message->audio hand-off pattern as
                                  // calibSamplesTotal)
    float calibPeakLin = 0.0f;   // audio thread only
    bool calibSawClip = false;
    // Kurisu 1.0: per-block peak histogram for the Clean channel's
    // percentile statistic (audio thread only, reset in
    // startCalibration like calibPeakLin). 8192 blocks covers the
    // 5 s window down to ~30-sample blocks at 48 kHz; if a host used
    // smaller blocks the first 8192 still span most of the window.
    static constexpr int kCalibHistMax = 8192;
    float calibBlockPeaks[kCalibHistMax] = {};
    int calibBlockCount = 0;

    // Fix 20: doubler state (audio thread). Fix 38: born sized for
    // the 48 kHz default rate at the scratch floor (prepareToPlay
    // re-sizes for the real rate) — the doubler indexes it modulo
    // its size with no empty check, unlike the delay lines.
    std::vector<float> doublerBuf = std::vector<float> ((size_t) (0.09 * 48000.0)
                                                        + (size_t) kScratchMinCapacity + 64, 0.0f);
    int doublerWritePos = 0;
    float doublerPhase = 0.0f;

    std::atomic<float>* gainParam = nullptr;
    std::atomic<float>* lowParam = nullptr;
    std::atomic<float>* midParam = nullptr;
    std::atomic<float>* highParam = nullptr;
    std::atomic<float>* resParam = nullptr;
    std::atomic<float>* presParam = nullptr;
    std::atomic<float>* masterParam = nullptr;
    std::atomic<float>* irOnParam = nullptr;
    std::atomic<float>* gateParam = nullptr;
    std::atomic<float>* gateOnParam = nullptr;
    std::atomic<float>* boostOnParam = nullptr;
    std::atomic<float>* powerParam = nullptr;
    std::atomic<float>* channelParam = nullptr;    // Fix 20
    std::atomic<float>* reverbParam = nullptr;
    std::atomic<float>* reverbOnParam = nullptr;
    std::atomic<float>* doubOnParam = nullptr;
    std::atomic<float>* doubTimeParam = nullptr;

    std::atomic<float> inputPeakLevel { 0.0f };    // Fix 13 metering
    std::atomic<float> outputPeakLevel { 0.0f };

    // Fix 21: tuner state. The ring buffer + analysis scratch are
    // audio-thread only; results cross to the editor via atomics.
    std::atomic<bool> tunerActiveA { false };
    std::atomic<bool> tunerMutedA { true };        // muting is the overlay's default
    std::atomic<float> tunerFreqA { 0.0f };
    std::atomic<int> tunerNoteA { -1 };
    std::atomic<float> tunerCentsA { 0.0f };
    static constexpr int kTunerRingSize = 8192;
    static constexpr int kTunerWindow = 3072;      // analysis window (samples)
    // Fix 39: born at full size, like the Fix 38 scratch buffers —
    // a host that calls processBlock before prepareToPlay must not
    // make feedTuner / analyseTuner / detectPitchHz allocate on
    // the audio thread. tunerYinBuf needs maxLag + 1 floats and
    // maxLag is capped at kTunerWindow / 2, so kTunerWindow / 2 + 1
    // always suffices. prepareToPlay still re-assigns the ring and
    // the window (same sizes; it clears the tuner state).
    std::vector<float> tunerRing      = std::vector<float> ((size_t) kTunerRingSize, 0.0f);
    std::vector<float> tunerWindowBuf = std::vector<float> ((size_t) kTunerWindow, 0.0f);
    std::vector<float> tunerYinBuf    = std::vector<float> ((size_t) kTunerWindow / 2 + 1, 1.0f);
    int tunerWritePos = 0, tunerSamplesSinceAnalysis = 0;
    float tunerHistory[3] = { 0.0f, 0.0f, 0.0f };  // median-of-3 smoothing
    int tunerHistoryCount = 0;

    // Fix 21: metronome state (atomics written by the editor,
    // scheduling state audio-thread only).
    std::atomic<double> metroBpmA { 120.0 };
    std::atomic<int> metroBeatsA { 4 };
    std::atomic<bool> metroRunningA { false };
    std::atomic<bool> metroAccentA { true };
    std::atomic<int> metroBeatA { 0 };
    std::atomic<juce::uint32> metroBeatCountA { 0 };
    double metroCountdown = 0.0;                   // samples until the next beat
    int metroBeatIdx = 0;
    bool metroWasRunning = false;
    int clickSamplesLeft = 0;                      // click synth state
    float clickPhase = 0.0f, clickEnv = 0.0f, clickFreq = 0.0f;

    // Fix 21: meter peak-hold + deferred MIDI preset load.
    std::atomic<float> meterPeakHoldA { 0.0f };
    std::atomic<int> pendingMidiPreset { -1 };
    std::atomic<juce::uint32> pendingMidiToggles { 0 };   // Fix 39: XOR-accumulated CC toggle bits (MidiToggleBit)

    // Kurisu 1.2 --------------------------------------------------------------
    void applyIRFolderSelection();   // message thread: resolve folder+relPath to userIRFile, then applyIR

    std::atomic<bool> languageJpA { false };
    std::atomic<int> skinA { kSkinBlackout };   // Kurisu 1.4: Blackout until state says otherwise
    juce::File irFolder;                    // empty = no folder chosen
    juce::String irSelectedRelPath;         // empty = built-in IR

    // Pedal param caches (audio thread).
    std::atomic<float>* boostDriveParam = nullptr;
    std::atomic<float>* boostToneParam = nullptr;
    std::atomic<float>* boostLevelParam = nullptr;
    std::atomic<float>* compOnParam = nullptr;
    std::atomic<float>* compThrParam = nullptr;
    std::atomic<float>* compRatioParam = nullptr;
    std::atomic<float>* compAttackParam = nullptr;
    std::atomic<float>* compReleaseParam = nullptr;
    std::atomic<float>* compMakeupParam = nullptr;
    std::atomic<float>* chorusOnParam = nullptr;
    std::atomic<float>* chorusRateParam = nullptr;
    std::atomic<float>* chorusDepthParam = nullptr;
    std::atomic<float>* chorusMixParam = nullptr;
    std::atomic<float>* delayOnParam = nullptr;
    std::atomic<float>* delayTimeParam = nullptr;
    std::atomic<float>* delayFbParam = nullptr;
    std::atomic<float>* delayMixParam = nullptr;
    std::atomic<float>* delaySyncParam = nullptr;
    juce::AudioParameterChoice* delayDivParam = nullptr;
    std::atomic<float>* reverbDecayParam = nullptr;
    std::atomic<float>* reverbToneParam = nullptr;
    std::atomic<float>* reverbPredelayParam = nullptr;

    // Boost tilt EQ (mono, double path): low shelf 250 Hz + high
    // shelf 2.5 kHz, driven by the Tone knob; bypassed at centre.
    juce::dsp::IIR::Filter<double> boostTiltLow, boostTiltHigh;
    float lastBoostTone = -1.0f;

    // Comp state (audio thread): the detector reuses the gate's
    // follower shape — a one-pole follower on |x| with separate
    // attack/release coefficients, then a smoothed gain.
    float compEnv = 0.0f, compGainSmooth = 1.0f;

    juce::dsp::Chorus<float> chorusFx;

    // Delay: stereo ring buffers, linear-interpolated reads.
    std::vector<float> delayBuf[2];
    int delayWritePos = 0;
    std::atomic<float> effectiveDelayMsA { kDefaultDelayTimeMs };
    std::atomic<bool> delaySyncHostA { false };
    std::atomic<double> hostBpmA { 0.0 };   // 0 = host gave no tempo
    juce::int64 lastTapMs = 0;              // message thread (tap tempo)
    double tapBpmEstimate = 0.0;

    // Reverb pedal: the embedded IR is decoded once so Decay can
    // rebuild shortened copies; pre-delay line + tone one-pole state.
    juce::AudioBuffer<float> reverbIRSource;
    double reverbIRSourceRate = 48000.0;
    float lastReverbDecayBuilt = -1.0f;
    std::vector<float> predelayBuf[2];
    int predelayWritePos = 0;
    float reverbToneState[2] = { 0.0f, 0.0f };
    float lastReverbTone = -1.0f;
    float reverbToneCoeff = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HaleAudioProcessor)
};
