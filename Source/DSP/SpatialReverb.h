#pragma once
#include "DspUtils.h"
#include <array>
#include <vector>

namespace oscillo {

// Stereo Modulated 4-Channel Hadamard FDN Reverb + Real Reverse Swell Reverb
class SpatialReverb {
public:
    void prepare(double sampleRate) {
        sr = std::max(sampleRate, 8000.0);
        const double srScale = sr / 44100.0;

        // Pre-delay line (up to 160 ms)
        size_t pdMin = static_cast<size_t>(sr * 0.18);
        size_t p = 1;
        while (p < pdMin) p <<= 1;
        pdSize = p;
        pdMask = pdSize - 1;
        pdBufL.assign(pdSize, 0.0f);
        pdBufR.assign(pdSize, 0.0f);

        // Input diffusers (2 stereo allpasses)
        static constexpr int kApLens[2] = { 142, 379 };
        for (int i = 0; i < 2; ++i) {
            apLen[i] = std::max(16, static_cast<int>(kApLens[i] * srScale));
            apBufL[i].assign(apLen[i], 0.0f);
            apBufR[i].assign(apLen[i], 0.0f);
            apIdx[i] = 0;
        }

        // 4-line modulated FDN prime delay lengths
        static constexpr int kFdnBase[4] = { 1559, 1933, 2287, 2749 };
        for (int i = 0; i < 4; ++i) {
            fdnLen[i] = std::max(64, static_cast<int>(kFdnBase[i] * srScale));
            fdnBuf[i].assign(static_cast<size_t>(fdnLen[i] + 32), 0.0f);
            fdnWrite[i] = 0;
            fdnDamp[i].setCutoff(sr, 7200.0f);
            fdnModPhase[i] = static_cast<double>(i) * 0.25;
        }

        // Reverse reverb dual-overlapping capture buffers (up to 1.2s swell)
        revChunkLen = std::max(2048, static_cast<int>(sr * 0.75));
        for (int b = 0; b < 2; ++b) {
            revBufL[b].assign(static_cast<size_t>(revChunkLen), 0.0f);
            revBufR[b].assign(static_cast<size_t>(revChunkLen), 0.0f);
        }

        mixSm.prepare(sr, 20.0f);
        preDelaySm.prepare(sr, 25.0f);
        revModeSm.prepare(sr, 30.0f);
        dcL.prepare(sr);
        dcR.prepare(sr);
        reset();
    }

    void reset() {
        std::fill(pdBufL.begin(), pdBufL.end(), 0.0f);
        std::fill(pdBufR.begin(), pdBufR.end(), 0.0f);
        pdWrite = 0;
        for (int i = 0; i < 2; ++i) {
            std::fill(apBufL[i].begin(), apBufL[i].end(), 0.0f);
            std::fill(apBufR[i].begin(), apBufR[i].end(), 0.0f);
            apIdx[i] = 0;
        }
        for (int i = 0; i < 4; ++i) {
            std::fill(fdnBuf[i].begin(), fdnBuf[i].end(), 0.0f);
            fdnWrite[i] = 0;
            fdnDamp[i].reset();
        }
        for (int b = 0; b < 2; ++b) {
            std::fill(revBufL[b].begin(), revBufL[b].end(), 0.0f);
            std::fill(revBufR[b].begin(), revBufR[b].end(), 0.0f);
        }
        revPosA = 0;
        revPosB = revChunkLen / 2;
        dcL.reset();
        dcR.reset();
        mixSm.reset(0.0f);
        preDelaySm.reset(0.0f);
        revModeSm.reset(0.0f);
    }

    void setParams(float mixPct, float decaySec, float preDelayMs, bool reverseOn) noexcept {
        mixSm.setTarget(clampf(mixPct * 0.01f, 0.0f, 1.0f));
        decaySeconds = clampf(decaySec, 0.3f, 15.0f);
        preDelaySm.setTarget(clampf(preDelayMs * 0.001f * static_cast<float>(sr), 0.0f, static_cast<float>(pdSize - 4)));
        revModeSm.setTarget(reverseOn ? 1.0f : 0.0f);
    }

