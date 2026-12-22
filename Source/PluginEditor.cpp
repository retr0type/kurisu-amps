#include "PluginEditor.h"
#include "BinaryData.h"

//==============================================================================
// Palette (Chris's standard page scheme, dark variant)
const juce::Colour PaletteLookAndFeel::bg        (0xff171410);
const juce::Colour PaletteLookAndFeel::surface   (0xff241c15);
const juce::Colour PaletteLookAndFeel::surfaceHi (0xff33271b);
const juce::Colour PaletteLookAndFeel::paper     (0xfff5f0e8);
const juce::Colour PaletteLookAndFeel::muted     (0xffa68f76);
const juce::Colour PaletteLookAndFeel::vermilion (0xffd0603f);
const juce::Colour PaletteLookAndFeel::indigo    (0xff3d4a63);
const juce::Colour PaletteLookAndFeel::indigoHi  (0xff5a6c8f);

PaletteLookAndFeel::PaletteLookAndFeel()
{
    setColour (juce::Label::textColourId, paper);
    setColour (juce::Slider::textBoxTextColourId, paper);
    // Fix 17: value boxes go soft — deep panel brown at ~85% alpha so
    // the plate shows faintly through, paper text, thin muted outline,
    // instead of the stark near-black rectangles of Fixes 12–16.
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xd9241c15));
    setColour (juce::Slider::textBoxOutlineColourId, muted.withAlpha (0.5f));
    setColour (juce::Slider::textBoxHighlightColourId, indigo);
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff0d0a07));
    setColour (juce::ComboBox::textColourId, paper);
    setColour (juce::ComboBox::arrowColourId, paper);
    setColour (juce::ComboBox::outlineColourId, muted.withAlpha (0.35f));
    setColour (juce::ComboBox::focusedOutlineColourId, vermilion);
    setColour (juce::ComboBox::buttonColourId, surface);
    setColour (juce::PopupMenu::backgroundColourId, surface);
    setColour (juce::PopupMenu::textColourId, paper);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, indigo);
    setColour (juce::PopupMenu::highlightedTextColourId, paper);
    setColour (juce::TextButton::buttonColourId, surface);
    setColour (juce::TextButton::buttonOnColourId, indigo);
    setColour (juce::TextButton::textColourOffId, paper);
    setColour (juce::TextButton::textColourOnId, paper);
    setColour (juce::ToggleButton::textColourId, paper);
    setColour (juce::ToggleButton::tickColourId, vermilion);
    setColour (juce::ToggleButton::tickDisabledColourId, muted);
    setColour (juce::TooltipWindow::backgroundColourId, surface);
    setColour (juce::TooltipWindow::textColourId, paper);
    setColour (juce::TooltipWindow::outlineColourId, muted.withAlpha (0.4f));

    // Fix 19: the knob body sprite, embedded via BinaryData. If it
    // ever fails to load, drawRotarySlider falls back to the Fix 18
    // vector body, so a knob can never render as nothing.
    knobSprite = juce::ImageFileFormat::loadFrom (BinaryData::knobsprite_png,
                                                  (size_t) BinaryData::knobsprite_pngSize);
}

//==============================================================================
// Knob rendering (Fix 19): TWO LAYERS. Layer 1 is the photoreal knob
// body SPRITE (embedded knob-sprite.png) drawn STATIC — it never
// rotates, so its shading and highlight stay fixed like a real knob
// under fixed light (the Fix 16 spec rejected rotating photo sprites
// for exactly that reason; here only the fin rotates). Layer 2 is the
// rotating fin: the Fix 18 chicken-head blade (lengthened, high
// contrast) plus a centre hub disc (radius 0.55 R) over its root and
// the paper indicator line on the blade's outer run.
// History: Fixes 13–18 drew the body as vectors over the plate's
// PRINTED rings; at radius 34 the knob floated, at 43 it swallowed
// the rings and clipped the printed labels, at 39 it still fought
// them. Fix 19 removes the rings and labels from the plate itself
// (plain wood now) and code-draws the labels, so the knob size is
// free: body radius 41.
// Pointer check (Fix 18, still true): this routine uses ONLY the
// angle JUCE's Slider passes in (rotaryStartAngle + sliderPos *
// sweep, JUCE defaults 1.2pi..2.8pi — nothing in HALE overrides
// them), so the drawn fin angle IS the slider angle for every knob,
// Gate included. If the sprite image failed to load, the body falls
// back to the Fix 18 vector knob so a knob never renders as nothing.
void PaletteLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                           float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                                           juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (1.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
    const bool enabled = slider.isEnabled();

    const float bodyR = radius - 5.0f;   // 41 at the Fix 19 slider size; 38 at Fix 20's 88 px nine-knob row
    const float R = bodyR;

    // Drop shadow (Fix 15/18: layered ellipses fake a soft blur, so
    // the knob sits ON the panel instead of floating above a hard
    // disc)
    for (int i = 3; i >= 1; --i)
    {
        const float grow = (float) i * 1.0f;
        g.setColour (juce::Colours::black.withAlpha ((enabled ? 0.08f : 0.045f) * (float) (4 - i) / 3.0f + 0.03f));
        g.fillEllipse (centre.x - bodyR - grow, centre.y - bodyR + 2.0f - grow * 0.4f,
                       (bodyR + grow) * 2.0f, (bodyR + grow) * 2.0f);
    }

    // --- Layer 1: the static sprite body -------------------------------
    if (knobSprite.isValid())
    {
        // The sprite's knob circle sits at 1/1.015 of its half-size,
        // so draw it a touch larger to land the BODY at exactly bodyR.
        const float half = bodyR * 1.015f;
        g.setOpacity (enabled ? 1.0f : 0.55f);
        g.drawImage (knobSprite,
                     centre.x - half, centre.y - half, half * 2.0f, half * 2.0f,
                     0, 0, knobSprite.getWidth(), knobSprite.getHeight());
        g.setOpacity (1.0f);
    }
    else
    {
        // Fallback (sprite failed to load): the Fix 18 vector body —
        // matte gradient, clipped sheen, two-tone knurling, rim.
        {
            juce::ColourGradient bodyGrad (surfaceHi.brighter (0.16f), centre.x - bodyR * 0.40f, centre.y - bodyR * 0.40f,
                                           juce::Colour (0xff171008), centre.x + bodyR * 0.25f, centre.y + bodyR * 0.80f,
                                           true);
            bodyGrad.addColour (0.45, surface.brighter (0.04f));
            bodyGrad.addColour (0.78, juce::Colour (0xff1d130a));
            g.setGradientFill (bodyGrad);
        }
        g.fillEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);
        g.setColour (muted.withAlpha (enabled ? 0.5f : 0.25f));
        g.drawEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f, 1.0f);

        {
            juce::Path bodyPath;
            bodyPath.addEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);
            g.saveState();
            g.reduceClipRegion (bodyPath);
            g.setGradientFill (juce::ColourGradient (paper.withAlpha (enabled ? 0.07f : 0.03f),
                                                     centre.x - bodyR * 0.35f, centre.y - bodyR * 0.55f,
                                                     juce::Colours::transparentWhite,
                                                     centre.x + bodyR * 0.30f, centre.y + bodyR * 0.25f, true));
            g.fillEllipse (centre.x - bodyR * 0.85f, centre.y - bodyR * 1.05f, bodyR * 1.5f, bodyR * 1.1f);
            g.restoreState();
        }

        for (int i = 0; i < 24; ++i)
        {
            const float a = (float) i * juce::MathConstants<float>::twoPi / 24.0f;
            const float c = std::cos (a), s = std::sin (a);
            g.setColour (juce::Colours::black.withAlpha (enabled ? 0.6f : 0.3f));
            g.drawLine (centre.x + c * (bodyR - 3.6f), centre.y + s * (bodyR - 3.6f),
                        centre.x + c * (bodyR + 0.6f), centre.y + s * (bodyR + 0.6f), 1.6f);
            const float a2 = a + 0.035f;
            const float c2 = std::cos (a2), s2 = std::sin (a2);
            g.setColour (paper.withAlpha (enabled ? 0.22f : 0.1f));
            g.drawLine (centre.x + c2 * (bodyR - 3.6f), centre.y + s2 * (bodyR - 3.6f),
                        centre.x + c2 * (bodyR + 0.6f), centre.y + s2 * (bodyR + 0.6f), 1.1f);
        }
    }

    // --- Layer 2: the rotating fin --------------------------------------
    // Chicken-head fin: tapered wedge from hub to rim, rotated to the
    // value (Fix 18: tip extended to 0.98 R, contrast raised). Its
    // root is covered by the hub disc drawn below.
    juce::Path fin;
    fin.startNewSubPath (centre.x - 0.30f * R, centre.y + 0.10f * R);
    fin.lineTo (centre.x - 0.09f * R, centre.y - 0.98f * R);
    fin.lineTo (centre.x + 0.09f * R, centre.y - 0.98f * R);
    fin.lineTo (centre.x + 0.30f * R, centre.y + 0.10f * R);
    fin.closeSubPath();
    fin.applyTransform (juce::AffineTransform::rotation (angle, centre.x, centre.y));

    // Fin's cast shadow on the knob body (Fix 15)
    {
        auto shadow = fin;
        shadow.applyTransform (juce::AffineTransform::translation (1.4f, 2.0f));
        g.setColour (juce::Colours::black.withAlpha (enabled ? 0.35f : 0.18f));
        g.fillPath (shadow);
    }

    // Fin body: vertical gradient, lit on top (Fix 15/18 contrast)
    g.setGradientFill (juce::ColourGradient (surfaceHi.brighter (0.75f), centre.x, centre.y - R,
                                             surfaceHi.darker (0.45f), centre.x, centre.y + R * 0.3f,
                                             false));
    if (! enabled)
        g.setColour (surfaceHi.withAlpha (0.5f));
    g.fillPath (fin);
    g.setColour (muted.withAlpha (enabled ? 0.85f : 0.4f));
    g.strokePath (fin, juce::PathStrokeType (0.9f));

    // Light edge down the fin's left flank (Fix 15)
    {
        juce::Path edge;
        edge.startNewSubPath (centre.x - 0.285f * R, centre.y + 0.09f * R);
        edge.lineTo (centre.x - 0.085f * R, centre.y - 0.96f * R);
        edge.applyTransform (juce::AffineTransform::rotation (angle, centre.x, centre.y));
        g.setColour (paper.withAlpha (enabled ? 0.4f : 0.18f));
        g.strokePath (edge, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Hub disc over the fin's root (Fix 19: radius 0.55 R, so the
    // fin reads as a pointer tab emerging from a centre cap). The
    // hub itself is circular, so it is drawn unrotated; its shading
    // stays fixed with the sprite's.
    {
        const float hubR = 0.55f * R;
        juce::ColourGradient hubGrad (surfaceHi.brighter (0.30f), centre.x - hubR * 0.4f, centre.y - hubR * 0.4f,
                                      juce::Colour (0xff0d0a07), centre.x + hubR * 0.3f, centre.y + hubR * 0.8f,
                                      true);
        g.setGradientFill (hubGrad);
        g.fillEllipse (centre.x - hubR, centre.y - hubR, hubR * 2.0f, hubR * 2.0f);
        g.setColour (muted.withAlpha (enabled ? 0.55f : 0.3f));
        g.drawEllipse (centre.x - hubR, centre.y - hubR, hubR * 2.0f, hubR * 2.0f, 0.9f);
        g.setColour (paper.withAlpha (enabled ? 0.30f : 0.14f));
        g.fillEllipse (centre.x - 0.10f * R, centre.y - 0.13f * R, 0.055f * R, 0.055f * R);
    }

    // Paper indicator line on the fin's visible run, from just
    // outside the hub to the tip (Fix 18: this line is the value
    // readout — full contrast, a touch wide)
    juce::Path line;
    line.addRectangle (centre.x - 1.7f, centre.y - 0.97f * R, 3.4f, 0.36f * R);
    line.applyTransform (juce::AffineTransform::rotation (angle, centre.x, centre.y));
    g.setColour (enabled ? paper : paper.withAlpha (0.4f));
    g.fillPath (line);
}

void PaletteLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                                           bool highlighted, bool down)
{
    auto bounds = button.getLocalBounds().toFloat();
    const float boxSize = 15.0f;
    auto box = juce::Rectangle<float> (bounds.getX(), bounds.getCentreY() - boxSize * 0.5f, boxSize, boxSize);

    g.setColour (highlighted ? surfaceHi : surface);
    g.fillRoundedRectangle (box, 3.0f);
    g.setColour (muted.withAlpha (0.5f));
    g.drawRoundedRectangle (box, 3.0f, 1.0f);

    if (button.getToggleState())
    {
        g.setColour (vermilion);
        auto inner = box.reduced (3.0f);
        juce::Path tick;
        tick.startNewSubPath (inner.getX(), inner.getCentreY());
        tick.lineTo (inner.getCentreX() - 1.0f, inner.getBottom());
        tick.lineTo (inner.getRight(), inner.getY());
        g.strokePath (tick, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    g.setColour (button.findColour (juce::ToggleButton::textColourId));
    g.setFont (juce::Font (juce::FontOptions (13.0f)));
    g.drawFittedText (button.getButtonText(),
                      juce::Rectangle<int> ((int) (box.getRight() + 6.0f), bounds.getY(),
                                            bounds.getWidth() - boxSize - 6.0f, bounds.getHeight()),
                      juce::Justification::centredLeft, 1);
    ignoreUnused (down);
}

// Preset field as a small dark LCD window (Fix 13): near-black inset with
// paper text; vermilion outline only on focus (set via colour above).
void PaletteLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool isButtonDown,
                                       int buttonX, int buttonY, int buttonW, int buttonH,
                                       juce::ComboBox& box)
{
    auto bounds = juce::Rectangle<int> (0, 0, width, height).toFloat();
    g.setColour (juce::Colour (0xff0d0a07));
    g.fillRoundedRectangle (bounds, 4.0f);
    // inset top shade — the LCD sits IN the panel
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawLine (bounds.getX() + 4.0f, bounds.getY() + 1.5f, bounds.getRight() - 4.0f, bounds.getY() + 1.5f, 1.0f);
    g.setColour (PaletteLookAndFeel::paper.withAlpha (0.07f));
    g.drawLine (bounds.getX() + 4.0f, bounds.getBottom() - 1.5f, bounds.getRight() - 4.0f, bounds.getBottom() - 1.5f, 1.0f);
    g.setColour (box.hasKeyboardFocus (true) ? vermilion : muted.withAlpha (0.4f));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 4.0f, 1.0f);

    auto arrowZone = juce::Rectangle<float> ((float) buttonX, (float) buttonY, (float) buttonW, (float) buttonH);
    juce::Path arrow;
    const float cx = arrowZone.getCentreX(), cy = arrowZone.getCentreY();
    arrow.addTriangle (cx - 4.5f, cy - 2.0f, cx + 4.5f, cy - 2.0f, cx, cy + 3.5f);
    g.setColour (paper.withAlpha (isButtonDown ? 0.6f : 1.0f));
    g.fillPath (arrow);
}

void PaletteLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button,
                                               const juce::Colour& backgroundColour,
                                               bool highlighted, bool down)
{
    auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
    auto base = backgroundColour;
    if (down)       base = base.brighter (0.12f);
    else if (highlighted) base = base.brighter (0.07f);
    g.setColour (base);
    g.fillRoundedRectangle (bounds, 4.0f);
    g.setColour (muted.withAlpha (0.35f));
    g.drawRoundedRectangle (bounds, 4.0f, 1.0f);
}

//==============================================================================
// LedSwitch — cream push button / power rocker with rectangular LED above.
void LedSwitch::drawLed (juce::Graphics& g, juce::Rectangle<float> area, bool on, bool green) const
{
    // Bezel
    g.setColour (juce::Colour (0xff0a0705));
    g.fillRoundedRectangle (area.expanded (2.0f, 2.0f), 3.0f);
    g.setColour (PaletteLookAndFeel::muted.withAlpha (0.35f));
    g.drawRoundedRectangle (area.expanded (2.0f, 2.0f), 3.0f, 0.75f);

    auto inner = area.reduced (1.0f);
    if (on)
    {
        // Halo spill (Fix 15: two layers, wide-and-faint + tight-and-hot),
        // hot core, near-white centre, glass fleck. Fix 20.1: the
        // channel LED's green variant swaps the whole hue set.
        const auto halo  = green ? juce::Colour (0xff2eff6a) : juce::Colour (0xffff3524);
        const auto gradA = green ? juce::Colour (0xff8affa0) : juce::Colour (0xffff8a5f);
        const auto gradB = green ? juce::Colour (0xff07c825) : juce::Colour (0xffe82507);
        const auto fleck = green ? juce::Colour (0xffd2ffc2) : juce::Colour (0xffffd9c2);
        g.setColour (halo.withAlpha (0.13f));
        g.fillRoundedRectangle (area.expanded (9.0f, 6.5f), 7.0f);
        g.setColour (halo.withAlpha (0.30f));
        g.fillRoundedRectangle (area.expanded (5.0f, 4.0f), 5.0f);
        g.setGradientFill (juce::ColourGradient (gradA, inner.getCentreX(), inner.getY(),
                                                 gradB, inner.getCentreX(), inner.getBottom(),
                                                 false));
        g.fillRoundedRectangle (inner, 2.0f);
        g.setColour (fleck.withAlpha (0.55f));
        g.fillEllipse (inner.getCentreX() - 4.0f, inner.getCentreY() - 1.8f, 8.0f, 3.6f);
        g.setColour (juce::Colours::white.withAlpha (0.75f));
        g.fillEllipse (inner.getX() + 3.0f, inner.getY() + 1.5f, 5.0f, 2.2f);
    }
    else
    {
        g.setColour (juce::Colour (0xff471009));   // dark red, unlit
        g.fillRoundedRectangle (inner, 2.0f);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.drawLine (inner.getX() + 2.0f, inner.getY() + 1.5f, inner.getRight() - 2.0f, inner.getY() + 1.5f, 1.0f);
    }
}

