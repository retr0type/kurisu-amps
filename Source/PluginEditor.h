#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "Lang.h"
#include "UpdateChecker.h"

//==============================================================================
/** Palette look-and-feel (Fix 12, extended in Fix 13): Chris's standard
    page scheme — deep warm-brown background, warm-paper text, vermilion
    accent, indigo secondary. Fix 19: the rotary drawing is a static
    photoreal knob SPRITE (embedded knob-sprite.png, never rotates, so
    its shading stays fixed) with a rotating vector fin + hub layer on
    top — the plate's printed rings and knob labels are gone, and the
    knob labels are code-drawn by the editor instead. */
class PaletteLookAndFeel : public juce::LookAndFeel_V4
{
public:
    static const juce::Colour bg          ; // 0xff171410 deep warm brown
    static const juce::Colour surface     ; // 0xff241c15 control surface
    static const juce::Colour surfaceHi   ; // 0xff33271b hover / cap
    static const juce::Colour paper       ; // 0xfff5f0e8 warm paper text
    static const juce::Colour muted       ; // 0xffa68f76 warm muted
    static const juce::Colour vermilion   ; // 0xffd0603f accent (dark scheme)
    static const juce::Colour indigo      ; // 0xff3d4a63 secondary
    static const juce::Colour indigoHi    ; // 0xff5a6c8f

    PaletteLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&,
                           bool shouldDrawButtonAsHighlighted,
                           bool shouldDrawButtonAsDown) override;
    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH,
                       juce::ComboBox&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

private:
    juce::Image knobSprite;   // Fix 19: embedded knob-sprite.png body
};

//==============================================================================
/** Faceplate switch (Fix 13): a cream push button (Boost/Gate/Channel)
    or a dark POWER rocker, drawn entirely with vector graphics, each
    with a small RECTANGULAR red LED window above it (Chris's spec from
    the 6505 photo: dark red when off, glowing red when on). APVTS
    ButtonAttachment drives it exactly like a plain ToggleButton.
    Fix 16: the component no longer draws its text label — the labels
    are printed on the photoreal plate under the switches.
    Fix 17: the body is inset to 58 px wide (visible panel gaps
    between neighbours) with a bottom shadow bevel; the rocker gets
    the same bevel treatment plus a pivot seam.
    Fix 18: the cream push-button body shrinks to 30x30 with a 4 px
    corner (square), centred in the unchanged full-size component so
    the click area stays large; the rocker body becomes a vertical
    36x56 rectangle with its pivot seam across the middle.
    Fix 20: the third switch is CHANNEL (the IR toggle moved up into
    the header's IR row); the plate now prints CHANNEL under it.
    Kurisu 1.0: FOUR push buttons (BOOST / GATE / REVERB / CHANNEL)
    in narrower 48 px components; the drawn body shrinks to 28x28 so
    the row fits without touching the GAIN knob's bounds. The rocker
    is unchanged. */
class LedSwitch : public juce::ToggleButton
{
public:
    enum class Style { pushButton, rocker };

    explicit LedSwitch (const juce::String& text, Style s = Style::pushButton)
        : juce::ToggleButton (text), style (s) {}

    void paint (juce::Graphics&) override;

    // Fix 20.1 (Chris): the CHANNEL switch's LED is always lit and
    // changes colour with the channel — RED on LEAD, GREEN on CLEAN —
    // instead of the standard lit-when-on red.
    bool channelStyle = false;

private:
    void drawLed (juce::Graphics&, juce::Rectangle<float> area, bool on, bool green = false) const;
    Style style;
};

//==============================================================================
/** Fix 21: the tuner overlay — a full-face panel below the header
    (approved mockup: gui/fix21-tuner-preview.png v2). Huge note name
    coloured by the traffic-light state (green in tune / yellow close
    / red way off, Chris's design), a needle arc whose zones are
    permanently painted in those colours, tick labels, and the cents
    readout in the arc's open lower-left interior. Band edges carry
    hysteresis so a decaying string doesn't flicker the colour.
    Fix 26: the reading reaches the paint through a TunerDisplayFilter
    (smoothing + note hysteresis + dropout hold) — see PluginProcessor.h. */
