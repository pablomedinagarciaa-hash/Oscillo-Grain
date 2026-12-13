#pragma once
#include "DspUtils.h"

namespace oscillo {

class ColorTexture {
public:
    void prepare(double sampleRate) {
        sr = std::max(sampleRate, 8000.0);
        satSm.prepare(sr, 15.0f);
        distSm.prepare(sr, 15.0f);
        crushSm.prepare(sr, 15.0f);
        colorSm.prepare(sr, 20.0f);
        foleySm.prepare(sr, 20.0f);

        dcL.prepare(sr);
        dcR.prepare(sr);
        tiltLoL.setCutoff(sr, 380.0f);
        tiltLoR.setCutoff(sr, 380.0f);
        tapeHissBpL.setCoeffs(BiquadRBJ::Type::BandPass, sr, 4200.0, 0.7);
        tapeHissBpR.setCoeffs(BiquadRBJ::Type::BandPass, sr, 4350.0, 0.7);
        rainLpL.setCutoff(sr, 1900.0f);
        rainLpR.setCutoff(sr, 2100.0f);
        staticBpL.setCoeffs(BiquadRBJ::Type::BandPass, sr, 1450.0, 1.4);
        staticBpR.setCoeffs(BiquadRBJ::Type::BandPass, sr, 1500.0, 1.4);

        followAtk = static_cast<float>(1.0 - std::exp(-1.0 / (sr * 0.008)));
        followRel = static_cast<float>(1.0 - std::exp(-1.0 / (sr * 0.350)));

        rng.seed(0xA5A5F00Du);
        reset();
    }

    void reset() {
        satSm.reset(0.0f);
        distSm.reset(0.0f);
        crushSm.reset(0.0f);
        colorSm.reset(0.0f);
        foleySm.reset(0.0f);
        dcL.reset(); dcR.reset();
        tiltLoL.reset(); tiltLoR.reset();
        tapeHissBpL.reset(); tapeHissBpR.reset();
        rainLpL.reset(); rainLpR.reset();
        staticBpL.reset(); staticBpR.reset();
        prevL = prevR = 0.0f;
        holdL = holdR = 0.0f;
        holdCounter = 0.0f;
        followEnv = 0.0f;
        pinkB0 = pinkB1 = pinkB2 = 0.0f;
        crackleEnergy = 0.0f;
        warmthGlow = 0.0f;
    }

    // foleyType: 0=VINYL, 1=TAPE, 2=RAIN, 3=STATIC
    void setParams(float saturator0to10, float distortion0to10, float bitcrushPct,
                   int foleyTypeIdx, float foleyMixPct, bool foleyFollowOn,
                   float colorPct) noexcept {
        satSm.setTarget(clampf(saturator0to10 * 0.1f, 0.0f, 1.0f));
        distSm.setTarget(clampf(distortion0to10 * 0.1f, 0.0f, 1.0f));
        crushSm.setTarget(clampf(bitcrushPct * 0.01f, 0.0f, 1.0f));
        foleyMode = std::max(0, std::min(3, foleyTypeIdx));
        foleySm.setTarget(clampf(foleyMixPct * 0.01f, 0.0f, 1.0f));
        followEnabled = foleyFollowOn;
        colorSm.setTarget(clampf(colorPct * 0.01f, 0.0f, 1.0f));
    }

    inline float getWarmthVisual() const noexcept { return warmthGlow; }
    inline float getCrackleVisual() const noexcept { return crackleEnergy; }