void LedSwitch::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const bool on = getToggleState();
    const bool pressed = on || isDown();

    // Rectangular LED window above the switch. Fix 20.1: in channel
    // style the LED never goes dark — red on LEAD (toggle off), green
    // on CLEAN (toggle on).
    const auto ledArea = juce::Rectangle<float> (bounds.getCentreX() - 13.0f, bounds.getY() + 2.0f, 26.0f, 10.0f);
    if (channelStyle)
        drawLed (g, ledArea, true, on);
    else
        drawLed (g, ledArea, on);

    // Fix 17: the body was inset to 58 px wide inside the 76 px
    // component so neighbours stopped merging into one slab.
    // Fix 18 (Chris's call from his Fix 17 screenshot): the cream
    // buttons shrink to about half size and go SQUARE — a 30x30 body
    // with a 4 px corner, centred in the unchanged full-size component
    // (the click area does NOT shrink). The rocker becomes a vertical
    // rectangle, 36 wide x 56 tall, centred on the same point the old
    // 58x76 body was centred on.
    // Kurisu 1.0: four push buttons now share the left cluster in
    // narrower (48 px) components, so the drawn body shrinks a touch
    // more, to 28x28 — same centre height as before.
    juce::Rectangle<float> body;
    float corner = 6.0f;
    if (style == Style::pushButton)
    {
        body = juce::Rectangle<float> (bounds.getCentreX() - 14.0f, bounds.getY() + 45.0f, 28.0f, 28.0f);
        corner = 4.0f;
    }
    else
    {
        body = juce::Rectangle<float> (bounds.getCentreX() - 18.0f, bounds.getY() + 32.0f, 36.0f, 56.0f);
        corner = 5.0f;
    }

    // Drop shadow (Fix 15: wide faint layer under a tighter darker one)
    g.setColour (juce::Colours::black.withAlpha (0.16f));
    g.fillRoundedRectangle (body.expanded (2.5f, 1.5f).translated (0.0f, 3.5f), corner + 2.0f);
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.fillRoundedRectangle (body.translated (0.0f, 2.5f), corner);

    if (style == Style::pushButton)
    {
        // Cream push button, darker + inset when engaged
        const auto top = pressed ? juce::Colour (0xffe9dcc0) : juce::Colour (0xfff6ecd6);
        const auto bot = pressed ? juce::Colour (0xffc9b18a) : juce::Colour (0xffd8c5a2);
        g.setGradientFill (juce::ColourGradient (top, body.getX(), body.getY(),
                                                 bot, body.getX(), body.getBottom(), false));
        g.fillRoundedRectangle (body, corner);

        // Fix 15: top sheen + bottom shade, clipped to the button face,
        // so it reads as a lit plastic cap rather than a flat tile. The
        // sheen halves when the button is pressed in.
        {
            juce::Path clip;
            clip.addRoundedRectangle (body, corner);
            g.saveState();
            g.reduceClipRegion (clip);
            g.setGradientFill (juce::ColourGradient (
                juce::Colours::white.withAlpha (pressed ? 0.10f : 0.22f), body.getX(), body.getY(),
                juce::Colours::transparentWhite, body.getX(), body.getCentreY(), false));
            g.fillRect (body);
            g.setGradientFill (juce::ColourGradient (
                juce::Colours::transparentBlack, body.getX(), body.getCentreY(),
                juce::Colours::black.withAlpha (0.18f), body.getX(), body.getBottom(), false));
            g.fillRect (body);
            g.restoreState();
        }

        g.setColour (juce::Colour (0xff6b5636).withAlpha (0.85f));
        g.drawRoundedRectangle (body, corner, 1.0f);
        if (pressed)
        {
            g.setColour (juce::Colours::black.withAlpha (0.18f));
            g.drawLine (body.getX() + 5.0f, body.getY() + 2.0f, body.getRight() - 5.0f, body.getY() + 2.0f, 2.0f);
        }
        else
        {
            g.setColour (juce::Colours::white.withAlpha (0.35f));
            g.drawLine (body.getX() + 5.0f, body.getY() + 2.0f, body.getRight() - 5.0f, body.getY() + 2.0f, 1.5f);
        }

        // Fix 17: bottom shadow bevel — a dark edge along the lower
        // rim (with a faint catch-light just above it) so the switch
        // reads as a raised physical cap, not a flat tile.
        g.setColour (juce::Colours::black.withAlpha (pressed ? 0.28f : 0.22f));
        g.drawLine (body.getX() + 5.0f, body.getBottom() - 2.0f, body.getRight() - 5.0f, body.getBottom() - 2.0f, 2.0f);
        g.setColour (juce::Colours::white.withAlpha (pressed ? 0.05f : 0.12f));
        g.drawLine (body.getX() + 5.0f, body.getBottom() - 4.5f, body.getRight() - 5.0f, body.getBottom() - 4.5f, 1.0f);
    }
    else
    {
        // POWER rocker: dark body, I/O marks, the engaged half sits deeper
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2b2119), body.getX(), body.getY(),
                                                 juce::Colour (0xff171008), body.getX(), body.getBottom(), false));
        g.fillRoundedRectangle (body, corner);

        // Fix 17: bevel treatment to match the push buttons — a top
        // sheen and a bottom shade, clipped to the rocker face.
        {
            juce::Path clip;
            clip.addRoundedRectangle (body, corner);
            g.saveState();
            g.reduceClipRegion (clip);
            g.setGradientFill (juce::ColourGradient (
                juce::Colours::white.withAlpha (0.14f), body.getX(), body.getY(),
                juce::Colours::transparentWhite, body.getX(), body.getCentreY(), false));
            g.fillRect (body);
            g.setGradientFill (juce::ColourGradient (
                juce::Colours::transparentBlack, body.getX(), body.getCentreY(),
                juce::Colours::black.withAlpha (0.30f), body.getX(), body.getBottom(), false));
            g.fillRect (body);
            g.restoreState();
        }

        g.setColour (PaletteLookAndFeel::muted.withAlpha (0.55f));
        g.drawRoundedRectangle (body, corner, 1.0f);
        // Fix 17: top highlight edge + bottom shadow bevel
        g.setColour (juce::Colours::white.withAlpha (0.22f));
        g.drawLine (body.getX() + 5.0f, body.getY() + 2.0f, body.getRight() - 5.0f, body.getY() + 2.0f, 1.5f);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.drawLine (body.getX() + 5.0f, body.getBottom() - 2.0f, body.getRight() - 5.0f, body.getBottom() - 2.0f, 2.0f);

        auto half = body.withHeight (body.getHeight() * 0.5f);
        if (on) half.setY (body.getCentreY());
        g.setColour (juce::Colours::black.withAlpha (0.30f));
        g.fillRoundedRectangle (half.reduced (3.0f), 4.0f);

        // Fix 17: pivot seam across the middle — a real rocker hinges here
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawLine (body.getX() + 4.0f, body.getCentreY(), body.getRight() - 4.0f, body.getCentreY(), 1.2f);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.drawLine (body.getX() + 4.0f, body.getCentreY() + 1.4f, body.getRight() - 4.0f, body.getCentreY() + 1.4f, 1.0f);

        g.setColour (PaletteLookAndFeel::paper.withAlpha (0.9f));
        g.setFont (juce::Font (juce::FontOptions (13.0f).withStyle ("Bold")));
        g.drawText ("I", juce::Rectangle<int> ((int) body.getX(), (int) body.getY() + 7,
                                               (int) body.getWidth(), 16),
                    juce::Justification::centred, false);
        g.drawEllipse (body.getCentreX() - 5.0f, body.getBottom() - 22.0f, 10.0f, 10.0f, 1.6f);
    }

    if (hasKeyboardFocus (true))
    {
        g.setColour (PaletteLookAndFeel::vermilion.withAlpha (0.8f));
        g.drawRoundedRectangle (body.expanded (2.0f), corner + 2.0f, 1.0f);
    }

    // Fix 16: no text label under the switch — BOOST / GATE /
    // REVERB / CHANNEL / POWER are printed on the plate itself
    // (Fix 20 plate edit swapped the third label from IR to CHANNEL;
    // Kurisu 1.0 reprinted the row for the four-button layout).
}

// (Kurisu 1.0: the Fix 20 PillToggle class is gone with the pill it
// drew — the Reverb toggle is a cream LedSwitch in the panel row now.)

//==============================================================================
// Small vector-drawn icons for the preset bar (Fix 7), rendered once into
// images: a floppy disk for save, a red X for delete.
static juce::Image makeFloppyImage()
{
    juce::Image img (juce::Image::ARGB, 24, 24, true);
    juce::Graphics g (img);
    const auto body = PaletteLookAndFeel::paper;
    const auto dark = PaletteLookAndFeel::surface;
    g.setColour (body);
    g.fillRoundedRectangle (3.0f, 2.0f, 18.0f, 20.0f, 2.0f);
    g.setColour (dark);
    g.fillRect (7.0f, 2.0f, 10.0f, 8.0f);
    g.setColour (body);
    g.fillRect (13.5f, 3.5f, 2.5f, 5.0f);
    g.setColour (PaletteLookAndFeel::muted);
    g.fillRect (6.0f, 13.0f, 12.0f, 9.0f);
    g.setColour (dark);
    g.drawHorizontalLine (16, 7.5f, 16.5f);
    g.drawHorizontalLine (19, 7.5f, 16.5f);
    return img;
}

static juce::Image makeXImage()
{
    juce::Image img (juce::Image::ARGB, 24, 24, true);
    juce::Graphics g (img);
    g.setColour (PaletteLookAndFeel::vermilion);
    juce::Path p;
    p.startNewSubPath (6.0f, 6.0f);
    p.lineTo (18.0f, 18.0f);
    p.startNewSubPath (18.0f, 6.0f);
    p.lineTo (6.0f, 18.0f);
    g.strokePath (p, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved,
                                           juce::PathStrokeType::rounded));
    return img;
}

//==============================================================================
HaleAudioProcessorEditor::HaleAudioProcessorEditor (HaleAudioProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p), calibProgressBar (calibProgressValue),
      tunerOverlay (p), metroOverlay (p), pedalsOverlay (p), aboutOverlay (p)
{
    setLookAndFeel (&paletteLnf);

    // Fix 16: the photoreal faceplate, embedded via BinaryData.
    // Kurisu 1.4: all three skins load once; selectPlateImage()
    // points plateImage at the processor's current skin (Blackout
    // until state says otherwise), falling back to Classic if the
    // chosen plate ever fails to load.
    plateImages[HaleAudioProcessor::kSkinBlackout]
        = juce::ImageFileFormat::loadFrom (BinaryData::plateblackout_png,
                                           (size_t) BinaryData::plateblackout_pngSize);
    plateImages[HaleAudioProcessor::kSkinSeigaiha]
        = juce::ImageFileFormat::loadFrom (BinaryData::plateseigaiha_png,
                                           (size_t) BinaryData::plateseigaiha_pngSize);
    plateImages[HaleAudioProcessor::kSkinClassic]
        = juce::ImageFileFormat::loadFrom (BinaryData::plate_png,
                                           (size_t) BinaryData::plate_pngSize);
    // Kurisu 1.4 (badge layer): the plates are badgeless now; each
    // skin's badge is its own image, drawn over the grille by
    // paint(). All three are extracted from the master plates
    // (A59: full raised rim; the old badge.png alpha clipped it).
    badgeImages[HaleAudioProcessor::kSkinBlackout]
        = juce::ImageFileFormat::loadFrom (BinaryData::badgeblackout_png,
                                           (size_t) BinaryData::badgeblackout_pngSize);
    badgeImages[HaleAudioProcessor::kSkinSeigaiha]
        = juce::ImageFileFormat::loadFrom (BinaryData::badgeseigaiha_png,
                                           (size_t) BinaryData::badgeseigaiha_pngSize);
    badgeImages[HaleAudioProcessor::kSkinClassic]
        = juce::ImageFileFormat::loadFrom (BinaryData::badgeclassic_png,
                                           (size_t) BinaryData::badgeclassic_pngSize);
    selectPlateImage();
    aboutOverlay.onSkinChanged = [this] { selectPlateImage(); repaint(); };

    if (! processorRef.modelLoaded() || ! processorRef.boostLoaded() || ! processorRef.cleanLoaded())
    {
        // Kurisu 1.2: the warning is a sentence — it localises with
        // the EN/JP toggle (re-rendered by applyLanguage).
        if (! processorRef.modelLoaded())
        {
            warnKind = 1;
            warnDetail = processorRef.getModelLoadError();
        }
        else if (! processorRef.boostLoaded())
        {
            warnKind = 2;
            warnDetail = processorRef.getBoostLoadError();
        }
        else
        {
            warnKind = 3;
            warnDetail = processorRef.getCleanLoadError();
        }
        statusLabel.setColour (juce::Label::textColourId, PaletteLookAndFeel::vermilion);
        statusLabel.setJustificationType (juce::Justification::centredRight);
        statusLabel.setFont (juce::Font (juce::FontOptions (11.0f)));
        addAndMakeVisible (statusLabel);
    }

    addKnob (gainKnob,   "gain",     "Gain");
    addKnob (lowKnob,    "low",      "Low");
    addKnob (midKnob,    "mid",      "Mid");
    addKnob (highKnob,   "high",     "High");
    addKnob (resKnob,    "resonance","Resonance");
    addKnob (presKnob,   "presence", "Presence");
    addKnob (masterKnob, "master",   "Master");
    addKnob (gateKnob,   "gate",     "Gate");
    gateKnob.slider.textFromValueFunction = [] (double v) { return juce::String (v, 0) + " %"; };
    gateKnob.slider.valueFromTextFunction = [] (const juce::String& s) { return s.getDoubleValue(); };
    // Kurisu 1.2: the Reverb knob moved to the pedalboard (REVERB
    // pedal, Level). The panel keeps eight knobs.

    addAndMakeVisible (gateSwitch);
    gateAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processorRef.apvts, "gateon", gateSwitch);

    // Fix 20: CHANNEL switch, with the LEAD/CLEAN state pill
    // (refreshed from the parameter in the timer — presets can flip
    // the channel too). Kurisu 1.0: the pill sits BELOW the printed
    // CHANNEL label (see resized()).
    channelPill.setText ("LEAD", juce::dontSendNotification);
    channelPill.setJustificationType (juce::Justification::centred);
    channelPill.setFont (juce::Font (juce::FontOptions (10.0f).withStyle ("Bold")));
    channelPill.setColour (juce::Label::backgroundColourId, juce::Colour (0xff0d0a07));
    channelPill.setColour (juce::Label::textColourId, PaletteLookAndFeel::paper);
    channelPill.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (channelPill);

    addAndMakeVisible (channelSwitch);
    channelSwitch.channelStyle = true;   // Fix 20.1: red LEAD / green CLEAN LED
    channelAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processorRef.apvts, "channel", channelSwitch);

    addAndMakeVisible (powerSwitch);
    powerAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processorRef.apvts, "power", powerSwitch);

    // --- preset bar: one editable dropdown + floppy save + red X delete --
    addAndMakeVisible (presetBox);
    presetBox.setEditableText (true);
    presetBox.setTextWhenNothingSelected ("Factory Default");
    presetBox.setTooltip ("Pick a preset to load it, or type a name and save");
    presetBox.onChange = [this]
    {
        // Fix 41: a popup pick carries its entry's id — load THAT
        // entry, so a factory preset and a user preset sharing a
        // name each load their own file. Typed text (no entry id)
        // keeps the name-based load, where the user copy wins.
        const int id = presetBox.getSelectedId();
        if (id >= 2 && id - 2 < presetBoxEntries.size())
        {
            processorRef.presetManager.loadPresetEntry (presetBoxEntries[id - 2]);
            return;
        }
        const auto name = presetBox.getText().trim();
        if (name == PresetManager::factoryDefaultName
            || processorRef.presetManager.getPresetNames().contains (name))
            processorRef.presetManager.loadPreset (name);
    };

    const auto floppy = makeFloppyImage();
    saveButton.setImages (false, true, true, floppy, 1.0f, {}, floppy, 0.75f, {}, floppy, 1.0f, {});
    saveButton.setTooltip ("Save preset");
    saveButton.onClick = [this] { savePresetClicked(); };
    addAndMakeVisible (saveButton);

    const auto xImg = makeXImage();
    deleteButton.setImages (false, true, true, xImg, 1.0f, {}, xImg, 0.75f, {}, xImg, 1.0f, {});
    deleteButton.setTooltip ("Delete preset");
    deleteButton.onClick = [this] { deletePresetClicked(); };
    addAndMakeVisible (deleteButton);

    refreshPresetBox();

    // --- custom IR row ----------------------------------------------------
    // Fix 33: the label's row-1 slot narrowed (PRESETS moved up beside
    // it), so the font steps down to keep "Cab IR: Built-in" whole.
    // Fix 34: the slot is 200 px wide again and the label is sized so
    // fitted text is capped at ONE line (see resized()) — longer
    // user-IR names ellipsise on that line (Chris accepted). The
    // border is zeroed so the fitted-text area is the full bounds:
    // no inset eating into the line cap or the usable width.
    irLabel.setFont (juce::Font (juce::FontOptions (12.0f)));
    irLabel.setBorderSize (juce::BorderSize<int> (0));
    irLabel.setColour (juce::Label::textColourId, PaletteLookAndFeel::paper);
    addAndMakeVisible (irLabel);
    refreshIRLabel();

    // Fix 20: the IR toggle relocated here from the panel, styled as
    // a button like its row-mates; the button text shows the state
    // (refreshed in the timer). The `iron` parameter is unchanged.
    irToggleButton.setClickingTogglesState (true);
    addAndMakeVisible (irToggleButton);
    irAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processorRef.apvts, "iron", irToggleButton);

    // Kurisu 1.2: the folder loader replaces the Load IR / Default IR
    // buttons. [Select IR...] opens the menu (Default IR pinned
    // first, then the chosen folder's top-level files, rescanned on
    // open) and its last item picks the folder.
    // Fix 33: the standalone [IR Folder...] button is REMOVED — it
    // did exactly what the menu's "Choose folder..." item does.
    irSelectButton.onClick = [this] { showIRMenu(); };
    addAndMakeVisible (irSelectButton);

    // Kurisu 1.2: PRESETS menu button (folder / export / import) and
    // ABOUT button in the row-2 gap; the EN/JP toggle in row 1. The
    // language button shows the language it switches TO.
    presetsButton.onClick = [this] { showPresetMenu(); };
    addAndMakeVisible (presetsButton);
    aboutButton.onClick = [this]
    {
        // Fix 33: toggle — clicking ABOUT while About is open closes
        // it, exactly like its Close button.
        if (aboutOverlay.isVisible())
        {
            aboutOverlay.setVisible (false);
            return;
        }
        tunerOverlay.setVisible (false);
        processorRef.setTunerActive (false);
        metroOverlay.setVisible (false);
        pedalsOverlay.setVisible (false);
        aboutOverlay.refresh();
        aboutOverlay.setVisible (true);
        aboutOverlay.toFront (true);
    };
    addAndMakeVisible (aboutButton);
    langButton.onClick = [this]
    {
        processorRef.setLanguageJP (! processorRef.isLanguageJP());
        applyLanguage();
    };
    addAndMakeVisible (langButton);

    // --- utility row 2 (Fix 20) ------------------------------------------
    auto setupCaption = [] (juce::Label& l, const juce::String& text)
    {
        l.setText (text, juce::dontSendNotification);
        l.setFont (juce::Font (juce::FontOptions (9.0f).withStyle ("Bold")));
        l.setColour (juce::Label::textColourId, PaletteLookAndFeel::muted);
        l.setJustificationType (juce::Justification::centredLeft);
    };
    setupCaption (calibCaption,   "CALIBRATION");
    setupCaption (modeCaption,    "OUTPUT MODE");
    setupCaption (doublerCaption, "DOUBLER");
    addAndMakeVisible (calibCaption);
    addAndMakeVisible (modeCaption);
    addAndMakeVisible (doublerCaption);

    // Kurisu 1.0: the tooltip carries the per-channel playing
    // prompt (refreshed on channel change — see refreshCalibrateTooltip).
    // Fix 28: the button wears a static vermilion outline while the
    // active channel is uncalibrated (see timerCallback) — the 1.0
    // pulse animation is gone (Chris's call: it verified in the
    // harness twice and never appeared on his Mac, twice).
    refreshCalibrateTooltip();
    calibrateButton.onClick = [this] { processorRef.startCalibration(); };
    addAndMakeVisible (calibrateButton);

    // Kurisu 1.0: visible version stamp, far right of header row 1 —
    // a stale copy can never again silently pretend to be current
    // (the Fix 9-era stale-standalone lesson).
    // Fix 38: the version comes from CMake's PROJECT_VERSION via
    // KURISU_VERSION_STRING — never a literal (a hand-typed stamp
    // is a stale stamp waiting for its release).
    versionLabel.setText ("KURISU " KURISU_VERSION_STRING, juce::dontSendNotification);
    versionLabel.setFont (juce::Font (juce::FontOptions (10.0f).withStyle ("Bold")));
    versionLabel.setColour (juce::Label::textColourId, PaletteLookAndFeel::muted);
    versionLabel.setJustificationType (juce::Justification::centredRight);
    versionLabel.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (versionLabel);

    // Trim readout: shows the calibration result; double-click to
    // type a manual value in dB (the manual-nudge path — a full
    // slider would break the approved utility-row layout).
    trimLabel.setText ("0.0 dB", juce::dontSendNotification);
    trimLabel.setJustificationType (juce::Justification::centred);
    trimLabel.setFont (juce::Font (juce::FontOptions (12.0f).withStyle ("Bold")));
    trimLabel.setColour (juce::Label::backgroundColourId, PaletteLookAndFeel::surface);
    trimLabel.setColour (juce::Label::outlineColourId, PaletteLookAndFeel::muted.withAlpha (0.5f));
    trimLabel.setEditable (false, true, false);
    addAndMakeVisible (trimLabel);
    trimLabel.onTextChange = [this]
    {
        // Only a committed USER edit counts: the timer's own readouts
        // ("No signal", "Calibrating 42 %", the formatted trim) must
        // never be parsed back into a trim value.
        if (trimTextFromTimer || trimLabel.isBeingEdited())
            return;
        const auto v = trimLabel.getText().getDoubleValue();
        if (std::abs (v - (double) processorRef.getInputTrimDb()) > 0.001)
            processorRef.setInputTrimDb ((float) v);
    };

    calibProgressBar.setColour (juce::ProgressBar::backgroundColourId, PaletteLookAndFeel::surface);
    calibProgressBar.setColour (juce::ProgressBar::foregroundColourId, PaletteLookAndFeel::vermilion);
    calibProgressBar.setPercentageDisplay (false);
    calibProgressBar.setVisible (false);
    addAndMakeVisible (calibProgressBar);

    monoButton.setClickingTogglesState (true);
    stereoButton.setClickingTogglesState (true);
    monoButton.setConnectedEdges (juce::Button::ConnectedOnRight);
    stereoButton.setConnectedEdges (juce::Button::ConnectedOnLeft);
    monoButton.onClick   = [this] { processorRef.setStereoMode (false); refreshModeButtons(); };
    stereoButton.onClick = [this] { processorRef.setStereoMode (true);  refreshModeButtons(); };
    addAndMakeVisible (monoButton);
    addAndMakeVisible (stereoButton);
    refreshModeButtons();

    doublerToggle.setClickingTogglesState (true);
    addAndMakeVisible (doublerToggle);
    doublerAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processorRef.apvts, "doubon", doublerToggle);

    doublerSlider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    doublerSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 54, 22);
    doublerSlider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xd9241c15));
    doublerSlider.setColour (juce::Slider::textBoxTextColourId, PaletteLookAndFeel::paper);
    doublerSlider.setColour (juce::Slider::textBoxOutlineColourId, PaletteLookAndFeel::muted.withAlpha (0.5f));
    addAndMakeVisible (doublerSlider);
    doublerAttachmentSlider = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processorRef.apvts, "doubtime", doublerSlider);
    // Fix 33: the value reads "7.0 ms" (Chris) — display only, via
    // the slider's text suffix (typed entry still parses; the
    // parameter itself is unchanged, still plain milliseconds).
    // updateText() forces the already-created value box to pick the
    // suffix up now instead of on the first drag.
    doublerSlider.setTextValueSuffix (" ms");
    doublerSlider.updateText();

    refreshUtilityStates();

    // --- Fix 21: practice buttons + overlays ------------------------------
    tunerButton.onClick = [this]
    {
        // Fix 33: toggle — clicking TUNER while the tuner is open
        // closes it, with the same cleanup as its Close button.
        if (tunerOverlay.isVisible())
        {
            tunerOverlay.setVisible (false);
            processorRef.setTunerActive (false);
            return;
        }
        metroOverlay.setVisible (false);
        pedalsOverlay.setVisible (false);
        aboutOverlay.setVisible (false);
        tunerOverlay.resetDisplay();   // Fix 26: no gliding in from a stale reading
        tunerOverlay.setVisible (true);
        tunerOverlay.toFront (true);
        processorRef.setTunerActive (true);
    };
    addAndMakeVisible (tunerButton);

    metroButton.setTooltip ("Metronome");
    metroButton.onClick = [this]
    {
        // Fix 33: toggle — clicking METRONOME while it is open closes it.
        if (metroOverlay.isVisible())
        {
            metroOverlay.setVisible (false);
            return;
        }
        if (tunerOverlay.isVisible())
        {
            tunerOverlay.setVisible (false);
            processorRef.setTunerActive (false);
        }
        pedalsOverlay.setVisible (false);
        aboutOverlay.setVisible (false);
        metroOverlay.setVisible (true);
        metroOverlay.toFront (true);
    };
    addAndMakeVisible (metroButton);

    // Kurisu 1.2: EFFECTS joins TUNER/METRONOME in the header.
    effectsButton.onClick = [this]
    {
        // Fix 33: toggle — clicking EFFECTS while the board is open closes it.
        if (pedalsOverlay.isVisible())
        {
            pedalsOverlay.setVisible (false);
            return;
        }
        if (tunerOverlay.isVisible())
        {
            tunerOverlay.setVisible (false);
            processorRef.setTunerActive (false);
        }
        metroOverlay.setVisible (false);
        aboutOverlay.setVisible (false);
        pedalsOverlay.refresh();
        pedalsOverlay.setVisible (true);
        pedalsOverlay.toFront (true);
    };
    addAndMakeVisible (effectsButton);

    tunerOverlay.onClose = [this]
    {
        tunerOverlay.setVisible (false);
        processorRef.setTunerActive (false);
    };
    metroOverlay.onClose = [this] { metroOverlay.setVisible (false); };
    pedalsOverlay.onClose = [this] { pedalsOverlay.setVisible (false); };
    aboutOverlay.onClose = [this] { aboutOverlay.setVisible (false); };
    addChildComponent (tunerOverlay);
    addChildComponent (metroOverlay);
    addChildComponent (pedalsOverlay);
    addChildComponent (aboutOverlay);

    // Kurisu 1.0: point the knob double-click resets at the starting
    // channel's defaults (the timer re-points them on every channel
    // change after this).
    refreshKnobDoubleClickDefaults();
    lastChannelSeen = processorRef.getActiveChannelIndex();

    // Kurisu 1.2: all sentence-bearing texts in one place.
    applyLanguage();

    lastPresetName = processorRef.presetManager.getCurrentPresetName();

    // Fix 21: 1100x542 — a 46 px input-meter strip joins the header
    // (Fix 20 was 1100x496 with the two header rows).
    // Fix 27: panel squeezed ~25% -> 1100x497 (see resized()).
    // Fix 35: the strip is gone (meter compacted into row 2) -> 1100x451.
    setSize (1100, 451);
    startTimerHz (30);
}

