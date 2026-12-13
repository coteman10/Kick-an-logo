#include "PluginEditor.h"

using namespace pk;

//==============================================================================
PatchLookAndFeel::PatchLookAndFeel()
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

void PatchLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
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

void PatchLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                         float, float, juce::Slider::SliderStyle, juce::Slider&)
{
    const float cx = x + w * 0.5f;

    g.setColour (ui::ink);
    g.fillRoundedRectangle (cx - 5.0f, (float) y, 10.0f, (float) h, 5.0f);

    juce::Rectangle<float> thumb (34.0f, 18.0f);
    thumb.setCentre (cx, pos);
    g.setColour (ui::orange);
    g.fillRoundedRectangle (thumb, 6.0f);
    g.setColour (ui::ink);
    g.drawRoundedRectangle (thumb, 6.0f, 3.0f);
    g.drawLine (thumb.getX() + 8.0f, pos, thumb.getRight() - 8.0f, pos, 2.0f);
}

//==============================================================================
static juce::String padOnId  (int i) { return "padOn"   + juce::String (i); }
static juce::String padAmtId (int i) { return "padAmt"  + juce::String (i); }
static juce::String srcDstId (int i) { return "srcDest" + juce::String (i); }
static juce::String srcAmtId (int i) { return "srcAmt"  + juce::String (i); }

PatchKickEditor::PatchKickEditor (PatchKickProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);
    setSize (640, 560);

    tuneKnob.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    tuneKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    tuneKnob.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);

    outKnob.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    outKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    outKnob.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);

    for (auto* f : { &decayFader, &pitchFader })
    {
        f->setSliderStyle (juce::Slider::LinearVertical);
        f->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    }

    engineBox.addItemList (juce::StringArray { "MOOG MODULAR", "ARP 2600", "ARP 2500", "PHASEPLANT", "DIGITAKT" }, 1);

    for (auto* c : std::initializer_list<juce::Component*> { &tuneKnob, &outKnob, &decayFader, &pitchFader, &engineBox })
        addAndMakeVisible (c);

    tuneAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "tune", tuneKnob);
    outAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "output", outKnob);
    decayAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "decay", decayFader);
    pitchAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "pitchenv", pitchFader);
    engineAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "engine", engineBox);

    startTimerHz (30);
}

PatchKickEditor::~PatchKickEditor()
{
    setLookAndFeel (nullptr);
}

void PatchKickEditor::resized()
{
    tuneKnob.setBounds (45, 100, 130, 130);
    decayFader.setBounds (50, 285, 40, 170);
    pitchFader.setBounds (150, 285, 40, 170);
    outKnob.setBounds (300, 455, 70, 70);
    engineBox.setBounds (420, 24, 190, 30);
}

//==============================================================================
juce::Point<float> PatchKickEditor::srcCentre (int i) const
{
    return { 300.0f + (float) i * 68.0f, 120.0f };
}

juce::Rectangle<float> PatchKickEditor::padRect (int i) const
{
    const int col = i % 4, row = i / 4;
    return { 270.0f + (float) col * 86.0f, 205.0f + (float) row * 125.0f, 72.0f, 64.0f };
}

juce::Rectangle<float> PatchKickEditor::jackRect() const
{
    return juce::Rectangle<float> (52.0f, 52.0f).withCentre ({ 560.0f, 490.0f });
}

int PatchKickEditor::hitSource (juce::Point<float> p) const
{
    for (int i = 0; i < numSrc; ++i)
        if (p.getDistanceFrom (srcCentre (i)) <= 24.0f)
            return i;
    return -1;
}

int PatchKickEditor::hitPad (juce::Point<float> p) const
{
    for (int i = 0; i < numPads; ++i)
        if (padRect (i).contains (p))
            return i;
    return -1;
}

float PatchKickEditor::getValue (const juce::String& id) const
{
    return proc.apvts.getRawParameterValue (id)->load();
}

void PatchKickEditor::setValue (const juce::String& id, float plain)
{
    if (auto* p = proc.apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (plain));
}

