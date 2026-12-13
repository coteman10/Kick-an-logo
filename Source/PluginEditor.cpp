#include "PluginEditor.h"

using namespace pk;

static juce::String fxId     (int i) { return "fx"      + juce::String (i); }
static juce::String srcDstId (int i) { return "srcDest" + juce::String (i); }
static juce::String srcAmtId (int i) { return "srcAmt"  + juce::String (i); }

//==============================================================================
KickLookAndFeel::KickLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, ui::cream);
    setColour (juce::ComboBox::outlineColourId,    ui::ink);
    setColour (juce::ComboBox::textColourId,       ui::ink);
    setColour (juce::ComboBox::arrowColourId,      ui::orange);
    setColour (juce::PopupMenu::backgroundColourId, ui::cream);
    setColour (juce::PopupMenu::textColourId,       ui::ink);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, ui::orange);
    setColour (juce::PopupMenu::highlightedTextColourId,       ui::cream);
}

void KickLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                        float startAngle, float endAngle, juce::Slider&)
{
    auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
    const float d = juce::jmin (bounds.getWidth(), bounds.getHeight());
    const auto  c = bounds.getCentre();
    auto outer = juce::Rectangle<float> (d, d).withCentre (c);

    g.setColour (ui::ink);
    g.fillEllipse (outer.expanded (3.0f));
    g.setColour (ui::orange);
    g.fillEllipse (outer);

    auto hole = outer.reduced (d * 0.30f);
    g.setColour (ui::cream);
    g.fillEllipse (hole);
    g.setColour (ui::ink);
    g.drawEllipse (hole, 3.0f);

    const float angle = startAngle + pos * (endAngle - startAngle);
    juce::Path notch;
    notch.addRoundedRectangle (-3.0f, -d * 0.5f + 5.0f, 6.0f, d * 0.17f, 2.0f);
    g.setColour (ui::ink);
    g.fillPath (notch, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
}

void KickLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                        float minPos, float maxPos, juce::Slider::SliderStyle,
                                        juce::Slider& slider)
{
    const float cx = (float) x + (float) w * 0.5f;

    g.setColour (ui::ink);
    g.fillRoundedRectangle (cx - 5.0f, (float) y, 10.0f, (float) h, 5.0f);

    // live modulation marker (only on effect faders that have a cable plugged in)
    const auto& props = slider.getProperties();
    if (props.contains ("mod") && (bool) props["patched"])
    {
        const float mod = juce::jlimit (0.0f, 1.0f, (float) (double) props["mod"]);
        const float mp  = juce::jmap (mod, minPos, maxPos);
        g.setColour (ui::cream);
        g.fillRoundedRectangle (cx - 9.0f, mp - 2.5f, 18.0f, 5.0f, 2.0f);
        g.setColour (ui::orange);
        g.fillRoundedRectangle (cx - 6.0f, mp - 1.0f, 12.0f, 2.0f, 1.0f);
    }

    juce::Rectangle<float> thumb (34.0f, 18.0f);
    thumb.setCentre (cx, pos);
    g.setColour (ui::orange);
    g.fillRoundedRectangle (thumb, 6.0f);
    g.setColour (ui::ink);
    g.drawRoundedRectangle (thumb, 6.0f, 3.0f);
    g.drawLine (thumb.getX() + 8.0f, pos, thumb.getRight() - 8.0f, pos, 2.0f);
}

//==============================================================================
KickGeneratorEditor::KickGeneratorEditor (KickGeneratorProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);
    setSize (760, 640);

    for (auto* k : { &tuneKnob, &outKnob })
    {
        k->setSliderStyle (juce::Slider::RotaryVerticalDrag);
        k->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        k->setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
        addAndMakeVisible (k);
    }

    auto setupFader = [this] (juce::Slider& f)
    {
        f.setSliderStyle (juce::Slider::LinearVertical);
        f.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        addAndMakeVisible (f);
    };

    setupFader (decayFader);
    setupFader (pitchFader);
    for (auto& f : fxFader)
        setupFader (f);

    engineBox.addItemList (juce::StringArray { "MOOG MODULAR", "ARP 2600", "ARP 2500", "PHASEPLANT", "DIGITAKT" }, 1);
    waveBox.addItemList (juce::StringArray { "SINE", "TRIANGLE" }, 1);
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

    startTimerHz (30);
}

KickGeneratorEditor::~KickGeneratorEditor()
{
    setLookAndFeel (nullptr);
}

void KickGeneratorEditor::resized()
{
    tuneKnob.setBounds (50, 130, 120, 120);
    decayFader.setBounds (50, 296, 40, 208);
    pitchFader.setBounds (150, 296, 40, 208);
    outKnob.setBounds (45, 548, 64, 64);

    for (int i = 0; i < numFx; ++i)
        fxFader[(size_t) i].setBounds ((int) colX (i) - 20, 296, 40, 208);

    engineBox.setBounds (430, 30, 170, 28);
    waveBox.setBounds (610, 30, 120, 28);
}

