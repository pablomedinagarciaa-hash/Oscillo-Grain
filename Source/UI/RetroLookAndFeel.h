#pragma once
#include <JuceHeader.h>
#include <functional>

namespace oscillo_ui {

// Custom vintage knob with vertical drag, double-click reset, Shift fine-tune,
// tap-to-cycle stepped selector support, and real-time retro tooltip callback
class VintageKnob : public juce::Slider {
public:
    VintageKnob() {
        setSliderStyle(juce::Slider::RotaryVerticalDrag);
        setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        setRotaryParameters(juce::MathConstants<float>::pi * 1.25f,
                            juce::MathConstants<float>::pi * 2.75f, true);
        setVelocityBasedMode(false);
        setMouseDragSensitivity(175);
    }

    void setStepChoices(juce::StringArray c) { choices = std::move(c); }
    void setUnitSuffix(const juce::String& u) { unit = u; }
    void setDefaultValue(double defVal) { setDoubleClickReturnValue(true, defVal); }
    void setAccentStyle(bool silverCap) { isSilverCap = silverCap; }

    std::function<void(const juce::String&, juce::Point<int>)> onTooltipUpdate;
    std::function<void()> onTooltipHide;

    juce::String formatCurrentValue() const {
        const double v = getValue();
        if (!choices.isEmpty()) {
            const int idx = juce::jlimit(0, choices.size() - 1, static_cast<int>(std::round(v)));
            return choices[idx];
        }
        if (unit == "Hz" && v >= 1000.0)
            return juce::String(v / 1000.0, 2) + " kHz";
        if (unit == "st")
            return (v > 0.05 ? "+" : "") + juce::String(v, 1) + " st";
        if (unit == "dB")
            return (v <= -59.5 ? "-inf" : ((v > 0.05 ? "+" : "") + juce::String(v, 1))) + " dB";
        if (unit == "s")
            return juce::String(v, 2) + " s";
        if (unit == "ms")
            return juce::String(std::round(v), 0) + " ms";
        if (unit == "%")
            return juce::String(std::round(v), 0) + "%";
        return juce::String(v, 1) + (unit.isNotEmpty() ? (" " + unit) : "");
    }

    void mouseDown(const juce::MouseEvent& e) override {
        dragDistance = 0.0f;
        setMouseDragSensitivity(e.mods.isShiftDown() ? 650 : 175);
        juce::Slider::mouseDown(e);
        emitTooltip();
    }

    void mouseDrag(const juce::MouseEvent& e) override {
        dragDistance = e.getDistanceFromDragStart();
        setMouseDragSensitivity(e.mods.isShiftDown() ? 650 : 175);
        juce::Slider::mouseDrag(e);
        emitTooltip();
    }

    void mouseUp(const juce::MouseEvent& e) override {
        juce::Slider::mouseUp(e);
        // Tap-to-cycle for stepped selector dials
        if (!choices.isEmpty() && dragDistance < 3.5f && e.getNumberOfClicks() == 1) {
            const int cur = static_cast<int>(std::round(getValue()));
            const int next = (cur + 1) % choices.size();
            setValue(static_cast<double>(next), juce::sendNotificationSync);
            emitTooltip();
        }
        if (onTooltipHide) onTooltipHide();
    }

    void mouseEnter(const juce::MouseEvent& e) override {
        juce::Slider::mouseEnter(e);
        emitTooltip();
    }

    void mouseExit(const juce::MouseEvent& e) override {
        juce::Slider::mouseExit(e);
        if (onTooltipHide) onTooltipHide();
    }

    bool getIsSilverCap() const noexcept { return isSilverCap; }
    bool isSteppedDial() const noexcept { return !choices.isEmpty(); }
    int getNumSteps() const noexcept { return choices.size(); }

private:
    void emitTooltip() {
        if (onTooltipUpdate) {
            auto p = getBounds().getCentre();
            onTooltipUpdate(getName() + ": " + formatCurrentValue(), p);
        }
    }