    // Process saturation, distortion, bitcrush & color timbre (can run PRE or POST)
    inline void processToneAndDrive(float& l, float& r) noexcept {
        const float sat = satSm.next();
        const float dist = distSm.next();
        const float crush = crushSm.next();
        const float color = colorSm.next();

        // Subtle global transformer warmth (even harmonics + soft knee)
        l = l + 0.018f * l * l - 0.008f * l * l * l;
        r = r + 0.016f * r * r - 0.008f * r * r * r;

        // 1. Asymmetric Tube/Tape Saturator with 2x oversampling + auto-gain compensation
        if (sat > 0.001f) {
            const float drive = 1.0f + sat * 5.5f;
            const float comp = 1.0f / (1.0f + sat * 0.72f);
            l = process2xOS(l, prevL, [drive](float x) {
                const float d = x * drive + 0.12f * (drive - 1.0f) * 0.15f;
                return std::tanh(d) - std::tanh(0.12f * (drive - 1.0f) * 0.15f);
            }) * comp;
            r = process2xOS(r, prevR, [drive](float x) {
                const float d = x * drive + 0.11f * (drive - 1.0f) * 0.15f;
                return std::tanh(d) - std::tanh(0.11f * (drive - 1.0f) * 0.15f);
            }) * comp;
        } else {
            prevL = l;
            prevR = r;
        }

        // 2. Aggressive Grit Distortion with 2x oversampling + auto-gain
        if (dist > 0.001f) {
            const float g = 1.0f + dist * 14.0f;
            const float comp = 1.0f / (1.0f + dist * 1.15f);
            auto gritFn = [g](float x) {
                const float v = x * g;
                const float hard = clampf(v, -1.2f, 1.2f);
                return 0.6f * std::tanh(v * 1.35f) + 0.4f * (hard / (1.0f + 0.35f * std::fabs(v)));
            };
            l = gritFn(l) * comp;
            r = gritFn(r) * comp;
        }

        // 3. Bitcrush (combined Sample Rate reduction + Bit Depth quantization)
        if (crush > 0.002f) {
            // Downsample factor from 1x up to 22x (at ~35% -> ~6kHz underwater OVO vibe)
            const float dsFactor = 1.0f + std::pow(crush, 1.55f) * 21.0f;
            holdCounter += 1.0f;
            if (holdCounter >= dsFactor) {
                holdCounter -= dsFactor;
                const float bits = 16.0f - crush * 12.2f; // down to ~3.8 bits
                const float levels = std::pow(2.0f, std::max(3.0f, bits));
                holdL = std::round(l * levels) / levels;
                holdR = std::round(r * levels) / levels;
            }
            const float blend = clampf(crush * 3.0f, 0.0f, 1.0f);
            l = l * (1.0f - blend) + holdL * blend;
            r = r * (1.0f - blend) + holdR * blend;
        }

        // 4. COLOR / TIMBRE signature (warm tilt + tape harmonic sheen)
        if (color > 0.002f) {
            const float loL = tiltLoL.processLP(l);
            const float loR = tiltLoR.processLP(r);
            const float hiL = l - loL;
            const float hiR = r - loR;
            const float excL = softClipTanh(hiL * (1.0f + color * 1.4f)) * 0.22f * color;
            const float excR = softClipTanh(hiR * (1.0f + color * 1.4f)) * 0.22f * color;
            l = loL * (1.0f + 0.22f * color) + hiL * (1.0f - 0.14f * color) + excL;
            r = loR * (1.0f + 0.22f * color) + hiR * (1.0f - 0.14f * color) + excR;
        }

        l = dcL.process(sanitizeSample(l));
        r = dcR.process(sanitizeSample(r));
        warmthGlow = clampf(sat * 0.6f + dist * 0.75f, 0.0f, 1.0f);
    }

