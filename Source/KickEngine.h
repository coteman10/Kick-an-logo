#pragma once
#include <cmath>
#include <algorithm>
#include <cstdint>

// PatchKick - kick voice with five selectable "engine" characters.
// These are original approximations of the *behaviour* of each synth family
// (pitch sweep, waveshape, click, digital grit). No code or samples from
// any of the referenced instruments are used.

namespace pk
{

constexpr float kTwoPi = 6.283185307179586f;

struct EngineProfile
{
    const char* name;
    float startMult;      // pitch multiplier at t=0 when Pitch Env is at max
    float pitchDecayMs;   // speed of the pitch sweep
    float tri;            // triangle amount in the body (0..1)
    float pulse;          // soft-square amount in the body (0..1)
    float fmIndex;        // 0 = pure oscillator, >0 = decaying FM
    float fmRatio;        // modulator/carrier ratio
    float clickLevel;     // transient level
    float clickBright;    // transient brightness (0..1)
    int   holdSamples;    // sample-and-hold factor (digital grit)
    float quantBits;      // 0 = off, otherwise bit depth of the body
};

inline const EngineProfile& getProfile (int i)
{
    static const EngineProfile profiles[] =
    {
        //  name            start  pDec   tri    pulse  fmIdx  fmRat  click  bright hold  bits
        { "MOOG MODULAR",   3.0f,  45.0f, 0.10f, 0.00f, 0.0f,  1.0f,  0.25f, 0.20f, 1,    0.0f  },
        { "ARP 2600",       4.5f,  30.0f, 0.35f, 0.00f, 0.0f,  1.0f,  0.40f, 0.35f, 1,    0.0f  },
        { "ARP 2500",       6.0f,  18.0f, 0.15f, 0.35f, 0.0f,  1.0f,  0.65f, 0.70f, 1,    0.0f  },
        { "PHASEPLANT",     5.0f,  25.0f, 0.00f, 0.00f, 2.2f,  1.5f,  0.35f, 0.50f, 1,    0.0f  },
        { "DIGITAKT",       4.0f,  32.0f, 0.00f, 0.10f, 0.0f,  1.0f,  0.50f, 0.60f, 2,    12.0f },
    };
    return profiles[std::clamp (i, 0, 4)];
}

class KickVoice
{
public:
    void prepare (double sr)
    {
        sampleRate = (float) sr;
        active = false;
    }

    void trigger (float vel, float baseHz, float decayMs, float pitchAmt, int engineIdx)
    {
        profile      = &getProfile (engineIdx);
        velocity     = vel;
        baseFreq     = baseHz;
        pitchAmount  = pitchAmt;
        phase        = 0.0f;
        fmPhase      = 0.0f;
        ampEnv       = 1.0f;
        pitchEnv     = 1.0f;
        clickEnv     = 1.0f;
        fade         = 0.0f;
        holdCount    = 0;
        held         = 0.0f;
        clickLp      = 0.0f;
        ampCoef      = coefFor (decayMs);
        pitchCoef    = coefFor (profile->pitchDecayMs);
        clickCoef    = coefFor (3.0f);
        active       = true;
    }

    // Produces one sample of body and one sample of click transient.
    void process (float& body, float& click)
    {
        if (! active || profile == nullptr)
        {
            body = 0.0f;
            click = 0.0f;
            return;
        }

        freq = baseFreq * (1.0f + (profile->startMult - 1.0f) * pitchAmount * pitchEnv);

        phase += freq / sampleRate;
        phase -= std::floor (phase);

        float s;
        if (profile->fmIndex > 0.0f)
        {
            fmPhase += freq * profile->fmRatio / sampleRate;
            fmPhase -= std::floor (fmPhase);
            s = std::sin (kTwoPi * phase
                          + profile->fmIndex * ampEnv * ampEnv * std::sin (kTwoPi * fmPhase));
        }
        else
        {
            s = std::sin (kTwoPi * phase);
        }

        const float triangle = (2.0f / 3.14159265f) * std::asin (std::sin (kTwoPi * phase));
        const float softSq   = std::tanh (3.0f * std::sin (kTwoPi * phase));
        const float sineMix  = 1.0f - profile->tri - profile->pulse;

        float b = s * sineMix + triangle * profile->tri + softSq * profile->pulse;

        if (profile->holdSamples > 1)
        {
            if (holdCount <= 0)
            {
                held = b;
                holdCount = profile->holdSamples - 1;
            }
            else
                --holdCount;

            b = held;
        }

        if (profile->quantBits > 0.0f)
        {
            const float q = std::pow (2.0f, profile->quantBits - 1.0f);
            b = std::round (b * q) / q;
        }

        fade = std::min (1.0f, fade + 1.0f / (0.0005f * sampleRate));
        const float velGain = 0.5f + 0.5f * velocity;
        body = b * ampEnv * fade * velGain;

        // click: filtered noise burst
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        const float noise = ((float) (rng & 0xFFFFu) / 32768.0f) - 1.0f;
        const float a = 0.05f + 0.9f * profile->clickBright;
        clickLp += a * (noise - clickLp);
        click = clickLp * clickEnv * profile->clickLevel * velGain;

        ampEnv   *= ampCoef;
        pitchEnv *= pitchCoef;
        clickEnv *= clickCoef;

        if (ampEnv < 0.0003f)
            active = false;
    }

    bool  isActive()  const { return active; }
    float getFreq()   const { return freq; }
    float getAmpEnv() const { return active ? ampEnv : 0.0f; }
    float getPitchEnv() const { return active ? pitchEnv : 0.0f; }
    float getVelocity() const { return velocity; }

private:
    float coefFor (float ms) const
    {
        return std::pow (0.001f, 1.0f / (std::max (0.1f, ms) * 0.001f * sampleRate));
    }

    const EngineProfile* profile = nullptr;
    float sampleRate = 44100.0f;
    bool  active = false;
    float velocity = 1.0f, baseFreq = 50.0f, pitchAmount = 0.5f, freq = 50.0f;
    float phase = 0.0f, fmPhase = 0.0f;
    float ampEnv = 0.0f, pitchEnv = 0.0f, clickEnv = 0.0f, fade = 1.0f;
    float ampCoef = 0.999f, pitchCoef = 0.99f, clickCoef = 0.9f;
    int   holdCount = 0;
    float held = 0.0f, clickLp = 0.0f;
    uint32_t rng = 0x12345678u;
};

} // namespace pk
