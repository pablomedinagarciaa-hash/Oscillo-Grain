#pragma once
#include <string>
#include <algorithm>
#include <cmath>

namespace oscillo {

struct PluginParams {
    // Master / CRT
    bool power = true;
    float intens = 75.0f;
    float focus = 72.0f;
    bool freeze = false;
    bool xyPadOn = false;
    bool xyHold = false;
    float xyX = 0.5f;
    float xyY = 0.5f;

    // Module 1: Half-Time + Tape Stop
    bool htOn = false;
    int htLoop = 0;         // 0=1/2, 1=1/4, 2=1/8, 3=1/16
    int htSpeed = 1;        // 0=1.5x, 1=2x, 2=4x
    float htSmooth = 20.0f; // 0..100 %
    float htBand = 20.0f;   // 20..4000 Hz
    float htMix = 100.0f;   // 0..100 %
    bool tapeStop = false;
    int tapeStopTime = 1;   // 0=1/4, 1=1/2, 2=1B

    // Module 2: Delay & Granular
    int delayType = 0;      // 0=MELODIAS, 1=VOCES, 2=TEXTURAS, 3=RITMICO, 4=AMBIENTE
    int syncDiv = 1;        // 0=1/16, 1=1/8, 2=1/4, 3=1/8D
    float reverse = 0.0f;   // 0..100 %
    float grainMs = 120.0f; // 10..500 ms
    float density = 45.0f;  // 0..100 %
    float spray = 0.0f;     // 0..100 %
    float feedback = 30.0f; // 0..120 %
    bool chop = false;

    // Module 3: Color & Textura
    float saturator = 0.0f;   // 0..10
    float distortion = 0.0f;  // 0..10
    float bitcrush = 0.0f;    // 0..100 %
    int foleyType = 0;        // 0=VINYL, 1=TAPE, 2=RAIN, 3=STATIC
    float foleyMix = 0.0f;    // 0..100 %
    bool foleyFollow = false;
    float colorTimbre = 0.0f; // 0..100 %
    int fxOrder = 0;          // 0=PRE, 1=POST

    // Module 4: Modulacion & Pitch
    float pitch = 0.0f;       // -24..+24 st
    int chord = 0;            // 0=SINGLE, 1=OCTAVES, 2=FIFTHS, 3=MIN7, 4=MAJ7, 5=SUS2
    float modPitch = 0.0f;    // 0..100 %
    bool vintageMod = false;
    float lfoRate = 0.5f;     // 0.05..15 Hz
    float lfoDepth = 0.0f;    // 0..100 %
    int modSource = 0;        // 0=LFO, 1=ENV
    int modDest = 0;          // 0=PITCH, 1=GRANO, 2=FILTRO

    // Module 5: Analog Chorus (BBD)
    float chorusRate = 0.6f;  // 0.05..5 Hz
    float chorusDepth = 0.0f; // 0..100 %
    float chorusMix = 0.0f;   // 0..100 %

    // Module 6: Reverb Espacial
    float reverbMix = 0.0f;      // 0..100 %
    float reverbDecay = 2.8f;    // 0.3..15 s
    float reverbPreDelay = 18.0f;// 0..150 ms
    bool reverbReverse = false;

    // Module 7: EQ 5-Bandas & Dinamica
    bool eqOn = true;
    float eqHpfFreq = 20.0f;     // 20..500 Hz
    float eqLowFreq = 110.0f;    // 50..350 Hz
    float eqLowGain = 0.0f;      // -16..+18 dB
    float eqMidFreq = 1000.0f;   // 250..5000 Hz
    float eqMidGain = 0.0f;      // -18..+18 dB
    float eqMidQ = 1.2f;         // 0.4..8.0
    float eqHighFreq = 6500.0f;  // 2500..14000 Hz
    float eqHighGain = 0.0f;     // -16..+18 dB
    float eqLpfFreq = 20000.0f;  // 1000..20000 Hz
    float ducking = 0.0f;        // 0..100 %
    float width = 100.0f;        // 0..150 %
    bool sideOnly = false;
    float dryWet = 50.0f;        // 0..100 %
    float outputDb = 0.0f;       // -60..+10 dB

