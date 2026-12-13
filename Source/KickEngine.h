#pragma once
#include <cmath>
#include <algorithm>
#include <cstdint>

// Kick Generator - kick voice with five selectable "engine" characters and a
// selectable base wave (sine or triangle).
// The engines are original approximations of the *behaviour* of each synth
// family (pitch sweep speed, warmth, click, digital grit). No code or samples
// from any referenced instrument are used.

namespace pk
{

constexpr float kTwoPi = 6.283185307179586f;

struct EngineProfile
{
    const char* name;
    float startMult;      // pitch multiplier at t=0 when Pitch Env is at max
    float pitchDecayMs;   // speed of the pitch sweep
    float sat;            // built-in warmth / saturation of the oscillator (0..1)
    float fmIndex;        // 0 = plain oscillator, >0 = decaying phase modulation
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
        //  name            start  pDec   sat   fmIdx  fmRat  click  bright hold  bits
        { "MOOG MODULAR",   3.0f,  45.0f, 0.50f, 0.0f,  1.0f,  0.30f, 0.20f, 1,    0.0f  },
        { "ARP 2600",       4.5f,  30.0f, 0.25f, 0.0f,  1.0f,  0.45f, 0.35f, 1,    0.0f  },
        { "ARP 2500",       6.0f,  18.0f, 0.00f, 0.0f,  1.0f,  0.70f, 0.70f, 1,    0.0f  },
        { "PHASEPLANT",     5.0f,  25.0f, 0.00f, 2.2f,  1.5f,  0.40f, 0.50f, 1,    0.0f  },
        { "DIGITAKT",       4.0f,  32.0f, 0.00f, 0.0f,  1.0f,  0.55f, 0.60f, 2,    12.0f },
    };
    return profiles[std::clamp (i, 0, 4)];
}

// wave: 0 = sine, 1 = triangle. Both start at a zero crossing, rising.
inline float osc (float p, int wave)
{
    p -= std::floor (p);
    if (wave == 0)
        return std::sin (kTwoPi * p);

    if (p < 0.25f) return 4.0f * p;
    if (p < 0.75f) return 2.0f - 4.0f * p;
    return 4.0f * p - 4.0f;
}

class KickVoice
{
public:
    void prepare (double sr)
    {
        sampleRate = (float) sr;
        active = false;
    }

    void trigger (float vel, float baseHz, float decayMs, float pitchAmt, int engineIdx, int waveIdx)
    {
        profile      = &getProfile (engineIdx);
        wave         = waveIdx;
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
        clickCoef    = coefFor (8.0f);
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

        float p = phase;
        if (profile->fmIndex > 0.0f)
        {
            fmPhase += freq * profile->fmRatio / sampleRate;
            fmPhase -= std::floor (fmPhase);
            p += profile->fmIndex * ampEnv * ampEnv * std::sin (kTwoPi * fmPhase) / kTwoPi;
        }

        float b = osc (p, wave);

        if (profile->sat > 0.0f)
        {
            const float g = 1.0f + profile->sat * 2.0f;
            b = std::tanh (g * b) / std::tanh (g);
        }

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

        // click: filtered noise burst, level-matched between bright and dark settings
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        const float noise = ((float) (rng & 0xFFFFu) / 32768.0f) - 1.0f;
        const float a = 0.05f + 0.9f * profile->clickBright;
        clickLp += a * (noise - clickLp);
        const float norm = 1.0f / std::sqrt (a / (2.0f - a));
        click = clickLp * norm * clickEnv * profile->clickLevel * velGain;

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

private:
    float coefFor (float ms) const
    {
        return std::pow (0.001f, 1.0f / (std::max (0.1f, ms) * 0.001f * sampleRate));
    }

    const EngineProfile* profile = nullptr;
    int   wave = 0;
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
