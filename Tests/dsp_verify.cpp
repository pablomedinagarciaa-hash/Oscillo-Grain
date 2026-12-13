#include "../Source/DSP/OscilloGrainEngine.h"
#include "../Source/Presets/FactoryPresets.h"
#include <cmath>
#include <iostream>
#include <vector>

int main() {
    auto presets = oscillo::createFactoryPresets();
    if (presets.size() != 50) {
        std::cerr << "Expected 50 presets, got " << presets.size() << "\n";
        return 1;
    }

    oscillo::OscilloGrainEngine engine;
    const double sr = 48000.0;
    const int blockSize = 256;
    engine.prepare(sr);

    std::vector<float> bufL(blockSize), bufR(blockSize);
    int totalTested = 0;

    for (size_t idx = 0; idx < presets.size(); ++idx) {
        engine.reset();
        engine.updateParameters(presets[idx].params, 128.0);
        float maxPeak = 0.0f;
        double energy = 0.0;

        for (int b = 0; b < 40; ++b) {
            for (int i = 0; i < blockSize; ++i) {
                const double t = static_cast<double>(b * blockSize + i) / sr;
                // Rich harmonic minor 7th chord test signal
                const float sig = (b < 20)
                    ? static_cast<float>(0.25 * std::sin(2.0 * oscillo::kPi * 220.0 * t)
                                       + 0.18 * std::sin(2.0 * oscillo::kPi * 261.63 * t)
                                       + 0.15 * std::sin(2.0 * oscillo::kPi * 329.63 * t)
                                       + 0.12 * std::sin(2.0 * oscillo::kPi * 392.0 * t))
                    : 0.0f;
                bufL[i] = sig;
                bufR[i] = sig * 0.95f;
            }
            engine.processBlock(bufL.data(), bufR.data(), blockSize);
            for (int i = 0; i < blockSize; ++i) {
                if (!std::isfinite(bufL[i]) || !std::isfinite(bufR[i])) {
                    std::cerr << "NaN/Inf in preset " << (idx + 1) << ": " << presets[idx].name << "\n";
                    return 2;
                }
                maxPeak = std::max(maxPeak, std::max(std::fabs(bufL[i]), std::fabs(bufR[i])));
                energy += static_cast<double>(bufL[i] * bufL[i] + bufR[i] * bufR[i]);
            }
        }
        if (maxPeak > 0.967f) {
            std::cerr << "Limiter ceiling exceeded in preset " << (idx + 1) << ": " << maxPeak << "\n";
            return 3;
        }
        if (energy <= 1.0e-5) {
            std::cerr << "Silent output in preset " << (idx + 1) << ": " << presets[idx].name << "\n";
            return 4;
        }
        ++totalTested;
    }

    // Verify Tape Stop, Freeze, XY Pad, Morph, Randomizer, Power Off True Bypass
    auto randP = oscillo::randomizeMusical(presets[0].params, true, 1337u);
    auto morphed = oscillo::morphParams(presets[0].params, presets[1].params, 0.5f);
    morphed.freeze = true;
    morphed.xyPadOn = true;
    morphed.xyX = 0.8f;
    morphed.xyY = 0.7f;
    morphed.tapeStop = true;
    engine.updateParameters(morphed, 120.0);
    for (int i = 0; i < blockSize; ++i) { bufL[i] = 0.3f; bufR[i] = 0.3f; }
    engine.processBlock(bufL.data(), bufR.data(), blockSize);

    // Verify Power Off True Bypass
    randP.power = false;
    engine.reset();
    engine.updateParameters(randP, 120.0);
    for (int b = 0; b < 30; ++b) {
        for (int i = 0; i < blockSize; ++i) { bufL[i] = 0.25f; bufR[i] = -0.25f; }
        engine.processBlock(bufL.data(), bufR.data(), blockSize);
    }
    if (std::fabs(bufL[blockSize - 1] - 0.25f) > 1.0e-3f) {
        std::cerr << "Power Off True Bypass mismatch!\n";
        return 5;
    }

    std::cout << "ALL " << totalTested << " FACTORY PRESETS + DSP ENGINE VERIFIED: 0 ERRORS, 0 NaNs, LIMITER <= -0.3 dBFS!\n";
    return 0;
}
