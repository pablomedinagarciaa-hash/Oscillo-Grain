#pragma once
#include "DspUtils.h"
#include "HalfTimeTapeStop.h"
#include "GranularDelay.h"
#include "ColorTexture.h"
#include "AnalogChorus.h"
#include "SpatialReverb.h"
#include "ParametricEQ.h"
#include "AnalogCompressor.h"
#include "../Presets/PresetData.h"
#include <atomic>

namespace oscillo {

struct TelemetrySnapshot {
    std::atomic<float> inputDb{ -60.0f };
    std::atomic<float> outputDb{ -60.0f };
    std::atomic<float> vuGrDb{ 0.0f };
    std::atomic<float> vuOutDb{ -20.0f };
    std::atomic<float> warmthGlow{ 0.0f };
    std::atomic<float> crackleEnergy{ 0.0f };
    std::atomic<float> modSignal{ 0.0f };
    std::atomic<float> tapeSpeed{ 1.0f };
    std::atomic<int> activeGrains{ 0 };
    std::atomic<float> audioEnergy{ 0.0f };
};

class OscilloGrainEngine {
public:
    static constexpr size_t kScopeCapacity = 4096;

    void prepare(double sampleRate) {
        sr = std::max(sampleRate, 8000.0);
        halfTime.prepare(sr);
        granular.prepare(sr);
        color.prepare(sr);
        chorus.prepare(sr);
        reverb.prepare(sr);
        eq.prepare(sr);
        comp.prepare(sr);

        powerSm.prepare(sr, 25.0f);
        dryWetSm.prepare(sr, 20.0f);
        outputSm.prepare(sr, 20.0f);
        widthSm.prepare(sr, 20.0f);
        sideOnlySm.prepare(sr, 20.0f);
        duckAmtSm.prepare(sr, 20.0f);
        xyXSm.prepare(sr, 25.0f);
        xyYSm.prepare(sr, 25.0f);

        bassMonoLpL.setCutoff(sr, 100.0f);
        bassMonoLpR.setCutoff(sr, 100.0f);
        vintageSilkLpL.setCutoff(sr, 14500.0f);
        vintageSilkLpR.setCutoff(sr, 14500.0f);

        envAtk = static_cast<float>(1.0 - std::exp(-1.0 / (sr * 0.008)));
        envRel = static_cast<float>(1.0 - std::exp(-1.0 / (sr * 0.140)));
        duckAtk = static_cast<float>(1.0 - std::exp(-1.0 / (sr * 0.006)));
        duckRel = static_cast<float>(1.0 - std::exp(-1.0 / (sr * 0.180)));
        limRel = static_cast<float>(1.0 - std::exp(-1.0 / (sr * 0.060)));

        reset();
    }

    void reset() {
        halfTime.reset();
        granular.reset();
        color.reset();
        chorus.reset();
        reverb.reset();
        eq.reset();
        comp.reset();
        scope.clear();
        bassMonoLpL.reset(); bassMonoLpR.reset();
        vintageSilkLpL.reset(); vintageSilkLpR.reset();
        lfoPhase = 0.0;
        wowPhaseA = 0.0;
        wowPhaseB = 0.37;
        envFollower = 0.0f;
        duckEnv = 0.0f;
        limGain = 1.0f;
        inMeterEnv = outMeterEnv = 0.0f;
        powerSm.reset(1.0f);
        dryWetSm.reset(0.5f);
        outputSm.reset(1.0f);
        widthSm.reset(1.0f);
        sideOnlySm.reset(0.0f);
        duckAmtSm.reset(0.0f);
        xyXSm.reset(0.5f);
        xyYSm.reset(0.5f);
    }

