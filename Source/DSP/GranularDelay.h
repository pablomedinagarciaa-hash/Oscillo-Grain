#pragma once
#include "DspUtils.h"
#include <array>
#include <vector>

namespace oscillo {

class GranularDelay {
public:
    static constexpr int kMaxGrains = 48;

    struct Grain {
        bool active = false;
        double readPos = 0.0;
        double rate = 1.0;
        double age = 0.0;
        double length = 4410.0;
        bool reversed = false;
        float panL = 0.707f;
        float panR = 0.707f;
        float gain = 1.0f;
        int windowType = 0; // 0=Hann, 1=Tukey, 2=SlowAttack
    };

    void prepare(double sampleRate) {
        sr = std::max(sampleRate, 8000.0);
        // 4 seconds stereo granular ring buffer
        size_t minLen = static_cast<size_t>(sr * 4.5);
        size_t p = 1;
        while (p < minLen) p <<= 1;
        bufSize = p;
        bufMask = bufSize - 1;

        bufL.assign(bufSize, 0.0f);
        bufR.assign(bufSize, 0.0f);

        delaySm.prepare(sr, 35.0f);
        fbSm.prepare(sr, 15.0f);
        freezeSm.prepare(sr, 25.0f);
        chopSm.prepare(sr, 4.0f);

        fbDampL.setCutoff(sr, 12000.0f);
        fbDampR.setCutoff(sr, 12000.0f);
        voiceBpL.setCoeffs(BiquadRBJ::Type::BandPass, sr, 1800.0, 0.65);
        voiceBpR.setCoeffs(BiquadRBJ::Type::BandPass, sr, 1800.0, 0.65);
        dcL.prepare(sr);
        dcR.prepare(sr);
        rng.seed(0x9E3779B9u);
        reset();
    }

    void reset() {
        std::fill(bufL.begin(), bufL.end(), 0.0f);
        std::fill(bufR.begin(), bufR.end(), 0.0f);
        for (auto& g : grains) g.active = false;
        writePos = 0;
        spawnAccum = 0.0;
        chopPhase = 0.0;
        pingPongFlip = false;
        fbSampleL = fbSampleR = 0.0f;
        voiceEnv = 0.0f;
        activeGrainCount = 0;
        dcL.reset();
        dcR.reset();
        fbDampL.reset();
        fbDampR.reset();
        voiceBpL.reset();
        voiceBpR.reset();
        delaySm.reset(static_cast<float>(sr * 0.25));
        fbSm.reset(0.3f);
        freezeSm.reset(0.0f);
        chopSm.reset(1.0f);
    }

    // delayType: 0=MELODIAS, 1=VOCES, 2=TEXTURAS, 3=RITMICO, 4=AMBIENTE
    // syncDiv:   0=1/16, 1=1/8, 2=1/4, 3=1/8D
    // chordIdx:  0=SINGLE, 1=OCTAVES, 2=FIFTHS, 3=MIN7, 4=MAJ7, 5=SUS2
    void setParams(int delayTypeIdx, int syncDivIdx, float reversePct, float grainSizeMs,
                   float densityPct, float sprayPct, float feedbackPct, bool chopOn,
                   bool freezeOn, float pitchSt, int chordIdx, float modPitchPct,
                   bool vintageModOn, float vintageWow, double bpm,
                   float modPitchOffsetSt, float modGrainOffsetMs) noexcept {
        algoType = std::max(0, std::min(4, delayTypeIdx));
        const double safeBpm = clampd(bpm, 40.0, 240.0);
        const double beatSec = 60.0 / safeBpm;
        static constexpr double kDivBeats[4] = { 0.25, 0.5, 1.0, 0.75 };
        const int di = std::max(0, std::min(3, syncDivIdx));
        const double targetDelaySamples = clampd(beatSec * kDivBeats[di] * sr, 64.0, static_cast<double>(bufSize) * 0.75);
        delaySm.setTarget(static_cast<float>(targetDelaySamples));

        chopPeriodSamples = std::max(256.0, beatSec * kDivBeats[di] * sr);
        reverseProb = clampf(reversePct * 0.01f, 0.0f, 1.0f);
        grainMs = clampf(grainSizeMs + modGrainOffsetMs, 10.0f, 500.0f);
        density = clampf(densityPct * 0.01f, 0.0f, 1.0f);
        spray = clampf(sprayPct * 0.01f, 0.0f, 1.0f);
        fbSm.setTarget(clampf(feedbackPct * 0.01f, 0.0f, 1.20f));
        chopEnabled = chopOn;
        frozen = freezeOn;
        freezeSm.setTarget(freezeOn ? 1.0f : 0.0f);
        basePitchSt = clampf(pitchSt + modPitchOffsetSt, -36.0f, 36.0f);
        chordMode = std::max(0, std::min(5, chordIdx));
        modPitchAmt = clampf(modPitchPct * 0.01f, 0.0f, 1.0f);
        vintageOn = vintageModOn;
        wowShift = vintageWow;
    }