void PatchKickEditor::gesture (const juce::String& id, bool begin)
{
    if (auto* p = proc.apvts.getParameter (id))
    {
        if (begin) p->beginChangeGesture();
        else       p->endChangeGesture();
    }
}

void PatchKickEditor::setDest (int src, int dest)
{
    gesture (srcDstId (src), true);
    setValue (srcDstId (src), (float) dest);
    gesture (srcDstId (src), false);
}

//==============================================================================
void PatchKickEditor::drawLabel (juce::Graphics& g, const juce::String& text,
                                 juce::Rectangle<int> area, float size)
{
    g.setColour (ui::ink);
    g.setFont (ui::helvBold (size));
    g.drawText (text, area, juce::Justification::centred, false);
}

void PatchKickEditor::paint (juce::Graphics& g)
{
    g.fillAll (ui::cream);

    // header
    g.setColour (ui::ink);
    g.setFont (ui::helvBold (32.0f));
    g.drawText ("PATCHKICK", 30, 18, 300, 40, juce::Justification::centredLeft, false);
    g.setColour (ui::orange);
    g.fillRoundedRectangle (30.0f, 62.0f, 120.0f, 6.0f, 3.0f);
    drawLabel (g, "ENGINE", { 420, 56, 190, 16 });

    // left panel labels
    drawLabel (g, "TUNE",      { 45, 232, 130, 18 }, 13.0f);
    drawLabel (g, "DECAY",     { 30, 460, 80, 18 });
    drawLabel (g, "PITCH ENV", { 120, 460, 100, 18 });

    // pads
    for (int i = 0; i < numPads; ++i)
    {
        auto r = padRect (i);
        const bool  on  = getValue (padOnId (i)) > 0.5f;
        const float amt = getValue (padAmtId (i));

        g.setColour (ui::creamDark);
        g.fillRoundedRectangle (r, 9.0f);

        if (on)
        {
            juce::Path clip;
            clip.addRoundedRectangle (r, 9.0f);
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (clip);
            g.setColour (ui::orange);
            g.fillRect (r.withTop (r.getBottom() - r.getHeight() * (0.18f + 0.82f * amt)));
        }

        g.setColour (ui::ink);
        g.drawRoundedRectangle (r, 9.0f, 3.0f);

        drawLabel (g, padNames[i], { (int) r.getX() - 6, (int) r.getBottom() + 5, (int) r.getWidth() + 12, 16 });
    }

    // sources
    for (int s = 0; s < numSrc; ++s)
    {
        const auto c = srcCentre (s);
        const bool connected = getValue (srcDstId (s)) > 0.5f;
        const float amt = getValue (srcAmtId (s));

        g.setColour (ui::ink);
        g.fillEllipse (c.x - 24.0f, c.y - 24.0f, 48.0f, 48.0f);
        g.setColour (connected ? ui::orange : ui::cream);
        g.fillEllipse (c.x - 19.0f, c.y - 19.0f, 38.0f, 38.0f);

        // amount arc
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, 13.0f, 13.0f, 0.0f, 0.0f, juce::MathConstants<float>::twoPi * amt, true);
        g.setColour (ui::ink);
        g.strokePath (arc, juce::PathStrokeType (3.0f));

        if (armedSrc == s)
        {
            g.setColour (ui::orange);
            g.drawEllipse (c.x - 29.0f, c.y - 29.0f, 58.0f, 58.0f, 3.0f);
        }

        drawLabel (g, srcNames[s], { (int) c.x - 34, (int) c.y + 30, 68, 16 }, 11.0f);
    }

    // cables (drawn over pads)
    for (int s = 0; s < numSrc; ++s)
    {
        const int d = (int) std::round (getValue (srcDstId (s)));
        if (d <= 0) continue;

        const auto a = srcCentre (s) + juce::Point<float> (0.0f, 22.0f);
        const auto b = padRect (d - 1).getCentre();

        juce::Path cable;
        cable.startNewSubPath (a);
        cable.cubicTo (a + juce::Point<float> (0.0f, 90.0f), b + juce::Point<float> (0.0f, -90.0f), b);

        g.setColour (ui::ink);
        g.strokePath (cable, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        g.setColour (ui::cream);
        g.fillEllipse (b.x - 8.0f, b.y - 8.0f, 16.0f, 16.0f);
        g.setColour (ui::ink);
        g.drawEllipse (b.x - 8.0f, b.y - 8.0f, 16.0f, 16.0f, 3.0f);
    }

    // output knob + trigger jack labels
    drawLabel (g, "OUTPUT", { 295, 528, 80, 18 });

    const auto jr = jackRect();
    g.setColour (ui::ink);
    g.fillEllipse (jr);
    g.setColour (ui::cream);
    g.fillEllipse (jr.reduced (6.0f));
    g.setColour (jackDown ? ui::orange : ui::ink);
    g.fillEllipse (jr.reduced (17.0f));
    drawLabel (g, "TRIGGER", { (int) jr.getX() - 14, 528, (int) jr.getWidth() + 28, 18 });

    // hint line
    g.setColour (ui::ink.withAlpha (0.55f));
    g.setFont (ui::helvBold (10.0f));
    g.drawText ("CLICK A SOURCE, THEN A PAD TO PATCH  -  DRAG TO SET AMOUNT  -  DOUBLE-CLICK A SOURCE TO UNPATCH",
                juce::Rectangle<int> (270, 428, 350, 24), juce::Justification::centredLeft, true);
}

