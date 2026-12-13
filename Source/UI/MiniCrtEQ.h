#pragma once
#include <JuceHeader.h>
#include "../PluginProcessor.h"
#include "../DSP/ParametricEQ.h"
#include <array>

namespace oscillo_ui {

class MiniCrtEQ : public juce::Component {
public:
    explicit MiniCrtEQ(OscilloGrainAudioProcessor& p)
        : processor(p), fft(9), window(kFftSize, juce::dsp::WindowingFunction<float>::hann) {
        fftData.fill(0.0f);
        spectrumSmooth.fill(-80.0f);
    }

    void tick60Hz() {
        std::array<float, kFftSize> latest{};
        processor.engine.scope.copyLatest(nullptr, latest.data(), kFftSize);
        std::copy(latest.begin(), latest.end(), fftData.begin());
        std::fill(fftData.begin() + kFftSize, fftData.end(), 0.0f);
        window.multiplyWithWindowingTable(fftData.data(), kFftSize);
        fft.performFrequencyOnlyForwardTransform(fftData.data());

        for (size_t i = 0; i < kFftSize / 2; ++i) {
            const float mag = fftData[i] / (static_cast<float>(kFftSize) * 0.25f);
            const float db = juce::jlimit(-72.0f, 6.0f, 20.0f * std::log10(std::max(mag, 1.0e-5f)));
            if (db > spectrumSmooth[i]) spectrumSmooth[i] = spectrumSmooth[i] * 0.45f + db * 0.55f;
            else spectrumSmooth[i] = spectrumSmooth[i] * 0.88f + db * 0.12f;
        }
        repaint();
    }