class TunerOverlay : public juce::Component
{
public:
    explicit TunerOverlay (HaleAudioProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();                       // called from the editor's 30 Hz timer
    void resetDisplay();                  // Fix 26: clear the display filter (fresh open)
    std::function<void()> onClose;

    // Fix 33: the tuner geometry lives in named constants so the
    // paint code and the verification harness read the SAME numbers.
    // The note glyph occupies noteRect(); the arc's coloured band
    // (centre arcCentreY, radius arcRadius, 24 px stroke) must stay
    // BELOW it — arcBandTopY() > noteRect().getBottom() is the
    // invariant Chris's screenshot demanded.
    // Fix 36: Fix 35's window shrink cut the overlay height
    // 398 -> 352 and arcCentreY (h + 25) dropped with it, silently
    // breaking the invariant (band top 150 vs glyph bottom 186 —
    // the band crossed the glyph's lower third again, Chris's
    // screenshot). The glyph shrinks and moves up (rect
    // {0, 36, w, 150} -> {0, 24, w, 120}, font 140 -> 112, the same
    // font/rect ratio) and the radius comes in 215 -> 205, so at
    // the CURRENT height the band top is 160 against a glyph
    // bottom of 144 — 16 px of clear air. The harness now asserts
    // the invariant at h=352, not just at the old 398.
    static juce::Rectangle<int> noteRect (int w) { return { 0, 24, w, 120 }; }
    static float arcCentreY (int h) { return (float) h + 25.0f; }
    static constexpr float arcRadius = 205.0f;
    static float arcBandTopY (int h) { return arcCentreY (h) - arcRadius - 12.0f; }

private:
    static juce::Colour bandColour (int band);   // 1 green, 2 yellow, 3 red
    HaleAudioProcessor& processorRef;
    juce::TextButton muteButton, closeButton { "CLOSE" };
    int band = 0;                                // 0 none, 1 green, 2 yellow, 3 red (hysteresis state)
    int noteNumber = -1;
    float cents = 0.0f;
    bool muted = true;
    TunerDisplayFilter displayFilter;            // Fix 26: smoothing / note hysteresis / dropout hold
    double lastRefreshMs = 0.0;                  // Fix 26: poll timing, feeds the filter's dt
};

//==============================================================================
/** Fix 21: the metronome overlay — same full-face panel style
    (approved mockup: gui/fix21-metronome-preview.png). Huge BPM
    readout, BPM slider, TAP tempo, START/STOP, beat dots with the
    beat-1 accent, and beats-per-bar pills 2..7. */
class MetronomeOverlay : public juce::Component
{
public:
    explicit MetronomeOverlay (HaleAudioProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();
    std::function<void()> onClose;

private:
    HaleAudioProcessor& processorRef;
    juce::Slider bpmSlider;
    juce::TextButton tapButton { "TAP" }, startButton { "START" },
                     accentButton, closeButton { "CLOSE" };
    juce::TextButton beatPills[6];
    std::vector<double> tapTimes;
    juce::uint32 lastBeatCount = 0;
    float beatFlash = 0.0f;               // decays in refresh(); drives the dot glow
    int displayBpm = 120;
};

//==============================================================================
/** Kurisu 1.2: a chrome stomp footswitch for the pedalboard. */
class StompSwitch : public juce::ToggleButton
{
public:
    StompSwitch() : juce::ToggleButton (juce::String()) {}
    void paint (juce::Graphics&) override;
    // Fix 27: with photoreal pedal art the footswitch is printed in the
    // art — the component stays as the click target but draws nothing.
    bool drawCap = true;
};

//==============================================================================
/** Fix 27: photoreal pedal art layout — feature positions as fractions
    of the silhouette-cropped art image, measured from the generated
    renders (see KURISU-1.2-FIX27-NOTES.md). discDiam / fsDiam are
    fractions of the art's WIDTH. */
struct PedalArtLayout
{
    float discX[5] = {};
    float discY = 0.0f;
    float discDiam = 0.2f;
    float ledX = 0.5f, ledY = 0.65f;
    float fsX = 0.5f, fsY = 0.84f, fsDiam = 0.15f;
    // Fix 28: fraction of the art's HEIGHT where the printed knob
    // labels end (measured from the renders). The sliders' value
    // boxes are dropped below this line — in Fix 27 they sat exactly
    // on the labels and hid them.
    float labelBottom = 0.33f;
};

//==============================================================================
/** Fix 29: editor-only 0–10 presentation for a parameter whose real
    range is not 0–10 — the BOOST pedal's Drive (−12..+12 dB) and
    Level (−12..+18 dB). A linear map between the slider's 0–10 knob
    units and the parameter's denormalised range, with the range read
    from the parameter itself, so the parameter, its ID, its dB range
    and its default are all untouched: presets, host state and
    automation keep speaking dB, and only the knob the user touches
    changes. (Drive: knob = (dB + 12) / 2.4, so 5.0 = 0 dB, the
    capture-true point. Level: knob = (dB + 12) / 3, so 7.0 = +9 dB,
    the standing default.)

    Modelled on juce::SliderParameterAttachment: parameter changes
    land on the slider under a callback guard (no write-back loop),
    and slider edits go through juce::ParameterAttachment, so change
    gestures and host notification behave exactly like a stock
    attachment. Double-click returns to the parameter's own default,
    expressed in knob units. */
class ScaledSliderAttachment : private juce::Slider::Listener
{
public:
    ScaledSliderAttachment (juce::AudioProcessorValueTreeState& apvts,
                            const char* paramId, juce::Slider& sliderToUse)
        : slider (sliderToUse),
          attachment (*apvts.getParameter (paramId),
                      [this] (float v) { setKnobFromParam (v); },
                      apvts.undoManager),
          range (apvts.getParameter (paramId)->getNormalisableRange())
    {
        slider.setRange (0.0, 10.0, 0.01);
        slider.textFromValueFunction = [] (double v) { return juce::String (v, 1); };
        slider.valueFromTextFunction = [] (const juce::String& s) { return s.getDoubleValue(); };
        slider.setDoubleClickReturnValue (true, toKnob ((double) range.convertFrom0to1 (
                                              apvts.getParameter (paramId)->getDefaultValue())));
        attachment.sendInitialUpdate();
        slider.addListener (this);
    }

