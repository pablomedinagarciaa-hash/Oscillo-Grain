#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "UI/RetroLookAndFeel.h"
#include "UI/CrtOscilloscope.h"
#include "UI/MiniCrtEQ.h"
#include "UI/AnalogVuMeter.h"
#include "UI/PresetBrowserOverlay.h"
#include <array>

class OscilloGrainAudioProcessorEditor : public juce::AudioProcessorEditor,
                                         private juce::Timer {
public:
    explicit OscilloGrainAudioProcessorEditor(OscilloGrainAudioProcessor&);
    ~OscilloGrainAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void syncPresetUiState();
    void showTooltip(const juce::String& text, juce::Point<int> anchor);
    void hideTooltip();
    void openSaveDialog();
    void openImportExportMenu();

    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

    void configureKnob(oscillo_ui::VintageKnob& k, const juce::String& name, const juce::String& unit,
                       double defVal, const char* paramId, std::unique_ptr<SliderAtt>& att,
                       bool silver = false, juce::StringArray stepChoices = {});
    void configureToggle(juce::TextButton& b, const juce::String& text, const char* paramId,
                         std::unique_ptr<ButtonAtt>& att, juce::Colour onCol = juce::Colour(0xFF4CD97B));

    OscilloGrainAudioProcessor& audioProcessor;
    oscillo_ui::RetroLookAndFeel laf;

    // 60 FPS Displays & Meters
    oscillo_ui::CrtOscilloscope crtScope;
    oscillo_ui::MiniCrtEQ miniEq;
    oscillo_ui::AnalogVuMeter vuMeter;
    oscillo_ui::SegmentedLedMeter meterIn, meterOut;
    oscillo_ui::PresetBrowserOverlay presetBrowser;

    // Header Controls
    oscillo_ui::VintageKnob kPresetDial;
    juce::TextButton btnPresets{ "PRESETS v" };
    std::array<juce::TextButton, 8> quickPresetBtns;
    juce::TextButton btnFav{ "<3" };
    juce::TextButton btnRandom{ "RND" };
    juce::TextButton btnSave{ "SAVE" };
    juce::TextButton btnImpExp{ "IMP/EXP" };
    juce::TextButton btnLock{ "LOCK" };
    juce::TextButton btnAB{ "A/B" };
    juce::Slider sMorph;

    // Master CRT & Power
    oscillo_ui::VintageKnob kIntens, kFocus;
    std::unique_ptr<SliderAtt> aIntens, aFocus;
    juce::TextButton btnPower{ "" };
    std::unique_ptr<ButtonAtt> aPower;
    juce::TextButton btnFreeze{ "FREEZE" }, btnXyPad{ "XY PAD" }, btnHoldXy{ "HOLD XY" };
    std::unique_ptr<ButtonAtt> aFreeze, aXyPad, aHoldXy;

    // Module 1: Half-Time + Tape Stop
    juce::TextButton btnHtOn{ "ON/OFF" };
    std::unique_ptr<ButtonAtt> aHtOn;
    std::array<juce::TextButton, 4> btnHtLoop;
    oscillo_ui::VintageKnob kHtSpeed, kHtSmooth, kHtBand, kHtMix;
    std::unique_ptr<SliderAtt> aHtSpeed, aHtSmooth, aHtBand, aHtMix;
    juce::TextButton btnTapeStop{ "STOP" };
    std::array<juce::TextButton, 3> btnTapeTime;

    // Module 2: Delay & Granular
    oscillo_ui::VintageKnob kDelayType, kSyncDiv, kReverse, kGrain, kDensity, kSpray, kFeedback;
    std::unique_ptr<SliderAtt> aDelayType, aSyncDiv, aReverse, aGrain, aDensity, aSpray, aFeedback;
    juce::TextButton btnChop{ "CHOP" };
    std::unique_ptr<ButtonAtt> aChop;

    // Module 3: Color & Textura
    oscillo_ui::VintageKnob kSat, kDist, kCrush, kFoleyType, kFoleyMix, kColor;
    std::unique_ptr<SliderAtt> aSat, aDist, aCrush, aFoleyType, aFoleyMix, aColor;
    juce::TextButton btnFollow{ "FOLLOW" }, btnFxOrder{ "PRE" };
    std::unique_ptr<ButtonAtt> aFollow;

    // Module 4: Modulacion & Pitch
    oscillo_ui::VintageKnob kPitch, kModPitch, kLfoRate, kLfoDepth, kChord;
    std::unique_ptr<SliderAtt> aPitch, aModPitch, aLfoRate, aLfoDepth, aChord;
    juce::TextButton btnVintageMod{ "VINTAGE" }, btnModSrc{ "LFO" };
    std::unique_ptr<ButtonAtt> aVintageMod;
    juce::Slider sModDest;
    std::unique_ptr<SliderAtt> aModDest;

    // Module 5: Analog Chorus
    oscillo_ui::VintageKnob kChRate, kChDepth, kChMix;
    std::unique_ptr<SliderAtt> aChRate, aChDepth, aChMix;

    // Module 6: Reverb Espacial
    oscillo_ui::VintageKnob kRevMix, kRevDecay, kRevPre;
    std::unique_ptr<SliderAtt> aRevMix, aRevDecay, aRevPre;
    juce::TextButton btnRevReverse{ "REVERSE" };
    std::unique_ptr<ButtonAtt> aRevReverse;

    // Module 7: EQ & Dinamica
    juce::TextButton btnEqOn{ "EQ ON" }, btnSideOnly{ "SIDE" };
    std::unique_ptr<ButtonAtt> aEqOn, aSideOnly;
    oscillo_ui::VintageKnob kEqLow, kEqMid, kEqHigh, kDucking, kWidth, kDryWet, kOutput;
    std::unique_ptr<SliderAtt> aEqLow, aEqMid, aEqHigh, aDucking, aWidth, aDryWet, aOutput;

    // Module 8: Analog Comp + VU
    juce::TextButton btnCompMode{ "OPTO 2A" }, btnScHpf{ "SC HPF" }, btnVuMode{ "GR" };
    std::unique_ptr<ButtonAtt> aScHpf;
    oscillo_ui::VintageKnob kCompPeak, kCompMakeup, kCompMix;
    std::unique_ptr<SliderAtt> aCompPeak, aCompMakeup, aCompMix;

    // Ambient 3D studio dust particles
    struct DustParticle { float x, y, vx, vy, r, alpha; };
    std::array<DustParticle, 36> dust{};

    // Discrete retro tooltip state
    juce::String tooltipText;
    juce::Point<int> tooltipPos;
    bool tooltipVisible = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OscilloGrainAudioProcessorEditor)
};