HaleAudioProcessorEditor::~HaleAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

//==============================================================================
// Kurisu 1.4: point the paint path at the processor's skin plate.
// Classic is the fallback of last resort (it is the plate every
// build since Fix 16 has shipped); if even that failed to load,
// paint() keeps its long-standing flat-surface fallback.
void HaleAudioProcessorEditor::selectPlateImage()
{
    const int skin = juce::jlimit (0, HaleAudioProcessor::kNumSkins - 1,
                                   processorRef.getSkin());
    plateImage = plateImages[skin];
    if (! plateImage.isValid())
        plateImage = plateImages[HaleAudioProcessor::kSkinClassic];
    badgeImage = badgeImages[skin];
    if (! badgeImage.isValid())
        badgeImage = badgeImages[HaleAudioProcessor::kSkinClassic];
}

void HaleAudioProcessorEditor::addKnob (Knob& knob, const juce::String& paramId,
                                        const juce::String& text)
{
    knob.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    knob.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 56, 18);
    // Fix 17: pin the soft value-box colours on the slider itself as
    // well as the look-and-feel, so the box renders the same however
    // the look-and-feel propagates to the text editor.
    knob.slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xd9241c15));
    knob.slider.setColour (juce::Slider::textBoxTextColourId, PaletteLookAndFeel::paper);
    knob.slider.setColour (juce::Slider::textBoxOutlineColourId, PaletteLookAndFeel::muted.withAlpha (0.5f));
    knob.slider.textFromValueFunction = [] (double v) { return juce::String (v, 1); };
    knob.slider.valueFromTextFunction = [] (const juce::String& t) { return t.getDoubleValue(); };
    addAndMakeVisible (knob.slider);

    // Fix 19: the plate no longer prints the knob labels, so the
    // editor draws them again — ALLCAPS like the plate's surviving
    // BOOST / GATE / IR / POWER print, positioned in resized() above
    // each knob, clear of the knob bounds (the printed labels sat
    // low enough for the Fix 17/18 knobs to clip them).
    knob.label.setText (text.toUpperCase(), juce::dontSendNotification);
    knob.label.setJustificationType (juce::Justification::centred);
    knob.label.setColour (juce::Label::textColourId, PaletteLookAndFeel::paper);
    knob.label.setFont (juce::Font (juce::FontOptions (13.0f).withStyle ("Bold")));
    addAndMakeVisible (knob.label);

    knob.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processorRef.apvts, paramId, knob.slider);
}

void HaleAudioProcessorEditor::refreshPresetBox()
{
    // Fix 41: the popup groups presets under two section headings
    // — Factory Presets (Factory Default first, then the factory
    // files) and User Presets (saves + imports). The box stays
    // editable: typing a name and saving works exactly as before.
    // The User heading is omitted while there are no user presets
    // (an empty headed section reads as a bug); Factory always
    // shows. Entry i wears id i + 2 (id 1 is Factory Default), and
    // presetBoxEntries stays index-aligned with those ids.
    const auto current = processorRef.presetManager.getCurrentPresetName();
    const bool jp = processorRef.isLanguageJP();
    presetBoxEntries = processorRef.presetManager.getPresetEntries();
    presetBox.clear (juce::dontSendNotification);
    presetBox.addSectionHeading (L (StrId::presetSectionFactory, jp));
    presetBox.addItem (PresetManager::factoryDefaultName, 1);
    int id = 2;
    bool userHeadingShown = false;
    for (const auto& entry : presetBoxEntries)
    {
        if (! entry.isFactory && ! userHeadingShown)
        {
            presetBox.addSectionHeading (L (StrId::presetSectionUser, jp));
            userHeadingShown = true;
        }
        presetBox.addItem (entry.name, id++);
    }
    presetBox.setText (current, juce::dontSendNotification);
    // Fix 41: setText() selects the FIRST item whose text matches,
    // so with a shadowed name it would point the selection at the
    // factory entry even when the user copy is the loaded one (and
    // a later pick of the factory entry would then compare equal
    // and never fire). Re-point the selection at the entry the
    // manager says is current.
    int selectId = 0;
    if (current == PresetManager::factoryDefaultName)
        selectId = 1;
    else
    {
        const bool wantFactory = processorRef.presetManager.currentPresetIsFactory();
        for (int i = 0; i < presetBoxEntries.size() && selectId == 0; ++i)
            if (presetBoxEntries[i].name == current
                && presetBoxEntries[i].isFactory == wantFactory)
                selectId = i + 2;
        for (int i = 0; i < presetBoxEntries.size() && selectId == 0; ++i)
            if (presetBoxEntries[i].name == current)
                selectId = i + 2;
    }
    if (selectId != 0)
        presetBox.setSelectedId (selectId, juce::dontSendNotification);
}

void HaleAudioProcessorEditor::savePresetClicked()
{
    auto name = presetBox.getText().trim();
    if (name.isEmpty() || name == PresetManager::factoryDefaultName)
        name = processorRef.presetManager.getCurrentPresetName();
    if (processorRef.presetManager.savePreset (name))
        refreshPresetBox();
}

void HaleAudioProcessorEditor::deletePresetClicked()
{
    const auto name = presetBox.getText().trim();
    // Fix 33: deleting a preset used to be instant — one misclick on
    // the X erased a dialled-in preset. Ask first (localised, like
    // the import-exists prompt). Factory Default is undeletable and
    // stays a silent no-op, exactly as before.
    if (name.isEmpty() || name == PresetManager::factoryDefaultName)
    {
        if (processorRef.presetManager.deletePreset (name))
            refreshPresetBox();
        return;
    }
    const bool jp = processorRef.isLanguageJP();
    auto* alert = new juce::AlertWindow (
        L (StrId::deleteConfirmTitle, jp),
        "'" + name + "'" + L (StrId::deleteConfirmBody, jp),
        juce::AlertWindow::QuestionIcon);
    alert->addButton (L (StrId::deleteConfirmButton, jp), 1,
                      juce::KeyPress (juce::KeyPress::returnKey));
    alert->addButton (L (StrId::cancel, jp), 0,
                      juce::KeyPress (juce::KeyPress::escapeKey));
    // Fix 38: the callback can fire after this editor is gone (the
    // host may close the plugin window while the modal dialog is
    // up), so it must never dereference a raw `this`. The
    // SafePointer nulls itself when the editor is destroyed, and
    // the dismissal then simply does nothing.
    juce::Component::SafePointer<HaleAudioProcessorEditor> safeThis (this);
    alert->enterModalState (true, juce::ModalCallbackFunction::create (
        [safeThis, name] (int chosen)
        {
            auto* self = safeThis.getComponent();
            if (self != nullptr && chosen == 1
                && self->processorRef.presetManager.deletePreset (name))
                self->refreshPresetBox();
        }), true);
}

void HaleAudioProcessorEditor::refreshIRLabel()
{
    irLabel.setText (L (StrId::cabPrefix, processorRef.isLanguageJP())
                     + processorRef.getActiveIRName(), juce::dontSendNotification);
}

void HaleAudioProcessorEditor::refreshModeButtons()
{
    const bool stereo = processorRef.isStereoMode();
    monoButton.setToggleState (! stereo, juce::dontSendNotification);
    stereoButton.setToggleState (stereo, juce::dontSendNotification);
}

// Fix 20 greying rules: the doubler controls follow the Mono/Stereo
// mode. (Fix 23 removed the only other rule — the Dynamics mini-knob
// that followed the calibrated flag; calibration gates nothing now.)
void HaleAudioProcessorEditor::refreshUtilityStates()
{
    const bool stereo = processorRef.isStereoMode();
    doublerToggle.setEnabled (stereo);
    doublerSlider.setEnabled (stereo);
}

// Kurisu 1.0 (the cancelled Fix 25, now built): double-clicking a
// per-channel knob reset it to the ACTIVE channel's capture
// defaults, so the editor re-pointed the seven channel knobs
// whenever the channel changed.
// Fix 33 (Kurisu 1.3.0, Chris's call): double-click now returns
// every amp knob to NOON — 5.0 on the tone stack, 50 % on the gate —
// on both channels alike; 12 o'clock is the public convention. The
// function (and its channel-change call site) stays, so the reset
// values live in exactly one place. Master already double-clicks to
// its APVTS default, which IS noon (5.0); Reverb Level is a shared
// control and keeps its own default.
void HaleAudioProcessorEditor::refreshKnobDoubleClickDefaults()
{
    Knob* knobs[HaleAudioProcessor::kNumChannelKnobs] =
        { &gainKnob, &lowKnob, &midKnob, &highKnob, &resKnob, &presKnob, &gateKnob };
    for (int i = 0; i < HaleAudioProcessor::kNumChannelKnobs; ++i)
        knobs[i]->slider.setDoubleClickReturnValue (
            true, (double) HaleAudioProcessor::kNoonSet[i]);
}

// Kurisu 1.0: the Calibrate tooltip names the playing style the
// ACTIVE channel calibrates on — palm-mute chugs for Lead, strummed
// chords for Clean (the two channels use different statistics).
void HaleAudioProcessorEditor::refreshCalibrateTooltip()
{
    const bool clean = processorRef.getActiveChannelIndex() == 1;
    calibrateButton.setTooltip (L (clean ? StrId::calibrateClean : StrId::calibrateLead,
                                   processorRef.isLanguageJP()));
}

//==============================================================================
// Kurisu 1.2: language. Every SENTENCE the editor draws goes through
// here (or reads the processor's language in paint/refresh); LABELS
// (knob names, pedal names, panel print) stay English in both
// languages by design.
//
// Fix 28 root cause for the six buttons that never localised: this
// function is the ONLY place button text is (re)set after
// construction, and TUNER / METRONOME / EFFECTS / MONO / STEREO (plus
// the overlays' CLOSE) were never given StrIds, so nothing ever
// touched their constructor-literal text again. The Fix 27 audit
// found the two controls that were set-once AND in this function's
// remit (Calibrate, the Metronome tooltip); these six sat outside it
// entirely, classified as labels. Chris's call: they localise. The
// main-window five are set here; CLOSE is set in each overlay's
// refresh(), which is where overlay texts already live.
void HaleAudioProcessorEditor::applyLanguage()
{
    const bool jp = processorRef.isLanguageJP();

    presetBox.setTooltip (L (StrId::presetBoxTooltip, jp));
    refreshPresetBox();   // Fix 41: the section headings localise too
    saveButton.setTooltip (L (StrId::savePresetTooltip, jp));
    deleteButton.setTooltip (L (StrId::deletePresetTooltip, jp));
    irToggleButton.setTooltip (L (StrId::irToggleTooltip, jp));
    irSelectButton.setButtonText (L (StrId::irSelectButton, jp));
    // Fix 33: no irFolderButton line — the button is gone; its StrId
    // stays in the table, orphaned (append-only, never renumbered).
    tunerButton.setTooltip (L (StrId::tunerTooltip, jp));
    effectsButton.setTooltip (L (StrId::effectsTooltip, jp));
    aboutButton.setTooltip (L (StrId::aboutTooltip, jp));
    aboutButton.setButtonText (L (StrId::aboutButton, jp));   // Fix 31: the label itself localises too
    presetsButton.setButtonText (L (StrId::presetsButton, jp));
    // Fix 28: the five main-window buttons Chris named.
    tunerButton.setButtonText (L (StrId::tunerButton, jp));
    metroButton.setButtonText (L (StrId::metroButton, jp));
    effectsButton.setButtonText (L (StrId::effectsButton, jp));
    monoButton.setButtonText (L (StrId::monoButton, jp));
    stereoButton.setButtonText (L (StrId::stereoButton, jp));
    // Fix 27 localisation audit: the Calibrate button's text and the
    // Metronome button's tooltip were set once in the constructor and
    // never followed the toggle. Both are actions, so both localise.
    calibrateButton.setButtonText (L (StrId::calibrateButton, jp));
    metroButton.setTooltip (L (StrId::metroTooltip, jp));
    langButton.setButtonText (jp ? "ENGLISH" : juce::String (juce::CharPointer_UTF8 ("\xe6\x97\xa5\xe6\x9c\xac\xe8\xaa\x9e")));
    trimLabel.setTooltip (L (StrId::trimTooltip, jp));
    refreshCalibrateTooltip();
    refreshIRLabel();

    if (warnKind > 0)
    {
        const auto id = warnKind == 1 ? StrId::modelMissingAmp
                      : warnKind == 2 ? StrId::modelMissingBoost
                                      : StrId::modelMissingClean;
        auto text = L (id, jp);
        if (warnDetail.isNotEmpty())
            text += " (" + warnDetail + ")";
        statusLabel.setText (text, juce::dontSendNotification);
    }

    if (aboutOverlay.isVisible())
        aboutOverlay.refresh();
    repaint();
}

//==============================================================================
// Kurisu 1.2: the IR folder loader menu. "Default IR" is pinned
// first and the scan runs fresh on every open.
// Fix 27 (Chris's call): the folder's TOP-LEVEL .wav files only, in
// one flat list — no subfolder recursion, no submenus (the 1.2
// recursive tree made the menu slow and deep in his library).
void HaleAudioProcessorEditor::showIRMenu()
{
    const bool jp = processorRef.isLanguageJP();
    juce::PopupMenu menu;
    const bool usingDefault = ! processorRef.isUsingUserIR();
    menu.addItem (1, "Default IR", true, usingDefault);

    const auto entries = processorRef.scanIRFolder();
    if (processorRef.getIRFolder().isDirectory() && ! entries.empty())
    {
        menu.addSeparator();
        for (int i = 0; i < (int) entries.size(); ++i)
        {
            const auto& e = entries[(size_t) i];
            const bool isCurrent = processorRef.isUsingUserIR()
                                && processorRef.getIRSelectedRelPath() == e.relPath;
            menu.addItem (2 + i, e.fileName, true, isCurrent);
        }
    }

    menu.addSeparator();
    menu.addItem (-1, L (StrId::irMenuChooseFolder, jp));

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (irSelectButton),
        [this, entries] (int result)
        {
            if (result == 1)
            {
                processorRef.useDefaultIR();
                refreshIRLabel();
            }
            else if (result == -1)
            {
                chooseIRFolder();
            }
            else if (result >= 2)
            {
                const int idx = result - 2;
                if (idx >= 0 && idx < (int) entries.size())
                {
                    processorRef.loadIRFromFolder (entries[(size_t) idx].relPath);
                    refreshIRLabel();
                }
            }
        });
}