    ~ScaledSliderAttachment() override
    {
        slider.removeListener (this);
    }

private:
    double toKnob (double paramValue) const
    {
        return (paramValue - (double) range.start) * 10.0
             / (double) (range.end - range.start);
    }

    double toParam (double knobValue) const
    {
        return (double) range.start
             + knobValue * (double) (range.end - range.start) / 10.0;
    }

    void setKnobFromParam (float paramValue)
    {
        const juce::ScopedValueSetter<bool> guard (ignoreCallbacks, true);
        slider.setValue (toKnob ((double) paramValue), juce::sendNotificationSync);
    }

    void sliderValueChanged (juce::Slider*) override
    {
        if (! ignoreCallbacks)
            attachment.setValueAsPartOfGesture ((float) toParam (slider.getValue()));
    }

    void sliderDragStarted (juce::Slider*) override { attachment.beginGesture(); }
    void sliderDragEnded   (juce::Slider*) override { attachment.endGesture(); }

    juce::Slider& slider;
    juce::ParameterAttachment attachment;
    juce::NormalisableRange<float> range;
    bool ignoreCallbacks = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScaledSliderAttachment)
};

//==============================================================================
/** Kurisu 1.2: one stompbox on the pedalboard overlay. Vector-drawn
    in the approved pedalboard v2 layout (coloured metal body, corner
    screws, cream name, LED that dies with the stomp, knobs that grey
    out while off). The knobs are ordinary rotary sliders, so they get
    the look-and-feel's Fix 19 rotating-sprite recipe for free. */
class PedalBox : public juce::Component
{
public:
    PedalBox (juce::Colour bodyColour, const juce::String& pedalName);

    void addKnob (juce::AudioProcessorValueTreeState& apvts,
                  const char* paramId, const juce::String& labelText,
                  bool percentFormat = false);
    // Fix 29: same knob, presented on a 0–10 scale in the editor
    // (BOOST Drive/Level — see ScaledSliderAttachment).
    void addKnobScaled (juce::AudioProcessorValueTreeState& apvts,
                        const char* paramId, const juce::String& labelText);
    void setStomp (juce::AudioProcessorValueTreeState& apvts, const char* paramId);
    // Fix 27: photoreal art (the 1.2 vector body remains the fallback).
    void setArt (const juce::Image& image, const PedalArtLayout& layout);

    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();   // LED + knob greying from the stomp state

    juce::Rectangle<int> getExtraArea() const;   // delay TAP/SYNC row (Fix 28: the name/LED band)
    juce::Rectangle<int> getReadoutArea() const; // Fix 28: delay sync readout (below the LED)

private:
    struct PedalKnob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        std::unique_ptr<ScaledSliderAttachment> scaledAttachment;   // Fix 29
    };

    // Fix 29: the shared half of addKnob / addKnobScaled — builds the
    // slider + label and parks the knob in the list; the caller adds
    // whichever attachment its presentation needs.
    PedalKnob& addKnobCommon (const juce::String& labelText, bool percentFormat);

    juce::Colour bodyColour;
    juce::String pedalName;
    std::vector<std::unique_ptr<PedalKnob>> knobs;
    StompSwitch stomp;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> stompAttachment;
    // Fix 27 art state; Fix 28 adds the brightened engaged twin
    // (the raw art read too dark when a pedal was switched on).
    juce::Image artImage, artImageDim, artImageBright;
    PedalArtLayout artLayout;
    bool hasArt = false;
    juce::Rectangle<int> artRect;   // where the art sits inside the box
};

