#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace pk;

static juce::String fxId (int i) { return "fx" + juce::String (i); }

juce::AudioProcessorValueTreeState::ParameterLayout KickGeneratorProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    StringArray engines;
    for (int i = 0; i < numEngines; ++i)
        engines.add (engineNames[i]);

    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "engine", 1 }, "Engine", engines, 0));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "wave", 1 }, "Wave",
                    StringArray { "SINE", "TRIANGLE" }, 0));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "tune", 1 }, "Tune",
                    NormalisableRange<float> (30.0f, 120.0f, 0.1f, 0.6f), 50.0f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "decay", 1 }, "Decay",
                    NormalisableRange<float> (60.0f, 1200.0f, 1.0f, 0.5f), 380.0f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "pitchenv", 1 }, "Pitch Env",
                    NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.6f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Output",
                    NormalisableRange<float> (-24.0f, 6.0f, 0.1f), -3.0f));

    // DRIVE CLIPPER BITCRUSH SUB CLICK TONE LADDER
    const float fxDefault[numFx] = { 0.35f, 0.0f, 0.0f, 0.35f, 0.3f, 0.0f, 0.0f };

    for (int i = 0; i < numFx; ++i)
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { fxId (i), 1 },
                        String (fxNames[i]), NormalisableRange<float> (0.0f, 1.0f, 0.001f), fxDefault[i]));

    return { p.begin(), p.end() };
}

KickGeneratorProcessor::KickGeneratorProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
}

bool KickGeneratorProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        || layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
}

void KickGeneratorProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    voice.prepare (sampleRate);
    ladder.reset();
    subPhase = 0.0f; crushCount = 0; crushHeld = 0.0f; toneState = toneState2 = 0.0f;
}

void KickGeneratorProcessor::startNote (int midiNote, float velocity)
{
    const float tune    = apvts.getRawParameterValue ("tune")->load();
    const float decay   = apvts.getRawParameterValue ("decay")->load();
    const float pitchEv = apvts.getRawParameterValue ("pitchenv")->load();
    const int   engine  = (int) apvts.getRawParameterValue ("engine")->load();
    const int   wave    = (int) apvts.getRawParameterValue ("wave")->load();

    // C1 (MIDI 36) plays the Tune frequency exactly
    const float hz = juce::jlimit (20.0f, 400.0f, tune * std::pow (2.0f, (midiNote - 36) / 12.0f));
    voice.trigger (velocity, hz, decay, pitchEv, engine, wave);
    subPhase = 0.0f;
}

void KickGeneratorProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    const int numSamples = buffer.getNumSamples();
    auto* left  = buffer.getWritePointer (0);
    auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;

    float amt[numFx];
    for (int i = 0; i < numFx; ++i)
        amt[i] = apvts.getRawParameterValue (fxId (i))->load();

    const float outGain = juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("output")->load());

    if (uiTrigger.exchange (false))
        startNote (36, 0.9f);

    auto it = midi.begin();

    for (int n = 0; n < numSamples; ++n)
    {
        while (it != midi.end() && (*it).samplePosition <= n)
        {
            const auto m = (*it).getMessage();
            if (m.isNoteOn())
                startNote (m.getNoteNumber(), m.getFloatVelocity());
            ++it;
        }

        float body = 0.0f, click = 0.0f;
        voice.process (body, click);
        float x = body;

        // SUB (one octave below)
        if (amt[3] > 0.001f)
        {
            subPhase += 0.5f * voice.getFreq() / (float) sr;
            subPhase -= std::floor (subPhase);
            x += std::sin (pk::kTwoPi * subPhase) * voice.getAmpEnv() * amt[3] * 0.8f;
        }

        // BITCRUSH
        if (amt[2] > 0.001f)
        {
            const int hold = 1 + (int) (amt[2] * 8.0f);
            if (crushCount <= 0) { crushHeld = x; crushCount = hold - 1; }
            else --crushCount;

            const float bits = 12.0f - amt[2] * 9.0f;
            const float q = std::pow (2.0f, bits - 1.0f);
            x = std::round (crushHeld * q) / q;
        }

        // DRIVE
        if (amt[0] > 0.001f)
        {
            const float g = 1.0f + amt[0] * 12.0f;
            x = std::tanh (g * x) / (1.0f + amt[0] * 0.5f);
        }

        // CLIPPER
        if (amt[1] > 0.001f)
            x = juce::jlimit (-1.0f, 1.0f, x * (1.0f + amt[1] * 3.0f)) * 0.9f;

        // CLICK (added after the saturators so the transient stays crisp)
        if (amt[4] > 0.001f)
            x += click * amt[4] * 3.0f;

        // LADDER: cutoff sweeps 20 kHz -> ~120 Hz as the fader rises, fixed resonance
        if (amt[6] > 0.001f)
        {
            const float fc = 20000.0f * std::pow (0.006f, amt[6]);
            x = ladder.process (x, fc, 1.6f, (float) sr);
        }

        // TONE (two-pole low-pass, 20 kHz down to ~150 Hz)
        if (amt[5] > 0.001f)
        {
            const float fc = 20000.0f * std::pow (0.0075f, amt[5]);
            const float a = 1.0f - std::exp (-pk::kTwoPi * fc / (float) sr);
            toneState  += a * (x - toneState);
            toneState2 += a * (toneState - toneState2);
            x = toneState2;
        }

        x = juce::jlimit (-1.0f, 1.0f, x * outGain);

        left[n] = x;
        if (right != nullptr)
            right[n] = x;
    }

    midi.clear();
}

juce::AudioProcessorEditor* KickGeneratorProcessor::createEditor()
{
    return new KickGeneratorEditor (*this);
}

void KickGeneratorProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void KickGeneratorProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new KickGeneratorProcessor();
}
