#pragma once
#include <JuceHeader.h>
#include "../PluginProcessor.h"
#include <array>

namespace oscillo_ui {

class CrtOscilloscope : public juce::Component {
public:
    explicit CrtOscilloscope(OscilloGrainAudioProcessor& p) : processor(p) {
        drySamples.fill(0.0f);
        wetSamples.fill(0.0f);
        afterglowSamples.fill(0.0f);
    }

    void tick60Hz() {
        auto params = processor.readCurrentParams();
        const bool isPowerOn = params.power;

        // Smooth Power-Off CRT tube collapse animation (1.0 = full screen -> 0.0 = off)
        if (isPowerOn) {
            powerAnim = std::min(1.0f, powerAnim + 0.09f);
        } else {
            powerAnim = std::max(0.0f, powerAnim - 0.065f);
        }

        processor.engine.scope.copyLatest(drySamples.data(), wetSamples.data(), kBufLen);

        // Phosphor persistence decay
        for (size_t i = 0; i < kBufLen; ++i) {
            afterglowSamples[i] = afterglowSamples[i] * 0.72f + wetSamples[i] * 0.28f;
        }

        // Update grain phosphor spark phase
        animPhase += 0.08f;
        repaint();
    }

    float getPowerAnim() const noexcept { return powerAnim; }

