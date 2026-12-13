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


constexpr int numEngines = 6;
inline constexpr const char* engineNames[numEngines] =
    { "MOOG MODULAR", "ARP 2600", "ARP 2500", "PHASEPLANT", "DIGITAKT", "ACOUSTIC" };

// Modal model of a real bass drum (physical-modelling style):
//  - batter head: inharmonic circular-membrane modes (ratios 1, 1.59, 2.14, 2.30, 2.65, 2.92)
//    with upper modes dying faster
//  - shell / air cavity resonance just below the fundamental
//  - "tension modulation": pitch is pushed up by the hit and relaxes in ~30 ms
//  - felt beater: short low-passed noise burst whose brightness follows velocity
//  - tiny random detune per hit, like no two real hits are identical
class AcousticKick
{
public:
    static constexpr int numModes = 6;

    void prepare (double sr) { sampleRate = (float) sr; active = false; }

    void trigger (float vel, float f0, float decayMs, float glide)
    {
        velocity = vel;

        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        const float human = 1.0f + 0.008f * (((float) (rng & 0xFFFFu) / 32768.0f) - 1.0f);
        baseFreq = f0 * human;

        static const float amp0[numModes] = { 1.00f, 0.50f, 0.32f, 0.24f, 0.15f, 0.10f };
        const float t60 = std::max (0.05f, decayMs * 0.001f);
        const float bright = 0.55f + 0.45f * vel;     // harder hit excites the upper modes more

        for (int i = 0; i < numModes; ++i)
        {
            phase[i] = 0.0f;
            env[i]   = 1.0f;
            amp[i]   = amp0[i] * (i == 0 ? 1.0f : std::pow (bright, 0.7f * (float) i));
            coef[i]  = std::pow (0.001f, 1.0f / ((t60 / (1.0f + 1.4f * (float) i)) * sampleRate));
        }

        cavPhase = 0.0f;
        cavEnv   = 1.0f;
        cavCoef  = std::pow (0.001f, 1.0f / (t60 * 0.8f * sampleRate));

        glideAmt  = glide * 0.55f;
        glideEnv  = 1.0f;
        glideCoef = std::pow (0.001f, 1.0f / (0.030f * sampleRate));

        clickEnv  = 1.0f;
        clickCoef = std::pow (0.001f, 1.0f / (0.006f * sampleRate));
        clickA    = 0.10f + 0.35f * vel;
        lp1 = lp2 = 0.0f;

        fade = 0.0f;
        curFreq = baseFreq;
        active = true;
    }

    void process (float& body, float& click)
    {
        if (! active)
        {
            body = click = 0.0f;
            return;
        }

        static const float ratio[numModes] = { 1.00f, 1.59f, 2.14f, 2.30f, 2.65f, 2.92f };
        const float gm = 1.0f + glideAmt * glideEnv;
        curFreq = baseFreq * gm;

        float sum = 0.0f;
        for (int i = 0; i < numModes; ++i)
        {
            phase[i] += baseFreq * ratio[i] * gm / sampleRate;
            phase[i] -= std::floor (phase[i]);
            sum += amp[i] * env[i] * std::sin (kTwoPi * phase[i]);
            env[i] *= coef[i];
        }

        cavPhase += baseFreq * 0.72f * (1.0f + 0.25f * glideAmt * glideEnv) / sampleRate;
        cavPhase -= std::floor (cavPhase);
        sum += 0.45f * cavEnv * std::sin (kTwoPi * cavPhase);
        cavEnv *= cavCoef;

        fade = std::min (1.0f, fade + 1.0f / (0.0004f * sampleRate));
        const float velGain = 0.45f + 0.55f * velocity;
        body = std::tanh (sum * 0.85f) * fade * velGain;   // soft peaks, like a real skin

        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        const float noise = ((float) (rng & 0xFFFFu) / 32768.0f) - 1.0f;
        lp1 += clickA * (noise - lp1);
        lp2 += clickA * (lp1 - lp2);
        click = lp2 * clickEnv * velGain * 2.2f;

        glideEnv *= glideCoef;
        clickEnv *= clickCoef;

        if (env[0] < 0.0003f)
            active = false;
    }

    bool  isActive() const { return active; }
    float getFreq()  const { return curFreq; }
    float getAmpEnv() const { return active ? env[0] : 0.0f; }

private:
    float sampleRate = 44100.0f;
    bool  active = false;
    float velocity = 1.0f, baseFreq = 50.0f, curFreq = 50.0f;
    float phase[numModes] {}, env[numModes] {}, amp[numModes] {}, coef[numModes] {};
    float cavPhase = 0.0f, cavEnv = 0.0f, cavCoef = 0.999f;
    float glideAmt = 0.0f, glideEnv = 0.0f, glideCoef = 0.99f;
    float clickEnv = 0.0f, clickCoef = 0.9f, clickA = 0.3f, lp1 = 0.0f, lp2 = 0.0f;
    float fade = 1.0f;
    uint32_t rng = 0xA341316Cu;
};

class KickVoice
{
public:
    void prepare (double sr)
    {
        sampleRate = (float) sr;
        active = false;
        acoustic.prepare (sr);
    }

    void trigger (float vel, float baseHz, float decayMs, float pitchAmt, int engineIdx, int waveIdx)
    {
        useAcoustic = engineIdx >= 5;
        if (useAcoustic)
        {
            acoustic.trigger (vel, baseHz, decayMs, pitchAmt);
            active = true;
            return;
        }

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
        if (useAcoustic)
        {
            acoustic.process (body, click);
            active = acoustic.isActive();
            return;
        }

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
    float getFreq()   const { return useAcoustic ? acoustic.getFreq() : freq; }
    float getAmpEnv() const { return ! active ? 0.0f : (useAcoustic ? acoustic.getAmpEnv() : ampEnv); }

private:
    float coefFor (float ms) const
    {
        return std::pow (0.001f, 1.0f / (std::max (0.1f, ms) * 0.001f * sampleRate));
    }

    AcousticKick acoustic;
    bool  useAcoustic = false;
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
