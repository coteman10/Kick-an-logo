#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace pk;

static juce::String padOnId  (int i) { return "padOn"   + juce::String (i); }
static juce::String padAmtId (int i) { return "padAmt"  + juce::String (i); }
static juce::String srcDstId (int i) { return "srcDest" + juce::String (i); }
static juce::String srcAmtId (int i) { return "srcAmt"  + juce::String (i); }

juce::AudioProcessorValueTreeState::ParameterLayout PatchKickProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    StringArray engines;
    for (int i = 0; i < 5; ++i)
        engines.add (getProfile (i).name);

    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "engine", 1 }, "Engine", engines, 0));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "tune", 1 }, "Tune",
                    NormalisableRange<float> (30.0f, 120.0f, 0.1f, 0.6f), 50.0f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "decay", 1 }, "Decay",
                    NormalisableRange<float> (60.0f, 1200.0f, 1.0f, 0.5f), 380.0f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "pitchenv", 1 }, "Pitch Env",
                    NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.6f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Output",
                    NormalisableRange<float> (-24.0f, 6.0f, 0.1f), -3.0f));

    for (int i = 0; i < numPads; ++i)
    {
        p.push_back (std::make_unique<AudioParameterBool>  (ParameterID { padOnId (i),  1 },
                        String (padNames[i]) + " On", i == 0 || i == 5));
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { padAmtId (i), 1 },
                        String (padNames[i]) + " Amount", NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.4f));
    }

    for (int i = 0; i < numSrc; ++i)
    {
        p.push_back (std::make_unique<AudioParameterInt>   (ParameterID { srcDstId (i), 1 },
                        String (srcNames[i]) + " Dest", 0, numPads, 0));
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { srcAmtId (i), 1 },
                        String (srcNames[i]) + " Amount", NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.5f));
    }

    return { p.begin(), p.end() };
}

PatchKickProcessor::PatchKickProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
}

bool PatchKickProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        || layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
}

void PatchKickProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    voice.prepare (sampleRate);

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, 1 };

    splitA.prepare (spec);
    splitA.setType (juce::dsp::LinkwitzRileyFilterType::lowpass);
    splitA.setCutoffFrequency (120.0f);
    splitB.prepare (spec);
    splitB.setType (juce::dsp::LinkwitzRileyFilterType::lowpass);
    splitB.setCutoffFrequency (2500.0f);

    compLow .setup ((float) sr, 8.0f, 90.0f, -10.0f);
    compMid .setup ((float) sr, 3.0f, 60.0f, -14.0f);
    compHigh.setup ((float) sr, 1.0f, 35.0f, -18.0f);

    using Coeffs = juce::dsp::IIR::Coefficients<float>;
    eqLow .coefficients = Coeffs::makeLowShelf  (sr,   70.0f, 0.7f, 1.0f);
    eqMid .coefficients = Coeffs::makePeakFilter(sr,  300.0f, 1.2f, 1.0f);
    eqHigh.coefficients = Coeffs::makeHighShelf (sr, 6000.0f, 0.7f, 1.0f);
    eqLow.reset(); eqMid.reset(); eqHigh.reset();
    lastEqAmt = -1.0f;

    splitA.reset(); splitB.reset();
    subPhase = 0.0f; crushCount = 0; crushHeld = 0.0f; toneState = 0.0f;
}

void PatchKickProcessor::updateEq (float amt)
{
    if (std::abs (amt - lastEqAmt) < 0.01f)
        return;

    lastEqAmt = amt;
    using Coeffs = juce::dsp::IIR::Coefficients<float>;
    *eqLow .coefficients = *Coeffs::makeLowShelf  (sr,   70.0f, 0.7f, juce::Decibels::decibelsToGain (amt * 6.0f));
    *eqMid .coefficients = *Coeffs::makePeakFilter(sr,  300.0f, 1.2f, juce::Decibels::decibelsToGain (-amt * 8.0f));
    *eqHigh.coefficients = *Coeffs::makeHighShelf (sr, 6000.0f, 0.7f, juce::Decibels::decibelsToGain (amt * 3.0f));
}