    juce::StringArray choices;
    juce::String unit;
    float dragDistance = 0.0f;
    bool isSilverCap = false;
};

class RetroLookAndFeel : public juce::LookAndFeel_V4 {
public:
    RetroLookAndFeel() {
        setColour(juce::TextButton::buttonColourId, juce::Colour(0xFFE7E1D3));
        setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xFF4CD97B));
        setColour(juce::TextButton::textColourOffId, juce::Colour(0xFF23221F));
        setColour(juce::TextButton::textColourOnId, juce::Colour(0xFF0E1D13));
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                          juce::Slider& slider) override {
        const auto bounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                                   static_cast<float>(width), static_cast<float>(height)).reduced(4.0f);
        const float radius = std::min(bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto centre = bounds.getCentre();
        const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

        auto* vk = dynamic_cast<VintageKnob*>(&slider);
        const bool silverCap = (vk != nullptr && vk->getIsSilverCap());
        const bool stepped = (vk != nullptr && vk->isSteppedDial());

        // Serigraphed outer tick marks
        const int ticks = stepped ? vk->getNumSteps() : 11;
        g.setColour(juce::Colour(0xFF3E3B34));
        for (int i = 0; i < ticks; ++i) {
            const float norm = (ticks > 1) ? static_cast<float>(i) / static_cast<float>(ticks - 1) : 0.5f;
            const float a = rotaryStartAngle + norm * (rotaryEndAngle - rotaryStartAngle) - juce::MathConstants<float>::halfPi;
            const float rIn = radius * 0.90f;
            const float rOut = radius * 1.06f;
            g.drawLine(centre.x + std::cos(a) * rIn, centre.y + std::sin(a) * rIn,
                       centre.x + std::cos(a) * rOut, centre.y + std::sin(a) * rOut,
                       (i == 0 || i == ticks - 1 || i == ticks / 2) ? 1.4f : 0.9f);
        }

        // Contact drop shadow
        const float kr = radius * 0.80f;
        g.setColour(juce::Colours::black.withAlpha(0.38f));
        g.fillEllipse(centre.x - kr + 1.5f, centre.y - kr + 3.0f, kr * 2.0f, kr * 2.0f);

        // Outer metallic skirt
        juce::ColourGradient skirtGrad(juce::Colour(0xFF4C4A45), centre.x - kr, centre.y - kr,
                                       juce::Colour(0xFF151513), centre.x + kr, centre.y + kr, false);
        g.setGradientFill(skirtGrad);
        g.fillEllipse(centre.x - kr, centre.y - kr, kr * 2.0f, kr * 2.0f);

        // Fluted knurling ridges around rim
        g.setColour(juce::Colours::white.withAlpha(0.08f));
        for (int i = 0; i < 18; ++i) {
            const float a = static_cast<float>(i) * (juce::MathConstants<float>::twoPi / 18.0f) + angle;
            g.drawLine(centre.x + std::cos(a) * (kr * 0.78f), centre.y + std::sin(a) * (kr * 0.78f),
                       centre.x + std::cos(a) * (kr * 0.97f), centre.y + std::sin(a) * (kr * 0.97f), 1.0f);
        }

        // Inner metallic cap
        const float cr = kr * 0.74f;
        if (silverCap) {
            juce::ColourGradient capGrad(juce::Colour(0xFFD5D1C5), centre.x - cr, centre.y - cr,
                                         juce::Colour(0xFF7B776D), centre.x + cr, centre.y + cr, false);
            g.setGradientFill(capGrad);
        } else {
            juce::ColourGradient capGrad(juce::Colour(0xFF5A5853), centre.x - cr, centre.y - cr,
                                         juce::Colour(0xFF201F1D), centre.x + cr, centre.y + cr, false);
            g.setGradientFill(capGrad);
        }
        g.fillEllipse(centre.x - cr, centre.y - cr, cr * 2.0f, cr * 2.0f);
        g.setColour(juce::Colours::white.withAlpha(0.22f));
        g.drawEllipse(centre.x - cr, centre.y - cr, cr * 2.0f, cr * 2.0f, 1.0f);

        // Crisp white pointer line
        const float pa = angle - juce::MathConstants<float>::halfPi;
        const float p0 = stepped ? -cr * 0.25f : cr * 0.12f;
        const float p1 = kr * 0.92f;
        g.setColour(silverCap ? juce::Colour(0xFF1A1917) : juce::Colour(0xFFF6F4EC));
        g.drawLine(centre.x + std::cos(pa) * p0, centre.y + std::sin(pa) * p0,
                   centre.x + std::cos(pa) * p1, centre.y + std::sin(pa) * p1, 2.3f);
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour& bg,
                              bool highlighted, bool down) override {
        auto r = b.getLocalBounds().toFloat().reduced(0.8f);
        const bool on = b.getToggleState();

        juce::Colour baseCol = on ? b.findColour(juce::TextButton::buttonOnColourId) : bg;
        if (down) baseCol = baseCol.darker(0.15f);
        else if (highlighted) baseCol = baseCol.brighter(0.08f);

        // Subtle glow when illuminated
        if (on) {
            g.setColour(baseCol.withAlpha(0.28f));
            g.fillRoundedRectangle(r.expanded(1.5f), 4.0f);
        }

        juce::ColourGradient grad(baseCol.brighter(0.14f), r.getTopLeft(),
                                  baseCol.darker(0.14f), r.getBottomLeft(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(r, 3.0f);

        g.setColour(juce::Colour(0xFF423F38));
        g.drawRoundedRectangle(r, 3.0f, 1.0f);
    }

    void drawLinearSlider(juce::Graphics& g, int x, int y, int w, int h,
                          float sliderPos, float /*minPos*/, float /*maxPos*/,
                          juce::Slider::SliderStyle style, juce::Slider& /*s*/) override {
        if (style == juce::Slider::LinearHorizontal) {
            const float cy = y + h * 0.5f;
            g.setColour(juce::Colour(0xFF282622));
            g.fillRoundedRectangle(static_cast<float>(x), cy - 2.5f, static_cast<float>(w), 5.0f, 2.0f);
            // Fader cap
            const float cw = 11.0f, ch = static_cast<float>(h) - 2.0f;
            juce::Rectangle<float> cap(sliderPos - cw * 0.5f, static_cast<float>(y) + 1.0f, cw, ch);
            g.setColour(juce::Colour(0xFF2B2A27));
            g.fillRoundedRectangle(cap, 2.0f);
            g.setColour(juce::Colour(0xFFEBE6D8));
            g.drawLine(cap.getCentreX(), cap.getY() + 2.0f, cap.getCentreX(), cap.getBottom() - 2.0f, 1.5f);
        } else {
            const float cx = x + w * 0.5f;
            g.setColour(juce::Colour(0xFF282622));
            g.fillRoundedRectangle(cx - 4.0f, static_cast<float>(y), 8.0f, static_cast<float>(h), 3.0f);
            juce::Rectangle<float> cap(cx - 8.0f, sliderPos - 6.0f, 16.0f, 12.0f);
            g.setColour(juce::Colour(0xFF44413B));
            g.fillRoundedRectangle(cap, 2.0f);
            g.setColour(juce::Colour(0xFFF2EDE0));
            g.drawLine(cap.getX() + 3.0f, cap.getCentreY(), cap.getRight() - 3.0f, cap.getCentreY(), 1.5f);
        }
    }
};

} // namespace oscillo_ui