    inline int getActiveGrainCount() const noexcept { return activeGrainCount; }

    inline void processSample(float inL, float inR, float& outL, float& outR) noexcept {
        const float delaySamples = delaySm.next();
        const float fb = fbSm.next();
        const float freezeMix = freezeSm.next();

        // Voice mode subtle internal ducking detector
        const float inLevel = 0.5f * (std::fabs(inL) + std::fabs(inR));
        voiceEnv += (inLevel > voiceEnv ? 0.01f : 0.0005f) * (inLevel - voiceEnv);

        // Feedback path protection: tape high-frequency damping (>12kHz), soft-clipper & DC-blocker
        float feedL = fbDampL.processLP(fbSampleL);
        float feedR = fbDampR.processLP(fbSampleR);
        if (algoType == 4) { // AMBIENTE: cross-feedback L/R
            const float cL = 0.7f * feedL + 0.3f * feedR;
            const float cR = 0.7f * feedR + 0.3f * feedL;
            feedL = cL;
            feedR = cR;
        }
        feedL = dcL.process(softClipTanh(feedL * fb));
        feedR = dcR.process(softClipTanh(feedR * fb));

        // Write into ring buffer unless frozen (crossfaded freeze capture)
        if (freezeMix < 0.999f) {
            const float writeGain = 1.0f - freezeMix;
            bufL[writePos] = sanitizeSample(inL * writeGain + feedL * (0.95f * writeGain + 0.05f));
            bufR[writePos] = sanitizeSample(inR * writeGain + feedR * (0.95f * writeGain + 0.05f));
            writePos = (writePos + 1) & bufMask;
        }

        // Base tap delay (gives crisp synced echo foundation especially at low density)
        const double wowDelay = vintageOn ? (wowShift * 0.004 * sr) : 0.0;
        const double baseRead = static_cast<double>(writePos) - static_cast<double>(delaySamples) - wowDelay;
        float tapL = readHermite(bufL, baseRead);
        float tapR = readHermite(bufR, baseRead - (vintageOn ? 11.0 : 0.0)); // slight analog L/R offset

        // Spawn granular voices
        const double grainLenSamples = std::max(64.0, (grainMs * 0.001) * sr);
        // Density maps from 2 grains/sec up to ~36 grains/sec proportional to grain size
        const double overlap = 0.8 + density * 14.0;
        const double spawnInterval = std::max(96.0, grainLenSamples / overlap);

        spawnAccum += 1.0;
        if (spawnAccum >= spawnInterval) {
            spawnAccum -= spawnInterval;
            spawnGrain(delaySamples, grainLenSamples);
        }

        // Accumulate active grains
        float gSumL = 0.0f;
        float gSumR = 0.0f;
        int count = 0;

        for (auto& g : grains) {
            if (!g.active) continue;
            const double norm = g.age / g.length;
            if (norm >= 1.0) {
                g.active = false;
                continue;
            }
            ++count;

            float win = 0.0f;
            if (g.windowType == 1) { // Tukey (RITMICO)
                const float a = 0.25f;
                const float nf = static_cast<float>(norm);
                if (nf < a * 0.5f) win = 0.5f * (1.0f - std::cos(kTwoPiF * nf / a));
                else if (nf > 1.0f - a * 0.5f) win = 0.5f * (1.0f - std::cos(kTwoPiF * (1.0f - nf) / a));
                else win = 1.0f;
            } else if (g.windowType == 2) { // Slow attack (AMBIENTE)
                const float nf = static_cast<float>(norm);
                win = std::pow(std::sin(nf * kPiF), 1.6f);
            } else { // Hann
                win = 0.5f * (1.0f - std::cos(kTwoPiF * static_cast<float>(norm)));
            }

            const float sL = readHermite(bufL, g.readPos);
            const float sR = readHermite(bufR, g.readPos);
            const float mono = 0.5f * (sL + sR);
            const float stereoBlend = 0.65f;
            const float chL = (sL * stereoBlend + mono * (1.0f - stereoBlend)) * g.panL * win * g.gain;
            const float chR = (sR * stereoBlend + mono * (1.0f - stereoBlend)) * g.panR * win * g.gain;

            gSumL += chL;
            gSumR += chR;

            g.readPos += g.reversed ? -g.rate : g.rate;
            if (g.readPos < 0.0) g.readPos += static_cast<double>(bufSize);
            if (g.readPos >= static_cast<double>(bufSize)) g.readPos -= static_cast<double>(bufSize);
            g.age += 1.0;
        }

        activeGrainCount = count;

        // Auto gain compensation for grain density
        const float normFactor = 1.0f / std::sqrt(1.0f + std::max(0, count - 1) * 0.45f);
        gSumL *= normFactor;
        gSumR *= normFactor;

        // Blend base synced delay tap with granular cloud according to algorithm & density
        float granularWeight = clampf(0.25f + density * 0.75f + reverseProb * 0.35f + (std::fabs(basePitchSt) > 0.1f ? 0.4f : 0.0f) + (chordMode > 0 ? 0.45f : 0.0f) + freezeMix, 0.0f, 1.0f);
        if (algoType == 2 || algoType == 4) granularWeight = std::max(granularWeight, 0.85f);

        float wetL = tapL * (1.0f - granularWeight) + gSumL * granularWeight;
        float wetR = tapR * (1.0f - granularWeight) + gSumR * granularWeight;

        // Algorithm-specific tone shaping
        if (algoType == 1) { // VOCES: soft bandpass + subtle internal vocal ducking
            const float bpL = voiceBpL.process(wetL);
            const float bpR = voiceBpR.process(wetR);
            wetL = wetL * 0.65f + bpL * 0.35f;
            wetR = wetR * 0.65f + bpR * 0.35f;
            const float vDuck = 1.0f / (1.0f + voiceEnv * 2.5f);
            wetL *= vDuck;
            wetR *= vDuck;
        } else if (algoType == 2) { // TEXTURAS: gentle stereo cross-diffusion
            const float dL = 0.82f * wetL + 0.18f * wetR;
            const float dR = 0.82f * wetR + 0.18f * wetL;
            wetL = dL;
            wetR = dR;
        }

        // Store feedback before Chop gate so echoes keep flowing cleanly
        fbSampleL = sanitizeSample(wetL);
        fbSampleR = sanitizeSample(wetR);

        // CHOP rhythmic wet gate (click-free smoothed square)
        if (chopEnabled) {
            chopPhase += 1.0 / chopPeriodSamples;
            if (chopPhase >= 1.0) chopPhase -= 1.0;
            const float gateTarget = (chopPhase < 0.5) ? 1.0f : 0.0f;
            chopSm.setTarget(gateTarget);
            const float g = chopSm.next();
            wetL *= g;
            wetR *= g;
        } else {
            chopSm.setTarget(1.0f);
            const float g = chopSm.next();
            wetL *= g;
            wetR *= g;
        }

        outL = sanitizeSample(wetL);
        outR = sanitizeSample(wetR);
    }

private:
    void spawnGrain(float delaySamples, double grainLenSamples) noexcept {
        Grain* slot = nullptr;
        for (auto& g : grains) {
            if (!g.active) {
                slot = &g;
                break;
            }
        }
        if (!slot) return;

        // Musical chord intervals
        float chordSt = 0.0f;
        switch (chordMode) {
            case 1: { static constexpr float iv[3] = { 0.0f, 12.0f, -12.0f }; chordSt = iv[rng.nextU32() % 3u]; break; }
            case 2: { static constexpr float iv[3] = { 0.0f, 7.0f, 12.0f }; chordSt = iv[rng.nextU32() % 3u]; break; }
            case 3: { static constexpr float iv[4] = { 0.0f, 3.0f, 7.0f, 10.0f }; chordSt = iv[rng.nextU32() % 4u]; break; }
            case 4: { static constexpr float iv[4] = { 0.0f, 4.0f, 7.0f, 11.0f }; chordSt = iv[rng.nextU32() % 4u]; break; }
            case 5: { static constexpr float iv[4] = { 0.0f, 2.0f, 7.0f, 12.0f }; chordSt = iv[rng.nextU32() % 4u]; break; }
            default: chordSt = 0.0f; break;
        }

        const float detuneSt = rng.nextFloatBipolar() * modPitchAmt * 0.85f + (vintageOn ? wowShift * 0.25f : 0.0f);
        const float totalSt = basePitchSt + chordSt + detuneSt;
        const double rate = std::pow(2.0, static_cast<double>(totalSt) / 12.0);

        const bool isRev = (rng.nextFloat01() < reverseProb);
        const double maxSpraySamples = static_cast<double>(bufSize) * 0.35;
        const double sprayOffset = static_cast<double>(rng.nextFloat01() * spray) * std::min(maxSpraySamples, static_cast<double>(delaySamples) * 1.5 + sr * 0.45);

        double startPos = static_cast<double>(writePos) - static_cast<double>(delaySamples) - sprayOffset;
        if (frozen) {
            // Read within the frozen capture window (~0.8s behind freeze writePos)
            const double freezeWindow = std::min(static_cast<double>(bufSize) * 0.25, sr * 0.85);
            startPos = static_cast<double>(writePos) - (0.05 + rng.nextFloat01() * (0.35 + 0.60 * spray)) * freezeWindow;
        } else if (rate > 1.0 && !isRev) {
            // Ensure fast-forward grains don't overtake write head
            const double lead = grainLenSamples * (rate - 1.0) + 16.0;
            startPos -= lead;
        }
        while (startPos < 0.0) startPos += static_cast<double>(bufSize);

        float pan = 0.5f;
        if (algoType == 3) { // RITMICO ping-pong
            pingPongFlip = !pingPongFlip;
            pan = pingPongFlip ? 0.15f : 0.85f;
        } else {
            const float spread = (algoType == 4 ? 0.48f : 0.22f) + spray * 0.45f;
            pan = clampf(0.5f + rng.nextFloatBipolar() * spread, 0.05f, 0.95f);
        }

        slot->active = true;
        slot->readPos = startPos;
        slot->rate = clampd(rate, 0.125, 4.0);
        slot->age = 0.0;
        slot->length = grainLenSamples;
        slot->reversed = isRev;
        slot->panL = std::cos(pan * kPiF * 0.5f);
        slot->panR = std::sin(pan * kPiF * 0.5f);
        slot->gain = (chordMode > 0 && chordSt != 0.0f) ? 0.85f : 1.0f;
        slot->windowType = (algoType == 3) ? 1 : ((algoType == 4) ? 2 : 0);
    }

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
    std::array<Grain, kMaxGrains> grains{};

    size_t writePos = 0;
    double spawnAccum = 0.0;
    double chopPhase = 0.0;
    double chopPeriodSamples = 22050.0;
    bool pingPongFlip = false;

    int algoType = 0;
    float reverseProb = 0.0f;
    float grainMs = 120.0f;
    float density = 0.45f;
    float spray = 0.0f;
    bool chopEnabled = false;
    bool frozen = false;
    float basePitchSt = 0.0f;
    int chordMode = 0;
    float modPitchAmt = 0.0f;
    bool vintageOn = false;
    float wowShift = 0.0f;

    float fbSampleL = 0.0f, fbSampleR = 0.0f;
    float voiceEnv = 0.0f;
    int activeGrainCount = 0;

    OnePoleSmoother delaySm, fbSm, freezeSm, chopSm;
    OnePoleFilter fbDampL, fbDampR;
    BiquadRBJ voiceBpL, voiceBpR;
    DCBlocker dcL, dcR;
    FastRng rng;
};

} // namespace oscillo
