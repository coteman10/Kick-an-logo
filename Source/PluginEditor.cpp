#include "PluginEditor.h"

using namespace pk;

static juce::String fxId (int i) { return "fx" + juce::String (i); }

//==============================================================================
// Neon drawing helpers
namespace
{
    // A fluorescent tube: soft halo layers, the coloured glass, and a hot white core.
    void glowPath (juce::Graphics& g, const juce::Path& p, juce::Colour c, float core, float intensity = 1.0f)
    {
        static const float wMul[] = { 6.5f, 4.6f, 3.1f, 1.9f };
        static const float aMul[] = { 0.05f, 0.08f, 0.15f, 0.30f };

        const auto style = [] (float w)
        {
            return juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        };

        for (int i = 0; i < 4; ++i)
        {
            g.setColour (c.withAlpha (aMul[i] * intensity));
            g.strokePath (p, style (core * wMul[i]));
        }

        g.setColour (c.withMultipliedAlpha (juce::jlimit (0.0f, 1.0f, intensity)));
        g.strokePath (p, style (core));

        g.setColour (c.interpolatedWith (juce::Colours::white, 0.75f).withMultipliedAlpha (juce::jlimit (0.0f, 1.0f, intensity)));
        g.strokePath (p, style (core * 0.38f));
    }

    juce::Path lineOf (juce::Point<float> a, juce::Point<float> b)
    {
        juce::Path p;
        p.startNewSubPath (a);
        p.lineTo (b);
        return p;
    }

    juce::Colour neonOf (const juce::Slider& s)
    {
        const auto& props = s.getProperties();
        if (props.contains ("neon"))
            return juce::Colour ((juce::uint32) (juce::int64) props["neon"]);
        return ui::cyan;
    }

    void ringNeon (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour col, float core, float intensity)
    {
        juce::Path ring;
        ring.addEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        glowPath (g, ring, col, core, intensity);
    }
}

//==============================================================================
KickLookAndFeel::KickLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff0a0d16));
    setColour (juce::ComboBox::outlineColourId,    ui::blue);
    setColour (juce::ComboBox::textColourId,       ui::white);
    setColour (juce::ComboBox::arrowColourId,      ui::cyan);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff0a0d16));
    setColour (juce::PopupMenu::textColourId,       ui::white);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, ui::blue);
    setColour (juce::PopupMenu::highlightedTextColourId,       ui::white);
}

void KickLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                        float startAngle, float endAngle, juce::Slider& slider)
{
    const auto neon = neonOf (slider);
    const float R = (float) juce::jmin (w, h) * 0.5f - 16.0f;   // margin so the glow is not clipped
    const juce::Point<float> c ((float) x + (float) w * 0.5f, (float) y + (float) h * 0.5f);

    // black mirror disc
    juce::ColourGradient disc (juce::Colour (0xff111729), c.x - R * 0.4f, c.y - R * 0.5f,
                               juce::Colour (0xff020308), c.x + R, c.y + R, true);
    g.setGradientFill (disc);
    g.fillEllipse (c.x - R, c.y - R, R * 2.0f, R * 2.0f);

    // infinity-mirror tunnel: rings shrink toward the centre and fade out
    for (int k = 1; k <= 4; ++k)
    {
        const float r = R * (0.84f - 0.15f * (float) (k - 1));
        const float a = 0.85f * std::pow (0.6f, (float) (k - 1));
        ringNeon (g, c, r, neon, 2.4f - 0.35f * (float) k, a);
    }

    // value arc on the outer rim: dim tube = unlit, bright = lit
    const float r0 = R * 0.95f;
    const float angle = startAngle + pos * (endAngle - startAngle);

    juce::Path unlit;
    unlit.addCentredArc (c.x, c.y, r0, r0, 0.0f, startAngle, endAngle, true);
    g.setColour (neon.withAlpha (0.16f));
    g.strokePath (unlit, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (pos > 0.002f)
    {
        juce::Path lit;
        lit.addCentredArc (c.x, c.y, r0, r0, 0.0f, startAngle, angle, true);
        glowPath (g, lit, neon, 4.4f);
    }

    // pointer
    const juce::Point<float> dir (std::sin (angle), -std::cos (angle));
    const auto p1 = c + dir * (R * 0.22f);
    const auto p2 = c + dir * (R * 0.72f);
    glowPath (g, lineOf (p1, p2), neon, 4.0f);

    g.setColour (juce::Colour (0xff020308));
    g.fillEllipse (c.x - R * 0.10f, c.y - R * 0.10f, R * 0.2f, R * 0.2f);
}

void KickLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                        float minPos, float, juce::Slider::SliderStyle,
                                        juce::Slider& slider)
{
    const auto neon = neonOf (slider);
    const float cx  = (float) x + (float) w * 0.5f;
    const float top = (float) y;
    const float bot = (float) (y + h);

    // black mirror slot with receding neon frames (infinity-mirror)
    const juce::Rectangle<float> slot (cx - 21.0f, top, 42.0f, (float) h);
    juce::ColourGradient grad (juce::Colour (0xff0e1220), slot.getX(), slot.getY(),
                               juce::Colour (0xff03040a), slot.getRight(), slot.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (slot, 6.0f);

    for (int k = 0; k < 4; ++k)
    {
        const auto r = slot.reduced (1.5f + (float) k * 3.2f, 1.5f + (float) k * 7.0f);
        g.setColour (neon.withAlpha (0.55f * std::pow (0.55f, (float) k)));
        g.drawRoundedRectangle (r, juce::jmax (1.0f, 5.0f - (float) k), 1.2f);
    }

    // the tube: glass (unlit) + lit part from the bottom up to the thumb
    const auto trackTop = juce::Point<float> (cx, top + 4.0f);
    const auto trackBot = juce::Point<float> (cx, bot - 4.0f);
    g.setColour (juce::Colour (0xff161b2b));
    g.strokePath (lineOf (trackTop, trackBot), juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (neon.withAlpha (0.18f));
    g.strokePath (lineOf (trackTop, trackBot), juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (pos < minPos - 1.0f)
        glowPath (g, lineOf ({ cx, minPos }, { cx, pos }), neon, 4.2f);

    // 3D neon box as the handle: back face, connecting edges, side faces, front face
    const float tw = 32.0f, th = 16.0f, off = 7.0f;
    const juce::Rectangle<float> front (cx - tw * 0.5f, pos - th * 0.5f, tw, th);
    const auto back = front.translated (off, -off);

    juce::Path rightFace;
    rightFace.startNewSubPath (front.getRight(), front.getY());
    rightFace.lineTo (back.getRight(),  back.getY());
    rightFace.lineTo (back.getRight(),  back.getBottom());
    rightFace.lineTo (front.getRight(), front.getBottom());
    rightFace.closeSubPath();

    juce::Path topFace;
    topFace.startNewSubPath (front.getX(), front.getY());
    topFace.lineTo (back.getX(),     back.getY());
    topFace.lineTo (back.getRight(), back.getY());
    topFace.lineTo (front.getRight(), front.getY());
    topFace.closeSubPath();

    g.setColour (neon.withAlpha (0.16f));
    g.fillPath (rightFace);
    g.setColour (neon.withAlpha (0.28f));
    g.fillPath (topFace);

    juce::Path backEdges;
    backEdges.addRectangle (back);
    backEdges.addPath (lineOf (front.getTopLeft(),     back.getTopLeft()));
    backEdges.addPath (lineOf (front.getTopRight(),    back.getTopRight()));
    backEdges.addPath (lineOf (front.getBottomRight(), back.getBottomRight()));
    glowPath (g, backEdges, neon, 1.8f, 0.5f);

    g.setColour (juce::Colour (0xe605060a));
    g.fillRect (front);

    juce::Path frontTube;
    frontTube.addRoundedRectangle (front, 2.0f);
    glowPath (g, frontTube, neon, 3.0f);
    glowPath (g, lineOf ({ front.getX() + 7.0f, pos }, { front.getRight() - 7.0f, pos }), neon, 2.0f, 0.8f);
}

//==============================================================================
KickGeneratorEditor::KickGeneratorEditor (KickGeneratorProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);
    setSize (760, 640);

    auto setNeon = [] (juce::Slider& s, juce::Colour c)
    {
        s.getProperties().set ("neon", (juce::int64) c.getARGB());
    };

    for (auto* k : { &tuneKnob, &outKnob })
    {
        k->setSliderStyle (juce::Slider::RotaryVerticalDrag);
        k->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        k->setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
        addAndMakeVisible (k);
    }
    setNeon (tuneKnob, ui::red);
    setNeon (outKnob, ui::white);

    auto setupFader = [this] (juce::Slider& f)
    {
        f.setSliderStyle (juce::Slider::LinearVertical);
        f.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        addAndMakeVisible (f);
    };

    setupFader (decayFader);
    setupFader (pitchFader);
    setNeon (decayFader, ui::blue);
    setNeon (pitchFader, ui::cyan);

    // DRIVE CLIPPER BITCRUSH SUB CLICK TONE LADDER
    const juce::Colour fxColours[numFx] = { ui::red, ui::yellow, ui::green, ui::blue, ui::white, ui::cyan, ui::magenta };
    for (int i = 0; i < numFx; ++i)
    {
        setupFader (fxFader[(size_t) i]);
        setNeon (fxFader[(size_t) i], fxColours[i]);
    }

    for (int i = 0; i < numEngines; ++i)
        engineBox.addItem (juce::String (engineNames[i]).toLowerCase(), i + 1);
    waveBox.addItemList (juce::StringArray { "sine", "triangle" }, 1);
    addAndMakeVisible (engineBox);
    addAndMakeVisible (waveBox);

    tuneAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "tune", tuneKnob);
    outAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "output", outKnob);
    decayAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "decay", decayFader);
    pitchAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "pitchenv", pitchFader);
    engineAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "engine", engineBox);
    waveAtt   = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "wave", waveBox);

    for (int i = 0; i < numFx; ++i)
        fxAtt.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            proc.apvts, fxId (i), fxFader[(size_t) i]));
}