void HaleAudioProcessorEditor::chooseIRFolder()
{
    irChooser = std::make_unique<juce::FileChooser> (
        L (StrId::irChooserTitle, processorRef.isLanguageJP()),
        processorRef.getIRFolder());
    irChooser->launchAsync (juce::FileBrowserComponent::openMode
                                | juce::FileBrowserComponent::canSelectDirectories,
        [this] (const juce::FileChooser& fc)
        {
            const auto folder = fc.getResult();
            if (folder.isDirectory())
            {
                processorRef.setIRFolder (folder);
                refreshIRLabel();
            }
            irChooser.reset();
        });
}

//==============================================================================
// Kurisu 1.2: preset folder / export / import.
void HaleAudioProcessorEditor::showPresetMenu()
{
    const bool jp = processorRef.isLanguageJP();
    juce::PopupMenu menu;
    menu.addItem (1, L (StrId::presetMenuOpenFolder, jp));
    menu.addSeparator();
    const auto current = processorRef.presetManager.getCurrentPresetName();
    menu.addItem (2, L (StrId::presetMenuExportOne, jp),
                  current != PresetManager::factoryDefaultName);
    menu.addItem (3, L (StrId::presetMenuExportAll, jp),
                  ! processorRef.presetManager.getPresetNames().isEmpty());
    menu.addItem (4, L (StrId::presetMenuImport, jp));

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (presetsButton),
        [this] (int result)
        {
            const bool jp2 = processorRef.isLanguageJP();
            if (result == 1)
            {
                processorRef.presetManager.getPresetDirectory().revealToUser();
            }
            else if (result == 2)
            {
                const auto name = processorRef.presetManager.getCurrentPresetName();
                presetChooser = std::make_unique<juce::FileChooser> (
                    L (StrId::exportOneTitle, jp2), juce::File{}, "*.xml");
                presetChooser->launchAsync (juce::FileBrowserComponent::saveMode
                                                | juce::FileBrowserComponent::canSelectFiles
                                                | juce::FileBrowserComponent::warnAboutOverwriting,
                    [this, name] (const juce::FileChooser& fc)
                    {
                        const auto dest = fc.getResult();
                        if (dest != juce::File{})
                            processorRef.presetManager.exportPreset (name, dest);
                        presetChooser.reset();
                    });
            }
            else if (result == 3)
            {
                presetChooser = std::make_unique<juce::FileChooser> (
                    L (StrId::exportAllTitle, jp2), juce::File{}, "");
                presetChooser->launchAsync (juce::FileBrowserComponent::openMode
                                                | juce::FileBrowserComponent::canSelectDirectories,
                    [this] (const juce::FileChooser& fc)
                    {
                        const auto dir = fc.getResult();
                        if (dir != juce::File{})
                            processorRef.presetManager.exportAllPresets (dir);
                        presetChooser.reset();
                    });
            }
            else if (result == 4)
            {
                presetChooser = std::make_unique<juce::FileChooser> (
                    L (StrId::importTitle, jp2), juce::File{}, "*.xml");
                presetChooser->launchAsync (juce::FileBrowserComponent::openMode
                                                | juce::FileBrowserComponent::canSelectFiles
                                                | juce::FileBrowserComponent::canSelectMultipleItems,
                    [this] (const juce::FileChooser& fc)
                    {
                        juce::StringArray files;
                        for (const auto& f : fc.getResults())
                            files.add (f.getFullPathName());
                        if (! files.isEmpty())
                            importPresetFiles (files);
                        presetChooser.reset();
                    });
            }
        });
}

void HaleAudioProcessorEditor::importPresetFiles (const juce::StringArray& files)
{
    bool anyImported = false;
    for (const auto& path : files)
    {
        const juce::File file (path);
        juce::String importedName;
        const auto result = processorRef.presetManager.importPreset (file, false, importedName);
        if (result == PresetManager::ImportResult::ok)
        {
            anyImported = true;
        }
        else if (result == PresetManager::ImportResult::nameCollision)
        {
            // Never silently overwrite: ask, offering the "Name (2)"
            // copy as the way forward.
            juce::String existingName;
            processorRef.presetManager.validatePresetFile (file, existingName);
            const bool jp = processorRef.isLanguageJP();
            auto* alert = new juce::AlertWindow (
                L (StrId::importExistsTitle, jp),
                "'" + existingName + "' " + L (StrId::importExistsBody1, jp),
                juce::AlertWindow::QuestionIcon);
            alert->addButton (L (StrId::importAsCopy, jp), 1, juce::KeyPress (juce::KeyPress::returnKey));
            alert->addButton (L (StrId::cancel, jp), 0, juce::KeyPress (juce::KeyPress::escapeKey));
            // Fix 38: SafePointer, exactly as in deletePresetClicked
            // above — the modal callback must survive the editor
            // being destroyed while the dialog is up.
            juce::Component::SafePointer<HaleAudioProcessorEditor> safeThis (this);
            alert->enterModalState (true, juce::ModalCallbackFunction::create (
                [safeThis, file] (int chosen)
                {
                    auto* self = safeThis.getComponent();
                    if (self != nullptr && chosen == 1)
                    {
                        juce::String renamed;
                        if (self->processorRef.presetManager.importPreset (file, true, renamed)
                                == PresetManager::ImportResult::ok)
                            self->refreshPresetBox();
                    }
                }), true);
        }
        // invalidFile / ioError: skipped silently — a dropped folder
        // of mixed files should not nag per file.
    }
    if (anyImported)
        refreshPresetBox();
}

bool HaleAudioProcessorEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& f : files)
        if (f.endsWithIgnoreCase (".xml"))
            return true;
    return false;
}

void HaleAudioProcessorEditor::filesDropped (const juce::StringArray& files, int, int)
{
    juce::StringArray xmlFiles;
    for (const auto& f : files)
        if (f.endsWithIgnoreCase (".xml"))
            xmlFiles.add (f);
    if (! xmlFiles.isEmpty())
        importPresetFiles (xmlFiles);
}

//==============================================================================
bool HaleAudioProcessorEditor::powerIsOn() const
{
    if (auto* v = processorRef.apvts.getRawParameterValue ("power"))
        return v->load() > 0.5f;
    return true;
}

void HaleAudioProcessorEditor::timerCallback()
{
    // Kurisu 1.0: real poll dt for the display-side filters (the
    // meter ballistics and the calibrate pulse), same pattern as
    // Fix 26's tuner filter.
    const double nowStampMs = juce::Time::getMillisecondCounterHiRes();
    const double dtSec = lastTimerStampMs > 0.0
        ? juce::jlimit (0.001, 0.25, (nowStampMs - lastTimerStampMs) / 1000.0)
        : 1.0 / 30.0;
    lastTimerStampMs = nowStampMs;

    // Meter ballistics — Kurisu 1.0: the BAR runs through
    // MeterBallistics (near-instant attack, ~250 ms release; Fix 21
    // had a fixed x0.88-per-poll decay, ~1 s and poll-rate dependent).
    // The peak-hold itself is exact, tracked on the audio thread in
    // the processor, and the PEAK readout reads it RAW — it never
    // passes through the ballistics. (Fix 35: clipHoldUntilMs is
    // still tracked for the reset bookkeeping in mouseDown, but the
    // compact meter has no CLIP lamp — the latched-red PEAK readout
    // carries the clip state, driven by meterColourStateForPeakHold.)
    const float rawIn = processorRef.getInputPeakLevel();
    meterBallistics.update (rawIn, dtSec);
    const float holdLin = processorRef.getMeterPeakHold();
    const juce::int64 nowMs = juce::Time::getMillisecondCounter();
    if (rawIn >= 0.9663f || (holdLin >= 0.9663f && holdLin != lastPeakHoldLin))
        clipHoldUntilMs = (juce::int64) nowMs + 1000;   // clip edge marker (see above)
    lastPeakHoldLin = holdLin;
    repaint (meterStripBounds);   // Fix 35: the compact meter's bounds in row 2

    // Fix 21: live overlays refresh from the processor's atomics.
    if (tunerOverlay.isVisible())
        tunerOverlay.refresh();
    if (metroOverlay.isVisible())
        metroOverlay.refresh();
    // Kurisu 1.2: pedalboard LED/greying + delay readout, and the
    // reverb Decay rebuild poll (a no-op unless the knob moved).
    if (pedalsOverlay.isVisible())
        pedalsOverlay.refresh();
    processorRef.refreshReverbIR();

    // Fix 21: a MIDI Program Change can load a preset behind the
    // editor's back — keep the preset box honest when it changes.
    const auto currentPreset = processorRef.presetManager.getCurrentPresetName();
    if (currentPreset != lastPresetName)
    {
        lastPresetName = currentPreset;
        if (! presetBox.hasKeyboardFocus (true))
            refreshPresetBox();
    }

    // ---- Fix 20 utility refresh ----
    auto setTrimText = [this] (const juce::String& t)
    {
        trimTextFromTimer = true;
        trimLabel.setText (t, juce::dontSendNotification);
        trimTextFromTimer = false;
    };
    const int status = processorRef.getCalibrationStatus();
    if (status == 1)
    {
        calibProgressValue = processorRef.getCalibrationProgress();
        calibProgressBar.setVisible (true);
        if (! trimLabel.isBeingEdited())
            setTrimText (L (StrId::statusCalibrating, processorRef.isLanguageJP())
                         + " " + juce::String (juce::roundToInt (calibProgressValue * 100.0)) + " %");
    }
    else
    {
        calibProgressBar.setVisible (false);
        if (status != lastCalibStatus && ! trimLabel.isBeingEdited())
        {
            if (status == 2)
                setTrimText (juce::String (processorRef.getInputTrimDb(), 1) + " dB");
            else if (status == 3)
                setTrimText (L (StrId::statusNoSignal, processorRef.isLanguageJP()));
            else if (status == 4)
                setTrimText (L (StrId::statusClipping, processorRef.isLanguageJP()));
        }
        else if (status == 0 && lastCalibStatus == 0 && ! trimLabel.isBeingEdited())
        {
            // Idle: keep the readout showing the current trim.
            const auto want = juce::String (processorRef.getInputTrimDb(), 1) + " dB";
            if (trimLabel.getText() != want)
                setTrimText (want);
        }
    }
    lastCalibStatus = status;

    // The channel the UI is showing, read from the parameter (the
    // pill below follows the same value). Computed before the
    // Calibrate-highlight block — it needs it there.
    bool clean = false;
    if (auto* v = processorRef.apvts.getRawParameterValue ("channel"))
        clean = v->load() > 0.5f;
    const int uiChannel = clean ? 1 : 0;

    // Fix 28: the Calibrate PULSE is gone (Chris's call). It keyed
    // off the per-channel flag (Fix 27) and passed the harness state
    // checks twice, yet never appeared on Chris's Mac — twice. In its
    // place, a STATIC highlight: while the ACTIVE channel is
    // uncalibrated the button wears a steady vermilion outline,
    // drawn in paintOverChildren. No animation and no timer-driven
    // repaint — this block only recomputes the boolean each tick
    // (from the same per-channel flag, for the channel taken from
    // the `channel` parameter, so it is right even with no audio
    // flowing) and repaints once when the boolean actually flips:
    // on a channel switch, and when a calibration lands.
    const bool wantCalibHighlight = ! processorRef.isChannelCalibrated (uiChannel);
    if (wantCalibHighlight != calibHighlight)
    {
        calibHighlight = wantCalibHighlight;
        repaint();
    }
    const auto wantPill = clean ? "CLEAN" : "LEAD";
    if (channelPill.getText() != wantPill)
        channelPill.setText (wantPill, juce::dontSendNotification);

    // Kurisu 1.0: on a channel change, re-point the knob double-click
    // resets at the new channel's defaults and refresh the Calibrate
    // tooltip's playing prompt.
    const int activeChannel = clean ? 1 : 0;
    if (activeChannel != lastChannelSeen)
    {
        lastChannelSeen = activeChannel;
        refreshKnobDoubleClickDefaults();
        refreshCalibrateTooltip();
    }

    // Toggle button texts follow their toggle states.
    const auto wantIrText = irToggleButton.getToggleState() ? "IR ON" : "IR OFF";
    if (irToggleButton.getButtonText() != wantIrText)
        irToggleButton.setButtonText (wantIrText);
    const auto wantDblText = doublerToggle.getToggleState() ? "ON" : "OFF";
    if (doublerToggle.getButtonText() != wantDblText)
        doublerToggle.setButtonText (wantDblText);

    refreshModeButtons();
    refreshUtilityStates();
}

//==============================================================================
// Fix 21: the input meter (Chris's design: set the MOTU M4's
// physical gain so the guitar peaks at -6 dB, inside HALE, no DAW
// needed). It reads the RAW input peak — pre-trim, pre-gate —
// because that is what the interface knob controls. This REPLACED
// the Fix 13 LED ladder (one meter, one job).
// Fix 35: the meter is COMPACT now and lives in header row 2's
// middle gap (between the trim readout and MONO), per Chris's
// approved relocation mockup — the full-width 46 px strip under
// the header is gone and the window is 46 px shorter. Same -36..0
// dB mapping, same ballistics-filtered fill, same raw peak-hold,
// same Fix 27 colour states. What the compact form drops, by
// design: the tick-number scale, the RAW sub-caption and the
// separate CLIP text (no room) — clip is still conveyed by the
// PEAK readout latching red, exactly as Fix 27 defined. The -6
// target keeps its vermilion tick but loses its "-6 TARGET" text
// label: at this height the label would need a ~7 px font, which
// is not legible. Clicking the meter still resets the peak hold.
// Fix 36: the group (caption + bar) is centred in the row-2 gap
// (centre x 305 — see resized()) and the PEAK readout sits
// directly under the BAR, centred on the bar's centre, instead of
// right-aligned across the old wide bounds (Chris's mockup).
void HaleAudioProcessorEditor::drawMeterStrip (juce::Graphics& g) const
{
    const auto strip = meterStripBounds.toFloat();
    const float x0 = strip.getX(), y0 = strip.getY();
    const float bx0 = x0 + 40.0f, bx1 = x0 + 132.0f;   // bar extent (92 px)
    const float by = y0 + 4.0f, bh = 11.0f;            // bar y / height
    auto posForDb = [&] (float db)
    {
        return bx0 + (juce::jlimit (-36.0f, 0.0f, db) + 36.0f) / 36.0f * (bx1 - bx0);
    };

    // Caption
    g.setColour (PaletteLookAndFeel::paper);
    g.setFont (juce::Font (juce::FontOptions (9.0f).withStyle ("Bold")));
    g.drawText ("INPUT", juce::Rectangle<int> ((int) x0, (int) y0 + 3, 36, 12),
                juce::Justification::centredLeft, false);

    // Fix 27: meter colours follow the peak-HOLD state (see
    // meterColourStateForPeakHold): clip (>= -0.3 dBFS) turns the bar
    // and the PEAK readout red — latched, because the hold itself
    // latches until the meter is clicked; a hold inside the
    // -9..-3 dB window around the -6 target turns the PEAK readout
    // green. Ballistics and the raw values are unchanged.
    const float holdLin = processorRef.getMeterPeakHold();
    const auto colourState = meterColourStateForPeakHold (holdLin);
    const bool clipped = colourState == MeterColourState::Clip;

    // Track + level fill (indigo, per the approved layout preview).
    // Kurisu 1.0: the fill level is the ballistics-filtered value;
    // the peak-hold marker and PEAK readout below use the RAW
    // processor peak-hold, unfiltered, exactly as before.
    g.setColour (PaletteLookAndFeel::surface);
    g.fillRoundedRectangle (bx0, by, bx1 - bx0, bh, 2.0f);
    const float dispDb = juce::Decibels::gainToDecibels (meterBallistics.value(), -60.0f);
    if (dispDb > -36.0f)
    {
        g.setColour (clipped ? juce::Colour (0xffff2015) : PaletteLookAndFeel::indigoHi);
        g.fillRoundedRectangle (bx0, by, posForDb (dispDb) - bx0, bh, 2.0f);
    }
    g.setColour (PaletteLookAndFeel::muted.withAlpha (0.35f));
    g.drawRoundedRectangle (bx0, by, bx1 - bx0, bh, 2.0f, 1.0f);

    // Peak-hold marker (paper line; red while the clip latch holds)
    if (holdLin > 0.0f)
    {
        const float px = posForDb (juce::Decibels::gainToDecibels (holdLin, -60.0f));
        g.setColour (clipped ? juce::Colour (0xffff2015) : PaletteLookAndFeel::paper);
        g.fillRect (px - 1.0f, by - 2.0f, 2.0f, bh + 4.0f);
    }

    // -6 dB target tick (vermilion; tick only at this size — see
    // the header comment).
    const float tx = posForDb (-6.0f);
    g.setColour (PaletteLookAndFeel::vermilion);
    g.fillRect (tx - 1.0f, by - 3.0f, 2.0f, bh + 6.0f);

    // Peak readout on its own row under the bar, centred on the
    // bar (Fix 36). Fix 27 colour states: red while clipped
    // (latched), green inside the target window, paper otherwise.
    // Fix 35: this readout is now also the clip indicator (see
    // header comment).
    g.setColour (colourState == MeterColourState::Clip     ? juce::Colour (0xffff2015)
                 : colourState == MeterColourState::InWindow ? juce::Colour (0xff54b260)
                                                             : PaletteLookAndFeel::paper);
    g.setFont (juce::Font (juce::FontOptions (11.0f).withStyle ("Bold")));
    const auto peakText = holdLin > 0.0f
        ? "PEAK " + juce::String (juce::Decibels::gainToDecibels (holdLin, -60.0f), 1) + " dB"
        : juce::String ("PEAK ---");
    const int barCentreX = juce::roundToInt ((bx0 + bx1) * 0.5f);
    g.drawText (peakText, juce::Rectangle<int> (barCentreX - 100, (int) y0 + 27, 200, 12),
                juce::Justification::centred, false);
}

void HaleAudioProcessorEditor::mouseDown (const juce::MouseEvent& e)
{
    // Clicking the compact meter resets the peak hold (and with it
    // the clip latch's memory of the held peak).
    if (meterStripBounds.contains (e.getPosition()))
    {
        processorRef.resetMeterPeakHold();
        lastPeakHoldLin = 0.0f;
        clipHoldUntilMs = 0;
        repaint (meterStripBounds);
    }
}