    void paint(juce::Graphics& g) override {
        const auto full = getLocalBounds().toFloat();
        auto params = processor.readCurrentParams();
        const bool pwr = params.power;

        g.setColour(juce::Colour(0xFF3A3934));
        g.fillRoundedRectangle(full, 6.0f);
        const auto s = full.reduced(4.0f);

        g.saveState();
        juce::Path clip;
        clip.addRoundedRectangle(s, 4.0f);
        g.reduceClipRegion(clip);

        g.setColour(pwr ? juce::Colour(0xFF071F14) : juce::Colour(0xFF060807));
        g.fillRect(s);

        if (!pwr) {
            g.restoreState();
            return;
        }

        // Logarithmic frequency grid (20Hz, 100Hz, 500Hz, 1k, 5k, 20k)
        static constexpr double kGridFreqs[6] = { 20.0, 100.0, 500.0, 1000.0, 5000.0, 20000.0 };
        g.setColour(juce::Colour(0xFF1A5A3A).withAlpha(0.45f));
        for (double f : kGridFreqs) {
            const float x = freqToX(f, s);
            g.drawLine(x, s.getY(), x, s.getBottom(), 0.7f);
        }
        // Horizontal dB lines (-18, -9, 0, +9, +18)
        for (float db : { -18.0f, -9.0f, 0.0f, 9.0f, 18.0f }) {
            const float y = dbToY(db, s);
            g.drawLine(s.getX(), y, s.getRight(), y, (db == 0.0f) ? 1.1f : 0.6f);
        }

        // 60 FPS FFT Real Spectrum fill
        const double sr = processor.getLastKnownSampleRate();
        juce::Path specPath;
        specPath.startNewSubPath(s.getBottomLeft());
        for (size_t bin = 1; bin < kFftSize / 2; ++bin) {
            const double freq = (static_cast<double>(bin) * sr) / static_cast<double>(kFftSize);
            if (freq < 20.0 || freq > 20000.0) continue;
            const float x = freqToX(freq, s);
            const float normDb = juce::jmap(spectrumSmooth[bin], -72.0f, 0.0f, 0.0f, 1.0f);
            const float y = s.getBottom() - juce::jlimit(0.0f, 1.0f, normDb) * s.getHeight() * 0.92f;
            specPath.lineTo(x, y);
        }
        specPath.lineTo(s.getBottomRight());
        specPath.closeSubPath();
        g.setColour(juce::Colour(0xFF2FE885).withAlpha(0.18f));
        g.fillPath(specPath);

        // 5-Band Parametric EQ Curve
        const float eqAlpha = params.eqOn ? 1.0f : 0.3f;
        juce::Path eqPath;
        const int steps = 110;
        for (int i = 0; i <= steps; ++i) {
            const float norm = static_cast<float>(i) / static_cast<float>(steps);
            const double freq = xToFreq(s.getX() + norm * s.getWidth(), s);
            const double db = oscillo::ParametricEQ::computeCurveDb(
                freq, sr,
                params.eqHpfFreq, params.eqLowFreq, params.eqLowGain,
                params.eqMidFreq, params.eqMidGain, params.eqMidQ,
                params.eqHighFreq, params.eqHighGain, params.eqLpfFreq);
            const float x = s.getX() + norm * s.getWidth();
            const float y = dbToY(static_cast<float>(db), s);
            if (i == 0) eqPath.startNewSubPath(x, y);
            else eqPath.lineTo(x, y);
        }

        g.setColour(juce::Colour(0xFF39FF92).withAlpha(0.28f * eqAlpha));
        g.strokePath(eqPath, juce::PathStrokeType(4.5f));
        g.setColour(juce::Colour(0xFFC4FFE0).withAlpha(0.95f * eqAlpha));
        g.strokePath(eqPath, juce::PathStrokeType(1.6f));

        // 5 Luminous Interactive Nodes
        auto nodes = getNodePositions(params, s);
        for (int i = 0; i < 5; ++i) {
            const bool sel = (i == activeNode || i == hoverNode);
            const float r = sel ? 5.5f : 4.2f;
            g.setColour(juce::Colour(0xFF3CFF8C).withAlpha((sel ? 0.55f : 0.25f) * eqAlpha));
            g.fillEllipse(nodes[i].x - r - 3.0f, nodes[i].y - r - 3.0f, (r + 3.0f) * 2.0f, (r + 3.0f) * 2.0f);
            g.setColour(juce::Colour(0xFFD8FFE9).withAlpha(eqAlpha));
            g.fillEllipse(nodes[i].x - r, nodes[i].y - r, r * 2.0f, r * 2.0f);
        }

        // Tiny frequency axis legend
        g.setFont(juce::Font(juce::FontOptions(8.5f, juce::Font::plain)));
        g.setColour(juce::Colour(0xFF66C994).withAlpha(0.75f));
        g.drawText("100", static_cast<int>(freqToX(100.0, s)) - 12, static_cast<int>(s.getBottom()) - 11, 24, 10, juce::Justification::centred);
        g.drawText("1k", static_cast<int>(freqToX(1000.0, s)) - 10, static_cast<int>(s.getBottom()) - 11, 20, 10, juce::Justification::centred);
        g.drawText("5k", static_cast<int>(freqToX(5000.0, s)) - 10, static_cast<int>(s.getBottom()) - 11, 20, 10, juce::Justification::centred);

        // Retro Tooltip inside Mini CRT while hovering/dragging a node
        if (activeNode >= 0 || hoverNode >= 0) {
            const int n = (activeNode >= 0) ? activeNode : hoverNode;
            juce::String txt;
            if (n == 0) txt = "HPF " + fmtHz(params.eqHpfFreq);
            else if (n == 1) txt = "LOW " + fmtHz(params.eqLowFreq) + " " + fmtDb(params.eqLowGain);
            else if (n == 2) txt = "MID " + fmtHz(params.eqMidFreq) + " " + fmtDb(params.eqMidGain) + " Q:" + juce::String(params.eqMidQ, 1);
            else if (n == 3) txt = "HIGH " + fmtHz(params.eqHighFreq) + " " + fmtDb(params.eqHighGain);
            else txt = "LPF " + fmtHz(params.eqLpfFreq);

            g.setColour(juce::Colour(0xDD071D12));
            g.fillRoundedRectangle(s.getX() + 4.0f, s.getY() + 3.0f, 138.0f, 14.0f, 3.0f);
            g.setColour(juce::Colour(0xFF9EFFCA));
            g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
            g.drawText(txt, static_cast<int>(s.getX() + 7.0f), static_cast<int>(s.getY() + 3.0f), 134, 14, juce::Justification::centredLeft);
        }

        g.setColour(juce::Colours::black.withAlpha(0.5f));
        g.drawRoundedRectangle(s, 4.0f, 1.5f);
        g.restoreState();
    }

    void mouseMove(const juce::MouseEvent& e) override {
        hoverNode = findClosestNode(e.position);
        repaint();
    }

    void mouseExit(const juce::MouseEvent&) override {
        hoverNode = -1;
        repaint();
    }

    void mouseDown(const juce::MouseEvent& e) override {
        activeNode = findClosestNode(e.position);
        dragStartY = e.position.y;
        dragStartQ = processor.readCurrentParams().eqMidQ;
    }

    void mouseDrag(const juce::MouseEvent& e) override {
        if (activeNode < 0) return;
        const auto s = getLocalBounds().toFloat().reduced(4.0f);
        const float freq = static_cast<float>(xToFreq(e.position.x, s));
        const float db = yToDb(e.position.y, s);

        if (activeNode == 2 && e.mods.isShiftDown()) {
            const float nq = juce::jlimit(0.4f, 8.0f, dragStartQ + (dragStartY - e.position.y) * 0.04f);
            setP("eqMidQ", nq);
            return;
        }
        if (activeNode == 0) setP("eqHpfFreq", juce::jlimit(20.0f, 500.0f, freq));
        else if (activeNode == 1) { setP("eqLowFreq", juce::jlimit(50.0f, 350.0f, freq)); setP("eqLowGain", juce::jlimit(-16.0f, 18.0f, db)); }
        else if (activeNode == 2) { setP("eqMidFreq", juce::jlimit(250.0f, 5000.0f, freq)); setP("eqMidGain", juce::jlimit(-18.0f, 18.0f, db)); }
        else if (activeNode == 3) { setP("eqHighFreq", juce::jlimit(2500.0f, 14000.0f, freq)); setP("eqHighGain", juce::jlimit(-16.0f, 18.0f, db)); }
        else if (activeNode == 4) setP("eqLpfFreq", juce::jlimit(1000.0f, 20000.0f, freq));
    }

