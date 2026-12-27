#pragma once

#include <array>
#include <cmath>
#include <algorithm>

/**
 * Cytomic TPT SVF 2nd-Order Butterworth Shelf (Q = 1/sqrt(2))
 *
 * Mathematically complementary pair at f0 = 666 Hz:
 *   - Low Shelf (<666 Hz) and High Shelf (>666 Hz) are maximally flat (zero ripple).
 *   - Equal boost/cut on both sums to a dead-flat gain shift across all frequencies.
 *   - Opposite boost/cut creates a clean analog tilt pivoting right at 666 Hz.
 *   - Unconditionally stable under fast real-time slider modulation.
 */
class TptButterworthShelf
{
public:
    void prepare (double sampleRate, float centerFreqHz) noexcept
    {
        constexpr float kPi = 3.14159265358979323846f;
        const float clampedFs = static_cast<float> (std::max (sampleRate, 8000.0));
        const float clampedFc = std::min (centerFreqHz, clampedFs * 0.45f);
        g0 = std::tan (kPi * clampedFc / clampedFs);
        reset();
    }

    void reset() noexcept
    {
        ic1 = 0.0f;
        ic2 = 0.0f;
    }

    inline float processLowShelf (float x, float gainDb) noexcept
    {
        constexpr float k = 1.4142135623730950488f; // 1 / Q_butterworth = sqrt(2)
        const float A = std::pow (10.0f, gainDb * 0.025f); // 10^(dB/40)
        const float g = g0 / std::sqrt (A);
        const float a1 = 1.0f / (1.0f + g * (g + k));
        const float a2 = g * a1;
        const float a3 = g * a2;

        const float m0 = 1.0f;
        const float m1 = k * (A - 1.0f);
        const float m2 = A * A - 1.0f;

        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;

        return m0 * x + m1 * v1 + m2 * v2;
    }

    inline float processHighShelf (float x, float gainDb) noexcept
    {
        constexpr float k = 1.4142135623730950488f; // 1 / Q_butterworth = sqrt(2)
        const float A = std::pow (10.0f, gainDb * 0.025f); // 10^(dB/40)
        const float g = g0 * std::sqrt (A);
        const float a1 = 1.0f / (1.0f + g * (g + k));
        const float a2 = g * a1;
        const float a3 = g * a2;

        const float m0 = A * A;
        const float m1 = k * (1.0f - A) * A;
        const float m2 = 1.0f - A * A;

        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;

        return m0 * x + m1 * v1 + m2 * v2;
    }

private:
    float g0 = 0.02f;
    float ic1 = 0.0f;
    float ic2 = 0.0f;
};

/**
 * Boss GE-7 Active Parallel Gyrator Bridge + 666 Hz Split Shelf + Analog.Man Pro Mod Stage
 */
class GyratorEQChannel
{
public:
    static constexpr int kNumBands = 7;
    static constexpr float kShelfPivotHz = 666.0f;
    static constexpr std::array<float, kNumBands> kBandFreqs = {
        100.0f, 200.0f, 400.0f, 800.0f, 1600.0f, 3200.0f, 6400.0f
    };

    void prepare (double sampleRate) noexcept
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

        // Complementary 666 Hz Split Shelves
        lowShelf666.prepare (fs, kShelfPivotHz);
        highShelf666.prepare (fs, kShelfPivotHz);

        // Input film-cap HPF (~14 Hz) — Analog.Man Pro Mod extended low-end clarity
        const float wHp = 2.0f * kPi * 14.0f / static_cast<float> (fs);
        hpCoeff = std::exp (-wHp);

        // Subtle op-amp bandwidth roll-off (~24 kHz) for smooth top end
        const float fcLp = std::min (24000.0f, static_cast<float> (fs * 0.45));
        const float wLp = 2.0f * kPi * fcLp / static_cast<float> (fs);
        lpAlpha = 1.0f - std::exp (-wLp);

        reset();
    }

    void reset() noexcept
    {
        ic1Pos.fill (0.0f);
        ic2Pos.fill (0.0f);
        ic1Neg.fill (0.0f);
        ic2Neg.fill (0.0f);
        lowShelf666.reset();
        highShelf666.reset();
        hpPrevIn = 0.0f;
        hpPrevOut = 0.0f;
        lpState = 0.0f;
    }

    inline float processSample (float input,
                                const std::array<float, kNumBands>& wPos,
                                const std::array<float, kNumBands>& wNeg,
                                float lowShelfDb,
                                float highShelfDb,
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

        float y = num / denom;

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

        // 3. 666 Hz Split Butterworth Shelves (<666 Hz Low Shelf + >666 Hz High Shelf)
        //    Always processed to keep SVF states warm (at 0 dB: m0=1, m1=0, m2=0 -> exact unity!)
        y = lowShelf666.processLowShelf (y, lowShelfDb);
        y = highShelf666.processHighShelf (y, highShelfDb);

        // 4. Output Level & Op-Amp Headroom Stage
        float out = y * levelGain;

        const float ceiling = proHeadroomMode ? 3.5f : 1.45f;
        out = ceiling * std::tanh (out / ceiling);

        // 5. Subtle analog output bandwidth smoothing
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

    TptButterworthShelf lowShelf666;
    TptButterworthShelf highShelf666;

    float hpCoeff = 0.999f;
    float hpPrevIn = 0.0f;
    float hpPrevOut = 0.0f;

    float lpAlpha = 0.8f;
    float lpState = 0.0f;
};
