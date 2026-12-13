#pragma once
#include "PluginProcessor.h"

namespace ui
{
    const juce::Colour cream     { 0xfff2e8d5 };
    const juce::Colour creamDark { 0xffe2d3b3 };
    const juce::Colour orange    { 0xffe8590c };
    const juce::Colour ink       { 0xff1c1b1a };

    // Helvetica Bold. On Windows JUCE substitutes Arial (metric-compatible)
    // because Helvetica is not installed there; on macOS it is real Helvetica.
    inline juce::Font helvBold (float size)
    {
        return juce::Font (juce::FontOptions ("Helvetica", size, juce::Font::bold));
    }
}

class PatchLookAndFeel : public juce::LookAndFeel_V4
{
public:
    PatchLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;

    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float minPos, float maxPos, juce::Slider::SliderStyle,
                           juce::Slider&) override;

    juce::Font getComboBoxFont (juce::ComboBox&) override { return ui::helvBold (14.0f); }
    juce::Font getPopupMenuFont() override { return ui::helvBold (14.0f); }
};

class PatchKickEditor : public juce::AudioProcessorEditor,
                        private juce::Timer
{
public:
    explicit PatchKickEditor (PatchKickProcessor&);
    ~PatchKickEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp   (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    void timerCallback() override { repaint(); }

    // geometry
    juce::Point<float>     srcCentre (int i) const;
    juce::Rectangle<float> padRect (int i) const;
    juce::Rectangle<float> jackRect() const;
    int hitSource (juce::Point<float>) const;
    int hitPad (juce::Point<float>) const;

    // parameter helpers
    float getValue (const juce::String& id) const;
    void  setValue (const juce::String& id, float plain);
    void  gesture (const juce::String& id, bool begin);
    void  setDest (int src, int dest);

    void drawLabel (juce::Graphics&, const juce::String&, juce::Rectangle<int>, float size = 12.0f);

    PatchKickProcessor& proc;
    PatchLookAndFeel lnf;

    juce::Slider tuneKnob, outKnob, decayFader, pitchFader;
    juce::ComboBox engineBox;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> tuneAtt, outAtt, decayAtt, pitchAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> engineAtt;

    enum class Drag { none, source, pad };
    Drag  dragMode = Drag::none;
    int   dragIdx = -1;
    float dragStartY = 0.0f, dragStartVal = 0.0f;
    bool  dragged = false;
    int   armedSrc = -1;
    bool  jackDown = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PatchKickEditor)
};