    void paint(juce::Graphics& g) override {
        const auto full = getLocalBounds().toFloat();
        auto params = processor.readCurrentParams();

        // Recessed dark metallic bezel
        g.setColour(juce::Colour(0xFF3A3934));
        g.fillRoundedRectangle(full, 10.0f);
        g.setColour(juce::Colour(0xFF1D1D1A));
        g.fillRoundedRectangle(full.reduced(4.0f), 8.0f);

        const auto screen = full.reduced(9.0f);
        g.saveState();
        juce::Path clipPath;
        clipPath.addRoundedRectangle(screen, 7.0f);
        g.reduceClipRegion(clipPath);

        // Freeze cold cyan/green outer glow inside glass
        juce::Colour bgCenter = params.freeze ? juce::Colour(0xFF0A2E2A) : juce::Colour(0xFF0B291B);
        juce::Colour bgEdge = juce::Colour(0xFF030B07);
        if (powerAnim < 0.02f) {
            bgCenter = juce::Colour(0xFF080C0A);
            bgEdge = juce::Colour(0xFF030504);
        }
        juce::ColourGradient crtBg(bgCenter, screen.getCentre(), bgEdge, screen.getTopLeft(), true);
        g.setGradientFill(crtBg);
        g.fillRect(screen);

        if (powerAnim > 0.01f) {
            // Etched CRT graticule (10x8 divisions + center tick marks)
            g.setColour(juce::Colour(0xFF1F6642).withAlpha(0.45f * powerAnim));
            for (int i = 1; i < 10; ++i) {
                const float x = screen.getX() + screen.getWidth() * (static_cast<float>(i) / 10.0f);
                g.drawLine(x, screen.getY(), x, screen.getBottom(), (i == 5) ? 1.2f : 0.7f);
            }
            for (int j = 1; j < 8; ++j) {
                const float y = screen.getY() + screen.getHeight() * (static_cast<float>(j) / 8.0f);
                g.drawLine(screen.getX(), y, screen.getRight(), y, (j == 4) ? 1.2f : 0.7f);
            }
            // Center axis fine subdivision ticks
            const float cx = screen.getCentreX(), cy = screen.getCentreY();
            for (int i = 0; i <= 40; ++i) {
                const float x = screen.getX() + screen.getWidth() * (static_cast<float>(i) / 40.0f);
                g.drawLine(x, cy - 3.0f, x, cy + 3.0f, 0.7f);
            }
            for (int j = 0; j <= 32; ++j) {
                const float y = screen.getY() + screen.getHeight() * (static_cast<float>(j) / 32.0f);
                g.drawLine(cx - 3.0f, y, cx + 3.0f, y, 0.7f);
            }

            // Realistic CRT Power-Off collapse transform
            float scaleY = 1.0f, scaleX = 1.0f;
            if (powerAnim < 1.0f) {
                if (powerAnim > 0.35f) {
                    scaleY = (powerAnim - 0.35f) / 0.65f;
                } else {
                    scaleY = 0.02f;
                    scaleX = powerAnim / 0.35f;
                }
            }

            const float intens = juce::jlimit(0.15f, 1.0f, params.intens * 0.01f);
            const float focus = juce::jlimit(0.0f, 1.0f, params.focus * 0.01f);
            const float beamWidth = juce::jmap(focus, 0.0f, 1.0f, 3.8f, 1.15f);
            const float satBoost = (params.saturator + params.distortion) * 0.05f;
            const float crushAmt = params.bitcrush * 0.01f;
            const float tapeSpd = processor.engine.telemetry.tapeSpeed.load(std::memory_order_relaxed);
            const float crackle = processor.engine.telemetry.crackleEnergy.load(std::memory_order_relaxed);
            const int activeGrains = processor.engine.telemetry.activeGrains.load(std::memory_order_relaxed);

            // Find zero-crossing trigger for stable waveform
            size_t trig = 64;
            for (size_t i = 64; i < kBufLen - kDrawPoints - 1; ++i) {
                if (wetSamples[i - 1] <= 0.0f && wetSamples[i] > 0.0f) {
                    trig = i;
                    break;
                }
            }

            const auto mapSample = [&](float s, size_t idx) -> juce::Point<float> {
                // Visual bitcrush staircase quantization
                if (crushAmt > 0.05f) {
                    const float steps = juce::jmap(crushAmt, 0.0f, 1.0f, 32.0f, 4.0f);
                    s = std::round(s * steps) / steps;
                }
                // Tape stop slows & drops wave amplitude visually
                s *= (0.15f + 0.85f * tapeSpd);
                // Vinyl/static crackle micro jitter
                if (crackle > 0.05f && ((idx * 37u) % 19u == 0u)) {
                    s += ((idx & 1u) ? 1.0f : -1.0f) * crackle * 0.22f;
                }
                const float normX = static_cast<float>(idx) / static_cast<float>(kDrawPoints - 1);
                const float px = cx + (normX - 0.5f) * screen.getWidth() * scaleX;
                const float py = cy - juce::jlimit(-0.92f, 0.92f, s * 1.15f) * (screen.getHeight() * 0.44f) * scaleY;
                return { px, py };
            };

            juce::Path dryPath, glowPath, wetPath;
            for (size_t i = 0; i < kDrawPoints; ++i) {
                const size_t si = (trig + i) % kBufLen;
                const auto pDry = mapSample(drySamples[si], i);
                const auto pGlow = mapSample(afterglowSamples[si], i);
                const auto pWet = mapSample(wetSamples[si], i);
                if (i == 0) {
                    dryPath.startNewSubPath(pDry);
                    glowPath.startNewSubPath(pGlow);
                    wetPath.startNewSubPath(pWet);
                } else {
                    dryPath.lineTo(pDry);
                    glowPath.lineTo(pGlow);
                    wetPath.lineTo(pWet);
                }
            }

            const juce::Colour phosBase = params.freeze ? juce::Colour(0xFF42FFD2) : juce::Colour(0xFF3CFF8C);

            // Reverse echo ghost trail
            if (params.reverse > 5.0f && powerAnim > 0.5f) {
                juce::Path revPath;
                for (size_t i = 0; i < kDrawPoints; i += 2) {
                    const size_t ri = (trig + (kDrawPoints - 1 - i)) % kBufLen;
                    const auto pt = mapSample(wetSamples[ri] * 0.65f, i);
                    if (i == 0) revPath.startNewSubPath(pt);
                    else revPath.lineTo(pt);
                }
                g.setColour(phosBase.withAlpha(0.18f * (params.reverse * 0.01f) * intens));
                g.strokePath(revPath, juce::PathStrokeType(1.4f));
            }

            // Dim dry signal reference
            g.setColour(phosBase.withAlpha(0.17f * intens));
            g.strokePath(dryPath, juce::PathStrokeType(1.0f));

            // Phosphor persistence afterglow bloom
            g.setColour(phosBase.withAlpha(0.24f * intens));
            g.strokePath(glowPath, juce::PathStrokeType(beamWidth + 4.5f + satBoost * 3.0f, juce::PathStrokeType::curved));
            g.setColour(phosBase.withAlpha(0.45f * intens));
            g.strokePath(wetPath, juce::PathStrokeType(beamWidth + 2.0f + satBoost * 1.5f, juce::PathStrokeType::curved));

            // Bright core beam
            g.setColour(juce::Colour(0xFFD8FFE9).withAlpha(0.95f * intens));
            g.strokePath(wetPath, juce::PathStrokeType(beamWidth, juce::PathStrokeType::curved));

            // Granular floating phosphor micro-sparks
            if (activeGrains > 0 && powerAnim > 0.6f) {
                const int sparks = std::min(28, activeGrains + static_cast<int>(params.spray * 0.2f));
                for (int s = 0; s < sparks; ++s) {
                    const float t = static_cast<float>(s) * 1.618f + animPhase * (params.freeze ? 0.25f : 1.0f);
                    const float sx = screen.getX() + std::fmod(std::fabs(std::sin(t * 2.1f) * 437.5f), 1.0f) * screen.getWidth();
                    const float spreadY = (0.12f + params.spray * 0.003f) * screen.getHeight();
                    const float sy = cy + std::sin(t * 3.7f) * spreadY * scaleY;
                    g.setColour(phosBase.withAlpha(0.55f * intens));
                    g.fillEllipse(sx - 1.5f, sy - 1.5f, 3.0f, 3.0f);
                }
            }

            // Bright collapse dot near power-off end
            if (powerAnim < 0.35f) {
                const float r = 3.0f + (powerAnim / 0.35f) * 9.0f;
                g.setColour(juce::Colour(0xFFE0FFF0).withAlpha(powerAnim * 2.8f));
                g.fillEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f);
            }

            // Interactive XY Pad Reticle overlay
            if (params.xyPadOn && powerAnim > 0.8f) {
                const float rx = screen.getX() + params.xyX * screen.getWidth();
                const float ry = screen.getBottom() - params.xyY * screen.getHeight();
                g.setColour(juce::Colour(0xFF55FFAA).withAlpha(0.55f));
                g.drawLine(screen.getX(), ry, screen.getRight(), ry, 1.0f);
                g.drawLine(rx, screen.getY(), rx, screen.getBottom(), 1.0f);
                g.setColour(juce::Colour(0xFF55FFAA).withAlpha(0.25f));
                g.fillEllipse(rx - 14.0f, ry - 14.0f, 28.0f, 28.0f);
                g.setColour(juce::Colour(0xFFD9FFEE));
                g.drawEllipse(rx - 8.0f, ry - 8.0f, 16.0f, 16.0f, 1.8f);
                g.fillEllipse(rx - 2.5f, ry - 2.5f, 5.0f, 5.0f);

                g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
                g.setColour(juce::Colour(0xFF9BFFCE));
                g.drawText("XY  X:" + juce::String(static_cast<int>(params.xyX * 100)) + "%  Y:" + juce::String(static_cast<int>(params.xyY * 100)) + "%",
                           screen.reduced(6.0f).removeFromTop(14.0f), juce::Justification::topRight);
            }
        }