//==============================================================================
void PatchKickEditor::mouseDown (const juce::MouseEvent& e)
{
    const auto pos = e.position;
    dragMode = Drag::none;
    dragged = false;

    if (jackRect().contains (pos))
    {
        proc.uiTrigger.store (true);
        jackDown = true;
        repaint();
        return;
    }

    if (const int s = hitSource (pos); s >= 0)
    {
        dragMode = Drag::source;
        dragIdx = s;
        dragStartY = pos.y;
        dragStartVal = getValue (srcAmtId (s));
        gesture (srcAmtId (s), true);
        return;
    }

    if (const int p = hitPad (pos); p >= 0)
    {
        if (armedSrc >= 0)
        {
            const int current = (int) std::round (getValue (srcDstId (armedSrc)));
            setDest (armedSrc, current == p + 1 ? 0 : p + 1);
            armedSrc = -1;
            repaint();
            return;
        }

        dragMode = Drag::pad;
        dragIdx = p;
        dragStartY = pos.y;
        dragStartVal = getValue (padAmtId (p));
        gesture (padAmtId (p), true);
    }
}

void PatchKickEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (dragMode == Drag::none)
        return;

    const float dy = dragStartY - e.position.y;
    if (std::abs (dy) > 3.0f)
        dragged = true;

    if (! dragged)
        return;

    const float v = juce::jlimit (0.0f, 1.0f, dragStartVal + dy / 120.0f);

    if (dragMode == Drag::source) setValue (srcAmtId (dragIdx), v);
    if (dragMode == Drag::pad)    setValue (padAmtId (dragIdx), v);
}

void PatchKickEditor::mouseUp (const juce::MouseEvent&)
{
    jackDown = false;

    if (dragMode == Drag::source)
    {
        gesture (srcAmtId (dragIdx), false);
        if (! dragged)
            armedSrc = (armedSrc == dragIdx) ? -1 : dragIdx;
    }
    else if (dragMode == Drag::pad)
    {
        gesture (padAmtId (dragIdx), false);
        if (! dragged)
        {
            gesture (padOnId (dragIdx), true);
            setValue (padOnId (dragIdx), getValue (padOnId (dragIdx)) > 0.5f ? 0.0f : 1.0f);
            gesture (padOnId (dragIdx), false);
        }
    }

    dragMode = Drag::none;
    repaint();
}

void PatchKickEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (const int s = hitSource (e.position); s >= 0)
    {
        setDest (s, 0);
        armedSrc = -1;
        repaint();
    }
}