void PatchKickProcessor::startNote (int midiNote, float velocity)
{
    const float tune    = apvts.getRawParameterValue ("tune")->load();
    const float decay   = apvts.getRawParameterValue ("decay")->load();
    const float pitchEv = apvts.getRawParameterValue ("pitchenv")->load();
    const int   engine  = (int) apvts.getRawParameterValue ("engine")->load();

    // C1 (MIDI 36) plays the Tune frequency exactly
    const float hz = juce::jlimit (20.0f, 400.0f, tune * std::pow (2.0f, (midiNote - 36) / 12.0f));
    lastVelocity = velocity;
    voice.trigger (velocity, hz, decay, pitchEv, engine);
    subPhase = 0.0f;
}

void PatchKickProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    const int numSamples = buffer.getNumSamples();
    auto* left  = buffer.getWritePointer (0);
    auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;

    // cache parameters
    bool  padOn[numPads];
    float padAmt[numPads];
    int   srcDest[numSrc];
    float srcAmt[numSrc];

    for (int i = 0; i < numPads; ++i)
    {
        padOn[i]  = apvts.getRawParameterValue (padOnId (i))->load() > 0.5f;
        padAmt[i] = apvts.getRawParameterValue (padAmtId (i))->load();
    }
    for (int i = 0; i < numSrc; ++i)
    {
        srcDest[i] = (int) std::round (apvts.getRawParameterValue (srcDstId (i))->load());
        srcAmt[i]  = apvts.getRawParameterValue (srcAmtId (i))->load();
    }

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

        // ---- modulation sources (0..1)
        lfoPhase += 3.0f / (float) sr;
        lfoPhase -= std::floor (lfoPhase);

        if (--noiseCounter <= 0)
        {
            rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
            noiseTarget = (float) (rng & 0xFFFFu) / 65535.0f;
            noiseCounter = (int) (sr * 0.02);
        }
        noiseSrc += 0.002f * (noiseTarget - noiseSrc);

        const float src[numSrc] =
        {
            voice.getPitchEnv(),
            voice.getAmpEnv(),
            0.5f + 0.5f * std::sin (pk::kTwoPi * lfoPhase),
            noiseSrc,
            lastVelocity
        };

        // ---- effective amount per pad (patch cables add on top of the knob)
        float amt[numPads];
        for (int p = 0; p < numPads; ++p)
            amt[p] = padOn[p] ? padAmt[p] : 0.0f;

        for (int s = 0; s < numSrc; ++s)
            if (srcDest[s] > 0)
            {
                const int d = srcDest[s] - 1;
                amt[d] += src[s] * srcAmt[s];
            }

        for (int p = 0; p < numPads; ++p)
            amt[p] = juce::jlimit (0.0f, 1.0f, amt[p]);

        // ---- voice
        float body = 0.0f, click = 0.0f;
        voice.process (body, click);
        float x = body;

        // SUB
        if (amt[5] > 0.001f)
        {
            subPhase += 0.5f * voice.getFreq() / (float) sr;
            subPhase -= std::floor (subPhase);
            x += std::sin (pk::kTwoPi * subPhase) * voice.getAmpEnv() * amt[5] * 0.8f;
        }

        // BITCRUSH
        if (amt[4] > 0.001f)
        {
            const int hold = 1 + (int) (amt[4] * 6.0f);
            if (crushCount <= 0) { crushHeld = x; crushCount = hold - 1; }
            else --crushCount;

            const float bits = 16.0f - amt[4] * 12.0f;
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
        if (amt[6] > 0.001f)
            x += click * amt[6] * 1.5f;

        // MB COMP
        if (amt[2] > 0.001f)
        {
            float low, high, mid, hi;
            splitA.processSample (0, x, low, high);
            splitB.processSample (0, high, mid, hi);
            x = compLow.process (low, amt[2]) + compMid.process (mid, amt[2]) + compHigh.process (hi, amt[2]);
        }

        // EQ
        if ((n & 63) == 0)
            updateEq (amt[3]);
        if (amt[3] > 0.001f)
            x = eqHigh.processSample (eqMid.processSample (eqLow.processSample (x)));

        // TONE (low-pass)
        if (amt[7] > 0.001f)
        {
            const float fc = 18000.0f * std::pow (0.02f, amt[7]);
            const float a = 1.0f - std::exp (-pk::kTwoPi * fc / (float) sr);
            toneState += a * (x - toneState);
            x = toneState;
        }

        x = juce::jlimit (-1.0f, 1.0f, x * outGain);

        left[n] = x;
        if (right != nullptr)
            right[n] = x;
    }

    midi.clear();
}

juce::AudioProcessorEditor* PatchKickProcessor::createEditor()
{
    return new PatchKickEditor (*this);
}

void PatchKickProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PatchKickProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PatchKickProcessor();
}
