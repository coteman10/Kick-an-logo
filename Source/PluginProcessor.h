#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "KickEngine.h"

namespace pk
{
constexpr int numFx = 7;

inline constexpr const char* fxNames[numFx] =
    { "DRIVE", "CLIPPER", "BITCRUSH", "SUB", "CLICK", "TONE", "LADDER" };

// Moog-style 4-pole transistor ladder low-pass with tanh saturation per stage.
struct Ladder
{
    float s[4] { 0.0f, 0.0f, 0.0f, 0.0f };

    void reset() { for (auto& v : s) v = 0.0f; }

    float process (float x, float fc, float k, float sr)
    {
        const float g = 1.0f - std::exp (-kTwoPi * std::min (fc, 0.45f * sr) / sr);

        float prev = std::tanh (x - k * s[3]);
        for (int i = 0; i < 4; ++i)
        {
            s[i] += g * (prev - std::tanh (s[i]));
            prev = std::tanh (s[i]);
        }
        return s[3] * (1.0f + 0.7f * k);   // compensate the bass loss caused by resonance
    }
};
}

class KickGeneratorProcessor : public juce::AudioProcessor
{
public:
    KickGeneratorProcessor();
    ~KickGeneratorProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Kick Generator"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<bool> uiTrigger { false };

private:
    void startNote (int midiNote, float velocity);

    pk::KickVoice voice;
    pk::Ladder ladder;
    double sr = 44100.0;

    float subPhase = 0.0f;
    float crushHeld = 0.0f;
    int   crushCount = 0;
    float toneState = 0.0f, toneState2 = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KickGeneratorProcessor)
};