//==============================================================================
void HaleAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (PaletteLookAndFeel::bg);

    // Fix 20: two header rows — a muted hairline under row 1
    // (preset / IR) and the vermilion hairline under row 2 (utility).
    // Fix 35: the muted hairline that sat under the old full-width
    // meter strip (y 145) is gone with the strip.
    g.setColour (PaletteLookAndFeel::muted.withAlpha (0.3f));
    g.fillRect (10, 41, getWidth() - 20, 1);
    g.setColour (PaletteLookAndFeel::vermilion.withAlpha (0.55f));
    g.fillRect (10, 98, getWidth() - 20, 1);

    // Fix 21/Fix 35: the input meter (RAW input, -6 target,
    // peak-hold) — compact, inside header row 2. See drawMeterStrip.
    drawMeterStrip (g);

    // Fix 16: the photoreal plate fills the grille and panel regions.
    // plate.png is the full faceplate (2288x768 as authored): the
    // grille piece is its top 391/768, the panel piece the rest. Each
    // piece is drawn into its own bounds so the printed elements land
    // where the live controls sit (see resized()).
    // The plate carries the transformers, the tubes (static baked
    // glow), the panel wood, screws and the SWITCH labels
    // (GATE / CHANNEL / POWER — Kurisu 1.2's reprint removed BOOST
    // and REVERB when their switches moved to the pedalboard) — and
    // there is deliberately no footer/caption text any more. Fix 19:
    // the knob rings and knob labels were removed from the plate;
    // the knob labels are code-drawn components now (see addKnob /
    // resized()).
    if (plateImage.isValid())
    {
        const int pw = plateImage.getWidth();
        const int ph = plateImage.getHeight();
        const int split = (int) std::lround ((double) ph * 391.0 / 768.0);

        g.drawImage (plateImage,
                     grilleBounds.getX(), grilleBounds.getY(),
                     grilleBounds.getWidth(), grilleBounds.getHeight(),
                     0, 0, pw, split);
        g.drawImage (plateImage,
                     panelBounds.getX(), panelBounds.getY(),
                     panelBounds.getWidth(), panelBounds.getHeight(),
                     0, split, pw, ph - split);

        // Kurisu 1.4 (badge layer): the badge is drawn OVER the
        // grille as its own image — the plates are badgeless, the
        // same layering the About overlay uses for Kuri. The badge
        // canvas (452x264) sits at plate (898, 58), unscaled. A59:
        // the assets are extracted from the master plates with
        // the FULL raised rim — the old badge.png canvas (900, 78,
        // 448x252) clipped the rim, whose top sits at plate
        // y~66-71, above that canvas. Each skin's badge sits at
        // its own measured plate position inside the shared
        // canvas. The canvas lies wholly inside the grille slice,
        // so map its rect through the grille piece's own
        // transform — the badge lands exactly where the master
        // plates' baked badge always landed, on every skin.
        if (badgeImage.isValid())
        {
            const float bx = (float) grilleBounds.getX()
                           + (float) grilleBounds.getWidth()  * (898.0f / (float) pw);
            const float by = (float) grilleBounds.getY()
                           + (float) grilleBounds.getHeight() * (58.0f / (float) split);
            const float bw = (float) grilleBounds.getWidth()  * (452.0f / (float) pw);
            const float bh = (float) grilleBounds.getHeight() * (264.0f / (float) split);
            g.drawImage (badgeImage, (int) std::lround (bx), (int) std::lround (by),
                         (int) std::lround (bw), (int) std::lround (bh),
                         0, 0, badgeImage.getWidth(), badgeImage.getHeight());
        }
    }
    else
    {
        // Plate failed to load: fall back to flat surfaces so the
        // controls still sit on something readable.
        g.setColour (PaletteLookAndFeel::surface);
        g.fillRoundedRectangle (grilleBounds.toFloat(), 6.0f);
        g.fillRoundedRectangle (panelBounds.toFloat(), 10.0f);
    }

    g.setColour (PaletteLookAndFeel::muted.withAlpha (0.35f));
    g.drawRoundedRectangle (grilleBounds.toFloat().reduced (0.5f), 6.0f, 1.0f);
    g.drawRoundedRectangle (panelBounds.toFloat().reduced (0.5f), 10.0f, 1.0f);

    // Fix 21: the LED ladder that used to live here is REMOVED —
    // the input meter in the header is the one meter now (Chris:
    // "one meter, one job"). The plate under the old ladder position
    // is plain grille mesh (its baked ladder was removed in the Fix
    // 16 plate derivation), so nothing shows through.
}

void HaleAudioProcessorEditor::paintOverChildren (juce::Graphics& g)
{
    // Fix 35: the header's grouping outlines (Fix 33, refined in
    // Fix 34) are ALL removed — Chris's call after seeing 1.3.0/1.3.1
    // on his Mac: the captioned groups sit on the bare header again.
    // The ONLY thing drawn here now is the Fix 28 Calibrate
    // highlight, which is a state indicator, not a group outline.

    // Fix 28: the static Calibrate highlight — a steady vermilion
    // outline (the button's own 4 px corner) while the ACTIVE
    // channel is uncalibrated. The state lives in timerCallback;
    // this only draws it. No animation, nothing time-dependent.
    if (! calibHighlight)
        return;
    g.setColour (PaletteLookAndFeel::vermilion);
    g.drawRoundedRectangle (calibrateButton.getBounds().toFloat().reduced (1.0f), 4.0f, 2.0f);
}

void HaleAudioProcessorEditor::resized()
{
    // Header row 1 (Fix 20): preset LCD + save/delete, then the IR
    // group — [IR toggle] [Select IR...] [IR Folder...] + the
    // active-IR name label. Kurisu 1.2: the folder loader replaces
    // the Load IR / Default IR buttons (Default IR now lives pinned
    // at the top of the Select IR menu), and the EN/JP language
    // toggle takes the slot before the version stamp.
    presetBox.setBounds (14, 8, 210, 28);
    saveButton.setBounds (230, 9, 26, 26);
    deleteButton.setBounds (262, 9, 26, 26);
    // Fix 33: PRESETS moves UP into row 1 beside the preset cluster
    // (it lived at row 2's left since 1.2), the IR Folder button is
    // gone, and the IR group shifts right into the freed space so
    // the Cab IR label keeps a workable width. Language + ABOUT
    // shift right, closer to the version stamp (Chris's mockup).
    presetsButton.setBounds (294, 9, 110, 27);
    // Fix 34: the Cab IR label widens to 200 px (Select IR and IR ON
    // shift right into the dead space before the language button;
    // the full "Cab IR: OH 412 MES+DZL V30 BOLD-05" measures 198 px
    // at the label's 12 px font, so it now fits whole) and shortens
    // to 22 px tall. The height matters as much as the width: JUCE's
    // fitted-text line cap is textHeight/fontHeight, and at the
    // 12 px font the old 28 px label admitted TWO lines — which is
    // how long IR names wrapped and spilled through the group
    // outline on Chris's Mac. At 22 px (with the label border zeroed
    // in the constructor) the cap is one line, so the longest names
    // ellipsise on a single line instead.
    irLabel.setBounds (408, 11, 200, 22);
    // Fix 33: Select IR sits beside the field and IR ON after it, so
    // the header group outline wraps field + Select IR with the IR
    // toggle genuinely outside it (the approved grouping mockup's
    // arrangement).
    irSelectButton.setBounds (614, 9, 100, 27);
    irToggleButton.setBounds (724, 9, 76, 27);
    langButton.setBounds (822, 9, 64, 27);
    aboutButton.setBounds (892, 9, 66, 27);

    // Header row 2 (Fix 20): captioned utility groups — CALIBRATION
    // (Calibrate, trim readout), OUTPUT MODE (Mono/Stereo segmented),
    // DOUBLER (toggle + Time mini-knob). Fix 23: the CALIBRATION group
    // lost its Dynamics mini-knob; the progress bar narrows to span
    // just the remaining contents (button + readout, x 14..190).
    // Kurisu 1.2: PRESETS + ABOUT fill the row's empty middle gap.
    // Fix 35: the CALIBRATION caption's box narrows 200 -> 120 (its
    // 9 px bold text measures ~70 px, so nothing visual changes) —
    // at 200 wide the box's right edge (x 214) overlapped the
    // compact meter's new home at x 198.
    calibCaption.setBounds (14, 45, 120, 12);
    calibrateButton.setBounds (14, 60, 92, 27);
    trimLabel.setBounds (112, 60, 78, 27);
    calibProgressBar.setBounds (14, 90, 176, 5);

    // Fix 33: PRESETS lives in row 1 now (see above) — row 2's left
    // is Calibrate only. (aboutButton has lived in row 1 since Fix 27.)

    modeCaption.setBounds (420, 45, 160, 12);
    monoButton.setBounds (420, 60, 72, 27);
    stereoButton.setBounds (492, 60, 84, 27);

    // Fix 33: the DOUBLER group is centred in the span between
    // STEREO's right edge (576) and EFFECTS' left edge (802) —
    // centre 689; the group (toggle + slider, 602..770) centres
    // on 686, within a couple of px.
    doublerCaption.setBounds (602, 45, 160, 12);
    doublerToggle.setBounds (602, 60, 62, 27);
    doublerSlider.setBounds (670, 56, 100, 35);

    // Fix 21: TUNER + METRONOME buttons at the far right of row 2,
    // aligned to the row's own button geometry (y 60, height 27).
    // Kurisu 1.2: EFFECTS joins them on the left.
    effectsButton.setBounds (802, 60, 86, 27);
    tunerButton.setBounds (896, 60, 86, 27);
    metroButton.setBounds (990, 60, 100, 27);

    if (statusLabel.isVisible())
        statusLabel.setBounds (802, 60, getWidth() - 802 - 14, 27);

    // Fix 35: the compact input meter lives in header row 2's
    // middle gap — between the trim readout's right edge (x 190)
    // and MONO's left edge (x 420), vertically centred in the row
    // (45..97). Fix 36: the meter GROUP (INPUT caption + 92 px bar,
    // 132 px wide in total) is now CENTRED in that gap — the gap's
    // centre is x 305, so the group spans 239..371 (49 px clear of
    // the trim readout, 49 px clear of MONO) and the PEAK readout
    // centres on the bar (see drawMeterStrip). meterStripBounds is
    // exactly the group: caption + bar + the PEAK row under the
    // bar, so the repaint region and the click-reset hit-test cover
    // all three. The overlays' home is unchanged (everything below
    // the two header rows).
    meterStripBounds = { 239, 50, 132, 40 };
    meterBarBounds = { meterStripBounds.getX() + 40, meterStripBounds.getY() + 4, 92, 11 };
    tunerOverlay.setBounds (0, 99, getWidth(), getHeight() - 99);
    metroOverlay.setBounds (0, 99, getWidth(), getHeight() - 99);
    pedalsOverlay.setBounds (0, 99, getWidth(), getHeight() - 99);
    aboutOverlay.setBounds (0, 99, getWidth(), getHeight() - 99);

    // Fix 16 plate regions: the grille piece of the plate is drawn
    // into grilleBounds and the panel piece into panelBounds.
    // Fix 20: both shift down 52 px for the taller header.
    // Fix 21: both shift down a further 46 px for the meter strip.
    // Fix 27: the panel strip is squeezed ~25% (180 -> 135 px) per
    // Chris's approved proportions mockup — the panel piece of the
    // plate is drawn vertically compressed into the shorter bounds
    // (paint() reads panelBounds, so no plate reprint is needed),
    // the knobs hug the grille, and the window shrinks to 1100x497.
    // Every panel-relative control offset below is the 1.2 offset
    // scaled by 0.75, so the controls stay registered with the
    // compressed print (switch label ink lands at +97..+105).
    // Fix 35: the meter strip is gone, so both regions shift back
    // UP by the freed 46 px and the window shrinks to 1100x451.
    // The bounds keep the same sizes (180 / 135), so each plate
    // piece draws at the same scale as in 1.3.1 — only its origin
    // moves — and the panel-relative offsets below are untouched.
    grilleBounds = { 14, 106, getWidth() - 28, 180 };
    panelBounds  = { 14, grilleBounds.getBottom() + 12, getWidth() - 28, 135 };

    const int panelY = panelBounds.getY();   // 298 (Fix 35; was 344)

    // Kurisu 1.2: the version stamp takes the free far-right slot of
    // header row 1 (after the language toggle).
    versionLabel.setBounds (964, 8, 122, 28);

    // Switches. Kurisu 1.2: the panel keeps GATE / CHANNEL only (the
    // Boost switch and the panel Reverb switch moved to the
    // pedalboard) and the 1.2 plate reprint carries just GATE /
    // CHANNEL / POWER print. The two push buttons use 64 px
    // components centred on the printed labels at dest x = 71 / 137
    // (the Fix 16 centres): 76 px components would overlap each
    // other by 10 px at those centres, 64 px leaves a 2 px gap
    // (GATE 39..103, CHANNEL 105..169). The drawn cream body (30 px)
    // and the LED sit well inside (LedSwitch's internal offsets are
    // fixed: LED at +2, body at +45, rocker at +32 — with the
    // component at panel +4 the pushbutton body centre lands at
    // panel +63, the x0.75 image of its 1.2 position). The CHANNEL
    // pill stays BELOW the printed label, centred on 137: the
    // squashed label ink occupies panel rows +97..+105, so the pill
    // sits at +107..+121, inside the panel (bottom +135). Geometry
    // proof: the CHANNEL component's right edge (169) is clear of
    // the GAIN slider's bounds (left edge 274 - 44 = 230) by 61 px.
    // POWER keeps its centre (1019).
    // Fix 33: the switches drop 5 px (panelY+4 -> +9). Their LEDs
    // sit at the component's very top with a halo that spills 6.5 px
    // ABOVE it — at +4 the halo was clipped by the panel's top edge
    // and the LEDs looked cut off (Chris's screenshot). At +9 the
    // whole halo (top edge at panelY+9+2-6.5 = panelY+4.5) renders
    // inside the panel, and the LED bezel still clears the switch
    // bodies by their fixed internal offsets. The pill drops 4 px
    // (+107 -> +111) for air under the printed CHANNEL label; its
    // bottom (+125) stays inside the panel (+135).
    gateSwitch   .setBounds (39,  panelY + 9, 64, 96);
    channelSwitch.setBounds (105, panelY + 9, 64, 96);
    channelPill  .setBounds (106, panelY + 111, 62, 14);
    powerSwitch  .setBounds (981, panelY + 9, 76, 96);

    // Knobs. Kurisu 1.2: EIGHT knobs — the Reverb knob moved to the
    // pedalboard with its pedal — respaced across the same span the
    // nine-knob row used: centres 274..930, ~94 px apart, sliders
    // 88 wide (Fix 27: 104 tall, so the sprite body radius is ~37 —
    // visually the same knob, hugging the grille). Order:
    // GAIN LOW MID HIGH RESONANCE PRESENCE GATE MASTER. The labels
    // stay code-drawn just under the panel's top edge.
    static const int knobCentreX[8] = { 274, 368, 461, 555, 649, 743, 836, 930 };
    Knob* knobs[] = { &gainKnob, &lowKnob, &midKnob, &highKnob,
                      &resKnob, &presKnob, &gateKnob, &masterKnob };
    for (int i = 0; i < 8; ++i)
    {
        knobs[i]->slider.setBounds (knobCentreX[i] - 44, panelY + 20, 88, 104);
        knobs[i]->label .setBounds (knobCentreX[i] - 60, panelY + 2, 120, 16);
    }
}

//==============================================================================
// Fix 21: TunerOverlay — see the class comment in PluginEditor.h.
// Geometry follows the approved v2 mockup: note name up top, arc
// beneath it (pivot below the panel's bottom edge, like the mock's),
// cents readout in the arc's open lower-left interior.
TunerOverlay::TunerOverlay (HaleAudioProcessor& p) : processorRef (p)
{
    muteButton.onClick = [this]
    {
        processorRef.setTunerMuted (! processorRef.isTunerMuted());
        refresh();
    };
    addAndMakeVisible (muteButton);

    // Fix 28: CLOSE localises (kept current in refresh()).
    closeButton.setButtonText (L (StrId::closeButton, processorRef.isLanguageJP()));
    closeButton.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (closeButton);
}

void TunerOverlay::resized()
{
    muteButton.setBounds (getWidth() - 150, 6, 136, 28);
    closeButton.setBounds (getWidth() - 126, getHeight() - 48, 112, 34);
}

juce::Colour TunerOverlay::bandColour (int b)
{
    // The traffic-light state colours (Chris's tuner design) —
    // deliberately NOT the palette; see DESIGN.md.
    switch (b)
    {
        case 1: return juce::Colour (0xff54b260);   // green: in tune
        case 2: return juce::Colour (0xffe8be3c);   // yellow: close
        case 3: return juce::Colour (0xffd63e30);   // red: way off
        default: return PaletteLookAndFeel::muted;
    }
}

void TunerOverlay::resetDisplay()
{
    displayFilter.reset();
    lastRefreshMs = 0.0;
    noteNumber = -1;
    cents = 0.0f;
    band = 0;
}

void TunerOverlay::refresh()
{
    // Fix 26: the published reading runs through the display filter
    // (one-pole smoothing + note hysteresis + dropout hold) and the
    // needle, the numeric readout and the band colour all consume
    // the FILTERED value, so the whole display calms together. The
    // processor's detection is untouched. dt is the real time since
    // the previous poll, so the smoothing is cadence-independent.
    const double nowMs = juce::Time::getMillisecondCounterHiRes();
    const double dt = lastRefreshMs > 0.0 ? (nowMs - lastRefreshMs) / 1000.0
                                          : 1.0 / 30.0;
    lastRefreshMs = nowMs;
    displayFilter.update (processorRef.getTunerNoteNumber(),
                          processorRef.getTunerCents(), dt);

    noteNumber = displayFilter.has() ? displayFilter.note() : -1;
    cents = displayFilter.cents();
    muted = processorRef.isTunerMuted();

    if (noteNumber < 0)
    {
        band = 0;
    }
    else
    {
        // Band edges with hysteresis: green holds until |cents| > 7,
        // red holds until |cents| < 18, so a decaying string hovering
        // on a boundary doesn't flicker the state colour.
        const float a = std::abs (cents);
        int raw = a <= 5.0f ? 1 : (a <= 20.0f ? 2 : 3);
        if (band == 1 && a <= 7.0f)
            raw = 1;
        else if (band == 3 && a >= 18.0f)
            raw = 3;
        band = raw;
    }

    // Fix 38: MUTE localises through the table (it was one of the
    // last hardcoded-English overlay buttons).
    const auto wantMute = L (muted ? StrId::tunerMuteOn : StrId::tunerMuteOff,
                             processorRef.isLanguageJP());
    if (muteButton.getButtonText() != wantMute)
        muteButton.setButtonText (wantMute);
    // Fix 28: the Close button follows the language toggle.
    const auto wantClose = L (StrId::closeButton, processorRef.isLanguageJP());
    if (closeButton.getButtonText() != wantClose)
        closeButton.setButtonText (wantClose);
    repaint();
}

