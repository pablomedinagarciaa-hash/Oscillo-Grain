#pragma once
#include "DspUtils.h"

namespace oscillo {

// 5-Band Parametric EQ in Series (HPF, Low Shelf, Mid Bell + Q, High Shelf, LPF)
class ParametricEQ {
public:
    void prepare(double sampleRate) {
        sr = std::max(sampleRate, 8000.0);
        hpfSm.prepare(sr, 20.0f);
        lowFreqSm.prepare(sr, 20.0f);
        lowGainSm.prepare(sr, 20.0f);
        midFreqSm.prepare(sr, 20.0f);
        midGainSm.prepare(sr, 20.0f);
        midQSm.prepare(sr, 20.0f);
        highFreqSm.prepare(sr, 20.0f);
        highGainSm.prepare(sr, 20.0f);
        lpfSm.prepare(sr, 20.0f);
        onSm.prepare(sr, 15.0f);
        reset();
    }

    void reset() {
        for (int i = 0; i < 5; ++i) {
            fltL[i].reset();
            fltR[i].reset();
        }
        hpfSm.reset(20.0f);
        lowFreqSm.reset(110.0f);
        lowGainSm.reset(0.0f);
        midFreqSm.reset(1000.0f);
        midGainSm.reset(0.0f);
        midQSm.reset(1.2f);
        highFreqSm.reset(6500.0f);
        highGainSm.reset(0.0f);
        lpfSm.reset(20000.0f);
        onSm.reset(1.0f);
        updateCounter = 0;
        updateCoeffsImmediate(20.0f, 110.0f, 0.0f, 1000.0f, 0.0f, 1.2f, 6500.0f, 0.0f, 20000.0f);
    }

    void setParams(bool eqOn, float hpfHz, float lowHz, float lowDb,
                   float midHz, float midDb, float midQ,
                   float highHz, float highDb, float lpfHz,
                   float filterModOctaves = 0.0f) noexcept {
        enabled = eqOn;
        onSm.setTarget(eqOn ? 1.0f : 0.0f);
        hpfSm.setTarget(clampf(hpfHz, 20.0f, 500.0f));
        lowFreqSm.setTarget(clampf(lowHz, 50.0f, 350.0f));
        lowGainSm.setTarget(clampf(lowDb, -16.0f, 18.0f));
        midFreqSm.setTarget(clampf(midHz, 250.0f, 5000.0f));
        midGainSm.setTarget(clampf(midDb, -18.0f, 18.0f));
        midQSm.setTarget(clampf(midQ, 0.4f, 8.0f));
        highFreqSm.setTarget(clampf(highHz, 2500.0f, 14000.0f));
        highGainSm.setTarget(clampf(highDb, -16.0f, 18.0f));
        const float modFactor = std::pow(2.0f, clampf(filterModOctaves, -3.0f, 3.0f));
        lpfSm.setTarget(clampf(lpfHz * modFactor, 400.0f, 20000.0f));
    }

    inline void processSample(float& l, float& r) noexcept {
        const float hpf = hpfSm.next();
        const float lF = lowFreqSm.next();
        const float lG = lowGainSm.next();
        const float mF = midFreqSm.next();
        const float mG = midGainSm.next();
        const float mQ = midQSm.next();
        const float hF = highFreqSm.next();
        const float hG = highGainSm.next();
        const float lpf = lpfSm.next();
        const float onG = onSm.next();

        // Update biquad coefficients every 16 samples for CPU efficiency + click-free smoothing
        if ((updateCounter++ & 15) == 0) {
            updateCoeffsImmediate(hpf, lF, lG, mF, mG, mQ, hF, hG, lpf);
        }

        if (onG <= 0.0005f) return;

        float eqL = l, eqR = r;
        for (int i = 0; i < 5; ++i) {
            eqL = fltL[i].process(eqL);
            eqR = fltR[i].process(eqR);
        }

        l = l * (1.0f - onG) + eqL * onG;
        r = r * (1.0f - onG) + eqR * onG;
    }

    // Compute combined magnitude response in dB for the Mini CRT 5-band curve display
    static double computeCurveDb(double freqHz, double sampleRate,
                                 double hpfHz, double lowHz, double lowDb,
                                 double midHz, double midDb, double midQ,
                                 double highHz, double highDb, double lpfHz) noexcept {
        BiquadRBJ b[5];
        b[0].setCoeffs(hpfHz > 22.0 ? BiquadRBJ::Type::HighPass : BiquadRBJ::Type::Bypass, sampleRate, hpfHz, 0.7071);
        b[1].setCoeffs(std::fabs(lowDb) > 0.05 ? BiquadRBJ::Type::LowShelf : BiquadRBJ::Type::Bypass, sampleRate, lowHz, 0.7071, lowDb);
        b[2].setCoeffs(std::fabs(midDb) > 0.05 ? BiquadRBJ::Type::Peak : BiquadRBJ::Type::Bypass, sampleRate, midHz, midQ, midDb);
        b[3].setCoeffs(std::fabs(highDb) > 0.05 ? BiquadRBJ::Type::HighShelf : BiquadRBJ::Type::Bypass, sampleRate, highHz, 0.7071, highDb);
        b[4].setCoeffs(lpfHz < 19500.0 ? BiquadRBJ::Type::LowPass : BiquadRBJ::Type::Bypass, sampleRate, lpfHz, 0.7071);

        double mag = 1.0;
        for (int i = 0; i < 5; ++i) mag *= b[i].magnitudeAtFreq(freqHz, sampleRate);
        return 20.0 * std::log10(std::max(mag, 1.0e-5));
    }

private:
    void updateCoeffsImmediate(float hpf, float lF, float lG,
                               float mF, float mG, float mQ,
                               float hF, float hG, float lpf) noexcept {
        auto setPair = [this](int idx, BiquadRBJ::Type t, double f, double q, double g = 0.0) {
            fltL[idx].setCoeffs(t, sr, f, q, g);
            fltR[idx].b0 = fltL[idx].b0;
            fltR[idx].b1 = fltL[idx].b1;
            fltR[idx].b2 = fltL[idx].b2;
            fltR[idx].a1 = fltL[idx].a1;
            fltR[idx].a2 = fltL[idx].a2;
        };
        setPair(0, hpf > 22.0f ? BiquadRBJ::Type::HighPass : BiquadRBJ::Type::Bypass, hpf, 0.7071);
        setPair(1, std::fabs(lG) > 0.05f ? BiquadRBJ::Type::LowShelf : BiquadRBJ::Type::Bypass, lF, 0.7071, lG);
        setPair(2, std::fabs(mG) > 0.05f ? BiquadRBJ::Type::Peak : BiquadRBJ::Type::Bypass, mF, mQ, mG);
        setPair(3, std::fabs(hG) > 0.05f ? BiquadRBJ::Type::HighShelf : BiquadRBJ::Type::Bypass, hF, 0.7071, hG);
        setPair(4, lpf < 19500.0f ? BiquadRBJ::Type::LowPass : BiquadRBJ::Type::Bypass, lpf, 0.7071);
    }

    double sr = 44100.0;
    bool enabled = true;
    int updateCounter = 0;
    BiquadRBJ fltL[5], fltR[5];
    OnePoleSmoother hpfSm, lowFreqSm, lowGainSm, midFreqSm, midGainSm, midQSm, highFreqSm, highGainSm, lpfSm, onSm;
};

} // namespace oscillo
