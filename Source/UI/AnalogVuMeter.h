#pragma once
#include <JuceHeader.h>
#include "../PluginProcessor.h"

namespace oscillo_ui {

class AnalogVuMeter : public juce::Component {
public:
    explicit AnalogVuMeter(OscilloGrainAudioProcessor& p) : processor(p) {}

    void tick60Hz() {
        auto params = processor.readCurrentParams();
        const float targetDb = (params.vuMode == 0)
            ? processor.engine.telemetry.vuGrDb.load(std::memory_order_relaxed)
            : processor.engine.telemetry.vuOutDb.load(std::memory_order_relaxed);
        const float eff = params.power ? targetDb : -20.0f;
        needleDb += 0.28f * (eff - needleDb);
        repaint();
    }

    void paint(juce::Graphics& g) override {
        const auto full = getLocalBounds().toFloat();
        auto params = processor.readCurrentParams();
        const bool pwr = params.power;

        // Dark metal bezel
        g.setColour(juce::Colour(0xFF282623));
        g.fillRoundedRectangle(full, 5.0f);
        const auto visor = full.reduced(4.0f);

        // Warm amber backlit vintage face
        if (pwr) {
            const float warmth = processor.engine.telemetry.warmthGlow.load(std::memory_order_relaxed);
            juce::ColourGradient bg(juce::Colour(0xFFFFD885).interpolatedWith(juce::Colour(0xFFFFB24A), warmth),
                                    visor.getCentreX(), visor.getY() + 4.0f,
                                    juce::Colour(0xFFB57B32), visor.getCentreX(), visor.getBottom(), true);
            g.setGradientFill(bg);
        } else {
            g.setColour(juce::Colour(0xFF3E3528));
        }
        g.fillRoundedRectangle(visor, 3.0f);

        const float pivotX = visor.getCentreX();
        const float pivotY = visor.getBottom() + visor.getHeight() * 0.36f;
        const float arcR = visor.getHeight() * 1.02f;
        const float startA = -0.68f;
        const float endA = 0.68f;

        // Scale arc (-20 .. 0 black, 0 .. +3 red zone)
        juce::Path scaleNormal, scaleRed;
        const float zeroNorm = 20.0f / 23.0f;
        const float zeroA = startA + zeroNorm * (endA - startA);
        scaleNormal.addCentredArc(pivotX, pivotY, arcR, arcR, 0.0f, startA, zeroA, true);
        scaleRed.addCentredArc(pivotX, pivotY, arcR, arcR, 0.0f, zeroA, endA, true);

        g.setColour(juce::Colour(0xFF2B2218));
        g.strokePath(scaleNormal, juce::PathStrokeType(1.3f));
        g.setColour(juce::Colour(0xFFB9251A));
        g.strokePath(scaleRed, juce::PathStrokeType(2.3f));

        // Scale ticks & numbers
        static constexpr float kMarks[7] = { -20.0f, -10.0f, -7.0f, -5.0f, -3.0f, 0.0f, 3.0f };
        g.setFont(juce::Font(juce::FontOptions(8.0f, juce::Font::bold)));
        for (float m : kMarks) {
            const float n = (m + 20.0f) / 23.0f;
            const float a = startA + n * (endA - startA) - juce::MathConstants<float>::halfPi;
            g.setColour(m > 0.0f ? juce::Colour(0xFFB9251A) : juce::Colour(0xFF2B2218));
            g.drawLine(pivotX + std::cos(a) * (arcR - 3.5f), pivotY + std::sin(a) * (arcR - 3.5f),
                       pivotX + std::cos(a) * (arcR + 3.5f), pivotY + std::sin(a) * (arcR + 3.5f), 1.1f);
        }

        g.setColour(juce::Colour(0xFF2B2218).withAlpha(0.85f));
        g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
        g.drawText("VU", visor.withTrimmedTop(visor.getHeight() * 0.42f).removeFromTop(14.0f), juce::Justification::centred);
        g.setFont(juce::Font(juce::FontOptions(8.0f, juce::Font::plain)));
        g.drawText(params.vuMode == 0 ? "GR" : "OUT", visor.reduced(4.0f), juce::Justification::bottomRight);

        // Animated VU Needle
        const float clamped = juce::jlimit(-20.0f, 3.0f, needleDb);
        // For GR mode, 0 dB rests right-side and deflects left on compression; for OUT mode, rises left -> right
        const float normVal = (params.vuMode == 0)
            ? juce::jlimit(0.0f, 1.0f, (20.0f + clamped) / 23.0f)
            : juce::jlimit(0.0f, 1.0f, (clamped + 20.0f) / 23.0f);
        const float na = startA + normVal * (endA - startA) - juce::MathConstants<float>::halfPi;

        g.saveState();
        g.reduceClipRegion(visor.toNearestInt());
        g.setColour(juce::Colours::black.withAlpha(0.25f));
        g.drawLine(pivotX + 1.5f, pivotY + 1.5f,
                   pivotX + std::cos(na) * (arcR + 5.0f) + 1.5f, pivotY + std::sin(na) * (arcR + 5.0f) + 1.5f, 1.6f);
        g.setColour(juce::Colour(0xFF1A1410));
        g.drawLine(pivotX, pivotY, pivotX + std::cos(na) * (arcR + 5.0f), pivotY + std::sin(na) * (arcR + 5.0f), 1.5f);
        g.restoreState();

        g.setColour(juce::Colours::black.withAlpha(0.45f));
        g.drawRoundedRectangle(visor, 3.0f, 1.2f);
    }

private:
    OscilloGrainAudioProcessor& processor;
    float needleDb = 0.0f;
};

// Segmented Real dBFS LED Bar Meter (-30 to +16 dB)
class SegmentedLedMeter : public juce::Component {
public:
    void setLevelDb(float db, bool powerOn) {
        levelDb = powerOn ? db : -60.0f;
        if (levelDb > peakDb) { peakDb = levelDb; peakHold = 30; }
        else if (peakHold > 0) --peakHold;
        else peakDb = std::max(levelDb, peakDb - 0.8f);
        repaint();
    }

    void paint(juce::Graphics& g) override {
        const auto r = getLocalBounds().toFloat();
        g.setColour(juce::Colour(0xFF171714));
        g.fillRoundedRectangle(r, 2.5f);

        const int segs = 18;
        const float gap = 2.0f;
        const float sw = (r.getWidth() - 4.0f - gap * (segs - 1)) / static_cast<float>(segs);
        const float norm = juce::jlimit(0.0f, 1.0f, (levelDb + 30.0f) / 46.0f);
        const int lit = static_cast<int>(std::round(norm * segs));
        const int peakIdx = static_cast<int>(std::round(juce::jlimit(0.0f, 1.0f, (peakDb + 30.0f) / 46.0f) * (segs - 1)));

        for (int i = 0; i < segs; ++i) {
            juce::Colour c = (i < 11) ? juce::Colour(0xFF39E67B)
                           : ((i < 15) ? juce::Colour(0xFFF5C842) : juce::Colour(0xFFE84235));
            const bool isOn = (i < lit) || (peakDb > -28.0f && i == peakIdx);
            g.setColour(isOn ? c : c.withAlpha(0.14f));
            const float sx = r.getX() + 2.0f + i * (sw + gap);
            g.fillRect(sx, r.getY() + 2.0f, sw, r.getHeight() - 4.0f);
        }
    }

private:
    float levelDb = -60.0f;
    float peakDb = -60.0f;
    int peakHold = 0;
};

} // namespace oscillo_ui
