#pragma once
#include "DspUtils.h"
#include <vector>

namespace oscillo {

// Stereo BBD / Roland Juno style Analog Chorus
class AnalogChorus {
public:
    void prepare(double sampleRate) {
        sr = std::max(sampleRate, 8000.0);
        size_t minLen = static_cast<size_t>(sr * 0.06); // 60 ms max BBD line
        size_t p = 1;
        while (p < minLen) p <<= 1;
        bufSize = p;
        bufMask = bufSize - 1;
        bufL.assign(bufSize, 0.0f);
        bufR.assign(bufSize, 0.0f);

        mixSm.prepare(sr, 15.0f);
        depthSm.prepare(sr, 20.0f);
        bbdLpL.setCutoff(sr, 9500.0f);
        bbdLpR.setCutoff(sr, 9500.0f);
        reset();
    }

    void reset() {
        std::fill(bufL.begin(), bufL.end(), 0.0f);
        std::fill(bufR.begin(), bufR.end(), 0.0f);
        writePos = 0;
        phase = 0.0;
        mixSm.reset(0.0f);
        depthSm.reset(0.0f);
        bbdLpL.reset();
        bbdLpR.reset();
    }

    void setParams(float rateHz, float depthPct, float mixPct) noexcept {
        rate = clampd(rateHz, 0.05, 5.0);
        depthSm.setTarget(clampf(depthPct * 0.01f, 0.0f, 1.0f));
        mixSm.setTarget(clampf(mixPct * 0.01f, 0.0f, 1.0f));
    }

    inline void processSample(float& l, float& r) noexcept {
        const float mix = mixSm.next();
        const float depth = depthSm.next();

        bufL[writePos] = l;
        bufR[writePos] = r;

        phase += rate / sr;
        if (phase >= 1.0) phase -= 1.0;

        // True Bypass at 0%
        if (mix <= 0.0005f) {
            writePos = (writePos + 1) & bufMask;
            return;
        }

        // Smooth triangle-sine hybrid LFO (quadrature L/R like Juno-60 BBD)
        const double lfoL = std::sin(phase * kTwoPi);
        const double lfoR = std::cos(phase * kTwoPi);

        const double baseDelay = sr * 0.0075; // 7.5 ms center
        const double modSpan = sr * 0.0055 * static_cast<double>(depth);

        const float wetL = bbdLpL.processLP(readHermite(bufL, static_cast<double>(writePos) - (baseDelay + lfoL * modSpan)));
        const float wetR = bbdLpR.processLP(readHermite(bufR, static_cast<double>(writePos) - (baseDelay + lfoR * modSpan)));

        l = l * (1.0f - mix * 0.5f) + wetL * (mix * 0.65f);
        r = r * (1.0f - mix * 0.5f) + wetR * (mix * 0.65f);

        writePos = (writePos + 1) & bufMask;
    }

private:
    inline float readHermite(const std::vector<float>& buf, double pos) const noexcept {
        while (pos < 0.0) pos += static_cast<double>(bufSize);
        const size_t i0 = static_cast<size_t>(pos) & bufMask;
        const size_t im1 = (i0 + bufSize - 1) & bufMask;
        const size_t i1 = (i0 + 1) & bufMask;
        const size_t i2 = (i0 + 2) & bufMask;
        const float frac = static_cast<float>(pos - std::floor(pos));
        return hermiteInterp(buf[im1], buf[i0], buf[i1], buf[i2], frac);
    }

    double sr = 44100.0;
    size_t bufSize = 4096;
    size_t bufMask = 4095;
    std::vector<float> bufL, bufR;
    size_t writePos = 0;
    double phase = 0.0;
    double rate = 0.6;
    OnePoleSmoother mixSm, depthSm;
    OnePoleFilter bbdLpL, bbdLpR;
};

} // namespace oscillo
