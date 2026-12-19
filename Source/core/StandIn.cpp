#include "StandIn.h"
#include <cmath>

namespace gg::standin
{
    namespace
    {
        constexpr float twoPi = juce::MathConstants<float>::twoPi;

        struct LP { float a, z = 0; LP (float fc, double sr) : a (std::exp (-twoPi * juce::jlimit (20.0f, 20000.0f, fc) / (float) sr)) {} float operator() (float x) { z = x * (1 - a) + z * a; return z; } };
        struct HP { LP lp; HP (float fc, double sr) : lp (fc, sr) {} float operator() (float x) { return x - lp (x); } };
        struct Biquad
        {
            juce::IIRFilter f;
            explicit Biquad (const juce::IIRCoefficients& c) { f.setCoefficients (c); }
            float operator() (float x) { return f.processSingleSampleRaw (x); }
        };

        // time constants from what was measured: peak -> -30 dB (decay, read on the analyser's smoothed level, so a
        // plain exponential needs a longer one than the arithmetic says) and peak -> -40 dB (ring)
        float tauFromDecay (float ms, float fallback)   { return ms > 1.0f ? ms / 1000.0f / 2.3f : fallback; }
        float tauFromToneDecay (float ms, float fallback) { return ms > 1.0f ? ms / 1000.0f / 3.2f : fallback; }   // (a clean tone reads as measured)
        float tauFromRing (float ms, float fallback)    { return ms > 1.0f ? ms / 1000.0f / 4.6f : fallback; }

        float pitchOf (const SoundInfo& s, float fallback)
        {
            return s.pitchHz > 20.0f && s.pitchHz < 2000.0f && s.pitchConf >= 0.3f ? s.pitchHz : fallback;
        }

        // brightness: the measured centre of the sound's spectrum, kept to a sensible range
        float brightness (const SoundInfo& s, float lo, float hi, float fallback)
        {
            return s.centroidHz > 0 ? juce::jlimit (lo, hi, s.centroidHz) : fallback;
        }

        struct Voice
        {
            double sr;
            juce::Random rng;
            juce::AudioBuffer<float> b;
            float attack;                  // seconds to the peak (a riser's slow rise; a hit's few ms)

            Voice (double rate, juce::int64 seed, float seconds, float attackMs)
                : sr (rate), rng (seed), b (2, juce::jmax (64, (int) (rate * juce::jlimit (0.05f, 8.0f, seconds)))),
                  attack (juce::jlimit (0.0005f, 4.0f, attackMs / 1000.0f))
            {
                b.clear();
            }

            int n() const               { return b.getNumSamples(); }
            float t (int i) const       { return (float) (i / sr); }
            float noise()               { return rng.nextFloat() * 2.0f - 1.0f; }
            float rise (float time) const   { return juce::jmin (1.0f, time / attack); }
            void set (int i, float v)   { b.setSample (0, i, v); }
            juce::AudioBuffer<float> done()
            {
                b.copyFrom (1, 0, b, 0, 0, n());
                // never a click at the end
                const int fade = juce::jmin (n() / 4, (int) (sr * 0.01));
                b.applyGainRamp (n() - fade, fade, 1.0f, 0.0f);
                return std::move (b);
            }
        };

        juce::AudioBuffer<float> kick (const SoundInfo& s, Voice v)
        {
            const float f0 = pitchOf (s, 55.0f);
            const float tau = tauFromToneDecay (s.decayMs, 0.12f);
            const float sweep = juce::jlimit (0.0f, 30.0f, 1.3f * (s.pitchGlide > 0 ? s.pitchGlide : 12.0f));   // (read over its first 150 ms)
            const float click = juce::jlimit (0.2f, 1.0f, s.centroidHz / 100.0f);
            const float sweepTime = 0.03f;
            const float sweepUp = std::pow (2.0f, sweep / 12.0f) - 1.0f;          // (how far above its note it starts)
            HP hp (3000, v.sr);
            float phase = 0;
            for (int i = 0; i < v.n(); ++i)
            {
                const float t = v.t (i);
                const float f = f0 * (1.0f + sweepUp * std::exp (-t / sweepTime));
                phase += twoPi * f / (float) v.sr;
                float x = std::sin (phase) * std::exp (-t / tau);
                if (t < 0.004f) x += click * hp (v.noise()) * (1 - t / 0.004f);
                v.set (i, std::tanh (x * 1.4f) * 0.9f);          // (a kick's "attack" is its sweep: no fade in)
            }
            return v.done();
        }