void KickGeneratorEditor::timerCallback()
{
    bool patched[numFx] {};
    for (int s = 0; s < numSrc; ++s)
    {
        const int d = (int) std::round (getValue (srcDstId (s)));
        if (d > 0) patched[d - 1] = true;
    }

    for (int i = 0; i < numFx; ++i)
    {
        auto& props = fxFader[(size_t) i].getProperties();
        props.set ("mod", (double) proc.fxDisplay[(size_t) i].load());
        props.set ("patched", patched[i]);
        fxFader[(size_t) i].repaint();
    }

    repaint();
}

//==============================================================================
int KickGeneratorEditor::hitSource (juce::Point<float> p) const
{
    for (int i = 0; i < numSrc; ++i)
        if (p.getDistanceFrom (srcCentre (i)) <= 26.0f)
            return i;
    return -1;
}

int KickGeneratorEditor::hitColumn (juce::Point<float> p) const
{
    for (int i = 0; i < numFx; ++i)
        if (dropZone (i).contains (p))
            return i;
    return -1;
}

float KickGeneratorEditor::getValue (const juce::String& id) const
{
    return proc.apvts.getRawParameterValue (id)->load();
}

void KickGeneratorEditor::setValue (const juce::String& id, float plain)
{
    if (auto* p = proc.apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (plain));
        p->endChangeGesture();
    }
}

void KickGeneratorEditor::setDest (int src, int dest)    { setValue (srcDstId (src), (float) dest); }
void KickGeneratorEditor::setSrcAmount (int src, float v) { setValue (srcAmtId (src), juce::jlimit (0.0f, 1.0f, v)); }

//==============================================================================
void KickGeneratorEditor::drawLabel (juce::Graphics& g, const juce::String& text,
                                     juce::Rectangle<int> area, float size)
{
    g.setColour (ui::ink);
    g.setFont (ui::helvBold (size));
    g.drawText (text, area, juce::Justification::centred, false);
}