void TunerOverlay::paint (juce::Graphics& g)
{
    const float W = (float) getWidth(), H = (float) getHeight();
    g.fillAll (PaletteLookAndFeel::bg);
    g.setColour (PaletteLookAndFeel::surface);
    g.fillRect (0.0f, 0.0f, W, 40.0f);
    g.setColour (PaletteLookAndFeel::vermilion);
    g.setFont (juce::Font (juce::FontOptions (15.0f).withStyle ("Bold")));
    g.drawText ("TUNER", juce::Rectangle<int> (16, 0, 200, 40),
                juce::Justification::centredLeft, false);

    static const char* noteNames[12] = { "C", "C#", "D", "D#", "E", "F",
                                         "F#", "G", "G#", "A", "A#", "B" };
    const bool have = noteNumber >= 0;
    const auto stateColour = bandColour (band);

    // Huge note name (dim neutral "--" when there is no pitch).
    // Fix 36: 140 -> 112 px, scaled by the note rect's shrink
    // (150 -> 120 tall) so the glyph keeps its proportions in the
    // smaller, higher rect (see the geometry constants in the header).
    g.setFont (juce::Font (juce::FontOptions (112.0f).withStyle ("Bold")));
    g.setColour (have ? stateColour : PaletteLookAndFeel::muted.withAlpha (0.5f));
    g.drawText (have ? juce::String (noteNames[((noteNumber % 12) + 12) % 12])
                     : juce::String ("--"),
                noteRect ((int) W),
                juce::Justification::centred, false);

    // The arc: pivot below the panel, 1 degree per cent, zones
    // permanently painted red / yellow / green / yellow / red.
    // Fix 33: the radius shrinks (292 -> 215) so the band sweeps
    // BELOW the note glyph, cradled under it — at 292 the band's
    // apex crossed the glyph's midline (Chris's screenshot). The
    // pivot stays at H+25, so the needle still enters at the hub.
    // Fix 36: radius 215 -> 205 (and the glyph smaller/higher) to
    // restore the invariant at the overlay's new 352 height — the
    // ticks, needle and zones all derive from C and R, so they
    // follow automatically.
    const juce::Point<float> C (W * 0.5f, arcCentreY ((int) H));
    const float R = arcRadius;
    auto arcPoint = [&C] (float c, float r)
    {
        const float th = c * juce::MathConstants<float>::pi / 180.0f;
        return juce::Point<float> (C.x + r * std::sin (th), C.y - r * std::cos (th));
    };
    struct Zone { float from, to; int bandIdx; };
    static const Zone zones[] = { { -50.0f, -20.0f, 3 }, { -20.0f, -5.0f, 2 },
                                  { -5.0f, 5.0f, 1 },
                                  { 5.0f, 20.0f, 2 }, { 20.0f, 50.0f, 3 } };
    for (const auto& z : zones)
    {
        juce::Path p;
        for (float c = z.from; c <= z.to + 0.01f; c += 2.0f)
        {
            const auto pt = arcPoint (c, R);
            if (c == z.from)
                p.startNewSubPath (pt);
            else
                p.lineTo (pt);
        }
        g.setColour (bandColour (z.bandIdx));
        g.strokePath (p, juce::PathStrokeType (24.0f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));
    }

    // Tick labels inside the arc
    g.setFont (juce::Font (juce::FontOptions (13.0f)));
    g.setColour (PaletteLookAndFeel::muted);
    for (float t : { -50.0f, -25.0f, 0.0f, 25.0f, 50.0f })
    {
        const auto pt = arcPoint (t, R - 44.0f);
        g.drawText (juce::String ((int) t),
                    juce::Rectangle<int> ((int) pt.x - 20, (int) pt.y - 9, 40, 18),
                    juce::Justification::centred, false);
    }

    // Needle (paper core over a vermilion under-stroke, as the mock)
    if (have)
    {
        const float nc = juce::jlimit (-50.0f, 50.0f, cents);
        const auto tip = arcPoint (nc, R + 4.0f);
        const auto base = arcPoint (nc, 28.0f);
        g.setColour (PaletteLookAndFeel::vermilion);
        g.drawLine (base.x, base.y, tip.x, tip.y, 5.0f);
        g.setColour (PaletteLookAndFeel::paper);
        g.drawLine (base.x, base.y, tip.x, tip.y, 2.0f);
    }
    // Hub cap at the bottom edge (the pivot itself is off-panel)
    g.setColour (PaletteLookAndFeel::surfaceHi);
    g.fillEllipse (W * 0.5f - 11.0f, H - 13.0f, 22.0f, 22.0f);
    g.setColour (PaletteLookAndFeel::muted);
    g.drawEllipse (W * 0.5f - 11.0f, H - 13.0f, 22.0f, 22.0f, 1.5f);

    // Cents readout — the arc's open lower-left interior (v2 mockup:
    // NOT up by the +50 tick, where the first mockup crowded it).
    // Fix 33: with the smaller arc the band's left tip now reaches
    // into the old (290, H-118) slot, so the readout moves to the
    // lower-left corner, as in Chris's approved arc mockup.
    if (have)
    {
        g.setFont (juce::Font (juce::FontOptions (32.0f).withStyle ("Bold")));
        g.setColour (stateColour);
        juce::String txt;
        if (cents > 0.5f)
            txt += "+";
        txt += juce::String (juce::roundToInt (cents)) + " cents";
        g.drawText (txt, juce::Rectangle<int> (48, (int) H - 110, 300, 44),
                    juce::Justification::centredLeft, false);
    }

    g.setFont (juce::Font (juce::FontOptions (11.0f)));
    g.setColour (PaletteLookAndFeel::muted);
    g.drawText (L (muted ? StrId::tunerFooterMuted : StrId::tunerFooterLive,
                   processorRef.isLanguageJP()),
                juce::Rectangle<int> (16, (int) H - 28, 560, 16),
                juce::Justification::centredLeft, false);
}

//==============================================================================
// Fix 21: MetronomeOverlay — see the class comment in PluginEditor.h.
MetronomeOverlay::MetronomeOverlay (HaleAudioProcessor& p) : processorRef (p)
{
    bpmSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    bpmSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    bpmSlider.setRange (40.0, 240.0, 1.0);
    bpmSlider.setValue (processorRef.getMetronomeBpm(), juce::dontSendNotification);
    bpmSlider.setColour (juce::Slider::trackColourId, PaletteLookAndFeel::vermilion);
    bpmSlider.setColour (juce::Slider::backgroundColourId, PaletteLookAndFeel::surfaceHi);
    bpmSlider.setColour (juce::Slider::thumbColourId, PaletteLookAndFeel::paper);
    bpmSlider.onValueChange = [this]
    {
        processorRef.setMetronomeBpm (bpmSlider.getValue());
        displayBpm = (int) std::lround (bpmSlider.getValue());
        repaint();
    };
    addAndMakeVisible (bpmSlider);

    tapButton.onClick = [this]
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        if (! tapTimes.empty() && now - tapTimes.back() > 2000.0)
            tapTimes.clear();
        tapTimes.push_back (now);
        if (tapTimes.size() > 5)
            tapTimes.erase (tapTimes.begin());
        if (tapTimes.size() >= 2)
        {
            double sum = 0.0;
            for (size_t i = 1; i < tapTimes.size(); ++i)
                sum += tapTimes[i] - tapTimes[i - 1];
            const double bpm = juce::jlimit (40.0, 240.0,
                                             60000.0 / (sum / (double) (tapTimes.size() - 1)));
            processorRef.setMetronomeBpm (bpm);
            bpmSlider.setValue (bpm, juce::dontSendNotification);
            displayBpm = (int) std::lround (bpm);
            repaint();
        }
    };
    addAndMakeVisible (tapButton);

    startButton.onClick = [this]
    {
        processorRef.setMetronomeRunning (! processorRef.isMetronomeRunning());
        refresh();
    };
    addAndMakeVisible (startButton);

    accentButton.onClick = [this]
    {
        processorRef.setMetronomeAccent (! processorRef.getMetronomeAccent());
        refresh();
    };
    addAndMakeVisible (accentButton);

    for (int i = 0; i < 6; ++i)
    {
        beatPills[i].setButtonText (juce::String (i + 2));
        beatPills[i].setClickingTogglesState (true);
        beatPills[i].onClick = [this, i]
        {
            processorRef.setMetronomeBeatsPerBar (i + 2);
            refresh();
        };
        addAndMakeVisible (beatPills[i]);
    }

    // Fix 28: CLOSE localises (kept current in refresh()).
    closeButton.setButtonText (L (StrId::closeButton, processorRef.isLanguageJP()));
    closeButton.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (closeButton);

    displayBpm = (int) std::lround (processorRef.getMetronomeBpm());
    refresh();
}

void MetronomeOverlay::resized()
{
    const int w = getWidth(), h = getHeight();
    // Fix 35: the overlay is 46 px shorter (352 tall) — the lower
    // cluster rides up with the bottom edge instead of colliding
    // with the bottom-anchored buttons. These h-relative forms
    // reproduce the pre-Fix 35 positions exactly at h=398.
    bpmSlider.setBounds (90, h - 106, 400, 30);
    for (int i = 0; i < 6; ++i)
        beatPills[i].setBounds (677 + i * 56, h - 162, 46, 30);
    tapButton.setBounds (16, h - 52, 96, 36);
    startButton.setBounds (124, h - 52, 110, 36);
    accentButton.setBounds (248, h - 52, 230, 36);
    closeButton.setBounds (w - 126, h - 48, 112, 34);
}

void MetronomeOverlay::refresh()
{
    const int bpm = (int) std::lround (processorRef.getMetronomeBpm());
    if (bpm != displayBpm && ! bpmSlider.isMouseButtonDown())
    {
        displayBpm = bpm;
        bpmSlider.setValue ((double) bpm, juce::dontSendNotification);
    }

    const auto count = processorRef.getMetronomeBeatCount();
    if (count != lastBeatCount)
    {
        lastBeatCount = count;
        beatFlash = 1.0f;
    }
    else
    {
        beatFlash = juce::jmax (0.0f, beatFlash - 0.15f);
    }

    // Fix 38: START/STOP localise through the table, like the
    // tuner's MUTE (the last hardcoded overlay buttons).
    const auto wantStart = L (processorRef.isMetronomeRunning() ? StrId::metroStop
                                                                 : StrId::metroStart,
                              processorRef.isLanguageJP());
    if (startButton.getButtonText() != wantStart)
        startButton.setButtonText (wantStart);
    const auto wantAccent = L (StrId::metroAccentPrefix, processorRef.isLanguageJP())
        + (processorRef.getMetronomeAccent() ? "ON" : "OFF");
    if (accentButton.getButtonText() != wantAccent)
        accentButton.setButtonText (wantAccent);

    const int beats = processorRef.getMetronomeBeatsPerBar();
    for (int i = 0; i < 6; ++i)
        beatPills[i].setToggleState (beats == i + 2, juce::dontSendNotification);

    // Fix 28: the Close button follows the language toggle.
    const auto wantClose = L (StrId::closeButton, processorRef.isLanguageJP());
    if (closeButton.getButtonText() != wantClose)
        closeButton.setButtonText (wantClose);
    repaint();
}

void MetronomeOverlay::paint (juce::Graphics& g)
{
    const float W = (float) getWidth(), H = (float) getHeight();
    g.fillAll (PaletteLookAndFeel::bg);
    g.setColour (PaletteLookAndFeel::surface);
    g.fillRect (0.0f, 0.0f, W, 40.0f);
    g.setColour (PaletteLookAndFeel::vermilion);
    g.setFont (juce::Font (juce::FontOptions (15.0f).withStyle ("Bold")));
    g.drawText ("METRONOME", juce::Rectangle<int> (16, 0, 240, 40),
                juce::Justification::centredLeft, false);

    // Huge BPM readout + caption. Fix 35: the readout's box rides
    // up with the shorter overlay (see resized()) — the h-relative
    // forms below reproduce the pre-Fix 35 positions at h=398.
    g.setColour (PaletteLookAndFeel::paper);
    g.setFont (juce::Font (juce::FontOptions (150.0f).withStyle ("Bold")));
    g.drawText (juce::String (displayBpm), juce::Rectangle<int> (40, (int) H - 334, 480, 180),
                juce::Justification::centred, false);
    g.setColour (PaletteLookAndFeel::muted);
    g.setFont (juce::Font (juce::FontOptions (16.0f).withStyle ("Bold")));
    g.drawText ("BPM", juce::Rectangle<int> (40, (int) H - 152, 480, 22),
                juce::Justification::centred, false);

    // Slider end labels
    g.setFont (juce::Font (juce::FontOptions (11.0f)));
    g.drawText ("40", juce::Rectangle<int> (90, (int) H - 72, 40, 14),
                juce::Justification::centredLeft, false);
    g.drawText ("240", juce::Rectangle<int> (450, (int) H - 72, 40, 14),
                juce::Justification::centredRight, false);

    // Beat dots: the current beat fills vermilion (with a decaying
    // glow right after the beat lands); the rest are muted outlines.
    const int beats = processorRef.getMetronomeBeatsPerBar();
    const bool running = processorRef.isMetronomeRunning();
    const int current = processorRef.getMetronomeBeat();
    const float spacing = 62.0f;
    const float x0 = 840.0f - (float) (beats - 1) * spacing * 0.5f;
    const float cy = H - 248.0f, r = 23.0f;   // Fix 35: rides up with the shorter overlay (150 at h=398)
    for (int i = 0; i < beats; ++i)
    {
        const float cx = x0 + (float) i * spacing;
        if (running && i == current)
        {
            if (i == 0 && processorRef.getMetronomeAccent())
            {
                g.setColour (PaletteLookAndFeel::vermilion.withAlpha (0.35f * beatFlash));
                g.fillEllipse (cx - r - 10.0f * beatFlash, cy - r - 10.0f * beatFlash,
                               (r + 10.0f * beatFlash) * 2.0f, (r + 10.0f * beatFlash) * 2.0f);
            }
            g.setColour (PaletteLookAndFeel::vermilion);
            g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);
        }
        else
        {
            g.setColour (PaletteLookAndFeel::surface);
            g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);
            g.setColour (PaletteLookAndFeel::muted);
            g.drawEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f, 2.0f);
        }
    }

    g.setFont (juce::Font (juce::FontOptions (11.0f).withStyle ("Bold")));
    g.setColour (PaletteLookAndFeel::muted);
    g.drawText ("BEATS PER BAR", juce::Rectangle<int> (620, (int) H - 196, 440, 16),
                juce::Justification::centred, false);
}

//==============================================================================
// Kurisu 1.2: StompSwitch — a chrome footswitch cap. Pressed (on)
// sits lower and darker; released (off) rides high and bright.
void StompSwitch::paint (juce::Graphics& g)
{
    if (! drawCap)
        return;   // Fix 27: the photoreal art carries the footswitch

    const auto bounds = getLocalBounds().toFloat();
    const float d = juce::jmin (bounds.getWidth(), bounds.getHeight());
    const auto circle = juce::Rectangle<float> (bounds.getCentreX() - d * 0.5f,
                                                bounds.getCentreY() - d * 0.5f, d, d);
    const bool on = getToggleState();

    // Mounting washer
    g.setColour (juce::Colour (0xff191919));
    g.fillEllipse (circle);
    g.setColour (juce::Colour (0xff555049));
    g.drawEllipse (circle, 1.5f);

    // Cap
    const auto cap = circle.reduced (d * 0.16f).withY (circle.getY() + (on ? d * 0.10f : d * 0.05f));
    juce::ColourGradient grad (on ? juce::Colour (0xff8f8a82) : juce::Colour (0xffd8d2c8),
                               cap.getX(), cap.getY(),
                               on ? juce::Colour (0xff4c4842) : juce::Colour (0xff8f8a82),
                               cap.getX(), cap.getBottom(), false);
    g.setGradientFill (grad);
    g.fillEllipse (cap);
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.fillEllipse (cap.getX() + cap.getWidth() * 0.28f, cap.getY() + cap.getHeight() * 0.14f,
                   cap.getWidth() * 0.30f, cap.getHeight() * 0.18f);
}

//==============================================================================
// Kurisu 1.2: PedalBox — see the class comment in PluginEditor.h.
PedalBox::PedalBox (juce::Colour body, const juce::String& name)
    : bodyColour (body), pedalName (name)
{
    addAndMakeVisible (stomp);
}

PedalBox::PedalKnob& PedalBox::addKnobCommon (const juce::String& labelText,
                                              bool percentFormat)
{
    auto knob = std::make_unique<PedalKnob>();
    knob->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    knob->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 46, 14);
    knob->slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xd9241c15));
    knob->slider.setColour (juce::Slider::textBoxTextColourId, PaletteLookAndFeel::paper);
    knob->slider.setColour (juce::Slider::textBoxOutlineColourId, PaletteLookAndFeel::muted.withAlpha (0.5f));
    if (percentFormat)
    {
        knob->slider.textFromValueFunction = [] (double v) { return juce::String (v, 0) + " %"; };
        knob->slider.valueFromTextFunction = [] (const juce::String& s) { return s.getDoubleValue(); };
    }
    else
    {
        knob->slider.textFromValueFunction = [] (double v) { return juce::String (v, 1); };
        knob->slider.valueFromTextFunction = [] (const juce::String& s) { return s.getDoubleValue(); };
    }
    addAndMakeVisible (knob->slider);

    knob->label.setText (labelText.toUpperCase(), juce::dontSendNotification);
    knob->label.setJustificationType (juce::Justification::centred);
    knob->label.setColour (juce::Label::textColourId, PaletteLookAndFeel::paper);
    knob->label.setFont (juce::Font (juce::FontOptions (10.0f).withStyle ("Bold")));
    addAndMakeVisible (knob->label);

    knobs.push_back (std::move (knob));
    return *knobs.back();
}

void PedalBox::addKnob (juce::AudioProcessorValueTreeState& apvts,
                        const char* paramId, const juce::String& labelText,
                        bool percentFormat)
{
    auto& knob = addKnobCommon (labelText, percentFormat);
    knob.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        apvts, paramId, knob.slider);
}

void PedalBox::addKnobScaled (juce::AudioProcessorValueTreeState& apvts,
                              const char* paramId, const juce::String& labelText)
{
    // Fix 29: the attachment constructor re-ranges the slider to
    // 0–10 and installs the knob-unit text functions.
    auto& knob = addKnobCommon (labelText, false);
    knob.scaledAttachment = std::make_unique<ScaledSliderAttachment> (
        apvts, paramId, knob.slider);
}

void PedalBox::setStomp (juce::AudioProcessorValueTreeState& apvts, const char* paramId)
{
    stompAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        apvts, paramId, stomp);
}

void PedalBox::setArt (const juce::Image& image, const PedalArtLayout& layout)
{
    artImage = image;
    artLayout = layout;
    hasArt = artImage.isValid();
    stomp.drawCap = ! hasArt;
    if (hasArt)
    {
        // The bypassed twin: desaturated and darkened, so a stomped-off
        // pedal reads as dead hardware (the 1.2 vector behaviour).
        artImageDim = artImage.createCopy();
        juce::Image::BitmapData data (artImageDim, juce::Image::BitmapData::readWrite);
        for (int y = 0; y < data.height; ++y)
        {
            for (int x = 0; x < data.width; ++x)
            {
                const auto c = data.getPixelColour (x, y);
                const float lum = 0.299f * c.getRed() / 255.0f
                                + 0.587f * c.getGreen() / 255.0f
                                + 0.114f * c.getBlue() / 255.0f;
                const auto grey = juce::Colour::fromRGB (
                    (juce::uint8) (lum * 255.0f), (juce::uint8) (lum * 255.0f),
                    (juce::uint8) (lum * 255.0f)).withAlpha (c.getAlpha());
                data.setPixelColour (x, y, c.interpolatedWith (grey, 0.45f).darker (0.55f));
            }
        }

        // Fix 28: the engaged twin. Chris liked the art but found it
        // too dark when a pedal was switched ON (the raw renders are
        // moody, and the board behind them is near-black). A straight
        // gain with a slight saturation lift, pre-rendered here like
        // the dim twin so paint() stays a plain drawImage. The dim
        // bypass twin is untouched — the on/off contrast is the point.
        artImageBright = artImage.createCopy();
        juce::Image::BitmapData bdata (artImageBright, juce::Image::BitmapData::readWrite);
        for (int y = 0; y < bdata.height; ++y)
        {
            for (int x = 0; x < bdata.width; ++x)
            {
                const auto c = bdata.getPixelColour (x, y);
                if (c.getAlpha() == 0)
                    continue;
                const float r = c.getRed() / 255.0f, g = c.getGreen() / 255.0f,
                            b = c.getBlue() / 255.0f;
                const float lum = 0.299f * r + 0.587f * g + 0.114f * b;
                const float sat = 1.08f, gain = 1.28f;
                auto chan = [&] (float v)
                {
                    return (juce::uint8) juce::jlimit (0.0f, 255.0f,
                        (lum + (v - lum) * sat) * gain * 255.0f);
                };
                bdata.setPixelColour (x, y, juce::Colour::fromRGBA (
                    chan (r), chan (g), chan (b), c.getAlpha()));
            }
        }
    }
    resized();
    repaint();
}

juce::Rectangle<int> PedalBox::getExtraArea() const
{
    if (hasArt)
    {
        // Fix 28: the DELAY extras row moves DOWN a hair. Measured
        // from the delay art: the printed name ends at 0.551 of the
        // art height and the LED lens starts at ~0.650 — the 24 px
        // row at 0.562 clears the word above (~3 px) and the lens
        // below (~3 px). Fix 27 put it at 0.515, across the name's
        // lower half — exactly what Chris flagged.
        return { 6, artRect.getY() + (int) (0.562f * (float) artRect.getHeight()),
                 getWidth() - 12, 24 };
    }
    return { 8, 122, getWidth() - 16, 52 };
}