//==============================================================================
/** Kurisu 1.2: the pedalboard overlay — five stompboxes in chain
    order (BOOST -> COMP -> CHORUS -> DELAY -> REVERB), same full-face
    panel pattern as the tuner/metronome overlays. The audio chain
    order in the processor is boost -> comp (pre-amp) and chorus ->
    delay -> reverb (post-cab); the board shows the single chain
    Chris approved in the pedalboard v2 mockup. */
class PedalsOverlay : public juce::Component
{
public:
    explicit PedalsOverlay (HaleAudioProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();
    std::function<void()> onClose;

private:
    HaleAudioProcessor& processorRef;
    PedalBox boostPedal, compPedal, chorusPedal, delayPedal, reverbPedal;
    juce::TextButton closeButton { "CLOSE" };
    // DELAY extras, living in the delay pedal's extra strip.
    juce::TextButton delayTapButton { "TAP" };
    juce::ToggleButton delaySyncToggle { "SYNC" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> delaySyncAttachment;
    juce::ComboBox delayDivBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> delayDivAttachment;
    juce::Label delayReadout;
};

//==============================================================================
/** Fix 36: a pill-shaped text button for the About page's two
    links — fully rounded ends, dark surface fill, muted outline,
    paper text. Both About links share this one class so they can
    never drift apart stylistically again (up to 1.3.2 one was a
    HyperlinkButton and the other a link-styled TextButton, and
    they rendered as two different species: an underlined link
    beside a wide, empty-looking outlined box). */
class PillButton : public juce::TextButton
{
public:
    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        auto bounds = getLocalBounds().toFloat().reduced (0.5f);
        const float radius = bounds.getHeight() * 0.5f;
        auto base = PaletteLookAndFeel::surface;
        if (down)                 base = base.brighter (0.15f);
        else if (highlighted)     base = base.brighter (0.08f);
        g.setColour (base);
        g.fillRoundedRectangle (bounds, radius);
        g.setColour (PaletteLookAndFeel::muted.withAlpha (0.55f));
        g.drawRoundedRectangle (bounds, radius, 1.0f);

        g.setColour (findColour (juce::TextButton::textColourOffId));
        g.setFont (getLookAndFeel().getTextButtonFont (*this, getHeight()));
        g.drawText (getButtonText(), getLocalBounds(),
                    juce::Justification::centred, false);
    }
};

//==============================================================================
/** Kurisu 1.4: one skin thumbnail on the About page — the plate
    image scaled to fit, a muted outline, and the app's selected
    treatment (vermilion 2 px outline, the same accent the Calibrate
    outline and the title rule speak) when it is the current skin.
    A plain juce::Button so triggerClick() and the harness treat it
    like every other control. */
class SkinThumbButton : public juce::Button
{
public:
    SkinThumbButton() : juce::Button ({}) {}

    void setImage (const juce::Image& img) { plate = img; repaint(); }
    void setBadgeImage (const juce::Image& img) { badge = img; repaint(); }
    void setSelected (bool shouldBeSelected) { selected = shouldBeSelected; repaint(); }
    bool isSelected() const { return selected; }

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        auto bounds = getLocalBounds().toFloat();
        g.setColour (PaletteLookAndFeel::surface);
        g.fillRect (bounds);
        if (plate.isValid())
            g.drawImage (plate, bounds,
                         juce::RectanglePlacement::stretchToFit);
        // Kurisu 1.4 (badge layer): the badge is a code-drawn layer,
        // not part of the plate art — draw it over the thumbnail at
        // the same plate-relative rect the Main view uses (badge
        // canvas at plate (898, 58), 452x264 of the 2288x768 plate;
        // A59 — the plate-extracted assets carry the full rim).
        if (badge.isValid())
            g.drawImage (badge,
                         bounds.getX() + bounds.getWidth()  * (898.0f / 2288.0f),
                         bounds.getY() + bounds.getHeight() * (58.0f  / 768.0f),
                         bounds.getWidth()  * (452.0f / 2288.0f),
                         bounds.getHeight() * (264.0f / 768.0f),
                         0, 0, badge.getWidth(), badge.getHeight());
        auto frame = bounds.reduced (0.5f);
        if (selected)
        {
            g.setColour (PaletteLookAndFeel::vermilion);
            g.drawRect (frame, 2.0f);
        }
        else
        {
            g.setColour (PaletteLookAndFeel::muted.withAlpha (0.55f));
            g.drawRect (frame, 1.0f);
        }
        if (highlighted || down)
        {
            g.setColour (juce::Colours::white.withAlpha (down ? 0.10f : 0.05f));
            g.fillRect (bounds);
        }
    }

private:
    juce::Image plate;
    juce::Image badge;
    bool selected = false;
};