void KickGeneratorEditor::drawCable (juce::Graphics& g, juce::Point<float> a, juce::Point<float> b)
{
    juce::Path cable;
    cable.startNewSubPath (a);
    const float sag = 40.0f + std::abs (b.y - a.y) * 0.35f;
    cable.cubicTo (a + juce::Point<float> (0.0f, sag), b + juce::Point<float> (0.0f, -sag), b);

    g.setColour (ui::ink);
    g.strokePath (cable, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void KickGeneratorEditor::paint (juce::Graphics& g)
{
    g.fillAll (ui::cream);

    // ---- header
    g.setColour (ui::ink);
    g.setFont (ui::helvBold (30.0f));
    g.drawText ("KICK GENERATOR", 30, 14, 380, 38, juce::Justification::centredLeft, false);
    g.setFont (ui::helvBold (11.0f));
    g.drawText ("BY GIUZZEPE", 32, 52, 200, 16, juce::Justification::centredLeft, false);
    g.setColour (ui::orange);
    g.fillRoundedRectangle (32.0f, 72.0f, 120.0f, 5.0f, 2.5f);

    drawLabel (g, "ENGINE", { 430, 12, 170, 16 });
    drawLabel (g, "WAVE",   { 610, 12, 120, 16 });

    // divider between the two panels
    g.setColour (ui::ink.withAlpha (0.25f));
    g.fillRect (236, 100, 2, 520);

    // ---- left panel
    drawLabel (g, "TUNE",      { 40, 254, 140, 18 }, 12.0f);
    drawLabel (g, "DECAY",     { 25, 512, 90, 18 });
    drawLabel (g, "PITCH ENV", { 120, 512, 100, 18 });
    drawLabel (g, "OUTPUT",    { 35, 612, 84, 18 });

    const auto tr = triggerRect();
    g.setColour (ui::ink);
    g.fillEllipse (tr);
    g.setColour (ui::cream);
    g.fillEllipse (tr.reduced (6.0f));
    g.setColour (triggerDown ? ui::orange : ui::ink);
    g.fillEllipse (tr.reduced (16.0f));
    drawLabel (g, "TRIGGER", { (int) tr.getX() - 16, 612, (int) tr.getWidth() + 32, 18 });

    // ---- effect columns: hole + label (faders are child components)
    int  destOfSrc[numSrc];
    bool jackUsed[numFx] {};
    for (int s = 0; s < numSrc; ++s)
    {
        destOfSrc[s] = (int) std::round (getValue (srcDstId (s)));
        if (destOfSrc[s] > 0) jackUsed[destOfSrc[s] - 1] = true;
    }

    const int hoverCol = dragSrc >= 0 && dragged ? hitColumn (dragPos) : -1;

    for (int i = 0; i < numFx; ++i)
    {
        const auto c = jackCentre (i);

        if (hoverCol == i)
        {
            g.setColour (ui::orange.withAlpha (0.25f));
            g.fillRoundedRectangle (dropZone (i), 10.0f);
        }

        g.setColour (ui::ink);
        g.fillEllipse (c.x - 14.0f, c.y - 14.0f, 28.0f, 28.0f);
        g.setColour (hoverCol == i ? ui::orange : ui::cream);
        g.fillEllipse (c.x - 9.0f, c.y - 9.0f, 18.0f, 18.0f);
        if (jackUsed[i])
        {
            g.setColour (ui::ink);
            g.fillEllipse (c.x - 5.0f, c.y - 5.0f, 10.0f, 10.0f);
        }

        drawLabel (g, fxNames[i], { (int) colX (i) - 32, 512, 64, 18 }, 10.0f);
    }

    // ---- sources
    for (int s = 0; s < numSrc; ++s)
    {
        const auto c = srcCentre (s);
        const float amt = getValue (srcAmtId (s));

        drawLabel (g, srcNames[s], { (int) c.x - 46, 86, 92, 16 }, 11.0f);

        g.setColour (ui::ink);
        g.fillEllipse (c.x - 24.0f, c.y - 24.0f, 48.0f, 48.0f);
        g.setColour (destOfSrc[s] > 0 ? ui::orange : ui::cream);
        g.fillEllipse (c.x - 19.0f, c.y - 19.0f, 38.0f, 38.0f);

        // amount arc
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, 11.0f, 11.0f, 0.0f, 0.0f,
                           juce::MathConstants<float>::twoPi * juce::jmax (0.02f, amt), true);
        g.setColour (ui::ink);
        g.strokePath (arc, juce::PathStrokeType (4.0f));

        if (dragSrc == s)
        {
            g.setColour (ui::orange);
            g.drawEllipse (c.x - 30.0f, c.y - 30.0f, 60.0f, 60.0f, 3.0f);
        }
    }

    // ---- cables (drawn last so they sit on top)
    for (int s = 0; s < numSrc; ++s)
        if (destOfSrc[s] > 0 && ! (dragSrc == s && dragged))
            drawCable (g, srcCentre (s) + juce::Point<float> (0.0f, 22.0f), jackCentre (destOfSrc[s] - 1));

    if (dragSrc >= 0 && dragged)
        drawCable (g, srcCentre (dragSrc) + juce::Point<float> (0.0f, 22.0f), dragPos);

    // ---- hints
    g.setColour (ui::ink.withAlpha (0.6f));
    g.setFont (ui::helvBold (10.0f));
    g.drawText ("ARRASTRA UN CIRCULO A UN HOYITO PARA CONECTAR UN CABLE",
                juce::Rectangle<int> (254, 552, 490, 16), juce::Justification::centredLeft, false);
    g.drawText ("CLIC EN UN CIRCULO = CAMBIA LA CANTIDAD DE MODULACION",
                juce::Rectangle<int> (254, 568, 490, 16), juce::Justification::centredLeft, false);
    g.drawText ("CLIC DERECHO O SOLTAR EN EL VACIO = QUITA EL CABLE",
                juce::Rectangle<int> (254, 584, 490, 16), juce::Justification::centredLeft, false);
}

//==============================================================================
void KickGeneratorEditor::mouseDown (const juce::MouseEvent& e)
{
    const auto pos = e.position;
    dragged = false;
    dragSrc = -1;

    if (triggerRect().contains (pos))
    {
        proc.uiTrigger.store (true);
        triggerDown = true;
        repaint();
        return;
    }

    if (const int s = hitSource (pos); s >= 0)
    {
        if (e.mods.isPopupMenu())
        {
            setDest (s, 0);
            repaint();
            return;
        }

        dragSrc = s;
        dragStart = dragPos = pos;
    }
}

void KickGeneratorEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (dragSrc < 0)
        return;

    dragPos = e.position;
    if (dragPos.getDistanceFrom (dragStart) > 6.0f)
        dragged = true;

    repaint();
}

void KickGeneratorEditor::mouseUp (const juce::MouseEvent& e)
{
    triggerDown = false;

    if (dragSrc >= 0)
    {
        if (dragged)
        {
            const int col = hitColumn (e.position);
            setDest (dragSrc, col >= 0 ? col + 1 : 0);   // empty space = pull the cable out
        }
        else
        {
            // plain click: 25% -> 50% -> 75% -> 100% -> 25% ...
            const int idx = (int) std::round (getValue (srcAmtId (dragSrc)) * 4.0f);
            setSrcAmount (dragSrc, (float) (idx % 4 + 1) / 4.0f);
        }
    }

    dragSrc = -1;
    dragged = false;
    repaint();
}

void KickGeneratorEditor::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (const int s = hitSource (e.position); s >= 0)
        setSrcAmount (s, getValue (srcAmtId (s)) + w.deltaY * 0.5f);
}
