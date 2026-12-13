#pragma once
#include "DspUtils.h"
#include <vector>

namespace oscillo {

class HalfTimeTapeStop {
public:
    void prepare(double sampleRate) {
        sr = std::max(sampleRate, 8000.0);
        // 8 seconds max buffer at 192kHz is overkill; allocate 6 seconds at current SR
        bufSize = static_cast<size_t>(sr * 6.0);
        if (bufSize < 65536) bufSize = 65536;
        // Round up to power of two for fast bitmasking
        size_t p = 1;
        while (p < bufSize) p <<= 1;
        bufSize = p;
        bufMask = bufSize - 1;

        bufL.assign(bufSize, 0.0f);
        bufR.assign(bufSize, 0.0f);

        tapeBufL.assign(bufSize, 0.0f);
        tapeBufR.assign(bufSize, 0.0f);

        mixSmoother.prepare(sr, 25.0f);
        onSmoother.prepare(sr, 20.0f);
        bandHpL.setCutoff(sr, 20.0f);
        bandHpR.setCutoff(sr, 20.0f);
        reset();
    }

    void reset() {
        std::fill(bufL.begin(), bufL.end(), 0.0f);
        std::fill(bufR.begin(), bufR.end(), 0.0f);
        std::fill(tapeBufL.begin(), tapeBufL.end(), 0.0f);
        std::fill(tapeBufR.begin(), tapeBufR.end(), 0.0f);
        writePos = 0;
        readPos = 0.0;
        oldReadPos = 0.0;
        loopCounter = 0.0;
        xfadeSamples = 0;
        xfadePos = 0;
        tapeWritePos = 0;
        tapeReadPos = 0.0;
        tapeSpeed = 1.0;
        tapeActive = false;
        bandHpL.reset();
        bandHpR.reset();
        mixSmoother.reset(0.0f);
        onSmoother.reset(0.0f);
    }

    // loopIdx: 0=1/2, 1=1/4, 2=1/8, 3=1/16
    // speedIdx: 0=1.5x (2/3 speed, -5st), 1=2x (1/2 speed, -12st), 2=4x (1/4 speed, -24st)
    // tapeTimeIdx: 0=1/4, 1=1/2, 2=1B
    void setParams(bool on, int loopIdx, int speedIdx, float smoothPct,
                   float bandHz, float mixPct, bool tapeStopOn, int tapeTimeIdx, double bpm) noexcept {
        enabled = on;
        onSmoother.setTarget(on ? 1.0f : 0.0f);
        mixSmoother.setTarget(clampf(mixPct * 0.01f, 0.0f, 1.0f));
        smoothAmount = clampf(smoothPct * 0.01f, 0.0f, 1.0f);
        currentBpm = clampd(bpm, 40.0, 240.0);

        const double beatsPerSec = currentBpm / 60.0;
        const double samplesPerBar = (4.0 / beatsPerSec) * sr;
        static constexpr double kLoopDivs[4] = { 0.5, 0.25, 0.125, 0.0625 };
        loopLengthSamples = std::max(256.0, samplesPerBar * kLoopDivs[clampf(static_cast<float>(loopIdx), 0.0f, 3.0f) > 2.5f ? 3 : std::max(0, loopIdx)]);

        static constexpr double kSpeeds[3] = { 2.0 / 3.0, 0.5, 0.25 };
        const int si = std::max(0, std::min(2, speedIdx));
        playbackRate = kSpeeds[si];

        bandCutoffHz = clampf(bandHz, 20.0f, 4000.0f);
        if (bandCutoffHz > 25.0f) {
            bandHpL.setCutoff(sr, bandCutoffHz);
            bandHpR.setCutoff(sr, bandCutoffHz);
        }

        // Tape stop target
        tapeStopEngaged = tapeStopOn;
        static constexpr double kTapeBars[3] = { 0.25, 0.5, 1.0 };
        const int ti = std::max(0, std::min(2, tapeTimeIdx));
        tapeStopDurationSamples = std::max(512.0, samplesPerBar * kTapeBars[ti]);
    }

    inline float getTapeSpeedVisual() const noexcept { return static_cast<float>(tapeSpeed); }