        // Subtle CRT glass reflection & vignette
        juce::ColourGradient glassSpec(juce::Colours::white.withAlpha(0.08f), screen.getTopLeft(),
                                       juce::Colours::transparentWhite, screen.getCentre(), false);
        g.setGradientFill(glassSpec);
        g.fillRect(screen);

        g.setColour(juce::Colours::black.withAlpha(0.45f));
        g.drawRoundedRectangle(screen, 7.0f, 3.0f);
        g.restoreState();
    }

    void mouseDown(const juce::MouseEvent& e) override { updateXYFromMouse(e); }
    void mouseDrag(const juce::MouseEvent& e) override { updateXYFromMouse(e); }
    void mouseUp(const juce::MouseEvent&) override {
        auto params = processor.readCurrentParams();
        if (params.xyPadOn && !params.xyHold) {
            setXY(0.5f, 0.5f);
        }
    }

private:
    void updateXYFromMouse(const juce::MouseEvent& e) {
        auto params = processor.readCurrentParams();
        if (!params.xyPadOn) return;
        const auto screen = getLocalBounds().toFloat().reduced(9.0f);
        const float nx = juce::jlimit(0.0f, 1.0f, (e.position.x - screen.getX()) / std::max(1.0f, screen.getWidth()));
        const float ny = juce::jlimit(0.0f, 1.0f, (screen.getBottom() - e.position.y) / std::max(1.0f, screen.getHeight()));
        setXY(nx, ny);
    }

    void setXY(float nx, float ny) {
        if (auto* px = processor.apvts.getParameter("xyX")) px->setValueNotifyingHost(nx);
        if (auto* py = processor.apvts.getParameter("xyY")) py->setValueNotifyingHost(ny);
    }

    static constexpr size_t kBufLen = 1024;
    static constexpr size_t kDrawPoints = 320;
    OscilloGrainAudioProcessor& processor;
    std::array<float, kBufLen> drySamples{};
    std::array<float, kBufLen> wetSamples{};
    std::array<float, kBufLen> afterglowSamples{};
    float powerAnim = 1.0f;
    float animPhase = 0.0f;
};

} // namespace oscillo_ui