    inline void processSample(float& l, float& r) noexcept {
        const float mix = mixSm.next();
        const float pdSamples = preDelaySm.next();
        const float revBlend = revModeSm.next();

        // Pre-delay
        pdBufL[pdWrite] = l;
        pdBufR[pdWrite] = r;
        const size_t pdRead = (pdWrite + pdSize - static_cast<size_t>(pdSamples)) & pdMask;
        float xL = pdBufL[pdRead];
        float xR = pdBufR[pdRead];
        pdWrite = (pdWrite + 1) & pdMask;

        if (mix <= 0.0005f) return;

        // Input diffusion
        for (int i = 0; i < 2; ++i) {
            const float g = 0.55f;
            const float dL = apBufL[i][apIdx[i]];
            const float vL = xL + dL * g;
            apBufL[i][apIdx[i]] = vL;
            xL = dL - vL * g;

            const float dR = apBufR[i][apIdx[i]];
            const float vR = xR + dR * g;
            apBufR[i][apIdx[i]] = vR;
            xR = dR - vR * g;

            if (++apIdx[i] >= apLen[i]) apIdx[i] = 0;
        }

        // 4-channel Hadamard FDN
        float d[4];
        static constexpr double kModRates[4] = { 0.43, 0.61, 0.79, 0.53 };
        for (int i = 0; i < 4; ++i) {
            fdnModPhase[i] += kModRates[i] / sr;
            if (fdnModPhase[i] >= 1.0) fdnModPhase[i] -= 1.0;
            const double mod = std::sin(fdnModPhase[i] * kTwoPi) * 6.0;
            const int totalSize = static_cast<int>(fdnBuf[i].size());
            double rPos = static_cast<double>(fdnWrite[i]) - static_cast<double>(fdnLen[i]) - mod;
            while (rPos < 0.0) rPos += static_cast<double>(totalSize);
            const int i0 = static_cast<int>(rPos) % totalSize;
            const int i1 = (i0 + 1) % totalSize;
            const float frac = static_cast<float>(rPos - std::floor(rPos));
            const float raw = fdnBuf[i][i0] + frac * (fdnBuf[i][i1] - fdnBuf[i][i0]);

            // Decay gain calibrated to RT60
            const double gDecay = std::pow(10.0, -3.0 * (static_cast<double>(fdnLen[i]) / sr) / static_cast<double>(decaySeconds));
            d[i] = fdnDamp[i].processLP(raw) * static_cast<float>(clampd(gDecay, 0.1, 0.992));
        }

        // Orthonormal 4x4 Hadamard matrix * 0.5
        const float h0 = 0.5f * ( d[0] + d[1] + d[2] + d[3]);
        const float h1 = 0.5f * ( d[0] - d[1] + d[2] - d[3]);
        const float h2 = 0.5f * ( d[0] + d[1] - d[2] - d[3]);
        const float h3 = 0.5f * ( d[0] - d[1] - d[2] + d[3]);

        fdnBuf[0][fdnWrite[0]] = sanitizeSample(h0 + xL * 0.55f);
        fdnBuf[1][fdnWrite[1]] = sanitizeSample(h1 + xR * 0.55f);
        fdnBuf[2][fdnWrite[2]] = sanitizeSample(h2 + (xL - xR) * 0.35f);
        fdnBuf[3][fdnWrite[3]] = sanitizeSample(h3 + (xL + xR) * 0.35f);

        for (int i = 0; i < 4; ++i) {
            if (++fdnWrite[i] >= static_cast<int>(fdnBuf[i].size())) fdnWrite[i] = 0;
        }

        float fwdL = dcL.process((d[0] + d[2] - d[3]) * 0.58f);
        float fwdR = dcR.process((d[1] - d[2] + d[3]) * 0.58f);

        // Real Reverse Reverb (dual-windowed reversed wet swell with rising envelope)
        float revL = 0.0f, revR = 0.0f;
        if (revBlend > 0.001f) {
            const int len = revChunkLen;
            // Buffer A
            const float normA = static_cast<float>(revPosA) / static_cast<float>(len);
            const float winA = std::sin(normA * kPiF) * (0.25f + 0.75f * normA); // swelling contour
            const int readIdxA = (len - 1) - revPosA;
            revL += revBufL[0][readIdxA] * winA;
            revR += revBufR[0][readIdxA] * winA;
            revBufL[0][revPosA] = fwdL;
            revBufR[0][revPosA] = fwdR;
            if (++revPosA >= len) revPosA = 0;

            // Buffer B (offset by 50% for seamless continuous reverse swell)
            const float normB = static_cast<float>(revPosB) / static_cast<float>(len);
            const float winB = std::sin(normB * kPiF) * (0.25f + 0.75f * normB);
            const int readIdxB = (len - 1) - revPosB;
            revL += revBufL[1][readIdxB] * winB;
            revR += revBufR[1][readIdxB] * winB;
            revBufL[1][revPosB] = fwdL;
            revBufR[1][revPosB] = fwdR;
            if (++revPosB >= len) revPosB = 0;
        }

        const float wetL = fwdL * (1.0f - revBlend) + revL * revBlend * 1.15f;
        const float wetR = fwdR * (1.0f - revBlend) + revR * revBlend * 1.15f;

        const float dryGain = std::cos(mix * kPiF * 0.5f);
        const float wetGain = std::sin(mix * kPiF * 0.5f);
        l = l * dryGain + wetL * wetGain;
        r = r * dryGain + wetR * wetGain;
    }

private:
    double sr = 44100.0;
    size_t pdSize = 8192, pdMask = 8191, pdWrite = 0;
    std::vector<float> pdBufL, pdBufR;

    std::array<std::vector<float>, 2> apBufL, apBufR;
    std::array<int, 2> apLen{ 142, 379 };
    std::array<int, 2> apIdx{ 0, 0 };

    std::array<std::vector<float>, 4> fdnBuf;
    std::array<int, 4> fdnLen{ 1559, 1933, 2287, 2749 };
    std::array<int, 4> fdnWrite{ 0, 0, 0, 0 };
    std::array<OnePoleFilter, 4> fdnDamp;
    std::array<double, 4> fdnModPhase{ 0.0, 0.25, 0.5, 0.75 };

    int revChunkLen = 32768;
    std::array<std::vector<float>, 2> revBufL, revBufR;
    int revPosA = 0, revPosB = 16384;

    float decaySeconds = 2.8f;
    OnePoleSmoother mixSm, preDelaySm, revModeSm;
    DCBlocker dcL, dcR;
};

} // namespace oscillo