KickGeneratorEditor::~KickGeneratorEditor()
{
    setLookAndFeel (nullptr);
}

void KickGeneratorEditor::resized()
{
    tuneKnob.setBounds (25, 85, 190, 190);
    decayFader.setBounds (45, 310, 52, 190);
    pitchFader.setBounds (145, 310, 52, 190);
    outKnob.setBounds (30, 535, 100, 100);

    for (int i = 0; i < numFx; ++i)
        fxFader[(size_t) i].setBounds ((int) colX (i) - 26, 110, 52, 390);

    engineBox.setBounds (430, 30, 170, 28);
    waveBox.setBounds (610, 30, 120, 28);
}

//==============================================================================
void KickGeneratorEditor::drawLabel (juce::Graphics& g, const juce::String& t,
                                     juce::Rectangle<int> area, float size)
{
    g.setColour (ui::text);
    g.setFont (ui::helvBold (size));
    g.drawText (t.toLowerCase(), area, juce::Justification::centred, false);
}

void KickGeneratorEditor::paint (juce::Graphics& g)
{
    // black mirror background
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0b0e18), 0.0f, 0.0f,
                                             ui::bg, 0.0f, (float) getHeight(), false));
    g.fillAll();

    // receding frames around the window: a tunnel in the mirror
    for (int k = 0; k < 3; ++k)
    {
        const float inset = 5.0f + (float) k * 6.0f;
        g.setColour (ui::blue.withAlpha (0.30f * std::pow (0.5f, (float) k)));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (inset), 8.0f, 1.2f);
    }

    // title
    const juce::String title ("Kick generator");
    g.setFont (ui::helvBold (30.0f));
    for (int i = 0; i < 8; ++i)
    {
        const float a = (float) i * juce::MathConstants<float>::pi * 0.25f;
        g.setColour (ui::blue.withAlpha (0.10f));
        g.drawText (title, juce::Rectangle<float> (30.0f + 2.0f * std::cos (a), 18.0f + 2.0f * std::sin (a), 380.0f, 38.0f),
                    juce::Justification::centredLeft, false);
    }
    g.setColour (ui::white);
    g.drawText (title, 30, 18, 380, 38, juce::Justification::centredLeft, false);
    glowPath (g, lineOf ({ 34.0f, 70.0f }, { 170.0f, 70.0f }), ui::red, 3.0f, 0.9f);

    drawLabel (g, "ENGINE", { 430, 12, 170, 16 });
    drawLabel (g, "WAVE",   { 610, 12, 120, 16 });

    // divider tube between the panels
    glowPath (g, lineOf ({ 237.0f, 100.0f }, { 237.0f, 620.0f }), ui::white, 1.6f, 0.35f);

    // labels
    drawLabel (g, "TUNE",      { 40, 266, 160, 18 }, 12.0f);
    drawLabel (g, "DECAY",     { 21, 510, 100, 18 });
    drawLabel (g, "PITCH ENV", { 121, 510, 100, 18 });
    drawLabel (g, "OUTPUT",    { 35, 622, 90, 16 });
    for (int i = 0; i < numFx; ++i)
        drawLabel (g, fxNames[i], { (int) colX (i) - 35, 510, 70, 18 });

    // trigger: neon rings in a tunnel
    const auto tc = triggerCentre();
    juce::ColourGradient disc (juce::Colour (0xff111729), tc.x - 14.0f, tc.y - 16.0f,
                               juce::Colour (0xff020308), tc.x + 36.0f, tc.y + 36.0f, true);
    g.setGradientFill (disc);
    g.fillEllipse (tc.x - 36.0f, tc.y - 36.0f, 72.0f, 72.0f);
    for (int k = 0; k < 3; ++k)
        ringNeon (g, tc, 30.0f - 8.0f * (float) k, ui::red, 3.0f - 0.6f * (float) k, 0.95f * std::pow (0.6f, (float) k));

    if (triggerDown)
    {
        g.setColour (ui::red.withAlpha (0.55f));
        g.fillEllipse (tc.x - 12.0f, tc.y - 12.0f, 24.0f, 24.0f);
    }
    drawLabel (g, "TRIGGER", { (int) tc.x - 45, 622, 90, 16 });
}

//==============================================================================
void KickGeneratorEditor::mouseDown (const juce::MouseEvent& e)
{
    if (e.position.getDistanceFrom (triggerCentre()) <= 38.0f)
    {
        proc.uiTrigger.store (true);
        triggerDown = true;
        repaint();
    }
}

void KickGeneratorEditor::mouseUp (const juce::MouseEvent&)
{
    if (triggerDown)
    {
        triggerDown = false;
        repaint();
    }
}