    inline void processSample(float& inL, float& inR) noexcept {
        // 1. Half-Time Buffer Write
        bufL[writePos] = inL;
        bufR[writePos] = inR;

        const float htOnGain = onSmoother.next();
        const float htMix = mixSmoother.next();

        if (htOnGain > 1.0e-5f || enabled) {
            loopCounter += 1.0;
            if (loopCounter >= loopLengthSamples) {
                loopCounter -= loopLengthSamples;
                oldReadPos = readPos;
                // Jump read pointer near current write head (with slight safety offset for Hermite)
                readPos = static_cast<double>((writePos + bufSize - 4) & bufMask);
                const double maxXfade = std::min(loopLengthSamples * 0.45, sr * 0.15);
                const double minXfade = sr * 0.004; // 4 ms anti-click minimum
                xfadeSamples = static_cast<int>(minXfade + smoothAmount * (maxXfade - minXfade));
                xfadePos = 0;
            }

            float htL = readHermite(bufL, readPos);
            float htR = readHermite(bufR, readPos);

            if (xfadePos < xfadeSamples && xfadeSamples > 0) {
                const float oldL = readHermite(bufL, oldReadPos);
                const float oldR = readHermite(bufR, oldReadPos);
                const float t = static_cast<float>(xfadePos) / static_cast<float>(xfadeSamples);
                const float gNew = std::sin(t * kPiF * 0.5f);
                const float gOld = std::cos(t * kPiF * 0.5f);
                htL = htL * gNew + oldL * gOld;
                htR = htR * gNew + oldR * gOld;
                oldReadPos += playbackRate;
                if (oldReadPos >= static_cast<double>(bufSize)) oldReadPos -= static_cast<double>(bufSize);
                ++xfadePos;
            }

            readPos += playbackRate;
            if (readPos >= static_cast<double>(bufSize)) readPos -= static_cast<double>(bufSize);

            // Band filter: keep sub-bass clean when Band > 25 Hz
            if (bandCutoffHz > 25.0f) {
                const float lpL = inL - bandHpL.processHP(inL);
                const float lpR = inR - bandHpR.processHP(inR);
                const float hpHtL = bandHpL.processHP(htL);
                const float hpHtR = bandHpR.processHP(htR);
                htL = lpL + hpHtL;
                htR = lpR + hpHtR;
            }

            const float effMix = htOnGain * htMix;
            inL = inL * (1.0f - effMix) + htL * effMix;
            inR = inR * (1.0f - effMix) + htR * effMix;
        } else {
            readPos = static_cast<double>((writePos + bufSize - 4) & bufMask);
            loopCounter = 0.0;
        }

        writePos = (writePos + 1) & bufMask;

        // 2. Tape Stop (analogue brake & spin-up)
        tapeBufL[tapeWritePos] = inL;
        tapeBufR[tapeWritePos] = inR;

        if (tapeStopEngaged) {
            if (!tapeActive) {
                tapeActive = true;
                tapeReadPos = static_cast<double>((tapeWritePos + bufSize - 4) & bufMask);
            }
            const double dec = 1.0 / tapeStopDurationSamples;
            tapeSpeed = std::max(0.0, tapeSpeed - dec);
        } else if (tapeActive) {
            const double inc = 1.0 / (tapeStopDurationSamples * 0.45);
            tapeSpeed = std::min(1.0, tapeSpeed + inc);
            if (tapeSpeed >= 0.9999) {
                tapeSpeed = 1.0;
                tapeActive = false;
            }
        }

        if (tapeActive) {
            const float outL = readHermite(tapeBufL, tapeReadPos);
            const float outR = readHermite(tapeBufR, tapeReadPos);
            // Smooth fade to silence as tape stops completely
            const float amp = clampf(static_cast<float>(tapeSpeed * 8.0), 0.0f, 1.0f);
            inL = outL * amp;
            inR = outR * amp;
            tapeReadPos += tapeSpeed;
            if (tapeReadPos >= static_cast<double>(bufSize)) tapeReadPos -= static_cast<double>(bufSize);
        }

        tapeWritePos = (tapeWritePos + 1) & bufMask;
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
    size_t bufSize = 262144;
    size_t bufMask = 262143;
    std::vector<float> bufL, bufR;
    std::vector<float> tapeBufL, tapeBufR;

    size_t writePos = 0;
    double readPos = 0.0;
    double oldReadPos = 0.0;
    double loopCounter = 0.0;
    double loopLengthSamples = 44100.0;
    double playbackRate = 0.5;
    double currentBpm = 120.0;
    float smoothAmount = 0.2f;
    float bandCutoffHz = 20.0f;
    bool enabled = false;

    int xfadeSamples = 0;
    int xfadePos = 0;

    size_t tapeWritePos = 0;
    double tapeReadPos = 0.0;
    double tapeSpeed = 1.0;
    double tapeStopDurationSamples = 22050.0;
    bool tapeStopEngaged = false;
    bool tapeActive = false;

    OnePoleSmoother onSmoother;
    OnePoleSmoother mixSmoother;
    OnePoleFilter bandHpL, bandHpR;
};

} // namespace oscillo
