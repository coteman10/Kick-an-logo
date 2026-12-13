#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include "KickEngine.h"

namespace pk
{
constexpr int numFx  = 8;
constexpr int numSrc = 5;

inline constexpr const char* fxNames[numFx] =
    { "DRIVE", "CLIPPER", "MB COMP", "EQ", "BITCRUSH", "SUB", "CLICK", "TONE" };

inline constexpr const char* srcNames[numSrc] =
    { "PITCH ENV", "AMP ENV", "LFO", "NOISE", "VELOCITY" };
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

    // effective effect amounts (fader + cables), for the editor's live markers
    std::array<std::atomic<float>, pk::numFx> fxDisplay;

private:
    struct BandComp
    {
        float env = 0.0f;
        float atk = 0.0f, rel = 0.0f, thrDb = -12.0f, makeupDb = 4.0f;

        void setup (float sr, float atkMs, float relMs, float thr, float makeup)
        {
            atk = std::exp (-1.0f / (sr * atkMs * 0.001f));
            rel = std::exp (-1.0f / (sr * relMs * 0.001f));
            thrDb = thr;
            makeupDb = makeup;
        }

        float process (float x, float amt)
        {
            const float lvl = std::abs (x);
            const float c = lvl > env ? atk : rel;
            env = lvl + c * (env - lvl);

            const float db = 20.0f * std::log10 (std::max (env, 1.0e-6f));
            const float over = db - thrDb;
            const float ratio = 1.0f + amt * 11.0f;
            const float gr = over > 0.0f ? over * (1.0f - 1.0f / ratio) : 0.0f;
            return x * juce::Decibels::decibelsToGain (-gr + amt * makeupDb);
        }
    };

    void startNote (int midiNote, float velocity);
    void updateEq (float amt);

    pk::KickVoice voice;
    double sr = 44100.0;

    juce::dsp::LinkwitzRileyFilter<float> splitA, splitB;
    BandComp compLow, compMid, compHigh;

    juce::dsp::IIR::Filter<float> eqLow, eqMid, eqHigh;
    float lastEqAmt = -1.0f;

    float lfoPhase = 0.0f, noiseSrc = 0.0f, noiseTarget = 0.0f;
    int   noiseCounter = 0;
    float lastVelocity = 1.0f;

    float subPhase = 0.0f;
    float crushHeld = 0.0f;
    int   crushCount = 0;
    float toneState = 0.0f, toneState2 = 0.0f;

    uint32_t rng = 0x9E3779B9u;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KickGeneratorProcessor)
};
