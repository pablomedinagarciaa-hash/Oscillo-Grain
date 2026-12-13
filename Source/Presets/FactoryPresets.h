#pragma once
#include "PresetData.h"
#include "../DSP/DspUtils.h"
#include <vector>

namespace oscillo {

inline std::vector<PresetEntry> createFactoryPresets() {
    std::vector<PresetEntry> list;
    list.reserve(50);

    auto add = [&](const char* name, const char* cat, auto&& fn) {
        PresetEntry e;
        e.name = name;
        e.category = cat;
        e.isUser = false;
        e.params = PluginParams{};
        fn(e.params);
        list.push_back(std::move(e));
    };

    // =========================================================================
    // A. LOS 8 BOTONES RAPIDOS SUPERIORES (1-8)
    // =========================================================================
    // 1. 40 Underwater Keys
    add("40 Underwater Keys", "Melodias", [](PluginParams& p) {
        p.delayType = 0; p.syncDiv = 2; p.grainMs = 140.0f; p.density = 35.0f; p.feedback = 28.0f;
        p.bitcrush = 32.0f; p.saturator = 2.4f; p.colorTimbre = 48.0f; p.vintageMod = true;
        p.modPitch = 14.0f; p.reverbMix = 24.0f; p.reverbDecay = 1.4f; p.reverbPreDelay = 12.0f;
        p.eqHpfFreq = 45.0f; p.eqHighGain = -6.0f; p.eqLpfFreq = 2800.0f;
        p.compMode = 0; p.compPeak = 42.0f; p.compMakeup = 2.0f; p.compMix = 65.0f;
        p.dryWet = 58.0f; p.width = 108.0f;
    });

    // 2. Astro Ad-Lib Hall
    add("Astro Ad-Lib Hall", "Voces", [](PluginParams& p) {
        p.delayType = 1; p.syncDiv = 3; p.reverse = 35.0f; p.grainMs = 155.0f; p.density = 55.0f;
        p.spray = 22.0f; p.feedback = 46.0f; p.saturator = 2.5f; p.colorTimbre = 32.0f;
        p.chorusRate = 0.55f; p.chorusDepth = 48.0f; p.chorusMix = 42.0f;
        p.reverbMix = 48.0f; p.reverbDecay = 4.2f; p.reverbPreDelay = 45.0f;
        p.eqHpfFreq = 140.0f; p.eqHighGain = 1.5f; p.eqLpfFreq = 12000.0f;
        p.ducking = 45.0f; p.width = 125.0f; p.dryWet = 44.0f;
        p.compMode = 1; p.compPeak = 52.0f; p.compMakeup = 2.5f; p.compMix = 55.0f;
    });

    // 3. DejaVu Dark 1/2
    add("DejaVu Dark 1/2", "Half-Time", [](PluginParams& p) {
        p.htOn = true; p.htLoop = 0; p.htSpeed = 1; p.htSmooth = 25.0f; p.htBand = 95.0f; p.htMix = 100.0f;
        p.delayType = 0; p.syncDiv = 1; p.density = 30.0f; p.feedback = 22.0f;
        p.saturator = 3.5f; p.colorTimbre = 35.0f;
        p.reverbMix = 22.0f; p.reverbDecay = 1.6f; p.reverbPreDelay = 15.0f;
        p.eqHpfFreq = 80.0f; p.eqLpfFreq = 6800.0f;
        p.compMode = 0; p.compPeak = 38.0f; p.compMakeup = 1.5f; p.compMix = 60.0f;
        p.dryWet = 28.0f; p.width = 105.0f;
    });

    // 4. Trapsoul Tape Pad
    add("Trapsoul Tape Pad", "Melodias", [](PluginParams& p) {
        p.delayType = 2; p.syncDiv = 2; p.grainMs = 220.0f; p.density = 68.0f; p.spray = 45.0f; p.feedback = 48.0f;
        p.saturator = 3.0f; p.colorTimbre = 55.0f; p.foleyType = 0; p.foleyMix = 25.0f; p.foleyFollow = true;
        p.vintageMod = true; p.modPitch = 32.0f;
        p.chorusRate = 0.45f; p.chorusDepth = 45.0f; p.chorusMix = 35.0f;
        p.reverbMix = 38.0f; p.reverbDecay = 3.6f; p.reverbPreDelay = 20.0f;
        p.eqHpfFreq = 75.0f; p.eqLpfFreq = 7500.0f;
        p.compMode = 0; p.compPeak = 35.0f; p.compMix = 50.0f;
        p.dryWet = 48.0f; p.width = 118.0f;
    });

    // 5. Reverse Arp Glue
    add("Reverse Arp Glue", "Melodias", [](PluginParams& p) {
        p.delayType = 0; p.syncDiv = 1; p.reverse = 100.0f; p.grainMs = 135.0f; p.density = 62.0f;
        p.spray = 18.0f; p.feedback = 45.0f; p.saturator = 2.0f; p.colorTimbre = 28.0f;
        p.reverbMix = 30.0f; p.reverbDecay = 2.6f; p.reverbPreDelay = 30.0f;
        p.eqHpfFreq = 110.0f; p.eqLpfFreq = 13500.0f;
        p.compMode = 0; p.compPeak = 48.0f; p.compMakeup = 1.5f; p.compMix = 70.0f;
        p.dryWet = 42.0f; p.width = 115.0f;
    });

    // 6. Tainy Sub-Space
    add("Tainy Sub-Space", "Texturas", [](PluginParams& p) {
        p.htOn = true; p.htLoop = 1; p.htSpeed = 1; p.htSmooth = 28.0f; p.htBand = 120.0f; p.htMix = 45.0f;
        p.delayType = 4; p.syncDiv = 2; p.grainMs = 210.0f; p.density = 65.0f; p.spray = 40.0f; p.feedback = 50.0f;
        p.chord = 1; p.saturator = 2.8f; p.colorTimbre = 45.0f;
        p.chorusRate = 0.35f; p.chorusDepth = 65.0f; p.chorusMix = 45.0f;
        p.reverbMix = 40.0f; p.reverbDecay = 4.4f; p.reverbPreDelay = 24.0f;
        p.eqHpfFreq = 65.0f; p.eqLpfFreq = 11500.0f;
        p.ducking = 40.0f; p.width = 130.0f; p.dryWet = 46.0f;
    });

    // 7. Lo-Fi MPC Crackle
    add("Lo-Fi MPC Crackle", "Lo-Fi & Grit", [](PluginParams& p) {
        p.delayType = 0; p.syncDiv = 1; p.grainMs = 95.0f; p.density = 35.0f; p.feedback = 24.0f;
        p.bitcrush = 35.0f; p.saturator = 5.5f; p.foleyType = 0; p.foleyMix = 45.0f; p.foleyFollow = true;
        p.vintageMod = true; p.modPitch = 48.0f; p.colorTimbre = 42.0f;
        p.eqHpfFreq = 90.0f; p.eqMidFreq = 1100.0f; p.eqMidGain = 3.0f; p.eqLpfFreq = 6500.0f;
        p.compMode = 1; p.compPeak = 55.0f; p.compMakeup = 2.0f; p.compMix = 40.0f;
        p.dryWet = 56.0f; p.width = 96.0f;
    });

    // 8. Init Clean
    add("Init Clean", "Base", [](PluginParams& p) {
        p = PluginParams{};
        p.syncDiv = 1; p.dryWet = 50.0f; p.outputDb = 0.0f;
    });

    // =========================================================================
    // B. MELODIAS, PIANOS & GUITARRAS (9-18)
    // =========================================================================
    // 9. Toronto 2AM Piano
    add("Toronto 2AM Piano", "Melodias", [](PluginParams& p) {
        p.delayType = 0; p.syncDiv = 2; p.reverse = 25.0f; p.grainMs = 175.0f; p.density = 52.0f; p.feedback = 40.0f;
        p.colorTimbre = 75.0f; p.saturator = 2.2f; p.vintageMod = true;
        p.reverbMix = 42.0f; p.reverbDecay = 3.5f; p.reverbPreDelay = 22.0f;
        p.eqHpfFreq = 60.0f; p.eqLpfFreq = 5500.0f;
        p.ducking = 35.0f; p.compMode = 0; p.compPeak = 38.0f; p.compMix = 60.0f;
        p.dryWet = 44.0f; p.width = 112.0f;
    });

    // 10. Rodeo Reverse Guitar
    add("Rodeo Reverse Guitar", "Melodias", [](PluginParams& p) {
        p.delayType = 0; p.syncDiv = 3; p.reverse = 90.0f; p.grainMs = 150.0f; p.density = 58.0f; p.feedback = 48.0f;
        p.saturator = 4.8f; p.distortion = 2.0f; p.colorTimbre = 38.0f;
        p.reverbMix = 35.0f; p.reverbDecay = 3.2f; p.reverbReverse = true;
        p.eqHpfFreq = 120.0f; p.eqLpfFreq = 10500.0f;
        p.width = 125.0f; p.dryWet = 46.0f;
    });

    // 11. Blonde Tape Chorus
    add("Blonde Tape Chorus", "Melodias", [](PluginParams& p) {
        p.delayType = 0; p.syncDiv = 2; p.grainMs = 130.0f; p.density = 30.0f; p.feedback = 18.0f;
        p.chorusRate = 0.4f; p.chorusDepth = 65.0f; p.chorusMix = 55.0f;
        p.vintageMod = true; p.saturator = 3.2f; p.colorTimbre = 45.0f;
        p.reverbMix = 20.0f; p.reverbDecay = 1.8f;
        p.compMode = 0; p.compPeak = 42.0f; p.compMakeup = 1.5f; p.compMix = 75.0f;
        p.dryWet = 30.0f; p.width = 120.0f;
    });

    // 12. Mike Dean Analog Wash
    add("Mike Dean Analog Wash", "Melodias", [](PluginParams& p) {
        p.delayType = 2; p.syncDiv = 2; p.grainMs = 240.0f; p.density = 74.0f; p.spray = 48.0f; p.feedback = 55.0f;
        p.saturator = 6.5f; p.colorTimbre = 60.0f; p.chord = 1;
        p.chorusRate = 0.5f; p.chorusDepth = 55.0f; p.chorusMix = 45.0f;
        p.reverbMix = 52.0f; p.reverbDecay = 6.0f; p.reverbPreDelay = 25.0f;
        p.compMode = 1; p.compPeak = 58.0f; p.compMakeup = 2.0f; p.compMix = 65.0f;
        p.eqHpfFreq = 85.0f; p.dryWet = 48.0f; p.width = 132.0f;
    });

    // 13. Octave Up Shimmer
    add("Octave Up Shimmer", "Melodias", [](PluginParams& p) {
        p.delayType = 0; p.syncDiv = 1; p.pitch = 12.0f; p.grainMs = 180.0f; p.density = 70.0f;
        p.spray = 35.0f; p.feedback = 50.0f;
        p.reverbMix = 50.0f; p.reverbDecay = 4.5f; p.reverbPreDelay = 28.0f;
        p.eqHpfFreq = 220.0f; p.eqHighGain = 3.0f;
        p.dryWet = 32.0f; p.width = 128.0f;
    });

    // 14. Fifths Harmonic Layer
    add("Fifths Harmonic Layer", "Melodias", [](PluginParams& p) {
        p.delayType = 2; p.syncDiv = 2; p.chord = 2; p.grainMs = 160.0f; p.density = 64.0f;
        p.spray = 40.0f; p.feedback = 42.0f; p.colorTimbre = 55.0f;
        p.reverbMix = 32.0f; p.reverbDecay = 3.1f;
        p.ducking = 30.0f; p.eqHpfFreq = 100.0f; p.dryWet = 34.0f; p.width = 122.0f;
    });

    // 15. Sub-Octave Weight
    add("Sub-Octave Weight", "Melodias", [](PluginParams& p) {
        p.delayType = 0; p.syncDiv = 1; p.pitch = -12.0f; p.grainMs = 210.0f; p.density = 60.0f;
        p.feedback = 22.0f; p.saturator = 4.5f; p.colorTimbre = 40.0f;
        p.eqHpfFreq = 35.0f; p.eqLowGain = 2.5f; p.eqLpfFreq = 3500.0f;
        p.compMode = 0; p.compPeak = 55.0f; p.compMakeup = 2.0f; p.compMix = 80.0f;
        p.dryWet = 28.0f; p.width = 90.0f;
    });

    // 16. Feid Neon Pluck
    add("Feid Neon Pluck", "Melodias", [](PluginParams& p) {
        p.delayType = 3; p.syncDiv = 3; p.reverse = 15.0f; p.grainMs = 90.0f; p.density = 48.0f; p.feedback = 44.0f;
        p.chorusRate = 0.85f; p.chorusDepth = 45.0f; p.chorusMix = 35.0f;
        p.reverbMix = 26.0f; p.reverbDecay = 1.4f; p.reverbPreDelay = 16.0f;
        p.eqHpfFreq = 120.0f; p.eqHighGain = 2.5f;
        p.ducking = 50.0f; p.width = 124.0f; p.dryWet = 38.0f;
    });

    // 17. Tame Impala Tape Wobble
    add("Tame Impala Tape Wobble", "Melodias", [](PluginParams& p) {
        p.delayType = 0; p.syncDiv = 1; p.grainMs = 150.0f; p.density = 52.0f; p.feedback = 62.0f;
        p.modPitch = 55.0f; p.lfoRate = 0.6f; p.lfoDepth = 45.0f; p.modSource = 0; p.modDest = 2;
        p.vintageMod = true; p.saturator = 5.0f; p.colorTimbre = 50.0f;
        p.reverbMix = 30.0f; p.reverbDecay = 2.8f;
        p.eqHpfFreq = 80.0f; p.eqLpfFreq = 8500.0f;
        p.compMode = 0; p.compPeak = 48.0f; p.compMix = 65.0f;
        p.dryWet = 46.0f; p.width = 115.0f;
    });

    // 18. LA-2A Velvet Keys
    add("LA-2A Velvet Keys", "Melodias", [](PluginParams& p) {
        p.delayType = 0; p.syncDiv = 2; p.density = 20.0f; p.feedback = 12.0f;
        p.saturator = 3.8f; p.colorTimbre = 65.0f;
        p.chorusRate = 0.35f; p.chorusDepth = 30.0f; p.chorusMix = 20.0f;
        p.reverbMix = 22.0f; p.reverbDecay = 1.1f; p.reverbPreDelay = 15.0f;
        p.eqHpfFreq = 45.0f; p.eqLowGain = 1.5f; p.eqHighGain = -1.5f; p.eqLpfFreq = 11000.0f;
        p.compMode = 0; p.compPeak = 55.0f; p.compMakeup = 2.5f; p.compMix = 100.0f;
        p.dryWet = 36.0f; p.width = 108.0f;
    });

    // =========================================================================
    // C. VOCES, COROS & AD-LIBS (19-26)
    // =========================================================================
    // 19. PND Filtered Vox
    add("PND Filtered Vox", "Voces", [](PluginParams& p) {
        p.delayType = 1; p.syncDiv = 2; p.reverse = 40.0f; p.grainMs = 145.0f; p.density = 52.0f; p.feedback = 46.0f;
        p.chorusRate = 0.5f; p.chorusDepth = 40.0f; p.chorusMix = 30.0f;
        p.reverbMix = 38.0f; p.reverbDecay = 2.8f; p.reverbPreDelay = 32.0f;
        p.eqHpfFreq = 240.0f; p.eqLpfFreq = 4500.0f;
        p.ducking = 55.0f; p.dryWet = 42.0f; p.width = 120.0f;
    });

    // 20. Weeknd 80s Hall
    add("Weeknd 80s Hall", "Voces", [](PluginParams& p) {
        p.delayType = 1; p.syncDiv = 2; p.grainMs = 160.0f; p.density = 46.0f; p.feedback = 34.0f;
        p.chorusRate = 0.65f; p.chorusDepth = 55.0f; p.chorusMix = 40.0f;
        p.reverbMix = 48.0f; p.reverbDecay = 5.2f; p.reverbPreDelay = 55.0f;
        p.eqHpfFreq = 160.0f; p.eqHighGain = 2.0f;
        p.ducking = 50.0f; p.compMode = 1; p.compPeak = 52.0f; p.compMix = 35.0f;
        p.dryWet = 40.0f; p.width = 130.0f;
    });

    // 21. Mora Reverse Vocal
    add("Mora Reverse Vocal", "Voces", [](PluginParams& p) {
        p.delayType = 1; p.syncDiv = 1; p.reverse = 85.0f; p.grainMs = 125.0f; p.density = 62.0f; p.feedback = 44.0f;
        p.reverbMix = 40.0f; p.reverbDecay = 3.2f; p.reverbReverse = true;
        p.eqHpfFreq = 180.0f; p.eqLpfFreq = 10000.0f;
        p.ducking = 60.0f; p.dryWet = 42.0f; p.width = 122.0f;
    });

    // 22. SZA Intimate Plate
    add("SZA Intimate Plate", "Voces", [](PluginParams& p) {
        p.delayType = 1; p.syncDiv = 0; p.grainMs = 85.0f; p.density = 34.0f; p.feedback = 20.0f;
        p.saturator = 2.5f; p.colorTimbre = 38.0f;
        p.reverbMix = 36.0f; p.reverbDecay = 1.4f; p.reverbPreDelay = 30.0f;
        p.eqHpfFreq = 150.0f; p.eqLpfFreq = 11500.0f;
        p.sideOnly = true; p.width = 118.0f; p.dryWet = 26.0f;
        p.compMode = 0; p.compPeak = 45.0f; p.compMakeup = 1.5f; p.compMix = 60.0f;
    });

    // 23. 1176 Slapback Radio
    add("1176 Slapback Radio", "Voces", [](PluginParams& p) {
        p.delayType = 1; p.syncDiv = 0; p.grainMs = 70.0f; p.density = 28.0f; p.feedback = 22.0f;
        p.distortion = 3.5f; p.saturator = 3.0f;
        p.foleyType = 3; p.foleyMix = 18.0f; p.foleyFollow = true;
        p.eqHpfFreq = 400.0f; p.eqMidFreq = 1200.0f; p.eqMidGain = 6.0f; p.eqMidQ = 1.4f; p.eqLpfFreq = 3200.0f;
        p.compMode = 1; p.compPeak = 70.0f; p.compMakeup = 3.0f; p.compMix = 85.0f;
        p.dryWet = 50.0f; p.width = 75.0f;
    });

    // 24. Quevedo Wide Hook
    add("Quevedo Wide Hook", "Voces", [](PluginParams& p) {
        p.delayType = 1; p.syncDiv = 2; p.grainMs = 140.0f; p.density = 48.0f; p.feedback = 38.0f;
        p.chorusRate = 0.55f; p.chorusDepth = 45.0f; p.chorusMix = 30.0f;
        p.reverbMix = 42.0f; p.reverbDecay = 3.0f; p.reverbPreDelay = 40.0f;
        p.eqHpfFreq = 160.0f; p.eqHighGain = 2.0f;
        p.width = 140.0f; p.sideOnly = true; p.ducking = 65.0f; p.dryWet = 38.0f;
        p.compMode = 1; p.compPeak = 44.0f; p.compMix = 50.0f;
    });

    // 25. Utopia Choir Swell
    add("Utopia Choir Swell", "Voces", [](PluginParams& p) {
        p.delayType = 4; p.syncDiv = 2; p.grainMs = 300.0f; p.density = 82.0f; p.spray = 55.0f; p.feedback = 54.0f;
        p.pitch = -12.0f; p.saturator = 4.0f; p.colorTimbre = 50.0f;
        p.reverbMix = 56.0f; p.reverbDecay = 5.5f; p.reverbReverse = true;
        p.eqHpfFreq = 95.0f; p.eqLpfFreq = 8500.0f;
        p.compMode = 0; p.compPeak = 45.0f; p.compMix = 60.0f;
        p.dryWet = 52.0f; p.width = 135.0f;
    });

    // 26. Telephone Dub Throw
    add("Telephone Dub Throw", "Voces", [](PluginParams& p) {
        p.delayType = 1; p.syncDiv = 3; p.grainMs = 115.0f; p.density = 42.0f; p.feedback = 74.0f;
        p.saturator = 5.5f; p.colorTimbre = 40.0f;
        p.reverbMix = 35.0f; p.reverbDecay = 2.6f; p.reverbPreDelay = 25.0f;
        p.eqHpfFreq = 350.0f; p.eqMidFreq = 1500.0f; p.eqMidGain = 3.5f; p.eqLpfFreq = 3800.0f;
        p.ducking = 42.0f; p.dryWet = 44.0f; p.width = 112.0f;
    });

    // =========================================================================
    // D. HALF-TIME & DEJA VU TEXTURES (27-34)
    // =========================================================================
    // 27. Metro Dark 1/4 Loop
    add("Metro Dark 1/4 Loop", "Half-Time", [](PluginParams& p) {
        p.htOn = true; p.htLoop = 1; p.htSpeed = 1; p.htSmooth = 20.0f; p.htBand = 75.0f; p.htMix = 100.0f;
        p.saturator = 4.2f; p.colorTimbre = 38.0f;
        p.reverbMix = 28.0f; p.reverbDecay = 2.5f; p.reverbPreDelay = 18.0f;
        p.eqHpfFreq = 65.0f; p.eqLpfFreq = 6000.0f;
        p.compMode = 0; p.compPeak = 44.0f; p.compMix = 65.0f;
        p.dryWet = 26.0f; p.width = 108.0f;
    });

    // 28. Triplet 1.5x Bounce
    add("Triplet 1.5x Bounce", "Half-Time", [](PluginParams& p) {
        p.htOn = true; p.htLoop = 1; p.htSpeed = 0; p.htSmooth = 15.0f; p.htBand = 55.0f; p.htMix = 100.0f;
        p.delayType = 0; p.syncDiv = 3; p.feedback = 32.0f;
        p.compMode = 1; p.compPeak = 52.0f; p.compMakeup = 1.5f; p.compMix = 60.0f;
        p.dryWet = 25.0f; p.width = 112.0f;
    });

    // 29. Half-Time Layer 50%
    add("Half-Time Layer 50%", "Half-Time", [](PluginParams& p) {
        p.htOn = true; p.htLoop = 0; p.htSpeed = 1; p.htSmooth = 24.0f; p.htBand = 160.0f; p.htMix = 48.0f;
        p.chorusRate = 0.5f; p.chorusDepth = 40.0f; p.chorusMix = 25.0f;
        p.eqHpfFreq = 70.0f; p.dryWet = 30.0f; p.width = 116.0f;
    });

    // 30. 1/8 Stutter Drop
    add("1/8 Stutter Drop", "Half-Time", [](PluginParams& p) {
        p.htOn = true; p.htLoop = 2; p.htSpeed = 1; p.htSmooth = 10.0f; p.htBand = 60.0f; p.htMix = 100.0f;
        p.delayType = 3; p.syncDiv = 1; p.grainMs = 80.0f; p.feedback = 36.0f;
        p.bitcrush = 18.0f; p.saturator = 3.0f;
        p.compMode = 1; p.compPeak = 58.0f; p.compMakeup = 2.0f; p.compMix = 70.0f;
        p.dryWet = 34.0f; p.width = 118.0f;
    });

    // 31. 1/16 Glitch Chop
    add("1/16 Glitch Chop", "Half-Time", [](PluginParams& p) {
        p.htOn = true; p.htLoop = 3; p.htSpeed = 1; p.htSmooth = 8.0f; p.htMix = 85.0f;
        p.delayType = 3; p.syncDiv = 0; p.chop = true; p.grainMs = 55.0f; p.density = 72.0f;
        p.spray = 20.0f; p.feedback = 42.0f; p.distortion = 2.5f;
        p.width = 125.0f; p.dryWet = 54.0f;
    });

    // 32. 4x Abyssal Drone
    add("4x Abyssal Drone", "Half-Time", [](PluginParams& p) {
        p.htOn = true; p.htLoop = 0; p.htSpeed = 2; p.htSmooth = 60.0f; p.htMix = 100.0f;
        p.delayType = 4; p.syncDiv = 2; p.grainMs = 360.0f; p.density = 78.0f; p.spray = 52.0f; p.feedback = 64.0f;
        p.reverbMix = 55.0f; p.reverbDecay = 9.0f; p.reverbPreDelay = 20.0f;
        p.eqHpfFreq = 50.0f; p.eqLpfFreq = 5800.0f;
        p.compMode = 0; p.compPeak = 45.0f; p.compMix = 60.0f;
        p.dryWet = 56.0f; p.width = 132.0f;
    });

    // 33. Reversed Half-Time
    add("Reversed Half-Time", "Half-Time", [](PluginParams& p) {
        p.htOn = true; p.htLoop = 0; p.htSpeed = 1; p.htSmooth = 22.0f; p.htMix = 80.0f;
        p.delayType = 2; p.syncDiv = 2; p.reverse = 100.0f; p.grainMs = 180.0f; p.density = 68.0f; p.feedback = 46.0f;
        p.reverbMix = 35.0f; p.reverbDecay = 3.5f; p.reverbReverse = true;
        p.eqHpfFreq = 110.0f; p.dryWet = 50.0f; p.width = 124.0f;
    });

    // 34. High-Band Slowed
    add("High-Band Slowed", "Half-Time", [](PluginParams& p) {
        p.htOn = true; p.htLoop = 1; p.htSpeed = 1; p.htSmooth = 24.0f; p.htBand = 480.0f; p.htMix = 65.0f;
        p.delayType = 0; p.syncDiv = 1; p.feedback = 34.0f;
        p.chorusRate = 0.55f; p.chorusDepth = 48.0f; p.chorusMix = 35.0f;
        p.eqHpfFreq = 75.0f; p.dryWet = 36.0f; p.width = 122.0f;
    });

    // =========================================================================
    // E. TEXTURAS GRANULARES, ACORDES & PADS (35-42)
    // =========================================================================
    // 35. Portal Micro-Grains
    add("Portal Micro-Grains", "Texturas", [](PluginParams& p) {
        p.delayType = 2; p.syncDiv = 0; p.grainMs = 35.0f; p.density = 85.0f; p.spray = 80.0f; p.feedback = 54.0f;
        p.pitch = 12.0f; p.lfoRate = 1.2f; p.lfoDepth = 55.0f; p.modSource = 0; p.modDest = 1;
        p.reverbMix = 45.0f; p.reverbDecay = 3.8f;
        p.eqHpfFreq = 140.0f; p.dryWet = 44.0f; p.width = 135.0f;
    });

    // 36. Crystallizer Reverse
    add("Crystallizer Reverse", "Texturas", [](PluginParams& p) {
        p.delayType = 0; p.syncDiv = 1; p.reverse = 100.0f; p.pitch = 12.0f; p.grainMs = 145.0f;
        p.density = 68.0f; p.spray = 28.0f; p.feedback = 58.0f;
        p.reverbMix = 40.0f; p.reverbDecay = 3.8f;
        p.eqHpfFreq = 160.0f; p.width = 135.0f; p.dryWet = 42.0f;
    });

    // 37. Microcosm Min7 Cloud
    add("Microcosm Min7 Cloud", "Texturas", [](PluginParams& p) {
        p.delayType = 2; p.syncDiv = 2; p.chord = 3; p.grainMs = 95.0f; p.density = 78.0f;
        p.spray = 65.0f; p.reverse = 50.0f; p.modPitch = 25.0f; p.feedback = 58.0f;
        p.reverbMix = 54.0f; p.reverbDecay = 5.5f; p.reverbPreDelay = 25.0f;
        p.eqHpfFreq = 100.0f; p.compMode = 0; p.compPeak = 40.0f; p.compMix = 55.0f;
        p.dryWet = 50.0f; p.width = 135.0f;
    });

    // 38. Blade Runner Brass Pad
    add("Blade Runner Brass Pad", "Texturas", [](PluginParams& p) {
        p.delayType = 4; p.syncDiv = 2; p.chord = 5; p.grainMs = 340.0f; p.density = 80.0f;
        p.spray = 55.0f; p.feedback = 62.0f; p.saturator = 5.0f; p.colorTimbre = 60.0f;
        p.chorusRate = 0.32f; p.chorusDepth = 70.0f; p.chorusMix = 50.0f;
        p.reverbMix = 62.0f; p.reverbDecay = 11.0f; p.reverbPreDelay = 30.0f;
        p.eqHpfFreq = 85.0f; p.eqLpfFreq = 9500.0f;
        p.width = 140.0f; p.dryWet = 54.0f;
    });

    // 39. Infinite Drone Bed
    add("Infinite Drone Bed", "Texturas", [](PluginParams& p) {
        p.delayType = 4; p.syncDiv = 2; p.grainMs = 440.0f; p.density = 92.0f; p.spray = 70.0f;
        p.feedback = 88.0f; p.lfoRate = 0.15f; p.lfoDepth = 52.0f; p.modSource = 0; p.modDest = 2;
        p.reverbMix = 66.0f; p.reverbDecay = 12.0f;
        p.eqHpfFreq = 75.0f; p.eqLpfFreq = 8500.0f;
        p.dryWet = 60.0f; p.width = 138.0f;
    });

    // 40. Reverse Reverb Swell
    add("Reverse Reverb Swell", "Texturas", [](PluginParams& p) {
        p.delayType = 4; p.syncDiv = 2; p.grainMs = 220.0f; p.density = 64.0f; p.spray = 35.0f; p.feedback = 38.0f;
        p.reverbMix = 75.0f; p.reverbDecay = 3.8f; p.reverbPreDelay = 10.0f; p.reverbReverse = true;
        p.ducking = 40.0f; p.eqHpfFreq = 110.0f; p.dryWet = 58.0f; p.width = 130.0f;
    });

    // 41. Detuned Rain Cloud
    add("Detuned Rain Cloud", "Texturas", [](PluginParams& p) {
        p.delayType = 2; p.syncDiv = 2; p.chord = 4; p.grainMs = 190.0f; p.density = 72.0f; p.spray = 58.0f;
        p.modPitch = 60.0f; p.vintageMod = true; p.feedback = 48.0f;
        p.foleyType = 2; p.foleyMix = 32.0f; p.foleyFollow = true;
        p.chorusRate = 0.42f; p.chorusDepth = 55.0f; p.chorusMix = 40.0f;
        p.reverbMix = 48.0f; p.reverbDecay = 4.5f;
        p.eqHpfFreq = 90.0f; p.eqLpfFreq = 8200.0f;
        p.dryWet = 48.0f; p.width = 132.0f;
    });

    // 42. Dynamic Env Texture
    add("Dynamic Env Texture", "Texturas", [](PluginParams& p) {
        p.delayType = 2; p.syncDiv = 1; p.modSource = 1; p.modDest = 2; p.lfoDepth = 65.0f;
        p.grainMs = 70.0f; p.density = 72.0f; p.spray = 90.0f; p.feedback = 46.0f;
        p.sideOnly = true; p.width = 150.0f; p.reverbMix = 35.0f; p.reverbDecay = 3.0f;
        p.eqHpfFreq = 120.0f; p.compMode = 0; p.compPeak = 42.0f; p.compMix = 55.0f;
        p.dryWet = 46.0f;
    });

    // =========================================================================
    // F. RITMICO, LO-FI, GRIT & EXPERIMENTAL (43-50)
    // =========================================================================
    // 43. Dub Tape Feedback
    add("Dub Tape Feedback", "Lo-Fi & Grit", [](PluginParams& p) {
        p.delayType = 3; p.syncDiv = 3; p.grainMs = 110.0f; p.density = 40.0f; p.feedback = 82.0f;
        p.saturator = 6.0f; p.vintageMod = true; p.colorTimbre = 48.0f;
        p.reverbMix = 28.0f; p.reverbDecay = 2.4f;
        p.eqHpfFreq = 140.0f; p.eqMidFreq = 950.0f; p.eqMidGain = 4.0f; p.eqLpfFreq = 5500.0f;
        p.compMode = 1; p.compPeak = 55.0f; p.compMix = 60.0f;
        p.dryWet = 42.0f; p.width = 122.0f;
    });

    // 44. Chopped 1/16 Gate
    add("Chopped 1/16 Gate", "Lo-Fi & Grit", [](PluginParams& p) {
        p.delayType = 3; p.chop = true; p.syncDiv = 0; p.grainMs = 65.0f; p.density = 64.0f;
        p.spray = 15.0f; p.feedback = 58.0f;
        p.reverbMix = 34.0f; p.reverbDecay = 2.4f;
        p.ducking = 40.0f; p.width = 145.0f; p.eqHpfFreq = 110.0f; p.dryWet = 48.0f;
    });

    // 45. J Dilla Dusty Vinyl
    add("J Dilla Dusty Vinyl", "Lo-Fi & Grit", [](PluginParams& p) {
        p.delayType = 0; p.syncDiv = 1; p.grainMs = 100.0f; p.density = 30.0f; p.feedback = 20.0f;
        p.bitcrush = 22.0f; p.foleyType = 0; p.foleyMix = 55.0f; p.foleyFollow = true;
        p.vintageMod = true; p.modPitch = 40.0f; p.saturator = 5.2f; p.colorTimbre = 50.0f;
        p.eqHpfFreq = 70.0f; p.eqLpfFreq = 5200.0f;
        p.compMode = 0; p.compPeak = 62.0f; p.compMakeup = 2.5f; p.compMix = 80.0f;
        p.dryWet = 48.0f; p.width = 98.0f;
    });

    // 46. VHS Tracking Flutter
    add("VHS Tracking Flutter", "Lo-Fi & Grit", [](PluginParams& p) {
        p.delayType = 2; p.syncDiv = 1; p.grainMs = 135.0f; p.density = 46.0f; p.feedback = 32.0f;
        p.foleyType = 1; p.foleyMix = 35.0f; p.foleyFollow = true;
        p.modPitch = 75.0f; p.lfoRate = 1.8f; p.lfoDepth = 38.0f; p.modSource = 0; p.modDest = 0;
        p.vintageMod = true; p.distortion = 2.8f; p.saturator = 3.5f;
        p.chorusRate = 0.9f; p.chorusDepth = 65.0f; p.chorusMix = 45.0f;
        p.eqHpfFreq = 85.0f; p.eqLpfFreq = 4800.0f;
        p.dryWet = 52.0f; p.width = 110.0f;
    });

    // 47. Yeezus Post-Reverb Grit
    add("Yeezus Post-Reverb Grit", "Lo-Fi & Grit", [](PluginParams& p) {
        p.fxOrder = 1; // POST
        p.delayType = 3; p.syncDiv = 0; p.grainMs = 75.0f; p.density = 54.0f; p.feedback = 46.0f;
        p.distortion = 7.0f; p.saturator = 6.5f; p.bitcrush = 50.0f;
        p.reverbMix = 35.0f; p.reverbDecay = 2.2f;
        p.eqHpfFreq = 95.0f; p.eqMidFreq = 1400.0f; p.eqMidGain = 4.5f; p.eqLpfFreq = 9500.0f;
        p.compMode = 1; p.compPeak = 85.0f; p.compMakeup = 2.0f; p.compMix = 80.0f;
        p.dryWet = 46.0f; p.outputDb = -1.5f;
    });

    // 48. 8-Bit Gameboy Echo
    add("8-Bit Gameboy Echo", "Lo-Fi & Grit", [](PluginParams& p) {
        p.delayType = 3; p.syncDiv = 0; p.grainMs = 48.0f; p.density = 56.0f; p.feedback = 44.0f;
        p.bitcrush = 78.0f; p.pitch = 12.0f; p.reverse = 20.0f;
        p.reverbMix = 18.0f; p.reverbDecay = 1.1f;
        p.eqHpfFreq = 180.0f; p.eqLpfFreq = 8500.0f;
        p.dryWet = 42.0f; p.width = 120.0f;
    });

    // 49. Analog Self-Oscillate
    add("Analog Self-Oscillate", "Lo-Fi & Grit", [](PluginParams& p) {
        p.delayType = 2; p.syncDiv = 1; p.grainMs = 155.0f; p.density = 62.0f; p.spray = 35.0f;
        p.feedback = 108.0f; p.saturator = 5.5f;
        p.lfoRate = 3.2f; p.lfoDepth = 60.0f; p.modSource = 0; p.modDest = 2;
        p.reverbMix = 32.0f; p.reverbDecay = 3.2f;
        p.eqHpfFreq = 120.0f; p.eqLpfFreq = 7500.0f;
        p.compMode = 1; p.compPeak = 68.0f; p.compMix = 75.0f;
        p.dryWet = 35.0f; p.outputDb = -1.0f;
    });

    // 50. Kanye Soul Chop 1/8
    add("Kanye Soul Chop 1/8", "Lo-Fi & Grit", [](PluginParams& p) {
        p.htOn = true; p.htSpeed = 0; p.htLoop = 2; p.htSmooth = 18.0f; p.htBand = 110.0f; p.htMix = 40.0f;
        p.delayType = 0; p.syncDiv = 1; p.pitch = 12.0f; p.grainMs = 120.0f; p.density = 44.0f; p.feedback = 28.0f;
        p.saturator = 4.8f; p.colorTimbre = 48.0f;
        p.foleyType = 0; p.foleyMix = 30.0f; p.foleyFollow = true;
        p.reverbMix = 22.0f; p.reverbDecay = 1.4f;
        p.eqHpfFreq = 85.0f; p.eqLpfFreq = 9200.0f;
        p.compMode = 0; p.compPeak = 50.0f; p.compMakeup = 2.0f; p.compMix = 75.0f;
        p.dryWet = 34.0f; p.width = 112.0f;
    });

    return list;
}

// Intelligent Musical Randomizer with strict studio safety guardrails
inline PluginParams randomizeMusical(const PluginParams& current, bool lockMixAndOut, uint32_t seed) noexcept {
    FastRng rng;
    rng.seed(seed);
    auto rf = [&](float lo, float hi) { return lo + rng.nextFloat01() * (hi - lo); };
    auto ri = [&](int lo, int hi) { return lo + static_cast<int>(rng.nextU32() % static_cast<uint32_t>(hi - lo + 1)); };
    auto chance = [&](float prob) { return rng.nextFloat01() < prob; };

    PluginParams p = current;
    p.power = true;
    p.freeze = false;
    p.tapeStop = false;

    // Half-Time (controlled 28% probability)
    p.htOn = chance(0.28f);
    p.htLoop = ri(0, 3);
    p.htSpeed = chance(0.75f) ? 1 : ri(0, 2);
    p.htSmooth = rf(12.0f, 45.0f);
    p.htBand = chance(0.55f) ? rf(80.0f, 350.0f) : 20.0f;
    p.htMix = p.htOn ? rf(40.0f, 100.0f) : 100.0f;

    // Delay & Granular
    p.delayType = ri(0, 4);
    p.syncDiv = ri(0, 3);
    p.reverse = chance(0.45f) ? rf(15.0f, 100.0f) : 0.0f;
    p.grainMs = rf(45.0f, 320.0f);
    p.density = rf(30.0f, 82.0f);
    p.spray = rf(0.0f, 75.0f);
    p.feedback = rf(15.0f, 82.0f); // Safety cap (< 95%)
    p.chop = chance(0.18f);

    // Color & Texture (never combines max feedback + max dist + max bitcrush)
    p.saturator = rf(0.5f, 6.2f);
    p.distortion = chance(0.28f) ? rf(0.5f, 4.5f) : 0.0f;
    p.bitcrush = (p.distortion < 2.5f && chance(0.25f)) ? rf(10.0f, 48.0f) : 0.0f;
    p.foleyType = ri(0, 3);
    p.foleyMix = chance(0.35f) ? rf(12.0f, 42.0f) : 0.0f;
    p.foleyFollow = true;
    p.colorTimbre = rf(15.0f, 75.0f);
    p.fxOrder = (p.distortion > 2.0f && chance(0.25f)) ? 1 : 0;

    // Pitch & Modulation
    static constexpr float kMusicalPitches[7] = { -12.0f, -7.0f, 0.0f, 0.0f, 0.0f, 7.0f, 12.0f };
    p.pitch = kMusicalPitches[ri(0, 6)];
    p.chord = chance(0.32f) ? ri(1, 5) : 0;
    p.modPitch = chance(0.55f) ? rf(5.0f, 48.0f) : 0.0f;
    p.vintageMod = chance(0.55f);
    p.lfoRate = rf(0.15f, 3.5f);
    p.lfoDepth = chance(0.42f) ? rf(10.0f, 52.0f) : 0.0f;
    p.modSource = chance(0.25f) ? 1 : 0;
    p.modDest = ri(0, 2);

    // Chorus & Reverb
    p.chorusRate = rf(0.2f, 1.4f);
    p.chorusDepth = rf(20.0f, 65.0f);
    p.chorusMix = chance(0.55f) ? rf(15.0f, 52.0f) : 0.0f;

    p.reverbMix = chance(0.75f) ? rf(15.0f, 58.0f) : 0.0f;
    p.reverbDecay = rf(1.0f, 6.8f);
    p.reverbPreDelay = rf(8.0f, 55.0f);
    p.reverbReverse = chance(0.22f);

    // Musical 5-Band EQ
    p.eqOn = true;
    p.eqHpfFreq = rf(55.0f, 220.0f);
    p.eqLowFreq = rf(80.0f, 180.0f);
    p.eqLowGain = rf(-3.5f, 3.0f);
    p.eqMidFreq = rf(500.0f, 2400.0f);
    p.eqMidGain = rf(-3.5f, 3.5f);
    p.eqMidQ = rf(0.7f, 2.2f);
    p.eqHighFreq = rf(4000.0f, 9500.0f);
    p.eqHighGain = rf(-4.0f, 3.5f);
    p.eqLpfFreq = rf(4200.0f, 18000.0f);

    p.ducking = chance(0.55f) ? rf(15.0f, 55.0f) : 0.0f;
    p.width = rf(95.0f, 140.0f);
    p.sideOnly = chance(0.14f);

    // Analog Comp
    p.compMode = ri(0, 1);
    p.compPeak = chance(0.65f) ? rf(25.0f, 62.0f) : 0.0f;
    p.compMakeup = (p.compPeak > 20.0f) ? rf(0.5f, 2.5f) : 0.0f;
    p.compMix = (p.compPeak > 20.0f) ? rf(35.0f, 80.0f) : 0.0f;
    p.compScHpf = true;

    if (!lockMixAndOut) {
        p.dryWet = rf(28.0f, 62.0f);
        p.outputDb = 0.0f;
    }
    return p;
}

} // namespace oscillo