//==============================================================================
/** Kurisu 1.2: the About overlay — KURISU wordmark, version
    with a "Get the latest version" link, the story line (no location,
    ever), JUCE / NAM Core credits, the MIDI map, the Ko-fi button and
    Kuri the squirrel mascot with his nameplate. Sentences localise
    with the EN/JP toggle; labels stay English.
    Fix 34: layout rebuilt to Chris's approved mockup composition —
    left-aligned column, Ko-fi bottom-left, Kuri large at the right
    edge, no badge.
    Fix 36: the column is compacted into one continuous stack under
    a larger (46 px) title, the two links become matching PillButtons
    fitted to their text in both languages, and Kuri grows to
    220 px tall (Chris's Mac test: the 1.3.2 page read emptier and
    weaker than the mockup). */
class AboutOverlay : public juce::Component
{
public:
    explicit AboutOverlay (HaleAudioProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();   // language-sensitive texts
    std::function<void()> onClose;

    // Fix 41: the update check fires when the page opens (this is
    // the only trigger — see UpdateChecker).
    void visibilityChanged() override;

    // Fix 41: the update status, applied by the checker's callback
    // (and by the harness, which stubs the network through this
    // exact seam). Re-renders the version row's status slot.
    void setUpdateStatus (UpdateChecker::Status status,
                          const juce::String& latestVersion,
                          const juce::String& releaseUrl);
    // Harness access (same pattern as kuriBounds above).
    UpdateChecker::Status updateStatusForTest() const { return updateStatus; }
    juce::String updateStatusTextForTest() const;
    juce::Rectangle<int> updateStatusBoundsForTest() const;
    // Fix 34: layout/test access to Kuri's draw rectangle (the
    // verification harness asserts the approved About composition:
    // Kuri large at the right edge).
    juce::Rectangle<int> kuriBounds() const { return kuriRect; }

    // Fix 36: the About stack's shared geometry — paint() and
    // resized() draw from these, and the harness asserts against
    // them (same pattern as kuriBounds).
    static float titleFontSize() { return 46.0f; }
    static juce::Rectangle<int> titleBounds() { return { 32, 48, 520, 54 }; }
    static juce::Rectangle<int> midiHeadingBounds() { return { 32, 224, 560, 14 }; }
    static juce::Rectangle<int> midiLineBounds() { return { 32, 242, 668, 16 }; }
    static int linkPillHeight() { return 24; }

    // Kurisu 1.4: the skin picker band, in the free strip under
    // the MIDI line (heading 266, thumbnails 284, names 332 — the
    // stack above is untouched; only the Ko-fi button moves right
    // to clear the thumbnails, see resized()). The thumbnails are
    // 137x46: the plate's own 2288:768 aspect at a size the band
    // honestly holds. Same harness-accessor pattern as above.
    static juce::Rectangle<int> skinHeadingBounds() { return { 32, 266, 400, 12 }; }
    static juce::Rectangle<int> skinThumbBounds (int i) { return { 32 + i * 145, 284, 137, 46 }; }
    static juce::Rectangle<int> skinNameBounds (int i)  { return { 32 + i * 145, 332, 137, 12 }; }
    // Test access (harness): the thumbnail buttons themselves.
    juce::Button& skinThumb (int i) { return skinThumbs[i]; }
    bool skinThumbSelected (int i) const { return skinThumbs[i].isSelected(); }
    std::function<void()> onSkinChanged;   // the editor swaps its plate

    // Fix 37: the manual lookup, exposed for the verification
    // harness (same pattern as the geometry accessors above).
    // manualCandidates returns the local search order for the
    // EN (jp == false) or JP manual: the INSTALLER location is
    // candidate [0] — the installer is the source of truth,
    // refreshed on every install — and the per-user companion
    // folder is candidate [1], the fallback for zip/source
    // builds that never ran an installer. findLocalManual
    // returns the first candidate that exists, or an invalid
    // File if neither does.
    static juce::Array<juce::File> manualCandidates (bool jp);
    static juce::File findLocalManual (bool jp);

private:
    // Fix 36: fit both link pills to their current (language-
    // dependent) texts and place them side by side. Called from
    // resized() and again from refresh() after the texts change.
    void layoutLinkPills();
    // Kurisu 1.2 (Chris, 2026-12-20): the User Manual button. ONE
    // button follows the EN/JP toggle — JP mode opens the JP manual,
    // EN mode the EN one (chosen over two small links: cleaner, and
    // the toggle already says which language you are reading).
    // Local-first, online fallback. The installers place BOTH PDFs
    // in the companion Manuals locations below; the release attaches
    // both to the GitHub release under the same file names:
    //   Kurisu-User-Manual-EN.pdf / Kurisu-User-Manual-JP.pdf
    // Searched in order (Fix 37: installer location FIRST —
    // see manualCandidates above for the rule and its history):
    //   1. Mac: /Library/Application Support/Kurisu/Manuals/<file>
    //      Windows: <global applications dir>/Kurisu/Manuals/<file>
    //   2. <user app data>/Chris Hale/Kurisu/Manuals/<file>
    //   3. https://github.com/retr0type/kurisu-amps/releases/latest/download/<file>
    void openManual();

    HaleAudioProcessor& processorRef;
    // Fix 34: the badge is no longer drawn on the About page (the
    // approved mockup's composition has no badge; the badge.png
    // asset itself stays embedded and untouched).
    juce::Image kuriImage;    // embedded kuri.png cutout
    juce::Rectangle<int> kuriRect;   // set in resized, used in paint
    juce::TextButton closeButton { "CLOSE" };
    PillButton latestLink;   // Fix 36: was a HyperlinkButton — now the same pill as manualLink
    PillButton manualLink;   // a button, not a hyperlink: the target is local-first (see openManual)
    juce::TextButton kofiButton;
    juce::Label storyLabel, creditsLabel, versionLabel, nameplateLabel;
    // Fix 41: the update status slot on the version row — a
    // vermilion link-button when a newer release exists, a quiet
    // muted label when up to date, both invisible while the status
    // is unknown (the 1.4.0 plain version line). The checker is
    // owned here because About opening is its only trigger.
    UpdateChecker updateChecker;
    juce::TextButton updateLink;
    juce::Label updateStatusLabel;
    UpdateChecker::Status updateStatus = UpdateChecker::Status::unknown;
    juce::String updateLatestVersion, updateReleaseUrl;
    void applyUpdateStatus();   // texts, visibility, bounds (language-aware)
    // Kurisu 1.4: the skin picker (thumbnails + name labels).
    SkinThumbButton skinThumbs[HaleAudioProcessor::kNumSkins];
    juce::Label skinNameLabels[HaleAudioProcessor::kNumSkins];
    void refreshSkinPicker();   // selection outlines + localised names
};

//==============================================================================
/** Fix 13 editor, grille revised in Fix 14, realism pass in Fix 15.
    Fix 16: the faceplate is now a PHOTOREAL PLATE image (derived from
    the approved v3 badge mockup: grille, transformers, tubes with a
    static baked glow, the engraved クリス badge, panel, printed
    labels and empty knob rings — no baked knobs, readouts, buttons or
    footer). Over the plate the editor still draws the LIVE parts:
    Fix 15's vector chicken-head knobs centred on the printed rings,
    the cream push buttons / power rocker with their rectangular LEDs,
    and the LED ladder input meter. The code-drawn preset bar and
    custom-IR row above the plate are unchanged.
    Fix 17 (panel pass): the knobs grow to radius 43 and fill their
    printed rings (their own drawn arcs removed — the rings carry
    them), the push buttons become separate bevelled switches with
    panel gaps between them, the rocker gets bevel + pivot seam, and
    the knob value boxes go dark translucent with paper text.
    Fix 18 (panel corrections): knob body back to radius 39 with
    matte shading, stronger knurling and a longer, higher-contrast
    fin; cream buttons shrink to square 30x30 bodies; the rocker
    goes vertical (36x56). Value boxes unchanged from Fix 17.
    Fix 19 (knob fix): the plate's printed knob rings and knob
    labels are REMOVED (plain wood there now — the vector knobs
    fought that baked geometry at every radius). Knobs are the
    static photoreal sprite + rotating fin/hub layer from the
    look-and-feel, and the eight knob labels are code-drawn above
    the knobs, clear of their bounds. Switches, LEDs, ladder,
    preset bar, IR row and value boxes are as Fix 18 left them.
    Fix 20 (feature build): the window grows to 1100x496 for a
    two-row header. Row 1: the preset group + the IR group as
    buttons ([IR toggle] [Load IR...] [Default IR] + name label —
    the IR toggle relocated off the panel). Row 2, captioned
    groups: CALIBRATION (Calibrate button, trim readout), OUTPUT MODE
    (Mono/Stereo segmented toggle, a global rig setting), DOUBLER
    (toggle + Time mini-knob, greyed in Mono mode). The panel gains
    the CHANNEL switch in the old IR slot (with a LEAD/CLEAN state
    pill) and a ninth knob, REVERB, at the far right with its ON
    pill under the value box; the knob row respaces (centres
    274..930) and the sprite bodies shrink to radius 38. */
class HaleAudioProcessorEditor : public juce::AudioProcessorEditor,
                                 private juce::Timer,
                                 public juce::FileDragAndDropTarget
{
public:
    explicit HaleAudioProcessorEditor (HaleAudioProcessor&);
    ~HaleAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;   // Fix 28: Calibrate outline
    void resized() override;

    // Fix 28: true while the Calibrate button wears its static
    // vermilion outline (the ACTIVE channel is uncalibrated). State
    // only — the outline is drawn in paintOverChildren. Public so
    // the verification harness can assert the state machine.
    bool isCalibrateHighlighted() const { return calibHighlight; }

    // Fix 35: layout accessors so the verification harness can
    // assert the compact meter's bounds and the shifted plate
    // regions (same pattern as AboutOverlay::kuriBounds in Fix 34).
    juce::Rectangle<int> compactMeterBounds() const { return meterStripBounds; }
    // Fix 36: the meter bar's own rectangle (inside meterStripBounds)
    // so the harness can assert the centred group and that the PEAK
    // readout centres on the bar.
    juce::Rectangle<int> meterBarRegion() const { return meterBarBounds; }
    juce::Rectangle<int> grilleRegion() const { return grilleBounds; }
    juce::Rectangle<int> panelRegion() const { return panelBounds; }

    // Kurisu 1.4: the plate the paint path is currently using (the
    // verification harness asserts the skin selection against it).
    juce::Image currentPlateImage() const { return plateImage; }
    void selectPlateImage();   // plateImage := the processor's skin plate

    // Fix 41: harness access to the preset dropdown (its popup
    // structure — section headings, per-entry ids — is the feature
    // under test) and to the entries the ids currently map to.
    juce::ComboBox& presetBoxForTest() { return presetBox; }
    const juce::Array<PresetManager::PresetEntry>& presetBoxEntriesForTest() const
    {
        return presetBoxEntries;
    }

    // Kurisu 1.2: drag-and-drop preset import.
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

private:
    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    void addKnob (Knob& knob, const juce::String& paramId, const juce::String& text);
    void refreshPresetBox();
    void savePresetClicked();
    void deletePresetClicked();
    void showPresetMenu();          // Kurisu 1.2: folder / export / import
    void importPresetFiles (const juce::StringArray& files);   // Kurisu 1.2
    void showIRMenu();              // Kurisu 1.2: the folder-loader menu
    void chooseIRFolder();          // Kurisu 1.2
    void refreshIRLabel();
    void applyLanguage();           // Kurisu 1.2: EN/JP sentences (labels stay English)
    void refreshModeButtons();      // Fix 20
    void refreshUtilityStates();    // Fix 20: doubler greying (Fix 23: dynamics greying went with the knob)
    void refreshKnobDoubleClickDefaults();   // Kurisu 1.0: per-channel double-click reset
    void refreshCalibrateTooltip();          // Kurisu 1.0: per-channel calibration prompt

    void timerCallback() override;
    void drawMeterStrip (juce::Graphics&) const;   // Fix 21 (replaces the LED ladder); Fix 35: compact, in header row 2
    void mouseDown (const juce::MouseEvent&) override;   // Fix 21: click the meter = reset peak hold
    bool powerIsOn() const;

    HaleAudioProcessor& processorRef;
    PaletteLookAndFeel paletteLnf;

    // Kurisu 1.2: eight panel knobs (the Reverb knob moved to the
    // pedalboard; Boost's switch went with it).
    Knob gainKnob, lowKnob, midKnob, highKnob, resKnob, presKnob, masterKnob, gateKnob;

    // Kurisu 1.2 panel: GATE / CHANNEL push buttons only (+ POWER).
    // The plate was reprinted to match (BOOST and REVERB print is
    // gone). CHANNEL keeps its LEAD/CLEAN pill BELOW the label.
    LedSwitch channelSwitch { "CHANNEL", LedSwitch::Style::pushButton };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> channelAttachment;
    juce::Label channelPill;   // Fix 20: LEAD / CLEAN readout (below the CHANNEL label)
    LedSwitch gateSwitch  { "GATE",  LedSwitch::Style::pushButton };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> gateAttachment;
    LedSwitch powerSwitch { "POWER", LedSwitch::Style::rocker };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> powerAttachment;

    // Preset bar: one editable dropdown + floppy save + red X delete.
    juce::ComboBox presetBox;
    // Fix 41: the classified entries behind the dropdown's popup,
    // in popup order (factory group, then user group). Popup item
    // id 1 is Factory Default; entry i wears id i + 2, so a pick
    // loads its own file even when a name exists in both sections.
    juce::Array<PresetManager::PresetEntry> presetBoxEntries;
    juce::ImageButton saveButton, deleteButton;
    juce::TooltipWindow tooltipWindow { this };
    juce::Label statusLabel;   // model-load warning only; invisible otherwise
    int warnKind = 0;          // Kurisu 1.2: 0 none, 1 amp, 2 boost, 3 clean (for language re-render)
    juce::String warnDetail;

    // Custom IR row (Fix 12; Fix 20: the IR toggle lives here as a
    // button). Kurisu 1.2: the Load IR / Default IR buttons are
    // replaced by the folder loader — [Select IR...] opens the menu
    // (Default IR pinned first, then the folder tree), [IR Folder...]
    // chooses the folder.
    juce::Label irLabel;
    juce::TextButton irToggleButton { "IR ON" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> irAttachment;
    juce::TextButton irSelectButton;
    // Fix 33: irFolderButton is GONE (the Select IR menu's
    // "Choose folder..." item does the same job). StrId::irFolderButton
    // stays in Lang.h, orphaned — the table is index-ordered and must
    // never be renumbered.
    std::unique_ptr<juce::FileChooser> irChooser;
    std::unique_ptr<juce::FileChooser> presetChooser;

    // Utility row 2 (Fix 20): captioned groups
    juce::Label calibCaption, modeCaption, doublerCaption;
    juce::TextButton calibrateButton { "Calibrate" };
    bool calibHighlight = false;   // Fix 28: static outline state (the 1.0 pulse is gone)
    juce::Label versionLabel;             // Kurisu 1.0: "KURISU 1.0" header stamp
    juce::Label trimLabel;                 // trim readout; double-click to type a value
    juce::ProgressBar calibProgressBar;
    double calibProgressValue = 0.0;
    int lastCalibStatus = 0;
    bool trimTextFromTimer = false;   // guards trimLabel.onTextChange
    juce::TextButton monoButton { "MONO" }, stereoButton { "STEREO" };
    juce::TextButton doublerToggle { "ON" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> doublerAttachment;
    juce::Slider doublerSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> doublerAttachmentSlider;

    // Faceplate state (Fix 16: photoreal plate)
    juce::Rectangle<int> grilleBounds;
    juce::Rectangle<int> panelBounds;
    juce::Image plateImage;           // the CURRENT skin's plate (what paint draws)
    // Kurisu 1.4: all three skins, loaded once at construction,
    // indexed by the processor's skin ids (0 Blackout, 1 Seigaiha,
    // 2 Classic = the original embedded plate.png).
    juce::Image plateImages[HaleAudioProcessor::kNumSkins];
    // Kurisu 1.4 (badge layer): the badge is NOT baked into the
    // plates any more — paint() draws the current skin's badge
    // image over the grille, the way the About overlay draws Kuri.
    // Classic's layer is badge.png itself (the asset the plate
    // badge was always pasted from, at plate (900, 78) unscaled);
    // Blackout / Seigaiha have their own layers carrying those
    // skins' §A56 medallion treatments (smoked bronze / bright
    // bronze + gold glyph), extracted from the shipped plates.
    juce::Image badgeImage;           // the CURRENT skin's badge layer
    juce::Image badgeImages[HaleAudioProcessor::kNumSkins];

    // Fix 21: header practice buttons + the two overlays, and the
    // input meter strip state (ballistics + clip hold live here; the
    // peak-hold value itself lives in the processor, tracked on the
    // audio thread so no transient is missed between polls).
    // Kurisu 1.2: EFFECTS joins TUNER/METRONOME; PRESETS + ABOUT sit
    // in the row-2 gap; the EN/JP toggle sits in row 1.
    juce::TextButton tunerButton { "TUNER" }, metroButton { "METRONOME" };
    juce::TextButton effectsButton { "EFFECTS" };
    juce::TextButton presetsButton;
    juce::TextButton aboutButton { "ABOUT" };
    juce::TextButton langButton;
    TunerOverlay tunerOverlay;
    MetronomeOverlay metroOverlay;
    PedalsOverlay pedalsOverlay;
    AboutOverlay aboutOverlay;
    juce::Rectangle<int> meterStripBounds;
    juce::Rectangle<int> meterBarBounds;   // Fix 36: bar inside the meter bounds (see resized)
    MeterBallistics meterBallistics;  // Kurisu 1.0: bar ballistics (the peak-hold
                                      // and PEAK readout stay raw — see drawMeterStrip)
    double lastTimerStampMs = 0.0;    // Kurisu 1.0: real dt for the ballistics
    int lastChannelSeen = -1;         // Kurisu 1.0: drives the per-channel refreshes
    float lastPeakHoldLin = 0.0f;     // for clip-edge detection
    juce::int64 clipHoldUntilMs = 0;
    juce::String lastPresetName;      // for spotting MIDI Program Change loads

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HaleAudioProcessorEditor)
};
