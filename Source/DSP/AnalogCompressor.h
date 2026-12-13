#pragma once
#include "DspUtils.h"

namespace oscillo {

// Single-Band Analog Compressor: OPTO (Teletronix LA-2A) & FET (UREI 1176)
class AnalogCompressor {
public:
    void prepare(double sampleRate) {
        sr = std::max(sampleRate, 8000.0);
        peakSm.prepare(sr, 15.0f);
        makeupSm.prepare(sr, 15.0f);
        mixSm.prepare(sr, 15.0f);
        scHpfL.setCutoff(sr, 100.0f);
        scHpfR.setCutoff(sr, 100.0f);
        vuCoeff = static_cast<float>(1.0 - std::exp(-1.0 / (sr * 0.075))); // ~300ms VU ballistics
        reset();
    }

    void reset() {
        peakSm.reset(0.0f);
        makeupSm.reset(0.0f);
        mixSm.reset(0.0f);
        scHpfL.reset();
        scHpfR.reset();
        envFast = 0.0f;
        envSlow = 0.0f;
        grDbCurrent = 0.0f;
        vuGrDb = 0.0f;
        vuOutDb = -60.0f;
    }

    // mode: 0=OPTO (2A), 1=FET (76)
    void setParams(int modeIdx, float peakDrivePct, float makeupDb,
                   float mixPct, bool scHpfOn) noexcept {
        mode = (modeIdx == 1) ? 1 : 0;
        peakSm.setTarget(clampf(peakDrivePct * 0.01f, 0.0f, 1.0f));
        makeupSm.setTarget(clampf(makeupDb, -6.0f, 12.0f));
        mixSm.setTarget(clampf(mixPct * 0.01f, 0.0f, 1.0f));
        scHpfEnabled = scHpfOn;
    }

    inline float getVuGrDb() const noexcept { return vuGrDb; }
    inline float getVuOutDb() const noexcept { return vuOutDb; }
    inline float getCompActivity() const noexcept { return clampf(-vuGrDb / 14.0f, 0.0f, 1.0f); }

    inline void processSample(float& l, float& r) noexcept {
        const float peak = peakSm.next();
        const float makeup = dbToGain(makeupSm.next());
        const float mix = mixSm.next();

        const float dryL = l;
        const float dryR = r;

        // Sidechain detector (with optional 100 Hz HPF)
        const float scL = scHpfEnabled ? scHpfL.processHP(l) : l;
        const float scR = scHpfEnabled ? scHpfR.processHP(r) : r;
        const float det = std::max(std::fabs(scL), std::fabs(scR));

        if (mix <= 0.0005f || peak <= 0.0005f) {
            grDbCurrent += 0.005f * (0.0f - grDbCurrent);
            vuGrDb += vuCoeff * (grDbCurrent - vuGrDb);
            const float outMag = 0.5f * (std::fabs(l) + std::fabs(r));
            const float outDb = clampf(gainToDb(outMag), -20.0f, 3.0f);
            vuOutDb += vuCoeff * (outDb - vuOutDb);
            return;
        }

        float grDb = 0.0f;
        if (mode == 0) {
            // OPTO (LA-2A): ~10ms attack, dual-stage optical T4B release (fast 60ms + slow 650ms memory)
            const float atk = static_cast<float>(1.0 - std::exp(-1.0 / (sr * 0.010)));
            const float relFast = static_cast<float>(1.0 - std::exp(-1.0 / (sr * 0.065)));
            const float relSlow = static_cast<float>(1.0 - std::exp(-1.0 / (sr * 0.650)));

            envFast += (det > envFast ? atk : relFast) * (det - envFast);
            envSlow += (det > envSlow ? atk * 0.35f : relSlow) * (det - envSlow);
            const float optoEnv = 0.65f * envFast + 0.35f * envSlow;

            const float threshDb = -4.0f - peak * 28.0f;
            const float inDb = gainToDb(optoEnv);
            const float over = inDb - threshDb;
            const float knee = 8.0f;
            if (over > -knee * 0.5f) {
                const float eff = (over < knee * 0.5f) ? ((over + knee * 0.5f) * (over + knee * 0.5f) / (2.0f * knee)) : over;
                // Program-dependent gentle ~3.5:1 ratio
                grDb = -eff * (1.0f - 1.0f / 3.5f);
            }
        } else {
            // FET (1176): ultra-fast 0.4ms attack, snappy 75ms release, punchy 8:1 ratio
            const float atk = static_cast<float>(1.0 - std::exp(-1.0 / (sr * 0.0004)));
            const float rel = static_cast<float>(1.0 - std::exp(-1.0 / (sr * 0.075)));
            envFast += (det > envFast ? atk : rel) * (det - envFast);

            const float threshDb = -3.0f - peak * 30.0f;
            const float inDb = gainToDb(envFast);
            const float over = inDb - threshDb;
            const float knee = 3.0f;
            if (over > -knee * 0.5f) {
                const float eff = (over < knee * 0.5f) ? ((over + knee * 0.5f) * (over + knee * 0.5f) / (2.0f * knee)) : over;
                grDb = -eff * (1.0f - 1.0f / 8.0f);
            }
        }

        grDb = clampf(grDb, -24.0f, 0.0f);
        grDbCurrent = grDb;
        const float grGain = dbToGain(grDb);

        // Apply compression + transformer / tube / FET harmonic color
        float wetL = l * grGain * makeup;
        float wetR = r * grGain * makeup;
        if (mode == 0) { // Tube LA-2A warmth
            wetL = softClipTanh(wetL * 1.06f) * 0.96f;
            wetR = softClipTanh(wetR * 1.06f) * 0.96f;
        } else { // Punchy 1176 FET odd harmonics
            wetL = softClipTanh(wetL * 1.15f + 0.04f * wetL * wetL * wetL) * 0.92f;
            wetR = softClipTanh(wetR * 1.15f + 0.04f * wetR * wetR * wetR) * 0.92f;
        }

        l = dryL * (1.0f - mix) + wetL * mix;
        r = dryR * (1.0f - mix) + wetR * mix;

        // Analog VU ballistics
        vuGrDb += vuCoeff * (grDbCurrent - vuGrDb);
        const float outMag = 0.5f * (std::fabs(l) + std::fabs(r));
        const float outDb = clampf(gainToDb(outMag), -20.0f, 3.0f);
        vuOutDb += vuCoeff * (outDb - vuOutDb);
    }

private:
    double sr = 44100.0;
    int mode = 0;
    bool scHpfEnabled = true;

    OnePoleSmoother peakSm, makeupSm, mixSm;
    OnePoleFilter scHpfL, scHpfR;

    float envFast = 0.0f, envSlow = 0.0f;
    float grDbCurrent = 0.0f;
    float vuGrDb = 0.0f, vuOutDb = -20.0f;
    float vuCoeff = 0.001f;
};

} // namespace oscillo