    void mouseUp(const juce::MouseEvent&) override { activeNode = -1; }

    void mouseDoubleClick(const juce::MouseEvent& e) override {
        const int n = findClosestNode(e.position);
        if (n == 0) setP("eqHpfFreq", 20.0f);
        else if (n == 1) { setP("eqLowFreq", 110.0f); setP("eqLowGain", 0.0f); }
        else if (n == 2) { setP("eqMidFreq", 1000.0f); setP("eqMidGain", 0.0f); setP("eqMidQ", 1.2f); }
        else if (n == 3) { setP("eqHighFreq", 6500.0f); setP("eqHighGain", 0.0f); }
        else if (n == 4) setP("eqLpfFreq", 20000.0f);
    }

    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override {
        const int n = findClosestNode(e.position);
        if (n == 2) {
            const float curQ = processor.readCurrentParams().eqMidQ;
            setP("eqMidQ", juce::jlimit(0.4f, 8.0f, curQ + wheel.deltaY * 1.6f));
        }
    }

private:
    void setP(const char* id, float val) {
        if (auto* param = processor.apvts.getParameter(id))
            param->setValueNotifyingHost(param->convertTo0to1(val));
    }

    static float freqToX(double f, juce::Rectangle<float> s) {
        const double norm = std::log10(juce::jlimit(20.0, 20000.0, f) / 20.0) / 3.0;
        return s.getX() + static_cast<float>(norm) * s.getWidth();
    }
    static double xToFreq(float x, juce::Rectangle<float> s) {
        const double norm = juce::jlimit(0.0, 1.0, static_cast<double>(x - s.getX()) / std::max(1.0, static_cast<double>(s.getWidth())));
        return 20.0 * std::pow(10.0, norm * 3.0);
    }
    static float dbToY(float db, juce::Rectangle<float> s) {
        const float norm = juce::jlimit(0.0f, 1.0f, (18.0f - db) / 36.0f);
        return s.getY() + norm * s.getHeight();
    }
    static float yToDb(float y, juce::Rectangle<float> s) {
        const float norm = juce::jlimit(0.0f, 1.0f, (y - s.getY()) / std::max(1.0f, s.getHeight()));
        return 18.0f - norm * 36.0f;
    }
    static juce::String fmtHz(float hz) {
        return (hz >= 1000.0f) ? (juce::String(hz / 1000.0f, 1) + "kHz") : (juce::String(static_cast<int>(hz)) + "Hz");
    }
    static juce::String fmtDb(float db) {
        return (db > 0.05f ? "+" : "") + juce::String(db, 1) + "dB";
    }

    std::array<juce::Point<float>, 5> getNodePositions(const oscillo::PluginParams& p, juce::Rectangle<float> s) const {
        return {{
            { freqToX(p.eqHpfFreq, s), dbToY(0.0f, s) },
            { freqToX(p.eqLowFreq, s), dbToY(p.eqLowGain, s) },
            { freqToX(p.eqMidFreq, s), dbToY(p.eqMidGain, s) },
            { freqToX(p.eqHighFreq, s), dbToY(p.eqHighGain, s) },
            { freqToX(p.eqLpfFreq, s), dbToY(0.0f, s) }
        }};
    }

    int findClosestNode(juce::Point<float> pt) const {
        auto params = processor.readCurrentParams();
        auto nodes = getNodePositions(params, getLocalBounds().toFloat().reduced(4.0f));
        int best = -1;
        float bestDist = 18.0f;
        for (int i = 0; i < 5; ++i) {
            const float d = pt.getDistanceFrom(nodes[i]);
            if (d < bestDist) { bestDist = d; best = i; }
        }
        return best;
    }

    static constexpr size_t kFftSize = 512;
    OscilloGrainAudioProcessor& processor;
    juce::dsp::FFT fft;
    juce::dsp::WindowingFunction<float> window;
    std::array<float, kFftSize * 2> fftData{};
    std::array<float, kFftSize / 2> spectrumSmooth{};
    int activeNode = -1;
    int hoverNode = -1;
    float dragStartY = 0.0f;
    float dragStartQ = 1.2f;
};

} // namespace oscillo_ui