        juce::AudioBuffer<float> bass808 (const SoundInfo& s, Voice v)
        {
            const float f0 = pitchOf (s, 49.0f);
            const float tau = s.ringMs > 1.0f ? s.ringMs / 1000.0f / 3.6f : tauFromToneDecay (s.decayMs, 0.5f);   // (as read on a clean tone)
            const float glide = juce::jlimit (0.0f, 12.0f, s.pitchGlide);
            const float drive = 1.2f + juce::jlimit (0.0f, 1.5f, s.traits.aggr * 1.5f);
            float phase = 0;
            for (int i = 0; i < v.n(); ++i)
            {
                const float t = v.t (i);
                const float f = f0 * std::pow (2.0f, glide / 12.0f * std::exp (-t / 0.06f));
                phase += twoPi * f / (float) v.sr;
                const float env = std::exp (-t / tau) * juce::jmin (1.0f, t / 0.002f);
                v.set (i, std::tanh (std::sin (phase) * env * drive) * 0.85f);
            }
            return v.done();
        }

        juce::AudioBuffer<float> snare (const SoundInfo& s, Voice v)
        {
            const float tone = pitchOf (s, 190.0f);
            const float tau = tauFromDecay (s.decayMs, 0.07f);
            const float bright = brightness (s, 1500.0f, 9000.0f, 4000.0f);
            const float noiseAmt = juce::jlimit (0.3f, 1.2f, 0.4f + s.flatness * 1.2f);
            Biquad hp (juce::IIRCoefficients::makeHighPass (v.sr, bright * 0.35)), lp (juce::IIRCoefficients::makeLowPass (v.sr, juce::jmin (16000.0, bright * 2.0)));
            float phase = 0;
            for (int i = 0; i < v.n(); ++i)
            {
                const float t = v.t (i);
                phase += twoPi * tone / (float) v.sr;
                const float body = (std::sin (phase) + 0.4f * std::sin (phase * 2.3f)) * std::exp (-t / 0.05f) * 0.55f;
                const float wires = lp (hp (v.noise())) * std::exp (-t / tau) * noiseAmt * 1.6f;
                v.set (i, (body + wires) * 0.8f * v.rise (t));
            }
            return v.done();
        }

        juce::AudioBuffer<float> clap (const SoundInfo& s, Voice v, int bursts)
        {
            const float tau = tauFromDecay (s.decayMs, 0.06f);
            const float bright = brightness (s, 800.0f, 4000.0f, 1500.0f);
            Biquad bp (juce::IIRCoefficients::makeBandPass (v.sr, bright, 0.9)), lp (juce::IIRCoefficients::makeLowPass (v.sr, 6000.0));
            const float gap = 0.011f;
            for (int i = 0; i < v.n(); ++i)
            {
                const float t = v.t (i);
                float env = 0;
                for (int k = 0; k < bursts; ++k)
                {
                    const float tk = t - (float) k * gap;
                    if (tk >= 0 && tk < gap) env = juce::jmax (env, std::exp (-tk / 0.0025f));
                }
                const float tailStart = (float) bursts * gap;
                if (t >= tailStart) env = juce::jmax (env, std::exp (-(t - tailStart) / tau));
                v.set (i, lp (bp (v.noise())) * env * 3.0f);
            }
            return v.done();
        }