    // Call once per block before processing audio samples
    void updateParameters(const PluginParams& p, double bpm) noexcept {
        params = p;
        hostBpm = clampd(bpm, 40.0, 240.0);

        powerSm.setTarget(p.power ? 1.0f : 0.0f);
        dryWetSm.setTarget(clampf(p.dryWet * 0.01f, 0.0f, 1.0f));
        outputSm.setTarget(dbToGain(clampf(p.outputDb, -60.0f, 10.0f)));
        widthSm.setTarget(clampf(p.width * 0.01f, 0.0f, 1.5f));
        sideOnlySm.setTarget(p.sideOnly ? 1.0f : 0.0f);
        duckAmtSm.setTarget(clampf(p.ducking * 0.01f, 0.0f, 1.0f));
        xyXSm.setTarget(p.xyPadOn ? clampf(p.xyX, 0.0f, 1.0f) : 0.5f);
        xyYSm.setTarget(p.xyPadOn ? clampf(p.xyY, 0.0f, 1.0f) : 0.5f);

        halfTime.setParams(p.htOn, p.htLoop, p.htSpeed, p.htSmooth,
                           p.htBand, p.htMix, p.tapeStop, p.tapeStopTime, hostBpm);
        chorus.setParams(p.chorusRate, p.chorusDepth, p.chorusMix);
        comp.setParams(p.compMode, p.compPeak, p.compMakeup, p.compMix, p.compScHpf);
    }