    // Module 8: Analog Comp (LA-2A / 1176) + VU
    int compMode = 0;         // 0=OPTO 2A, 1=FET 76
    float compPeak = 0.0f;    // 0..100 %
    float compMakeup = 0.0f;  // -6..+12 dB
    float compMix = 0.0f;     // 0..100 %
    bool compScHpf = true;
    int vuMode = 0;           // 0=GR, 1=OUT
};

struct PresetEntry {
    std::string name;
    std::string category;
    bool isUser = false;
    PluginParams params;
};

inline PluginParams morphParams(const PluginParams& a, const PluginParams& b, float t) noexcept {
    t = std::max(0.0f, std::min(1.0f, t));
    auto lf = [t](float va, float vb) { return va + (vb - va) * t; };
    auto lb = [t](bool va, bool vb) { return (t < 0.5f) ? va : vb; };
    auto li = [t](int va, int vb) { return (t < 0.5f) ? va : vb; };

    PluginParams r = (t < 0.5f) ? a : b;
    r.intens = lf(a.intens, b.intens);
    r.focus = lf(a.focus, b.focus);
    r.xyX = lf(a.xyX, b.xyX);
    r.xyY = lf(a.xyY, b.xyY);

    r.htOn = lb(a.htOn, b.htOn);
    r.htLoop = li(a.htLoop, b.htLoop);
    r.htSpeed = li(a.htSpeed, b.htSpeed);
    r.htSmooth = lf(a.htSmooth, b.htSmooth);
    r.htBand = lf(a.htBand, b.htBand);
    r.htMix = lf(a.htMix, b.htMix);
    r.tapeStop = lb(a.tapeStop, b.tapeStop);
    r.tapeStopTime = li(a.tapeStopTime, b.tapeStopTime);

    r.delayType = li(a.delayType, b.delayType);
    r.syncDiv = li(a.syncDiv, b.syncDiv);
    r.reverse = lf(a.reverse, b.reverse);
    r.grainMs = lf(a.grainMs, b.grainMs);
    r.density = lf(a.density, b.density);
    r.spray = lf(a.spray, b.spray);
    r.feedback = lf(a.feedback, b.feedback);
    r.chop = lb(a.chop, b.chop);

    r.saturator = lf(a.saturator, b.saturator);
    r.distortion = lf(a.distortion, b.distortion);
    r.bitcrush = lf(a.bitcrush, b.bitcrush);
    r.foleyType = li(a.foleyType, b.foleyType);
    r.foleyMix = lf(a.foleyMix, b.foleyMix);
    r.foleyFollow = lb(a.foleyFollow, b.foleyFollow);
    r.colorTimbre = lf(a.colorTimbre, b.colorTimbre);
    r.fxOrder = li(a.fxOrder, b.fxOrder);

    r.pitch = lf(a.pitch, b.pitch);
    r.chord = li(a.chord, b.chord);
    r.modPitch = lf(a.modPitch, b.modPitch);
    r.vintageMod = lb(a.vintageMod, b.vintageMod);
    r.lfoRate = lf(a.lfoRate, b.lfoRate);
    r.lfoDepth = lf(a.lfoDepth, b.lfoDepth);
    r.modSource = li(a.modSource, b.modSource);
    r.modDest = li(a.modDest, b.modDest);

    r.chorusRate = lf(a.chorusRate, b.chorusRate);
    r.chorusDepth = lf(a.chorusDepth, b.chorusDepth);
    r.chorusMix = lf(a.chorusMix, b.chorusMix);

    r.reverbMix = lf(a.reverbMix, b.reverbMix);
    r.reverbDecay = lf(a.reverbDecay, b.reverbDecay);
    r.reverbPreDelay = lf(a.reverbPreDelay, b.reverbPreDelay);
    r.reverbReverse = lb(a.reverbReverse, b.reverbReverse);

    r.eqOn = lb(a.eqOn, b.eqOn);
    r.eqHpfFreq = lf(a.eqHpfFreq, b.eqHpfFreq);
    r.eqLowFreq = lf(a.eqLowFreq, b.eqLowFreq);
    r.eqLowGain = lf(a.eqLowGain, b.eqLowGain);
    r.eqMidFreq = lf(a.eqMidFreq, b.eqMidFreq);
    r.eqMidGain = lf(a.eqMidGain, b.eqMidGain);
    r.eqMidQ = lf(a.eqMidQ, b.eqMidQ);
    r.eqHighFreq = lf(a.eqHighFreq, b.eqHighFreq);
    r.eqHighGain = lf(a.eqHighGain, b.eqHighGain);
    r.eqLpfFreq = lf(a.eqLpfFreq, b.eqLpfFreq);

    r.ducking = lf(a.ducking, b.ducking);
    r.width = lf(a.width, b.width);
    r.sideOnly = lb(a.sideOnly, b.sideOnly);
    r.dryWet = lf(a.dryWet, b.dryWet);
    r.outputDb = lf(a.outputDb, b.outputDb);

    r.compMode = li(a.compMode, b.compMode);
    r.compPeak = lf(a.compPeak, b.compPeak);
    r.compMakeup = lf(a.compMakeup, b.compMakeup);
    r.compMix = lf(a.compMix, b.compMix);
    r.compScHpf = lb(a.compScHpf, b.compScHpf);
    return r;
}

} // namespace oscillo