        juce::AudioBuffer<float> rim (const SoundInfo& s, Voice v)
        {
            const float f = pitchOf (s, 520.0f);
            const float tau = tauFromDecay (s.decayMs, 0.012f);
            HP hp (2000, v.sr);
            for (int i = 0; i < v.n(); ++i)
            {
                const float t = v.t (i);
                const float x = (0.6f * std::sin (twoPi * f * 3.2f * t) + 0.5f * std::sin (twoPi * f * t)) * std::exp (-t / tau)
                              + 0.15f * hp (v.noise()) * std::exp (-t / 0.004f);
                v.set (i, x * 0.9f);
            }
            return v.done();
        }

        // hats, cymbals: metal (a few square waves) and noise, as bright and as long as the real one
        juce::AudioBuffer<float> metal (const SoundInfo& s, Voice v, float fallbackTau, float lowCut, float bell)
        {
            const float tau = tauFromRing (s.ringMs, tauFromDecay (s.decayMs, fallbackTau));
            const float bright = brightness (s, 3000.0f, 14000.0f, 8000.0f);
            HP hp1 (lowCut, v.sr), hp2 (lowCut, v.sr);
            const float scale = bright / 8000.0f;
            for (int i = 0; i < v.n(); ++i)
            {
                const float t = v.t (i);
                float m = 0;
                for (float f : { 4120.0f, 5310.0f, 6870.0f, 8140.0f, 9530.0f })
                    m += std::sin (twoPi * f * scale * t) > 0 ? 0.12f : -0.12f;
                float x = hp2 (hp1 (v.noise() + m * 0.5f)) * std::exp (-t / tau) * (bell > 0 ? 0.25f : 1.0f);
                if (bell > 0)
                    for (float f : { 2950.0f, 3720.0f, 4410.0f })
                        x += bell * std::sin (twoPi * f * t) * std::exp (-t / (tau * 0.6f));
                v.set (i, x * 1.2f * v.rise (t));
            }
            return v.done();
        }

        juce::AudioBuffer<float> tom (const SoundInfo& s, Voice v)
        {
            const float f0 = pitchOf (s, 120.0f);
            const float tau = tauFromToneDecay (s.decayMs, 0.15f);
            const float glide = juce::jlimit (0.0f, 7.0f, s.pitchGlide > 0 ? s.pitchGlide : 3.0f);
            Biquad stick (juce::IIRCoefficients::makeBandPass (v.sr, 2200.0, 0.8));
            float phase = 0;
            for (int i = 0; i < v.n(); ++i)
            {
                const float t = v.t (i);
                const float f = f0 * std::pow (2.0f, glide / 12.0f * std::exp (-t / 0.05f));
                phase += twoPi * f / (float) v.sr;
                float x = std::sin (phase) * std::exp (-t / tau) * 0.8f
                        + 0.2f * std::sin (phase * 2.0f) * std::exp (-t / (tau * 0.4f));
                if (t < 0.02f) x += 0.5f * stick (v.noise()) * (1 - t / 0.02f);
                v.set (i, x);
            }
            return v.done();
        }

        juce::AudioBuffer<float> perc (const SoundInfo& s, Voice v)
        {
            const float tau = tauFromDecay (s.decayMs, 0.08f);
            switch (s.percKind)
            {
                case PercKind::shaker:
                case PercKind::tambourine:
                {
                    HP hp (s.percKind == PercKind::shaker ? 5000.0f : 3500.0f, v.sr);
                    const float att = juce::jlimit (0.003f, 0.08f, s.attackMs / 1000.0f);
                    for (int i = 0; i < v.n(); ++i)
                    {
                        const float t = v.t (i);
                        const float env = t < att ? t / att : std::exp (-(t - att) / tau);
                        float x = hp (v.noise()) * env * 0.8f;
                        if (s.percKind == PercKind::tambourine) x += 0.25f * std::sin (twoPi * 5200.0f * t) * env;
                        v.set (i, x);
                    }
                    return v.done();
                }
                case PercKind::snap:
                    if (s.hasPitch()) break;            // (a snap with a note: a tuned knock, below)
                    return clap (s, std::move (v), 1);
                case PercKind::cowbell:
                {
                    const float f = pitchOf (s, 562.0f);
                    for (int i = 0; i < v.n(); ++i)
                    {
                        const float t = v.t (i);
                        const float sq = (std::sin (twoPi * f * t) > 0 ? 0.5f : -0.5f) + (std::sin (twoPi * f * 1.5f * t) > 0 ? 0.3f : -0.3f);
                        v.set (i, sq * std::exp (-t / tau) * 0.6f);
                    }
                    return v.done();
                }
                default:
                    break;
            }
            // congas, blocks, triangles, anything else with a note: a tuned knock
            const float f = pitchOf (s, brightness (s, 150.0f, 3000.0f, 400.0f));
            for (int i = 0; i < v.n(); ++i)
            {
                const float t = v.t (i);
                v.set (i, (std::sin (twoPi * f * t) + 0.3f * std::sin (twoPi * f * 2.7f * t)) * std::exp (-t / tau) * 0.7f);
            }
            return v.done();
        }