    // Procedural Foley layer (summed smoothly before Comp/Output with FOLLOW envelope)
    inline void processFoleyLayer(float refInL, float refInR, float& outL, float& outR) noexcept {
        const float fMix = foleySm.next();
        const float refAmp = 0.5f * (std::fabs(refInL) + std::fabs(refInR));
        const float c = (refAmp > followEnv) ? followAtk : followRel;
        followEnv += c * (refAmp - followEnv);
        followEnv = flushDenormal(followEnv);

        if (fMix <= 0.0005f) {
            crackleEnergy *= 0.96f;
            return;
        }

        const float wL = rng.nextFloatBipolar();
        const float wR = rng.nextFloatBipolar();
        // Pink noise approximation
        pinkB0 = 0.99765f * pinkB0 + wL * 0.0990460f;
        pinkB1 = 0.96300f * pinkB1 + wL * 0.2965164f;
        pinkB2 = 0.57000f * pinkB2 + wL * 1.0526913f;
        const float pink = (pinkB0 + pinkB1 + pinkB2 + wL * 0.1848f) * 0.08f;

        float fL = 0.0f, fR = 0.0f;
        crackleEnergy *= 0.96f;

        switch (foleyMode) {
            case 0: { // VINYL (warm dust hiss + organic needle crackles)
                float crackle = 0.0f;
                const float r0 = rng.nextFloat01();
                if (r0 > 0.99935f) {
                    crackle = (rng.nextFloatBipolar()) * 0.55f;
                    crackleEnergy = 1.0f;
                } else if (r0 > 0.9972f) {
                    crackle = (rng.nextFloatBipolar()) * 0.14f;
                    crackleEnergy = std::max(crackleEnergy, 0.4f);
                }
                fL = pink * 0.16f + crackle * 0.9f;
                fR = pink * 0.16f + crackle * 0.7f;
                break;
            }
            case 1: { // TAPE (magnetic tape hiss)
                fL = tapeHissBpL.process(wL) * 0.14f + pink * 0.10f;
                fR = tapeHissBpR.process(wR) * 0.14f + pink * 0.10f;
                break;
            }
            case 2: { // RAIN (fine nocturnal rain + micro droplets)
                float drop = (rng.nextFloat01() > 0.9985f) ? rng.nextFloatBipolar() * 0.22f : 0.0f;
                fL = rainLpL.processLP(wL * 0.22f + drop);
                fR = rainLpR.processLP(wR * 0.22f + drop * 0.6f);
                break;
            }
            case 3: { // STATIC (vintage warm circuit/radio static)
                float hum = std::sin(staticPhase) * 0.025f;
                staticPhase += static_cast<float>(kTwoPi * 50.0 / sr);
                if (staticPhase > kTwoPiF) staticPhase -= kTwoPiF;
                float pop = (rng.nextFloat01() > 0.9990f) ? rng.nextFloatBipolar() * 0.35f : 0.0f;
                fL = staticBpL.process(wL * 0.24f + pop) + hum;
                fR = staticBpR.process(wR * 0.24f + pop * 0.8f) + hum;
                if (std::fabs(pop) > 0.1f) crackleEnergy = 0.8f;
                break;
            }
        }

        const float envScale = followEnabled ? clampf(followEnv * 6.5f, 0.0f, 1.0f) : 1.0f;
        const float gain = fMix * 0.24f * envScale;
        outL += fL * gain;
        outR += fR * gain;
    }

private:
    template <typename Fn>
    inline float process2xOS(float x, float& prev, Fn&& fn) noexcept {
        const float mid = 0.5f * (prev + x);
        prev = x;
        const float y0 = fn(mid);
        const float y1 = fn(x);
        return 0.5f * (y0 + y1);
    }

    double sr = 44100.0;
    int foleyMode = 0;
    bool followEnabled = false;

    OnePoleSmoother satSm, distSm, crushSm, colorSm, foleySm;
    DCBlocker dcL, dcR;
    OnePoleFilter tiltLoL, tiltLoR, rainLpL, rainLpR;
    BiquadRBJ tapeHissBpL, tapeHissBpR, staticBpL, staticBpR;

    float prevL = 0.0f, prevR = 0.0f;
    float holdL = 0.0f, holdR = 0.0f;
    float holdCounter = 0.0f;
    float followEnv = 0.0f, followAtk = 0.01f, followRel = 0.001f;
    float pinkB0 = 0.0f, pinkB1 = 0.0f, pinkB2 = 0.0f;
    float staticPhase = 0.0f;
    float crackleEnergy = 0.0f;
    float warmthGlow = 0.0f;
    FastRng rng;
};

} // namespace oscillo
