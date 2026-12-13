#pragma once
#include "PluginProcessor.h"
#include "BinaryData.h"

namespace ui
{
    // Palette: fluorescent tubes on a black mirror
    const juce::Colour bg      { 0xff05060a };
    const juce::Colour text    { 0xffd3dcf2 };
    const juce::Colour red     { 0xffff2a4d };
    const juce::Colour yellow  { 0xffffe03a };
    const juce::Colour green   { 0xff35ff8a };
    const juce::Colour blue    { 0xff2f7bff };
    const juce::Colour white   { 0xffeaf4ff };
    const juce::Colour cyan    { 0xff2ff3ff };
    const juce::Colour magenta { 0xffff2fd0 };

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

    int getSliderThumbRadius (juce::Slider&) override { return 16; }   // room for the 3D handle's glow

    juce::Font getComboBoxFont (juce::ComboBox&) override { return ui::helvBold (13.0f); }
    juce::Font getPopupMenuFont() override { return ui::helvBold (13.0f); }
};

class KickGeneratorEditor : public juce::AudioProcessorEditor
{
public:
    explicit KickGeneratorEditor (KickGeneratorProcessor&);
    ~KickGeneratorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp   (const juce::MouseEvent&) override;

private:
    float colX (int i) const { return 290.0f + (float) i * 70.0f; }
    juce::Point<float> triggerCentre() const { return { 500.0f, 585.0f }; }

    void drawLabel (juce::Graphics&, const juce::String&, juce::Rectangle<int>, float size = 11.0f);

    KickGeneratorProcessor& proc;
    KickLookAndFeel lnf;

    juce::Slider tuneKnob, outKnob, decayFader, pitchFader;
    std::array<juce::Slider, pk::numFx> fxFader;
    juce::ComboBox engineBox, waveBox;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> tuneAtt, outAtt, decayAtt, pitchAtt;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> fxAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> engineAtt, waveAtt;

    bool triggerDown = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KickGeneratorEditor)
};
