#pragma once
#include "PluginProcessor.h"
#include "BinaryData.h"

namespace ui
{
    const juce::Colour cream     { 0xfff2e8d5 };
    const juce::Colour creamDark { 0xffe2d3b3 };
    const juce::Colour orange    { 0xffe8590c };
    const juce::Colour ink       { 0xff1c1b1a };

    // The label font is embedded in the plugin (Resources/LabelFont.ttf), so it
    // looks the same on every computer. Windows has no Helvetica, which is why
    // relying on the system font gave a thin fallback.
    inline juce::Typeface::Ptr labelTypeface()
    {
        static juce::Typeface::Ptr tf = juce::Typeface::createSystemTypefaceFor (
            BinaryData::LabelFont_ttf, (size_t) BinaryData::LabelFont_ttfSize);
        return tf;
    }

    inline juce::Font helvBold (float size)
    {
        if (auto tf = labelTypeface())
            return juce::Font (juce::FontOptions (tf).withHeight (size));

        return juce::Font (juce::FontOptions ("Arial", size, juce::Font::bold));
    }
}

class KickLookAndFeel : public juce::LookAndFeel_V4
{
public:
    KickLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;

    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float minPos, float maxPos, juce::Slider::SliderStyle,
                           juce::Slider&) override;

    int getSliderThumbRadius (juce::Slider&) override { return 9; }

    juce::Font getComboBoxFont (juce::ComboBox&) override { return ui::helvBold (13.0f); }
    juce::Font getPopupMenuFont() override { return ui::helvBold (13.0f); }
};

class KickGeneratorEditor : public juce::AudioProcessorEditor,
                            private juce::Timer
{
public:
    explicit KickGeneratorEditor (KickGeneratorProcessor&);
    ~KickGeneratorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void mouseDown  (const juce::MouseEvent&) override;
    void mouseDrag  (const juce::MouseEvent&) override;
    void mouseUp    (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void timerCallback() override;

    // geometry
    float colX (int i) const { return 280.0f + (float) i * 60.0f; }
    juce::Point<float>     srcCentre (int i) const { return { 290.0f + (float) i * 100.0f, 135.0f }; }
    juce::Point<float>     jackCentre (int i) const { return { colX (i), 268.0f }; }
    juce::Rectangle<float> dropZone (int i) const { return { colX (i) - 30.0f, 240.0f, 60.0f, 290.0f }; }
    juce::Rectangle<float> triggerRect() const { return juce::Rectangle<float> (50.0f, 50.0f).withCentre ({ 170.0f, 580.0f }); }
    int hitSource (juce::Point<float>) const;
    int hitColumn (juce::Point<float>) const;

    // parameter helpers
    float getValue (const juce::String& id) const;
    void  setValue (const juce::String& id, float plain);
    void  setDest (int src, int dest);
    void  setSrcAmount (int src, float v);

    void drawLabel (juce::Graphics&, const juce::String&, juce::Rectangle<int>, float size = 11.0f);
    void drawCable (juce::Graphics&, juce::Point<float> from, juce::Point<float> to);

    KickGeneratorProcessor& proc;
    KickLookAndFeel lnf;

    juce::Slider tuneKnob, outKnob, decayFader, pitchFader;
    std::array<juce::Slider, pk::numFx> fxFader;
    juce::ComboBox engineBox, waveBox;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> tuneAtt, outAtt, decayAtt, pitchAtt;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> fxAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> engineAtt, waveAtt;

    int   dragSrc = -1;
    bool  dragged = false;
    juce::Point<float> dragStart, dragPos;
    bool  triggerDown = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KickGeneratorEditor)
};