juce::Rectangle<int> PedalBox::getReadoutArea() const
{
    if (hasArt)
    {
        // Fix 28: the sync readout gets its own band — between the
        // LED lens (bottom ~0.688) and the footswitch (top ~0.770).
        // It used to ride 26 px under the extras row, which no
        // longer fits once the row moves into the name/LED band.
        return { 6, artRect.getY() + (int) (0.700f * (float) artRect.getHeight()),
                 getWidth() - 12, 14 };
    }
    return { 8, 122 + 26, getWidth() - 16, 14 };
}

void PedalBox::resized()
{
    const int w = getWidth(), h = getHeight();

    if (hasArt)
    {
        // Fit the art inside the box at its natural aspect (a real
        // stompbox is wider than the tall 1.2 layout slot), centred
        // horizontally and bottom-aligned so the pedal sits on the
        // board. Controls register to the ART, not the slot.
        const float aw = (float) artImage.getWidth(), ah = (float) artImage.getHeight();
        const float scale = juce::jmin ((float) w / aw, (float) h / ah);
        const int dw = juce::roundToInt (aw * scale), dh = juce::roundToInt (ah * scale);
        artRect = { (w - dw) / 2, h - dh, dw, dh };

        const int n = (int) knobs.size();
        for (int i = 0; i < n; ++i)
        {
            auto& k = knobs[(size_t) i];
            k->label.setVisible (false);   // the art prints its own labels
            const float cx = (float) artRect.getX() + artLayout.discX[i] * (float) dw;
            const float cy = (float) artRect.getY() + artLayout.discY * (float) dh;
            const int sw = juce::roundToInt (artLayout.discDiam * (float) dw * 1.12f);
            // Fix 28: the value box drops below the art's printed
            // knob labels. In Fix 27 the box (the slider's bottom
            // 14 px strip) landed exactly on the label band and hid
            // it. The component now grows SYMMETRICALLY around the
            // disc centre: the text-box strip's top sits 4 px below
            // the labels (labelBottom), and the top edge moves up by
            // the same amount the bottom edge moved down, so the
            // rotary area's centre — and with it the fin knob on the
            // disc — is pixel-identical to Fix 27. (The rotary area
            // also stays taller than wide, so the look-and-feel's
            // min(width, height) knob size is unchanged.)
            const int boxTop = artRect.getY()
                             + juce::roundToInt (artLayout.labelBottom * (float) dh) + 4;
            const int compBottom = boxTop + 14;   // 14 = text-box strip height
            const int compTop = 2 * juce::roundToInt (cy) - boxTop;
            k->slider.setBounds (juce::roundToInt (cx) - sw / 2,
                                 compTop, sw, compBottom - compTop);
        }

        const int fsD = juce::roundToInt (artLayout.fsDiam * (float) dw);
        stomp.setBounds (juce::roundToInt ((float) artRect.getX() + artLayout.fsX * (float) dw) - fsD / 2,
                         juce::roundToInt ((float) artRect.getY() + artLayout.fsY * (float) dh) - fsD / 2,
                         fsD, fsD);
        return;
    }

    const int n = (int) knobs.size();
    if (n > 0)
    {
        const int slot = w / n;
        for (int i = 0; i < n; ++i)
        {
            const int cx = slot * i + slot / 2;
            const int sw = juce::jmin (52, slot - 4);
            knobs[(size_t) i]->label .setBounds (slot * i, 6, slot, 14);
            knobs[(size_t) i]->slider.setBounds (cx - sw / 2, 20, sw, 64);
        }
    }
    stomp.setBounds (w / 2 - 22, h - 66, 44, 44);
}

void PedalBox::refresh()
{
    const bool on = stomp.getToggleState();
    for (auto& k : knobs)
        k->slider.setEnabled (on);
    repaint();
}

void PedalBox::paint (juce::Graphics& g)
{
    if (hasArt)
    {
        // Fix 27: photoreal pedal art (approved mockup's look —
        // individual straight-on renders in the mockup's colours,
        // background keyed out). The knob discs in the art are bare:
        // the amp's own fin-knob sliders sit on them (see resized()).
        // The printed name and knob labels are part of the art, so
        // they stay English in both languages, per the standing rule.
        const bool on = stomp.getToggleState();
        const auto r = artRect.toFloat();

        // Soft shadow so the pedal sits on the board.
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (r.translated (0.0f, 5.0f).expanded (2.0f), 12.0f);

        // Fix 28: engaged = the brightened twin; bypassed = the dim
        // twin (unchanged since Fix 27).
        g.drawImage (on ? artImageBright : artImageDim, r,
                     juce::RectanglePlacement::stretchToFit, false);

        // LED: the unlit lens is printed in the art; light it here.
        if (on)
        {
            const float lx = (float) artRect.getX() + artLayout.ledX * (float) artRect.getWidth();
            const float ly = (float) artRect.getY() + artLayout.ledY * (float) artRect.getHeight();
            g.setColour (juce::Colour (0xffff2015).withAlpha (0.30f));
            g.fillEllipse (lx - 10.0f, ly - 10.0f, 20.0f, 20.0f);
            g.setColour (juce::Colour (0xffff3524));
            g.fillEllipse (lx - 6.0f, ly - 6.0f, 12.0f, 12.0f);
            g.setColour (juce::Colours::white.withAlpha (0.75f));
            g.fillEllipse (lx - 2.0f, ly - 3.0f, 4.0f, 3.0f);
        }
        return;
    }

    const auto bounds = getLocalBounds().toFloat().reduced (1.0f);
    const bool on = stomp.getToggleState();

    juce::ColourGradient grad (bodyColour.brighter (on ? 0.28f : 0.10f), bounds.getX(), bounds.getY(),
                               bodyColour.darker (0.55f), bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (bounds, 10.0f);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawRoundedRectangle (bounds, 10.0f, 1.5f);
    g.setColour (juce::Colours::white.withAlpha (on ? 0.20f : 0.08f));
    g.drawRoundedRectangle (bounds.reduced (2.5f), 8.0f, 1.0f);

    // Corner screws
    g.setColour (juce::Colour (0xff2b2b2b));
    for (auto corner : { juce::Point<float> (12.0f, 12.0f),
                         juce::Point<float> (bounds.getRight() - 12.0f, 12.0f),
                         juce::Point<float> (12.0f, bounds.getBottom() - 12.0f),
                         juce::Point<float> (bounds.getRight() - 12.0f, bounds.getBottom() - 12.0f) })
    {
        g.fillEllipse (corner.x - 3.5f, corner.y - 3.5f, 7.0f, 7.0f);
        g.setColour (juce::Colour (0xff777777));
        g.drawLine (corner.x - 2.5f, corner.y, corner.x + 2.5f, corner.y, 1.2f);
        g.setColour (juce::Colour (0xff2b2b2b));
    }

    // Pedal name (a LABEL — English in both languages, by design)
    g.setColour (on ? PaletteLookAndFeel::paper : PaletteLookAndFeel::paper.withAlpha (0.45f));
    g.setFont (juce::Font (juce::FontOptions (16.0f).withStyle ("Bold")));
    g.drawText (pedalName, juce::Rectangle<int> (6, 92, getWidth() - 12, 22),
                juce::Justification::centred, false);

    // LED: lit red while the pedal is on, dead dark while off. It
    // sits beside the stomp, like the real thing.
    const float ledX = (float) getWidth() * 0.5f + 34.0f;
    const float ledY = (float) getHeight() - 60.0f;
    if (on)
    {
        g.setColour (juce::Colour (0xffff2015).withAlpha (0.30f));
        g.fillEllipse (ledX - 4.0f, ledY - 4.0f, 20.0f, 20.0f);
        g.setColour (juce::Colour (0xffff3524));
    }
    else
    {
        g.setColour (juce::Colour (0xff3d0f0a));
    }
    g.fillEllipse (ledX, ledY, 12.0f, 12.0f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawEllipse (ledX, ledY, 12.0f, 12.0f, 1.0f);
}

//==============================================================================
// Kurisu 1.2: PedalsOverlay — see the class comment in PluginEditor.h.
// Colours follow the approved pedalboard v2 mockup: BOOST green,
// COMP blue, CHORUS teal, DELAY charcoal, REVERB bronze.
PedalsOverlay::PedalsOverlay (HaleAudioProcessor& p)
    : processorRef (p),
      boostPedal  (juce::Colour (0xff2e5d3a), "BOOST"),
      compPedal   (juce::Colour (0xff24507e), "COMP"),
      chorusPedal (juce::Colour (0xff1b7f8c), "CHORUS"),
      delayPedal  (juce::Colour (0xff3a3a3c), "DELAY"),
      reverbPedal (juce::Colour (0xff8a5a28), "REVERB")
{
    auto& apvts = processorRef.apvts;

    boostPedal.addKnobScaled (apvts, "boostdrive", "Drive");   // Fix 29: 0–10 in the editor
    boostPedal.addKnob (apvts, "boosttone", "Tone");
    boostPedal.addKnobScaled (apvts, "boostlevel", "Level");   // Fix 29: 0–10 in the editor
    boostPedal.setStomp (apvts, "booston");
    addAndMakeVisible (boostPedal);

    compPedal.addKnob (apvts, "compthr", "Threshold");
    compPedal.addKnob (apvts, "compratio", "Ratio");
    compPedal.addKnob (apvts, "compattack", "Attack");
    compPedal.addKnob (apvts, "comprelease", "Release");
    compPedal.addKnob (apvts, "compmakeup", "Level");
    compPedal.setStomp (apvts, "compon");
    addAndMakeVisible (compPedal);

    chorusPedal.addKnob (apvts, "chorusrate", "Rate");
    chorusPedal.addKnob (apvts, "chorusdepth", "Depth");
    chorusPedal.addKnob (apvts, "chorusmix", "Mix");
    chorusPedal.setStomp (apvts, "choruson");
    addAndMakeVisible (chorusPedal);

    delayPedal.addKnob (apvts, "delaytime", "Time");
    delayPedal.addKnob (apvts, "delayfb", "Feedback");
    delayPedal.addKnob (apvts, "delaymix", "Mix");
    delayPedal.setStomp (apvts, "delayon");
    addAndMakeVisible (delayPedal);

    reverbPedal.addKnob (apvts, "reverb", "Level", true);
    reverbPedal.addKnob (apvts, "reverbdecay", "Decay");
    reverbPedal.addKnob (apvts, "reverbtone", "Tone");
    reverbPedal.addKnob (apvts, "reverbpredelay", "Pre-delay");
    reverbPedal.setStomp (apvts, "reverbon");
    addAndMakeVisible (reverbPedal);

    // Fix 27: photoreal pedal art — individual straight-on renders
    // in the approved mockup's colours (green Boost, charcoal Comp,
    // indigo Chorus, dark Delay, bronze Reverb), backgrounds keyed
    // out. Layout fractions measured from the renders; the knob
    // sliders sit on the art's bare discs. If an image ever fails to
    // load, that pedal keeps its 1.2 vector body.
    {
        PedalArtLayout boostArt;
        boostArt.discX[0] = 0.194f; boostArt.discX[1] = 0.500f; boostArt.discX[2] = 0.805f;
        boostArt.discY = 0.165f; boostArt.discDiam = 0.262f;
        boostArt.labelBottom = 0.322f;   // Fix 28 (measured)
        boostArt.ledX = 0.498f; boostArt.ledY = 0.699f;
        boostArt.fsX = 0.496f; boostArt.fsY = 0.863f; boostArt.fsDiam = 0.15f;
        boostPedal.setArt (juce::ImageFileFormat::loadFrom (BinaryData::pedalboost_png,
                                                            (size_t) BinaryData::pedalboost_pngSize),
                           boostArt);

        PedalArtLayout compArt;
        compArt.discX[0] = 0.123f; compArt.discX[1] = 0.310f; compArt.discX[2] = 0.495f;
        compArt.discX[3] = 0.680f; compArt.discX[4] = 0.866f;
        compArt.discY = 0.187f; compArt.discDiam = 0.145f;
        compArt.labelBottom = 0.298f;   // Fix 28 (measured)
        compArt.ledX = 0.498f; compArt.ledY = 0.691f;
        compArt.fsX = 0.495f; compArt.fsY = 0.841f; compArt.fsDiam = 0.15f;
        compPedal.setArt (juce::ImageFileFormat::loadFrom (BinaryData::pedalcomp_png,
                                                           (size_t) BinaryData::pedalcomp_pngSize),
                          compArt);

        PedalArtLayout chorusArt;
        chorusArt.discX[0] = 0.196f; chorusArt.discX[1] = 0.500f; chorusArt.discX[2] = 0.808f;
        chorusArt.discY = 0.172f; chorusArt.discDiam = 0.255f;
        chorusArt.labelBottom = 0.317f;   // Fix 28 (measured)
        chorusArt.ledX = 0.500f; chorusArt.ledY = 0.675f;
        chorusArt.fsX = 0.495f; chorusArt.fsY = 0.842f; chorusArt.fsDiam = 0.15f;
        chorusPedal.setArt (juce::ImageFileFormat::loadFrom (BinaryData::pedalchorus_png,
                                                             (size_t) BinaryData::pedalchorus_pngSize),
                            chorusArt);

        PedalArtLayout delayArt;
        delayArt.discX[0] = 0.198f; delayArt.discX[1] = 0.524f; delayArt.discX[2] = 0.821f;
        delayArt.discY = 0.188f; delayArt.discDiam = 0.21f;
        delayArt.labelBottom = 0.322f;   // Fix 28 (measured)
        delayArt.ledX = 0.499f; delayArt.ledY = 0.659f;
        delayArt.fsX = 0.498f; delayArt.fsY = 0.838f; delayArt.fsDiam = 0.20f;
        delayPedal.setArt (juce::ImageFileFormat::loadFrom (BinaryData::pedaldelay_png,
                                                            (size_t) BinaryData::pedaldelay_pngSize),
                           delayArt);

        PedalArtLayout reverbArt;
        reverbArt.discX[0] = 0.156f; reverbArt.discX[1] = 0.388f;
        reverbArt.discX[2] = 0.615f; reverbArt.discX[3] = 0.846f;
        reverbArt.discY = 0.181f; reverbArt.discDiam = 0.228f;
        reverbArt.labelBottom = 0.320f;   // Fix 28 (measured)
        reverbArt.ledX = 0.495f; reverbArt.ledY = 0.661f;
        reverbArt.fsX = 0.494f; reverbArt.fsY = 0.839f; reverbArt.fsDiam = 0.17f;
        reverbPedal.setArt (juce::ImageFileFormat::loadFrom (BinaryData::pedalreverb_png,
                                                             (size_t) BinaryData::pedalreverb_pngSize),
                            reverbArt);
    }

    // DELAY extras (children of the overlay, positioned over the
    // delay pedal's extra strip in resized()).
    delayTapButton.setTooltip (L (StrId::delayTapTooltip, processorRef.isLanguageJP()));
    delayTapButton.onClick = [this] { processorRef.tapDelayTempo(); };
    addAndMakeVisible (delayTapButton);

    delaySyncToggle.setClickingTogglesState (true);
    delaySyncToggle.setColour (juce::ToggleButton::textColourId, PaletteLookAndFeel::paper);
    addAndMakeVisible (delaySyncToggle);
    delaySyncAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        apvts, "delaysync", delaySyncToggle);

    delayDivBox.addItemList ({ "1/4", "1/8", "1/8.", "1/16", "1/2" }, 1);
    addAndMakeVisible (delayDivBox);
    delayDivAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        apvts, "delaydiv", delayDivBox);

    delayReadout.setColour (juce::Label::textColourId, PaletteLookAndFeel::muted);
    delayReadout.setFont (juce::Font (juce::FontOptions (11.0f)));
    delayReadout.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (delayReadout);

    // Fix 28: CLOSE localises (kept current in refresh()).
    closeButton.setButtonText (L (StrId::closeButton, processorRef.isLanguageJP()));
    closeButton.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (closeButton);
}

void PedalsOverlay::paint (juce::Graphics& g)
{
    const float W = (float) getWidth(), H = (float) getHeight();
    g.fillAll (PaletteLookAndFeel::bg);
    g.setColour (PaletteLookAndFeel::surface);
    g.fillRect (0.0f, 0.0f, W, 40.0f);
    g.setColour (PaletteLookAndFeel::vermilion);
    g.setFont (juce::Font (juce::FontOptions (15.0f).withStyle ("Bold")));
    g.drawText ("PEDALS", juce::Rectangle<int> (16, 0, 160, 40),
                juce::Justification::centredLeft, false);
    // Fix 33: the "BOOST > COMP > CHORUS > DELAY > REVERB" chain
    // text that sat beside the PEDALS title is removed (Chris) —
    // the pedals are labelled on their own faces.

    // The board the pedals sit on.
    g.setColour (juce::Colour (0xff0d0a07));
    g.fillRoundedRectangle (8.0f, 46.0f, W - 16.0f, H - 54.0f, 8.0f);
    g.setColour (PaletteLookAndFeel::muted.withAlpha (0.25f));
    g.drawRoundedRectangle (8.0f, 46.0f, W - 16.0f, H - 54.0f, 8.0f, 1.0f);
}

void PedalsOverlay::resized()
{
    closeButton.setBounds (getWidth() - 104, 6, 88, 28);

    const int y = 54, h = getHeight() - 62;
    const int widths[5] = { 170, 258, 170, 208, 214 };
    PedalBox* pedals[5] = { &boostPedal, &compPedal, &chorusPedal, &delayPedal, &reverbPedal };
    int x = 16;
    for (int i = 0; i < 5; ++i)
    {
        pedals[i]->setBounds (x, y, widths[i], h);
        x += widths[i] + 8;
    }

    // DELAY extras over the delay pedal's extra strip; the sync
    // readout in its own band below the LED (Fix 28).
    const auto extra = delayPedal.getExtraArea().translated (delayPedal.getX(), delayPedal.getY());
    delayTapButton.setBounds (extra.getX(), extra.getY(), 52, 24);
    delaySyncToggle.setBounds (extra.getX() + 58, extra.getY(), 64, 24);
    delayDivBox.setBounds (extra.getX() + 126, extra.getY(), 66, 24);
    const auto readout = delayPedal.getReadoutArea().translated (delayPedal.getX(), delayPedal.getY());
    delayReadout.setBounds (readout);
}

void PedalsOverlay::refresh()
{
    boostPedal.refresh();
    compPedal.refresh();
    chorusPedal.refresh();
    delayPedal.refresh();
    reverbPedal.refresh();

    // Fix 28: the Close button follows the language toggle.
    const auto wantClose = L (StrId::closeButton, processorRef.isLanguageJP());
    if (closeButton.getButtonText() != wantClose)
        closeButton.setButtonText (wantClose);

    const bool jp = processorRef.isLanguageJP();
    delayTapButton.setTooltip (L (StrId::delayTapTooltip, jp));
    juce::String readout;
    if (auto* v = processorRef.apvts.getRawParameterValue ("delaysync"); v != nullptr && v->load() > 0.5f)
    {
        readout = L (processorRef.delaySyncUsingHost() ? StrId::delaySyncHost
                                                       : StrId::delaySyncMetro, jp)
                + " - " + juce::String (processorRef.getEffectiveDelayMs(), 0) + " ms";
    }
    if (delayReadout.getText() != readout)
        delayReadout.setText (readout, juce::dontSendNotification);
}