    void processBlock(float* chL, float* chR, int numSamples) noexcept {
        float peakIn = 0.0f;
        float peakOut = 0.0f;

        for (int i = 0; i < numSamples; ++i) {
            const float inL = sanitizeSample(chL[i]);
            const float inR = sanitizeSample(chR[i]);
            const float rawDryL = inL;
            const float rawDryR = inR;

            peakIn = std::max(peakIn, std::max(std::fabs(inL), std::fabs(inR)));

            const float pwr = powerSm.next();
            const float dryWet = dryWetSm.next();
            const float outGain = outputSm.next();
            const float width = widthSm.next();
            const float sideOnly = sideOnlySm.next();
            const float duckAmt = duckAmtSm.next();
            const float xyX = xyXSm.next();
            const float xyY = xyYSm.next();

            // True Bypass when POWER OFF (after crossfade completes)
            if (pwr <= 0.0005f) {
                chL[i] = rawDryL;
                chR[i] = rawDryR;
                peakOut = std::max(peakOut, std::max(std::fabs(rawDryL), std::fabs(rawDryR)));
                scope.push(0.5f * (rawDryL + rawDryR), 0.5f * (rawDryL + rawDryR));
                continue;
            }

            // Global Modulators: LFO / Envelope Follower & Vintage Mod Wow/Flutter
            const float inMag = 0.5f * (std::fabs(inL) + std::fabs(inR));
            envFollower += ((inMag > envFollower) ? envAtk : envRel) * (inMag - envFollower);
            duckEnv += ((inMag > duckEnv) ? duckAtk : duckRel) * (inMag - duckEnv);

            lfoPhase += static_cast<double>(clampf(params.lfoRate, 0.05f, 15.0f)) / sr;
            if (lfoPhase >= 1.0) lfoPhase -= 1.0;
            const float lfoVal = std::sin(static_cast<float>(lfoPhase * kTwoPi));
            const float envVal = clampf(envFollower * 3.8f, 0.0f, 1.0f) * 2.0f - 1.0f;
            const float modSrc = (params.modSource == 1) ? envVal : lfoVal;
            const float modAmt = modSrc * (params.lfoDepth * 0.01f);

            // Vintage Mod analog drift (wow 0.45Hz + flutter 5.3Hz)
            wowPhaseA += 0.45 / sr; if (wowPhaseA >= 1.0) wowPhaseA -= 1.0;
            wowPhaseB += 5.30 / sr; if (wowPhaseB >= 1.0) wowPhaseB -= 1.0;
            const float vintageWow = params.vintageMod
                ? static_cast<float>(0.72 * std::sin(wowPhaseA * kTwoPi) + 0.28 * std::sin(wowPhaseB * kTwoPi))
                : 0.0f;

            // XY Pad musical offset (centered at 0.5, 0.5 -> 0 offset)
            const float dx = (xyX - 0.5f) * 2.0f; // -1..+1
            const float dy = (xyY - 0.5f) * 2.0f; // -1..+1

            const float effSpray = clampf(params.spray + dx * 45.0f, 0.0f, 100.0f);
            const float effColor = clampf(params.colorTimbre + dx * 35.0f, 0.0f, 100.0f);
            const float effReverse = clampf(params.reverse + std::max(0.0f, dx) * 40.0f, 0.0f, 100.0f);
            const float effDensity = clampf(params.density + dy * 40.0f, 0.0f, 100.0f);
            const float effRevMix = clampf(params.reverbMix + dy * 35.0f, 0.0f, 100.0f);
            const float effFb = clampf(params.feedback + dy * 28.0f, 0.0f, 112.0f); // anti-clip ceiling

            // Mod destination routing
            const float modPitchSt = (params.modDest == 0) ? (modAmt * 3.0f) : 0.0f;
            const float modGrainMs = (params.modDest == 1) ? (modAmt * 85.0f) : 0.0f;
            const float modFilterOct = (params.modDest == 2) ? (modAmt * 2.0f) : 0.0f;

            // Update dynamic block-rate/per-sample modulated engines every 8 samples
            if ((i & 7) == 0) {
                granular.setParams(params.delayType, params.syncDiv, effReverse, params.grainMs,
                                   effDensity, effSpray, effFb, params.chop, params.freeze,
                                   params.pitch, params.chord, params.modPitch,
                                   params.vintageMod, vintageWow, hostBpm,
                                   modPitchSt, modGrainMs);
                color.setParams(params.saturator, params.distortion, params.bitcrush,
                                params.foleyType, params.foleyMix, params.foleyFollow, effColor);
                reverb.setParams(effRevMix, params.reverbDecay, params.reverbPreDelay, params.reverbReverse);
                eq.setParams(params.eqOn, params.eqHpfFreq, params.eqLowFreq, params.eqLowGain,
                             params.eqMidFreq, params.eqMidGain, params.eqMidQ,
                             params.eqHighFreq, params.eqHighGain, params.eqLpfFreq,
                             modFilterOct);
            }

            // === SIGNAL CHAIN ===
            // 1. Half-Time + Tape Stop
            float sigL = inL;
            float sigR = inR;
            halfTime.processSample(sigL, sigR);

            // Keep pre-granular signal for Dry path (so Half-Time + Tape Stop affect full signal naturally when ON)
            const float dryPathL = sigL;
            const float dryPathR = sigR;

            // 2. Delay & Granular + Chord/Pitch + Chop
            float wetL = 0.0f, wetR = 0.0f;
            granular.processSample(sigL, sigR, wetL, wetR);

            // 3A. Color & Textura (if FX ORDER = PRE)
            if (params.fxOrder == 0) {
                color.processToneAndDrive(wetL, wetR);
            }

            // 4. Analog Chorus (BBD)
            chorus.processSample(wetL, wetR);

            // 5. Spatial Reverb (+ Reverse)
            reverb.processSample(wetL, wetR);

            // 3B. Color & Textura (if FX ORDER = POST)
            if (params.fxOrder == 1) {
                color.processToneAndDrive(wetL, wetR);
            }

            // Vintage Mod silky ultra-high rolloff + subtle stereo tolerance
            if (params.vintageMod) {
                wetL = vintageSilkLpL.processLP(wetL) * 1.015f;
                wetR = vintageSilkLpR.processLP(wetR) * 0.985f;
            }

            // 6. 5-Band Parametric EQ
            eq.processSample(wetL, wetR);

            // 7. Ducking (sidechained from dry input)
            if (duckAmt > 0.001f) {
                const float duckGain = 1.0f / (1.0f + duckEnv * duckAmt * 14.0f);
                wetL *= duckGain;
                wetR *= duckGain;
            }

            // 8. Mid/Side Width (with <100 Hz bass mono protection) + SIDE ONLY
            {
                const float loL = bassMonoLpL.processLP(wetL);
                const float loR = bassMonoLpR.processLP(wetR);
                const float loMono = 0.5f * (loL + loR);
                const float hiL = wetL - loL;
                const float hiR = wetR - loR;

                const float mid = 0.5f * (hiL + hiR) * (1.0f - sideOnly);
                const float side = 0.5f * (hiL - hiR) * width;
                const float loKeep = loMono * (1.0f - sideOnly);

                wetL = loKeep + mid + side;
                wetR = loKeep + mid - side;
            }

            // 9. Equal-Power Dry / Wet Mix
            const float dryG = std::cos(dryWet * kPiF * 0.5f);
            const float wetG = std::sin(dryWet * kPiF * 0.5f);
            float mixL = dryPathL * dryG + wetL * wetG;
            float mixR = dryPathR * dryG + wetR * wetG;

            // 10. Foley / Texture layer (with FOLLOW envelope) summed smoothly before Analog Comp
            color.processFoleyLayer(rawDryL, rawDryR, mixL, mixR);

            // 11. Analog Compressor (LA-2A / 1176)
            comp.processSample(mixL, mixR);

            // 12. Output Gain + Transparent -0.3 dBFS Safety Limiter
            mixL *= outGain;
            mixR *= outGain;

            const float limCeiling = 0.96605f; // -0.3 dBFS
            const float peakMag = std::max(std::fabs(mixL), std::fabs(mixR));
            const float targetLim = (peakMag > limCeiling) ? (limCeiling / peakMag) : 1.0f;
            if (targetLim < limGain) limGain = targetLim;
            else limGain += limRel * (targetLim - limGain);

            mixL = clampf(mixL * limGain, -limCeiling, limCeiling);
            mixR = clampf(mixR * limGain, -limCeiling, limCeiling);

            // Power crossfade against True Bypass
            const float finalL = sanitizeSample(rawDryL * (1.0f - pwr) + mixL * pwr);
            const float finalR = sanitizeSample(rawDryR * (1.0f - pwr) + mixR * pwr);

            chL[i] = finalL;
            chR[i] = finalR;

            peakOut = std::max(peakOut, std::max(std::fabs(finalL), std::fabs(finalR)));
            scope.push(0.5f * (rawDryL + rawDryR), 0.5f * (finalL + finalR));
        }

        // Update atomic UI telemetry once per block (lock-free)
        inMeterEnv = std::max(peakIn, inMeterEnv * 0.86f);
        outMeterEnv = std::max(peakOut, outMeterEnv * 0.86f);
        telemetry.inputDb.store(clampf(gainToDb(inMeterEnv), -60.0f, 16.0f), std::memory_order_relaxed);
        telemetry.outputDb.store(clampf(gainToDb(outMeterEnv), -60.0f, 16.0f), std::memory_order_relaxed);
        telemetry.vuGrDb.store(comp.getVuGrDb(), std::memory_order_relaxed);
        telemetry.vuOutDb.store(comp.getVuOutDb(), std::memory_order_relaxed);
        telemetry.warmthGlow.store(clampf(color.getWarmthVisual() * 0.7f + comp.getCompActivity() * 0.55f, 0.0f, 1.0f), std::memory_order_relaxed);
        telemetry.crackleEnergy.store(color.getCrackleVisual(), std::memory_order_relaxed);
        telemetry.modSignal.store(std::sin(static_cast<float>(lfoPhase * kTwoPi)), std::memory_order_relaxed);
        telemetry.tapeSpeed.store(halfTime.getTapeSpeedVisual(), std::memory_order_relaxed);
        telemetry.activeGrains.store(granular.getActiveGrainCount(), std::memory_order_relaxed);
        telemetry.audioEnergy.store(clampf(outMeterEnv * 1.4f, 0.0f, 1.0f), std::memory_order_relaxed);
    }

    LockFreeScopeBuffer<kScopeCapacity> scope;
    TelemetrySnapshot telemetry;

private:
    double sr = 44100.0;
    double hostBpm = 120.0;
    PluginParams params;

    HalfTimeTapeStop halfTime;
    GranularDelay granular;
    ColorTexture color;
    AnalogChorus chorus;
    SpatialReverb reverb;
    ParametricEQ eq;
    AnalogCompressor comp;

    OnePoleSmoother powerSm, dryWetSm, outputSm, widthSm, sideOnlySm, duckAmtSm, xyXSm, xyYSm;
    OnePoleFilter bassMonoLpL, bassMonoLpR, vintageSilkLpL, vintageSilkLpR;

    double lfoPhase = 0.0, wowPhaseA = 0.0, wowPhaseB = 0.37;
    float envFollower = 0.0f, envAtk = 0.01f, envRel = 0.001f;
    float duckEnv = 0.0f, duckAtk = 0.01f, duckRel = 0.001f;
    float limGain = 1.0f, limRel = 0.001f;
    float inMeterEnv = 0.0f, outMeterEnv = 0.0f;
};

} // namespace oscillo