        // effects: a build (it rises to its peak), a hit with a tail, or a short accent, as long as the real one
        juce::AudioBuffer<float> fx (const SoundInfo& s, Voice v)
        {
            const float len = (float) v.n() / (float) v.sr;
            const bool build = s.attackMs > 120.0f;
            const float bright = brightness (s, 300.0f, 8000.0f, 2000.0f);
            LP lp (bright, v.sr);
            float phase = 0;
            const float tau = tauFromDecay (s.decayMs, len / 4.0f);
            for (int i = 0; i < v.n(); ++i)
            {
                const float t = v.t (i);
                const float pos = t / len;
                float x;
                if (build)
                {
                    const float peak = juce::jlimit (0.05f, 1.0f, (s.attackMs / 1000.0f) / len);
                    const float env = pos < peak ? std::pow (pos / peak, 2.0f) : std::exp (-(t - peak * len) / 0.08f);
                    phase += twoPi * (200.0f + bright * pos * pos) / (float) v.sr;
                    x = (0.5f * std::sin (phase) + 0.4f * lp (v.noise())) * env;
                }
                else if (s.subShare + s.lowShare > 0.5f)
                {
                    phase += twoPi * (40.0f + 80.0f * std::exp (-t / 0.2f)) / (float) v.sr;
                    x = (std::sin (phase) * 0.8f + 0.3f * lp (v.noise()) * std::exp (-t / 0.05f)) * std::exp (-t / tau);
                }
                else
                    x = lp (v.noise()) * std::exp (-t / tau) * v.rise (t);
                v.set (i, x * 0.9f);
            }
            return v.done();
        }
    }

    juce::AudioBuffer<float> make (const SoundInfo& s, double sampleRate)
    {
        const auto seed = (juce::int64) s.path.hashCode64();
        // as long as the real one (up to 8 s: enough to hear it), or, not known, as long as it rings
        const float rings = juce::jmax (s.decayMs * 1.6f, s.ringMs * 1.2f) / 1000.0f;
        const float len = juce::jlimit (0.06f, 8.0f, s.duration > 0.02f ? s.duration : juce::jmax (0.15f, rings));
        Voice v (sampleRate, seed, len, s.attackMs);
        switch (s.cat)
        {
            case Cat::kick:       return kick (s, std::move (v));
            case Cat::bass808:    return bass808 (s, std::move (v));
            case Cat::snare:      return snare (s, std::move (v));
            case Cat::clap:       return clap (s, std::move (v), juce::jlimit (2, 4, s.burstCount > 1 ? s.burstCount : 3));
            case Cat::rim:        return rim (s, std::move (v));
            case Cat::closedHat:  return metal (s, std::move (v), 0.03f, 7000.0f, 0.0f);
            case Cat::openHat:    return metal (s, std::move (v), 0.25f, 6000.0f, 0.0f);
            case Cat::crash:      return metal (s, std::move (v), 0.9f, 3500.0f, 0.0f);
            case Cat::ride:       return metal (s, std::move (v), 0.8f, 5000.0f, 0.3f);
            case Cat::tom:        return tom (s, std::move (v));
            case Cat::perc:       return perc (s, std::move (v));
            case Cat::fx:         return fx (s, std::move (v));
            default:              return perc (s, std::move (v));
        }
    }
}