//==============================================================================
// Kurisu 1.2: AboutOverlay — see the class comment in PluginEditor.h.
AboutOverlay::AboutOverlay (HaleAudioProcessor& p) : processorRef (p)
{
    // Fix 34: the About page is rebuilt to Chris's approved mockup
    // composition — a left-aligned text column with Kuri large at
    // the right edge. The Fix 27 centred column and its badge are
    // gone (the badge asset stays embedded; it is simply not drawn
    // here any more).
    kuriImage = juce::ImageFileFormat::loadFrom (BinaryData::kuri_png,
                                                 (size_t) BinaryData::kuri_pngSize);

    storyLabel.setJustificationType (juce::Justification::centredLeft);
    storyLabel.setColour (juce::Label::textColourId, PaletteLookAndFeel::paper);
    storyLabel.setFont (juce::Font (juce::FontOptions (14.0f)));
    addAndMakeVisible (storyLabel);

    creditsLabel.setJustificationType (juce::Justification::centredLeft);
    creditsLabel.setColour (juce::Label::textColourId, PaletteLookAndFeel::muted);
    creditsLabel.setFont (juce::Font (juce::FontOptions (12.0f)));
    addAndMakeVisible (creditsLabel);

    versionLabel.setJustificationType (juce::Justification::centredLeft);
    versionLabel.setColour (juce::Label::textColourId, PaletteLookAndFeel::muted);
    versionLabel.setFont (juce::Font (juce::FontOptions (12.0f).withStyle ("Bold")));
    addAndMakeVisible (versionLabel);

    // Fix 41: the update status slot, in the dead space on the
    // version row (the version text is short; the text column runs
    // to x=692 and Kuri starts near x=860, so nothing moves). The
    // link is a flat vermilion TextButton; the up-to-date note is a
    // muted label in the version label's own voice. Both start
    // hidden — the status is unknown until the checker speaks, and
    // unknown means the plain 1.4.0 version line.
    updateLink.setColour (juce::TextButton::buttonColourId, juce::Colour (0x00000000));
    updateLink.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0x00000000));
    updateLink.setColour (juce::TextButton::textColourOffId, PaletteLookAndFeel::vermilion);
    updateLink.setColour (juce::TextButton::textColourOnId, PaletteLookAndFeel::vermilion);
    updateLink.onClick = [this]
    {
        juce::URL (updateReleaseUrl.isNotEmpty() ? updateReleaseUrl
                                                 : juce::String (UpdateChecker::releasesPageUrl()))
            .launchInDefaultBrowser();
    };
    addChildComponent (updateLink);

    updateStatusLabel.setJustificationType (juce::Justification::centredLeft);
    updateStatusLabel.setColour (juce::Label::textColourId, PaletteLookAndFeel::muted);
    updateStatusLabel.setFont (juce::Font (juce::FontOptions (12.0f)));
    updateStatusLabel.setInterceptsMouseClicks (false, false);
    addChildComponent (updateStatusLabel);

    updateChecker.onStatus = [this] (UpdateChecker::Status status,
                                     const juce::String& version,
                                     const juce::String& url)
    {
        setUpdateStatus (status, version, url);
    };

    // Fix 36: both links are PillButtons with identical styling
    // (paper text on the shared pill); only their actions differ.
    latestLink.setColour (juce::TextButton::textColourOffId, PaletteLookAndFeel::paper);
    latestLink.setColour (juce::TextButton::textColourOnId, PaletteLookAndFeel::paper);
    latestLink.onClick = []
    {
        juce::URL ("https://github.com/retr0type/kurisu-amps/releases").launchInDefaultBrowser();
    };
    addAndMakeVisible (latestLink);

    // The manual button: a pill like latestLink, but its target is
    // decided at click time (local PDF first, online fallback —
    // see openManual).
    manualLink.setColour (juce::TextButton::textColourOffId, PaletteLookAndFeel::paper);
    manualLink.setColour (juce::TextButton::textColourOnId, PaletteLookAndFeel::paper);
    manualLink.onClick = [this] { openManual(); };
    addAndMakeVisible (manualLink);

    kofiButton.setColour (juce::TextButton::buttonColourId, PaletteLookAndFeel::vermilion);
    kofiButton.setColour (juce::TextButton::textColourOffId, PaletteLookAndFeel::paper);
    kofiButton.onClick = []
    {
        juce::URL ("https://ko-fi.com/kurisuamps").launchInDefaultBrowser();
    };
    addAndMakeVisible (kofiButton);

    // Kuri's nameplate (the name itself is a label — it stays as-is
    // in both languages).
    nameplateLabel.setText (juce::String (juce::CharPointer_UTF8 ("\xe3\x82\xaf\xe3\x83\xaa \xc2\xb7 KURI")),
                            juce::dontSendNotification);
    nameplateLabel.setJustificationType (juce::Justification::centred);
    nameplateLabel.setFont (juce::Font (juce::FontOptions (11.0f).withStyle ("Bold")));
    nameplateLabel.setColour (juce::Label::textColourId, PaletteLookAndFeel::paper);
    nameplateLabel.setColour (juce::Label::backgroundColourId, juce::Colour (0xff0d0a07));
    addAndMakeVisible (nameplateLabel);

    // Kurisu 1.4: the skin picker. Each thumbnail shows its own
    // plate (the same BinaryData images the editor paints with);
    // clicking one applies the skin to the processor immediately —
    // the editor hears about it through onSkinChanged and swaps
    // the Main view's plate behind this overlay.
    {
        static const struct { const char* data; int size; } plates[HaleAudioProcessor::kNumSkins] = {
            { BinaryData::plateblackout_png, (int) BinaryData::plateblackout_pngSize },
            { BinaryData::plateseigaiha_png, (int) BinaryData::plateseigaiha_pngSize },
            { BinaryData::plate_png,         (int) BinaryData::plate_pngSize }
        };
        // Kurisu 1.4 (badge layer): the thumbnails' plates are
        // badgeless too, so each thumb also gets its skin's badge
        // layer (SkinThumbButton draws it over the plate).
        static const struct { const char* data; int size; } badges[HaleAudioProcessor::kNumSkins] = {
            { BinaryData::badgeblackout_png, (int) BinaryData::badgeblackout_pngSize },
            { BinaryData::badgeseigaiha_png, (int) BinaryData::badgeseigaiha_pngSize },
            { BinaryData::badgeclassic_png,  (int) BinaryData::badgeclassic_pngSize }
        };
        for (int i = 0; i < HaleAudioProcessor::kNumSkins; ++i)
        {
            skinThumbs[i].setImage (juce::ImageFileFormat::loadFrom (plates[i].data,
                                                                     (size_t) plates[i].size));
            skinThumbs[i].setBadgeImage (juce::ImageFileFormat::loadFrom (badges[i].data,
                                                                          (size_t) badges[i].size));
            skinThumbs[i].onClick = [this, i]
            {
                processorRef.setSkin (i);
                refreshSkinPicker();
                if (onSkinChanged) onSkinChanged();
            };
            addAndMakeVisible (skinThumbs[i]);

            skinNameLabels[i].setJustificationType (juce::Justification::centred);
            skinNameLabels[i].setFont (juce::Font (juce::FontOptions (11.0f)));
            skinNameLabels[i].setColour (juce::Label::textColourId, PaletteLookAndFeel::paper);
            skinNameLabels[i].setInterceptsMouseClicks (false, false);
            addAndMakeVisible (skinNameLabels[i]);
        }
    }

    closeButton.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (closeButton);

    refresh();
}

void AboutOverlay::refreshSkinPicker()
{
    const bool jp = processorRef.isLanguageJP();
    static const StrId nameIds[HaleAudioProcessor::kNumSkins] = {
        StrId::skinNameBlackout, StrId::skinNameSeigaiha, StrId::skinNameClassic
    };
    const int current = processorRef.getSkin();
    for (int i = 0; i < HaleAudioProcessor::kNumSkins; ++i)
    {
        skinThumbs[i].setSelected (i == current);
        skinNameLabels[i].setText (L (nameIds[i], jp), juce::dontSendNotification);
        // The selected skin's name takes the vermilion accent, the
        // same selected-state language as the thumbnail outline.
        skinNameLabels[i].setColour (juce::Label::textColourId,
                                     i == current ? PaletteLookAndFeel::vermilion
                                                  : PaletteLookAndFeel::paper);
    }
    repaint();
}

juce::Array<juce::File> AboutOverlay::manualCandidates (bool jp)
{
    const auto fileName = jp ? "Kurisu-User-Manual-JP.pdf" : "Kurisu-User-Manual-EN.pdf";

    juce::Array<juce::File> candidates;
    // Fix 37: the INSTALLER location comes first. The installers
    // refresh it on every install, so it always carries the
    // manual for the version actually installed — the installer
    // is the source of truth. The per-user companion folder is
    // the fallback, for zip/source builds that never ran an
    // installer. Before Fix 37 the order was the other way
    // round, and a stale PDF left in the per-user folder by an
    // old zip install outranked the fresh installer copy
    // forever (Chris's Mac, 2026-12-21: 1.2-era PDFs in
    // ~/Library/Chris Hale/Kurisu/Manuals shadowed the manuals
    // the 1.3.3 pkg had just installed).
    // 1. System companion folder installed by the installers.
   #if JUCE_MAC
    candidates.add (juce::File ("/Library/Application Support/Kurisu/Manuals").getChildFile (fileName));
   #else
    candidates.add (juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory)
                        .getChildFile ("Kurisu").getChildFile ("Manuals").getChildFile (fileName));
   #endif
    // 2. Per-user companion folder (same root as the presets).
    candidates.add (juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                        .getChildFile ("Chris Hale").getChildFile ("Kurisu")
                        .getChildFile ("Manuals").getChildFile (fileName));
    return candidates;
}

juce::File AboutOverlay::findLocalManual (bool jp)
{
    for (const auto& f : manualCandidates (jp))
        if (f.existsAsFile())
            return f;
    return {};
}

void AboutOverlay::openManual()
{
    const bool jp = processorRef.isLanguageJP();
    const auto local = findLocalManual (jp);
    // Fix 32: open the local PDF with startAsProcess() and CHECK the
    // result. The old code launched it as a URL and returned
    // unconditionally — when that launch failed, the click was a
    // silent dead-end and the online fallback below never ran.
    if (local.existsAsFile() && local.startAsProcess())
        return;
    const auto fileName = jp ? "Kurisu-User-Manual-JP.pdf" : "Kurisu-User-Manual-EN.pdf";
    juce::URL ("https://github.com/retr0type/kurisu-amps/releases/latest/download/"
               + juce::String (fileName)).launchInDefaultBrowser();
}

void AboutOverlay::refresh()
{
    const bool jp = processorRef.isLanguageJP();
    closeButton.setButtonText (L (StrId::closeButton, jp));   // Fix 28
    versionLabel.setText (L (StrId::aboutVersionPrefix, jp) + KURISU_VERSION_STRING, juce::dontSendNotification);
    latestLink.setButtonText (L (StrId::aboutLatest, jp));
    manualLink.setButtonText (L (StrId::aboutManual, jp));
    kofiButton.setButtonText (L (StrId::aboutKofi, jp));
    storyLabel.setText (L (StrId::aboutStory, jp), juce::dontSendNotification);
    creditsLabel.setText (L (StrId::aboutCredits, jp), juce::dontSendNotification);
    layoutLinkPills();   // Fix 36: pill widths follow the (new) texts
    refreshSkinPicker(); // Kurisu 1.4: names + selection follow the language
    applyUpdateStatus(); // Fix 41: the status texts follow the language too
    repaint();
}

void AboutOverlay::visibilityChanged()
{
    // Fix 41: About opening is the update check's only trigger.
    if (isVisible())
        updateChecker.checkIfNeeded();
}

void AboutOverlay::setUpdateStatus (UpdateChecker::Status status,
                                    const juce::String& latestVersion,
                                    const juce::String& releaseUrl)
{
    updateStatus = status;
    updateLatestVersion = latestVersion;
    updateReleaseUrl = releaseUrl;
    applyUpdateStatus();
    repaint();
}

void AboutOverlay::applyUpdateStatus()
{
    const bool jp = processorRef.isLanguageJP();
    const bool available = updateStatus == UpdateChecker::Status::updateAvailable;
    const bool upToDate  = updateStatus == UpdateChecker::Status::upToDate;

    if (available)
        updateLink.setButtonText (L (StrId::updateAvailable, jp)
                                      .replace ("{v}", updateLatestVersion));
    if (upToDate)
        updateStatusLabel.setText (L (StrId::updateUpToDate, jp), juce::dontSendNotification);

    updateLink.setVisible (available);
    updateStatusLabel.setVisible (upToDate);
    if (! available && ! upToDate)
        return;

    // The slot starts just after the version text on its own row
    // (versionLabel: x=32, y=112, 12 pt bold) and is fitted to the
    // status text; nothing else on the page moves.
    const int x = 32 + juce::roundToInt (juce::TextLayout::getStringWidth (
                        versionLabel.getFont(), versionLabel.getText())) + 16;
    if (available)
    {
        const auto font = updateLink.getLookAndFeel().getTextButtonFont (updateLink, 18);
        const int w = juce::roundToInt (juce::TextLayout::getStringWidth (
                            font, updateLink.getButtonText())) + 8;
        updateLink.setBounds (x, 112, w, 18);
    }
    else
    {
        const int w = juce::roundToInt (juce::TextLayout::getStringWidth (
                            updateStatusLabel.getFont(), updateStatusLabel.getText())) + 4;
        updateStatusLabel.setBounds (x, 112, w, 18);
    }
}

juce::String AboutOverlay::updateStatusTextForTest() const
{
    if (updateLink.isVisible())
        return updateLink.getButtonText();
    if (updateStatusLabel.isVisible())
        return updateStatusLabel.getText();
    return {};
}

juce::Rectangle<int> AboutOverlay::updateStatusBoundsForTest() const
{
    if (updateLink.isVisible())
        return updateLink.getBounds();
    if (updateStatusLabel.isVisible())
        return updateStatusLabel.getBounds();
    return {};
}

void AboutOverlay::layoutLinkPills()
{
    // Fix 36: each pill is fitted to its current text at the
    // button's own font (the same font paintButton draws with),
    // plus padding; the pair sits side by side with an 8 px gap.
    // Measuring at runtime is what makes the JP texts fit their
    // pills exactly as the EN ones do.
    const int pillH = linkPillHeight(), pillY = 136, gap = 8, pad = 30;
    auto fitWidth = [pillH, pad] (juce::TextButton& b)
    {
        const auto font = b.getLookAndFeel().getTextButtonFont (b, pillH);
        return juce::roundToInt (juce::TextLayout::getStringWidth (font, b.getButtonText())) + pad;
    };
    const int latestW = fitWidth (latestLink);
    latestLink.setBounds (32, pillY, latestW, pillH);
    manualLink.setBounds (32 + latestW + gap, pillY, fitWidth (manualLink), pillH);
}

void AboutOverlay::resized()
{
    // Fix 34: the approved mockup composition, in the app's flat
    // style — everything left-aligned in a column at x=32 (the MIDI
    // block included), the Ko-fi button bottom-LEFT, and Kuri LARGE
    // at the right edge with his nameplate centred under him.
    // Fix 35: the window is 46 px shorter, so the overlay is
    // 1100x352 now — the Ko-fi button anchors to the bottom
    // (H - 54, which reproduces the old y=344 exactly at H=398)
    // instead of sitting at a fixed y that would fall off the
    // bottom edge.
    // Fix 36: the column is compacted into one continuous stack
    // under the (larger) title — version 112, link pills 136, story
    // 168, credits 190, MIDI heading/line at 224/242 (paint) — with
    // even 14-18 px gaps and no dead air before the MIDI block.
    // The text column still ends at x=692; Kuri (220 tall now, left
    // edge ~860) never meets it.
    // Kurisu 1.4: the skin picker takes the band under the MIDI
    // line, and the Ko-fi button keeps its bottom anchor but at
    // x=475 (see below) — "bottom-left" above is the Fix 34
    // composition this round amends.
    const int W = getWidth();
    const int H = getHeight();
    closeButton.setBounds (W - 104, 6, 88, 28);

    versionLabel.setBounds (32, 112, 400, 18);
    applyUpdateStatus();   // Fix 41: the status slot rides the version row
    layoutLinkPills();
    storyLabel.setBounds (32, 168, 660, 20);
    creditsLabel.setBounds (32, 190, 660, 18);

    // Kurisu 1.4: the skin picker fills the free band under the
    // MIDI line (heading in paint at 266, thumbnails at 284, names
    // at 332). The Ko-fi button — the ONLY pre-1.4 element that
    // moves — slides right along the same bottom anchor to clear
    // the thumbnails (x 32 -> 475; it still ends at x=725, well
    // clear of Kuri at ~860).
    for (int i = 0; i < HaleAudioProcessor::kNumSkins; ++i)
    {
        skinThumbs[i].setBounds (skinThumbBounds (i));
        skinNameLabels[i].setBounds (skinNameBounds (i));
    }

    kofiButton.setBounds (475, H - 54, 250, 30);

    const int kuriH = 220;
    const int kuriW = kuriImage.isValid()
        ? juce::roundToInt ((float) kuriH * (float) kuriImage.getWidth()
                                        / (float) kuriImage.getHeight())
        : 226;
    kuriRect = { W - 14 - kuriW, H - 28 - kuriH, kuriW, kuriH };
    nameplateLabel.setBounds (kuriRect.getCentreX() - 55, H - 24, 110, 14);
}

void AboutOverlay::paint (juce::Graphics& g)
{
    const float W = (float) getWidth();
    g.fillAll (PaletteLookAndFeel::bg);
    g.setColour (PaletteLookAndFeel::surface);
    g.fillRect (0.0f, 0.0f, W, 40.0f);
    g.setColour (PaletteLookAndFeel::vermilion);
    g.setFont (juce::Font (juce::FontOptions (15.0f).withStyle ("Bold")));
    g.drawText ("ABOUT", juce::Rectangle<int> (16, 0, 160, 40),
                juce::Justification::centredLeft, false);

    // Fix 34: the KURISU title, left-aligned like the mockup, with
    // a thin vermilion rule under it. (No badge — see resized().)
    // Fix 36: the title grows to 46 px bold, and the rule is sized
    // to the title's measured width instead of a fixed 300 px line
    // that outran the old, smaller wordmark.
    g.setColour (PaletteLookAndFeel::paper);
    const auto titleFont = juce::Font (juce::FontOptions (titleFontSize()).withStyle ("Bold"));
    g.setFont (titleFont);
    g.drawText ("KURISU", titleBounds(),
                juce::Justification::centredLeft, false);
    g.setColour (PaletteLookAndFeel::vermilion);
    g.fillRect (32.0f, (float) titleBounds().getBottom() + 4.0f,
                juce::TextLayout::getStringWidth (titleFont, "KURISU"), 2.0f);

    // MIDI map (labels — English in both languages), left-aligned
    // in the same column as everything else (Fix 34). Fix 36: the
    // block pulls up into the compacted stack (224/242 — no dead
    // air between the credits and the heading any more).
    g.setColour (PaletteLookAndFeel::muted);
    g.setFont (juce::Font (juce::FontOptions (10.0f).withStyle ("Bold")));
    g.drawText (L (StrId::aboutMidiHeading, processorRef.isLanguageJP()),
                midiHeadingBounds(),
                juce::Justification::centredLeft, false);
    g.setFont (juce::Font (juce::FontOptions (11.0f)));
    g.drawText ("CC20 Channel - CC21 Reverb - CC22 Boost - CC23 Comp - CC24 Chorus - CC25 Delay - Program Change: Presets",
                midiLineBounds(),
                juce::Justification::centredLeft, false);

    // Kurisu 1.4: the skin picker heading, in the MIDI heading's
    // own style (the thumbnails + names are components, placed in
    // resized()).
    g.setColour (PaletteLookAndFeel::muted);
    g.setFont (juce::Font (juce::FontOptions (10.0f).withStyle ("Bold")));
    g.drawText (L (StrId::skinHeading, processorRef.isLanguageJP()),
                skinHeadingBounds(),
                juce::Justification::centredLeft, false);

    // Kuri, large at the right edge (Fix 34).
    if (kuriImage.isValid())
        g.drawImage (kuriImage, kuriRect.getX(), kuriRect.getY(),
                     kuriRect.getWidth(), kuriRect.getHeight(),
                     0, 0, kuriImage.getWidth(), kuriImage.getHeight());
}
