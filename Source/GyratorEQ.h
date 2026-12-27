#pragma once

#include <array>
#include <cmath>
#include <algorithm>

/**
 * Boss GE-7 Active Parallel Gyrator Bridge + Analog.Man Pro Mod Stage
 *
 * Circuit Topology:
 *   - 7 resonant RLC-emulated gyrators (100, 200, 400, 800, 1600, 3200, 6400 Hz)
 *     arranged in a Zero-Delay Feedback (ZDF) Topology-Preserving Transform (TPT)
 *     State-Variable Filter bridge around an inverting/non-inverting op-amp stage.
 *   - Naturally yields proportional-Q behavior (wide/gentle at +/-3 dB, focused at +/-15 dB)
 *     and authentic adjacent-band gyrator summing without artificial inter-band notches.
 *   - Strictly passive / unconditionally stable across all slider combinations & sample rates.
 *
 * Analog.Man Pro Mod Voicing:
 *   - Film-capacitor input DC block (~14 Hz) and subtle ultrasonic smoothing (~24 kHz)
 *     for clean, open bandwidth without stock GE-7 hiss.
 *   - Selectable OPA2134 18V Pro headroom (ultra-clean, musical ceiling) or
 *     9V Vintage rail (subtle warm op-amp soft-clipping when Level/boosts are pushed hard).
 */
class GyratorEQChannel
{
public:
    static constexpr int kNumBands = 7;
    static constexpr std::array<float, kNumBands> kBandFreqs = {
        100.0f, 200.0f, 400.0f, 800.0f, 1600.0f, 3200.0f, 6400.0f
    };

    void prepare (double sampleRate)
    {
        fs = std::max (sampleRate, 8000.0);

        constexpr float kPi = 3.14159265358979323846f;
        constexpr float kBaseQ = 2.20f;

        for (int i = 0; i < kNumBands; ++i)
        {
            const float fc = std::min (kBandFreqs[static_cast<size_t> (i)],
                                       static_cast<float> (fs * 0.45));
            const float g = std::tan (kPi * fc / static_cast<float> (fs));
            const float k = 1.0f / kBaseQ;
            const float a1Val = 1.0f / (1.0f + g * (g + k));
            const float a2Val = g * a1Val;
            const float a3Val = g * a2Val;

            kDamp[static_cast<size_t> (i)] = k;
            a1[static_cast<size_t> (i)] = a1Val;
            a2[static_cast<size_t> (i)] = a2Val;
            a3[static_cast<size_t> (i)] = a3Val;
            gInst[static_cast<size_t> (i)] = k * a2Val;
        }

        // Input film-cap HPF (~14 Hz) — Analog.Man Pro Mod extended low-end clarity
        const float wHp = 2.0f * kPi * 14.0f / static_cast<float> (fs);
        hpCoeff = std::exp (-wHp);

        // Subtle op-amp bandwidth roll-off (~24 kHz) for smooth top end
        const float fcLp = std::min (24000.0f, static_cast<float> (fs * 0.45));
        const float wLp = 2.0f * kPi * fcLp / static_cast<float> (fs);
        lpAlpha = 1.0f - std::exp (-wLp);

        reset();
    }

    void reset()
    {
        ic1Pos.fill (0.0f);
        ic2Pos.fill (0.0f);
        ic1Neg.fill (0.0f);
        ic2Neg.fill (0.0f);
        hpPrevIn = 0.0f;
        hpPrevOut = 0.0f;
        lpState = 0.0f;
    }

    inline float processSample (float input,
                                const std::array<float, kNumBands>& wPos,
                                const std::array<float, kNumBands>& wNeg,
                                float levelGain,
                                bool proHeadroomMode) noexcept
    {
        // 1. Input buffer + film-capacitor AC coupling (14 Hz HPF)
        const float x = input - hpPrevIn + hpCoeff * hpPrevOut;
        hpPrevIn = input;
        hpPrevOut = x;

        // 2. Exact Zero-Delay Feedback Parallel Gyrator Bridge
        float num = x;
        float denom = 1.0f;

        for (int i = 0; i < kNumBands; ++i)
        {
            const auto idx = static_cast<size_t> (i);
            const float wp = wPos[idx];
            const float wn = wNeg[idx];

            if (wp > 1.0e-6f)
            {
                const float sPos = kDamp[idx] * (a1[idx] * ic1Pos[idx] - a2[idx] * ic2Pos[idx]);
                num += wp * (gInst[idx] * x + sPos);
            }

            if (wn > 1.0e-6f)
            {
                const float sNeg = kDamp[idx] * (a1[idx] * ic1Neg[idx] - a2[idx] * ic2Neg[idx]);
                num -= wn * sNeg;
                denom += wn * gInst[idx];
            }
        }

        const float y = num / denom;

        // Update all TPT SVF gyrator integrator states
        for (int i = 0; i < kNumBands; ++i)
        {
            const auto idx = static_cast<size_t> (i);

            const float v3p = x - ic2Pos[idx];
            const float v1p = a1[idx] * ic1Pos[idx] + a2[idx] * v3p;
            const float v2p = ic2Pos[idx] + a2[idx] * ic1Pos[idx] + a3[idx] * v3p;
            ic1Pos[idx] = 2.0f * v1p - ic1Pos[idx];
            ic2Pos[idx] = 2.0f * v2p - ic2Pos[idx];

            const float v3n = y - ic2Neg[idx];
            const float v1n = a1[idx] * ic1Neg[idx] + a2[idx] * v3n;
            const float v2n = ic2Neg[idx] + a2[idx] * ic1Neg[idx] + a3[idx] * v3n;
            ic1Neg[idx] = 2.0f * v1n - ic1Neg[idx];
            ic2Neg[idx] = 2.0f * v2n - ic2Neg[idx];
        }

        // 3. Output Level & Op-Amp Headroom Stage
        float out = y * levelGain;

        const float ceiling = proHeadroomMode ? 3.5f : 1.45f;
        out = ceiling * std::tanh (out / ceiling);

        // 4. Subtle analog output bandwidth smoothing
        lpState += lpAlpha * (out - lpState);
        return lpState;
    }

private:
    double fs = 88200.0;

    std::array<float, kNumBands> kDamp {};
    std::array<float, kNumBands> a1 {};
    std::array<float, kNumBands> a2 {};
    std::array<float, kNumBands> a3 {};
    std::array<float, kNumBands> gInst {};

    std::array<float, kNumBands> ic1Pos {};
    std::array<float, kNumBands> ic2Pos {};
    std::array<float, kNumBands> ic1Neg {};
    std::array<float, kNumBands> ic2Neg {};

    float hpCoeff = 0.999f;
    float hpPrevIn = 0.0f;
    float hpPrevOut = 0.0f;

    float lpAlpha = 0.8f;
    float lpState = 0.0f;
};
