#include "PluginEditor.h"

namespace {
    // Panel layout constants (Total window 1340 x 880; 3D chassis sits centered on wooden studio desk)
    constexpr int kWinW = 1340;
    constexpr int kWinH = 880;
    constexpr int kPanelX = 70;
    constexpr int kPanelY = 46;
    constexpr int kPanelW = 1200;
    constexpr int kPanelH = 774;

    void drawSectionFrame(juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title) {
        auto r = area.toFloat();
        g.setColour(juce::Colour(0xFFEAE4D6));
        g.fillRoundedRectangle(r, 6.0f);
        g.setColour(juce::Colour(0xFF9F9A8B));
        g.drawRoundedRectangle(r, 6.0f, 1.2f);

        // Header bar with engraved lines
        const float ty = r.getY() + 10.0f;
        g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
        const int tw = static_cast<int>(juce::GlyphArrangement::getStringWidth(g.getCurrentFont(), title)) + 16;
        const float cx = r.getCentreX();
        g.setColour(juce::Colour(0xFF938D7E));
        g.fillRect(r.getX() + 10.0f, ty - 1.5f, std::max(4.0f, (r.getWidth() - tw) * 0.5f - 14.0f), 3.0f);
        g.fillRect(cx + tw * 0.5f + 4.0f, ty - 1.5f, std::max(4.0f, (r.getWidth() - tw) * 0.5f - 14.0f), 3.0f);
        g.setColour(juce::Colour(0xFF23211E));
        g.drawText(title, area.withHeight(20), juce::Justification::centred);
    }

    void drawKnobLabel(juce::Graphics& g, const juce::Component& c, const juce::String& label, const juce::String& sub = {}) {
        auto b = c.getBounds();
        g.setColour(juce::Colour(0xFF22201D));
        g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
        g.drawText(label, b.getX() - 10, b.getBottom() - 1, b.getWidth() + 20, 12, juce::Justification::centred);
        if (sub.isNotEmpty()) {
            g.setColour(juce::Colour(0xFF5D594F));
            g.setFont(juce::Font(juce::FontOptions(8.2f, juce::Font::plain)));
            g.drawText(sub, b.getX() - 10, b.getBottom() + 9, b.getWidth() + 20, 10, juce::Justification::centred);
        }
    }
}

OscilloGrainAudioProcessorEditor::OscilloGrainAudioProcessorEditor(OscilloGrainAudioProcessor& p)
    : AudioProcessorEditor(&p),
      audioProcessor(p),
      crtScope(p),
      miniEq(p),
      vuMeter(p),
      presetBrowser(p)
{
    setLookAndFeel(&laf);
    setSize(kWinW, kWinH);

    // Seed ambient studio dust particles
    oscillo::FastRng rng;
    rng.seed(0xC0FFEE42u);
    for (auto& d : dust) {
        d.x = rng.nextFloat01() * kWinW;
        d.y = rng.nextFloat01() * kWinH;
        d.vx = rng.nextFloatBipolar() * 0.18f;
        d.vy = -0.05f - rng.nextFloat01() * 0.14f;
        d.r = 1.0f + rng.nextFloat01() * 1.8f;
        d.alpha = 0.08f + rng.nextFloat01() * 0.22f;
    }

    // Displays
    addAndMakeVisible(crtScope);
    addAndMakeVisible(miniEq);
    addAndMakeVisible(vuMeter);
    addAndMakeVisible(meterIn);
    addAndMakeVisible(meterOut);

    // Header: Preset Dial (stepped physical dial)
    kPresetDial.setName("PRESET DIAL");
    kPresetDial.setRange(0.0, static_cast<double>(std::max(1, audioProcessor.getTotalPresetCount() - 1)), 1.0);
    kPresetDial.setValue(audioProcessor.getActivePresetIndex(), juce::dontSendNotification);
    kPresetDial.setAccentStyle(true);
    kPresetDial.onValueChange = [this] {
        const int idx = static_cast<int>(std::round(kPresetDial.getValue()));
        if (idx != audioProcessor.getActivePresetIndex()) {
            audioProcessor.loadPresetByIndex(idx);
            syncPresetUiState();
        }
    };
    kPresetDial.onTooltipUpdate = [this](const juce::String&, juce::Point<int> pt) {
        showTooltip("PRESET: " + audioProcessor.getProgramName(audioProcessor.getActivePresetIndex()), pt);
    };
    kPresetDial.onTooltipHide = [this] { hideTooltip(); };
    addAndMakeVisible(kPresetDial);

    btnPresets.onClick = [this] {
        presetBrowser.refresh();
        presetBrowser.setVisible(!presetBrowser.isVisible());
        presetBrowser.toFront(true);
    };
    addAndMakeVisible(btnPresets);

    static const char* kQuickNames[8] = {
        "40 Under", "Astro Hall", "DejaVu 1/2", "Trapsoul",
        "Rev Arp", "Tainy Sub", "Lo-Fi MPC", "Init Clean"
    };
    for (int i = 0; i < 8; ++i) {
        quickPresetBtns[i].setButtonText(kQuickNames[i]);
        quickPresetBtns[i].setClickingTogglesState(false);
        quickPresetBtns[i].setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xFF4CD97B));
        quickPresetBtns[i].onClick = [this, i] {
            audioProcessor.loadPresetByIndex(i);
            syncPresetUiState();
        };
        addAndMakeVisible(quickPresetBtns[i]);
    }

    btnFav.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xFFE85A71));
    btnFav.onClick = [this] {
        audioProcessor.toggleFavorite(audioProcessor.getProgramName(audioProcessor.getActivePresetIndex()));
        syncPresetUiState();
    };
    addAndMakeVisible(btnFav);

    btnRandom.onClick = [this] {
        audioProcessor.triggerMusicalRandomize();
        syncPresetUiState();
    };
    addAndMakeVisible(btnRandom);

    btnSave.onClick = [this] { openSaveDialog(); };
    addAndMakeVisible(btnSave);

    btnImpExp.onClick = [this] { openImportExportMenu(); };
    addAndMakeVisible(btnImpExp);

    btnLock.setClickingTogglesState(true);
    btnLock.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xFFE8B44C));
    btnLock.onClick = [this] { audioProcessor.setMixOutputLock(btnLock.getToggleState()); };
    addAndMakeVisible(btnLock);

    btnAB.setClickingTogglesState(true);
    btnAB.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xFF60C8E8));
    btnAB.onClick = [this] {
        audioProcessor.selectSlotAB(btnAB.getToggleState());
        sMorph.setValue(audioProcessor.getMorphPosition(), juce::dontSendNotification);
        btnAB.setButtonText(btnAB.getToggleState() ? "B" : "A");
    };
    btnAB.setButtonText("A");
    addAndMakeVisible(btnAB);

    sMorph.setSliderStyle(juce::Slider::LinearHorizontal);
    sMorph.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    sMorph.setRange(0.0, 1.0, 0.005);
    sMorph.setValue(0.0, juce::dontSendNotification);
    sMorph.onValueChange = [this] {
        audioProcessor.setMorphPosition(static_cast<float>(sMorph.getValue()));
    };
    addAndMakeVisible(sMorph);

    // Master CRT Knobs & Power
    configureKnob(kIntens, "INTENS", "%", 75.0, "intens", aIntens, true);
    configureKnob(kFocus, "FOCUS", "%", 72.0, "focus", aFocus, true);
    configureToggle(btnPower, "PWR", "power", aPower, juce::Colour(0xFFD9362B));
    configureToggle(btnFreeze, "FREEZE", "freeze", aFreeze, juce::Colour(0xFF45E8C8));
    configureToggle(btnXyPad, "XY PAD", "xyPadOn", aXyPad, juce::Colour(0xFF4CD97B));
    configureToggle(btnHoldXy, "HOLD XY", "xyHold", aHoldXy, juce::Colour(0xFFE6B84C));

    // Module 1: Half-Time + Tape Stop
    configureToggle(btnHtOn, "ON/OFF", "htOn", aHtOn, juce::Colour(0xFFA26BFF));
    static const char* kLoops[4] = { "1/2", "1/4", "1/8", "1/16" };
    for (int i = 0; i < 4; ++i) {
        btnHtLoop[i].setButtonText(kLoops[i]);
        btnHtLoop[i].setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xFFA26BFF));
        btnHtLoop[i].onClick = [this, i] {
            if (auto* param = audioProcessor.apvts.getParameter("htLoop"))
                param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(i)));
        };
        addAndMakeVisible(btnHtLoop[i]);
    }
    configureKnob(kHtSpeed, "SPEED", "", 1.0, "htSpeed", aHtSpeed, false, { "1.5x", "2x", "4x" });
    configureKnob(kHtSmooth, "SMOOTH", "%", 20.0, "htSmooth", aHtSmooth);
    configureKnob(kHtBand, "BAND", "Hz", 20.0, "htBand", aHtBand);
    configureKnob(kHtMix, "MIX", "%", 100.0, "htMix", aHtMix);

    btnTapeStop.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFFBF3B2C));
    btnTapeStop.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xFFFF5938));
    btnTapeStop.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    btnTapeStop.setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    btnTapeStop.onStateChange = [this] {
        const bool down = btnTapeStop.isDown();
        if (auto* param = audioProcessor.apvts.getParameter("tapeStop"))
            param->setValueNotifyingHost(down ? 1.0f : 0.0f);
    };
    addAndMakeVisible(btnTapeStop);

    static const char* kTapeT[3] = { "1/4", "1/2", "1B" };
    for (int i = 0; i < 3; ++i) {
        btnTapeTime[i].setButtonText(kTapeT[i]);
        btnTapeTime[i].setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xFFFF8838));
        btnTapeTime[i].onClick = [this, i] {
            if (auto* param = audioProcessor.apvts.getParameter("tapeStopTime"))
                param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(i)));
        };
        addAndMakeVisible(btnTapeTime[i]);
    }

    // Module 2: Delay & Granular
    configureKnob(kDelayType, "TIPO DELAY", "", 0.0, "delayType", aDelayType, false,
                  { "MELODIAS", "VOCES", "TEXTURAS", "RITMICO", "AMBIENTE" });
    configureKnob(kSyncDiv, "SYNC", "", 1.0, "syncDiv", aSyncDiv, false,
                  { "1/16", "1/8", "1/4", "1/8D" });
    configureKnob(kReverse, "REVERSA", "%", 0.0, "reverse", aReverse);
    configureKnob(kGrain, "GRANO", "ms", 120.0, "grainMs", aGrain);
    configureKnob(kDensity, "DENSIDAD", "%", 45.0, "density", aDensity);
    configureKnob(kSpray, "SPRAY", "%", 0.0, "spray", aSpray);
    configureKnob(kFeedback, "FEEDBACK", "%", 30.0, "feedback", aFeedback);
    configureToggle(btnChop, "CHOP", "chop", aChop, juce::Colour(0xFFE6A23C));

    // Module 3: Color & Textura
    configureKnob(kSat, "SATURADOR", "", 0.0, "saturator", aSat);
    configureKnob(kDist, "DISTORSION", "", 0.0, "distortion", aDist);
    configureKnob(kCrush, "BITCRUSH", "%", 0.0, "bitcrush", aCrush);
    configureKnob(kFoleyType, "FOLEY", "", 0.0, "foleyType", aFoleyType, false,
                  { "VINYL", "TAPE", "RAIN", "STATIC" });
    configureKnob(kFoleyMix, "RUIDO", "%", 0.0, "foleyMix", aFoleyMix);
    configureKnob(kColor, "COLOR", "%", 0.0, "colorTimbre", aColor);
    configureToggle(btnFollow, "FOLLOW", "foleyFollow", aFollow, juce::Colour(0xFF4CD97B));
    btnFxOrder.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xFFE6783C));
    btnFxOrder.onClick = [this] {
        const bool nextPost = !(audioProcessor.readCurrentParams().fxOrder == 1);
        if (auto* param = audioProcessor.apvts.getParameter("fxOrder"))
            param->setValueNotifyingHost(nextPost ? 1.0f : 0.0f);
    };
    addAndMakeVisible(btnFxOrder);

    // Module 4: Modulacion & Pitch
    configureKnob(kPitch, "PITCH", "st", 0.0, "pitch", aPitch);
    configureKnob(kModPitch, "MOD PITCH", "%", 0.0, "modPitch", aModPitch);
    configureKnob(kLfoRate, "VEL LFO", "Hz", 0.5, "lfoRate", aLfoRate);
    configureKnob(kLfoDepth, "PROF LFO", "%", 0.0, "lfoDepth", aLfoDepth);
    configureKnob(kChord, "CHORD", "", 0.0, "chord", aChord, false,
                  { "SINGLE", "OCTAVES", "FIFTHS", "MIN 7", "MAJ 7", "SUS 2" });
    configureToggle(btnVintageMod, "VINTAGE MOD", "vintageMod", aVintageMod, juce::Colour(0xFFE6A23C));
    btnModSrc.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xFF5CE1A8));
    btnModSrc.onClick = [this] {
        const bool nextEnv = !(audioProcessor.readCurrentParams().modSource == 1);
        if (auto* param = audioProcessor.apvts.getParameter("modSource"))
            param->setValueNotifyingHost(nextEnv ? 1.0f : 0.0f);
    };
    addAndMakeVisible(btnModSrc);

    sModDest.setSliderStyle(juce::Slider::LinearVertical);
    sModDest.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    addAndMakeVisible(sModDest);
    aModDest = std::make_unique<SliderAtt>(audioProcessor.apvts, "modDest", sModDest);

    // Module 5: Analog Chorus (BBD)
    configureKnob(kChRate, "RATE", "Hz", 0.6, "chorusRate", aChRate);
    configureKnob(kChDepth, "DEPTH", "%", 0.0, "chorusDepth", aChDepth);
    configureKnob(kChMix, "MIX", "%", 0.0, "chorusMix", aChMix);

    // Module 6: Reverb Espacial
    configureKnob(kRevMix, "MIX", "%", 0.0, "reverbMix", aRevMix);
    configureKnob(kRevDecay, "DECAY", "s", 2.8, "reverbDecay", aRevDecay);
    configureKnob(kRevPre, "PRE-DELAY", "ms", 18.0, "reverbPreDelay", aRevPre);
    configureToggle(btnRevReverse, "REVERSE", "reverbReverse", aRevReverse, juce::Colour(0xFF4CD97B));

    // Module 7: EQ & Dinamica
    configureToggle(btnEqOn, "EQ ON", "eqOn", aEqOn, juce::Colour(0xFF4CD97B));
    configureToggle(btnSideOnly, "SIDE ONLY", "sideOnly", aSideOnly, juce::Colour(0xFF55C4E8));
    configureKnob(kEqLow, "EQ LOW", "dB", 0.0, "eqLowGain", aEqLow);
    configureKnob(kEqMid, "EQ MID", "dB", 0.0, "eqMidGain", aEqMid);
    configureKnob(kEqHigh, "EQ HIGH", "dB", 0.0, "eqHighGain", aEqHigh);
    configureKnob(kDucking, "DUCKING", "%", 0.0, "ducking", aDucking);
    configureKnob(kWidth, "WIDTH", "%", 100.0, "width", aWidth);
    configureKnob(kDryWet, "DRY/WET", "%", 50.0, "dryWet", aDryWet);
    configureKnob(kOutput, "OUTPUT", "dB", 0.0, "outputDb", aOutput);

    // Module 8: Analog Comp + VU
    btnCompMode.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xFFE68A3C));
    btnCompMode.onClick = [this] {
        const bool nextFet = !(audioProcessor.readCurrentParams().compMode == 1);
        if (auto* param = audioProcessor.apvts.getParameter("compMode"))
            param->setValueNotifyingHost(nextFet ? 1.0f : 0.0f);
    };
    addAndMakeVisible(btnCompMode);
    configureToggle(btnScHpf, "SC HPF", "compScHpf", aScHpf, juce::Colour(0xFF4CD97B));
    btnVuMode.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xFFFFB84D));
    btnVuMode.onClick = [this] {
        const bool nextOut = !(audioProcessor.readCurrentParams().vuMode == 1);
        if (auto* param = audioProcessor.apvts.getParameter("vuMode"))
            param->setValueNotifyingHost(nextOut ? 1.0f : 0.0f);
    };
    addAndMakeVisible(btnVuMode);
    configureKnob(kCompPeak, "PEAK", "%", 0.0, "compPeak", aCompPeak);
    configureKnob(kCompMakeup, "MAKEUP", "dB", 0.0, "compMakeup", aCompMakeup);
    configureKnob(kCompMix, "MIX", "%", 0.0, "compMix", aCompMix);

    // Preset browser overlay (hidden initially)
    presetBrowser.onPresetSelected = [this] { syncPresetUiState(); };
    addChildComponent(presetBrowser);

    syncPresetUiState();
    startTimerHz(60);
}

OscilloGrainAudioProcessorEditor::~OscilloGrainAudioProcessorEditor() {
    stopTimer();
    setLookAndFeel(nullptr);
}

void OscilloGrainAudioProcessorEditor::configureKnob(
    oscillo_ui::VintageKnob& k, const juce::String& name, const juce::String& unit,
    double defVal, const char* paramId, std::unique_ptr<SliderAtt>& att,
    bool silver, juce::StringArray stepChoices)
{
    k.setName(name);
    k.setUnitSuffix(unit);
    k.setAccentStyle(silver);
    if (!stepChoices.isEmpty()) k.setStepChoices(std::move(stepChoices));
    k.onTooltipUpdate = [this](const juce::String& t, juce::Point<int> pt) { showTooltip(t, pt); };
    k.onTooltipHide = [this] { hideTooltip(); };
    addAndMakeVisible(k);
    att = std::make_unique<SliderAtt>(audioProcessor.apvts, paramId, k);
    k.setDefaultValue(defVal);
}

void OscilloGrainAudioProcessorEditor::configureToggle(
    juce::TextButton& b, const juce::String& text, const char* paramId,
    std::unique_ptr<ButtonAtt>& att, juce::Colour onCol)
{
    b.setButtonText(text);
    b.setClickingTogglesState(true);
    b.setColour(juce::TextButton::buttonOnColourId, onCol);
    addAndMakeVisible(b);
    att = std::make_unique<ButtonAtt>(audioProcessor.apvts, paramId, b);
}

void OscilloGrainAudioProcessorEditor::syncPresetUiState() {
    const int activeIdx = audioProcessor.getActivePresetIndex();
    const int maxIdx = std::max(1, audioProcessor.getTotalPresetCount() - 1);
    kPresetDial.setRange(0.0, static_cast<double>(maxIdx), 1.0);
    kPresetDial.setValue(activeIdx, juce::dontSendNotification);

    for (int i = 0; i < 8; ++i)
        quickPresetBtns[i].setToggleState(activeIdx == i, juce::dontSendNotification);

    btnFav.setToggleState(audioProcessor.isFavorite(audioProcessor.getProgramName(activeIdx)), juce::dontSendNotification);
    repaint();
}

void OscilloGrainAudioProcessorEditor::showTooltip(const juce::String& text, juce::Point<int> anchor) {
    tooltipText = text;
    tooltipPos = anchor;
    tooltipVisible = true;
    repaint();
}

void OscilloGrainAudioProcessorEditor::hideTooltip() {
    tooltipVisible = false;
    repaint();
}

void OscilloGrainAudioProcessorEditor::openSaveDialog() {
    auto* aw = new juce::AlertWindow("Guardar Preset de Usuario", "Nombre del preset:", juce::MessageBoxIconType::NoIcon);
    aw->addTextEditor("name", audioProcessor.getProgramName(audioProcessor.getActivePresetIndex()) + " Custom");
    aw->addButton("Guardar", 1);
    aw->addButton("Cancelar", 0);
    aw->enterModalState(true, juce::ModalCallbackFunction::create([this, aw](int res) {
        if (res == 1) {
            audioProcessor.saveUserPreset(aw->getTextEditorContents("name"));
            syncPresetUiState();
        }
        delete aw;
    }));
}

void OscilloGrainAudioProcessorEditor::openImportExportMenu() {
    juce::PopupMenu menu;
    menu.addItem(1, "Exportar preset actual (.json al portapapeles)");
    menu.addItem(2, "Exportar carpeta Usuario (.json al portapapeles)");
    menu.addSeparator();
    menu.addItem(3, "Importar JSON (pegar texto)");
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&btnImpExp), [this](int res) {
        if (res == 1 || res == 2) {
            juce::SystemClipboard::copyTextToClipboard(audioProcessor.exportPresetToJson(res == 2));
            showTooltip("JSON COPIADO AL PORTAPAPELES", btnImpExp.getBounds().getCentre());
        } else if (res == 3) {
            auto* aw = new juce::AlertWindow("Importar Preset JSON", "Pega el contenido .json aqui:", juce::MessageBoxIconType::NoIcon);
            aw->addTextEditor("json", juce::SystemClipboard::getTextFromClipboard());
            aw->addButton("Importar", 1);
            aw->addButton("Cancelar", 0);
            aw->enterModalState(true, juce::ModalCallbackFunction::create([this, aw](int r) {
                if (r == 1) {
                    if (audioProcessor.importPresetFromJson(aw->getTextEditorContents("json"))) {
                        syncPresetUiState();
                        showTooltip("PRESET IMPORTADO OK", btnImpExp.getBounds().getCentre());
                    } else {
                        showTooltip("JSON INVALIDO", btnImpExp.getBounds().getCentre());
                    }
                }
                }), true);
        }
    });
}

void OscilloGrainAudioProcessorEditor::timerCallback() {
    auto params = audioProcessor.readCurrentParams();
    crtScope.tick60Hz();
    miniEq.tick60Hz();
    vuMeter.tick60Hz();

    meterIn.setLevelDb(audioProcessor.engine.telemetry.inputDb.load(std::memory_order_relaxed), params.power);
    meterOut.setLevelDb(audioProcessor.engine.telemetry.outputDb.load(std::memory_order_relaxed), params.power);

    // Sync state indicators for multi-button & mode toggles
    for (int i = 0; i < 4; ++i)
        btnHtLoop[i].setToggleState(params.htLoop == i, juce::dontSendNotification);
    for (int i = 0; i < 3; ++i)
        btnTapeTime[i].setToggleState(params.tapeStopTime == i, juce::dontSendNotification);

    btnFxOrder.setButtonText(params.fxOrder == 1 ? "POST" : "PRE");
    btnFxOrder.setToggleState(params.fxOrder == 1, juce::dontSendNotification);

    btnModSrc.setButtonText(params.modSource == 1 ? "ENV" : "LFO");
    btnModSrc.setToggleState(params.modSource == 1, juce::dontSendNotification);

    btnCompMode.setButtonText(params.compMode == 1 ? "FET 76" : "OPTO 2A");
    btnCompMode.setToggleState(params.compMode == 1, juce::dontSendNotification);

    btnVuMode.setButtonText(params.vuMode == 1 ? "OUT" : "GR");
    btnVuMode.setToggleState(params.vuMode == 1, juce::dontSendNotification);

    // Update ambient dust particles (slow in Half-Time, frozen in Freeze)
    const float speedScale = params.freeze ? 0.0f : (params.htOn ? 0.25f : 1.0f);
    for (auto& d : dust) {
        d.x += d.vx * speedScale;
        d.y += d.vy * speedScale;
        if (d.y < 0.0f) d.y = static_cast<float>(kWinH);
        if (d.x < 0.0f) d.x = static_cast<float>(kWinW);
        if (d.x > static_cast<float>(kWinW)) d.x = 0.0f;
    }
    repaint();
}

void OscilloGrainAudioProcessorEditor::paint(juce::Graphics& g) {
    auto params = audioProcessor.readCurrentParams();
    const float pwrAnim = crtScope.getPowerAnim();
    const float audioE = audioProcessor.engine.telemetry.audioEnergy.load(std::memory_order_relaxed);
    const float warmth = audioProcessor.engine.telemetry.warmthGlow.load(std::memory_order_relaxed) * pwrAnim;
    const float crtGlow = (0.35f + 0.65f * (params.intens * 0.01f)) * (0.6f + 0.4f * audioE) * pwrAnim;

    // 1. Nocturnal 3D Studio Backdrop (shifts toward deep purple/blue when HALF-TIME is ON)
    juce::Colour bgTop = params.htOn && params.power ? juce::Colour(0xFF171128) : juce::Colour(0xFF15120F);
    juce::Colour bgBot = params.htOn && params.power ? juce::Colour(0xFF0E0B1A) : juce::Colour(0xFF0C0907);
    juce::ColourGradient studioBg(bgTop, 0.0f, 0.0f, bgBot, 0.0f, static_cast<float>(kWinH), false);
    g.setGradientFill(studioBg);
    g.fillAll();

    // Subtle studio speakers bokeh silhouettes on far left/right
    g.setColour(juce::Colours::black.withAlpha(0.45f));
    g.fillRoundedRectangle(-10.0f, 120.0f, 75.0f, 520.0f, 12.0f);
    g.fillRoundedRectangle(static_cast<float>(kWinW - 65), 120.0f, 75.0f, 520.0f, 12.0f);

    // 2. Dark Studio Wood Desk at bottom
    const float deskY = static_cast<float>(kPanelY + kPanelH - 12);
    juce::ColourGradient woodGrad(juce::Colour(0xFF3E2617), 0.0f, deskY,
                                  juce::Colour(0xFF1E1109), 0.0f, static_cast<float>(kWinH), false);
    g.setGradientFill(woodGrad);
    g.fillRect(0.0f, deskY, static_cast<float>(kWinW), static_cast<float>(kWinH) - deskY);

    // Subtle horizontal wood grain streaks
    g.setColour(juce::Colours::black.withAlpha(0.16f));
    for (int y = static_cast<int>(deskY) + 6; y < kWinH; y += 9)
        g.drawHorizontalLine(y, 0.0f, static_cast<float>(kWinW));

    // Dynamic CRT green phosphor reflection on wood desk
    if (crtGlow > 0.02f) {
        juce::Colour reflCol = params.freeze ? juce::Colour(0xFF34FFD0) : juce::Colour(0xFF30FF88);
        juce::ColourGradient crtRefl(reflCol.withAlpha(0.18f * crtGlow), 350.0f, deskY + 20.0f,
                                     juce::Colours::transparentBlack, 350.0f, static_cast<float>(kWinH), true);
        g.setGradientFill(crtRefl);
        g.fillEllipse(80.0f, deskY - 10.0f, 560.0f, 110.0f);
    }

    // Dynamic warm amber valve/saturation reflection from chassis vents & VU onto desk
    if (warmth > 0.03f) {
        juce::ColourGradient amberRefl(juce::Colour(0xFFFF8E2B).withAlpha(0.24f * warmth),
                                       static_cast<float>(kPanelX + kPanelW - 140), deskY + 12.0f,
                                       juce::Colours::transparentBlack,
                                       static_cast<float>(kPanelX + kPanelW - 140), static_cast<float>(kWinH), true);
        g.setGradientFill(amberRefl);
        g.fillEllipse(static_cast<float>(kPanelX + kPanelW - 420), deskY - 12.0f, 480.0f, 120.0f);
    }

    // Ambient floating dust particles in studio air
    for (const auto& d : dust) {
        juce::Colour dc = (params.htOn && params.power) ? juce::Colour(0xFFB59CFF) : juce::Colour(0xFFFFE7C8);
        g.setColour(dc.withAlpha(d.alpha * (0.3f + 0.7f * pwrAnim)));
        g.fillEllipse(d.x, d.y, d.r, d.r);
    }

    // 3. 1/4" Audio Jack Cables entering left & right sides of chassis
    const float jackY = static_cast<float>(kPanelY + kPanelH - 115);
    g.setColour(juce::Colour(0xFF1E1D1B));
    g.fillRect(0.0f, jackY + 6.0f, static_cast<float>(kPanelX - 24), 10.0f);
    g.fillRect(static_cast<float>(kPanelX + kPanelW + 24), jackY + 6.0f, 70.0f, 10.0f);
    g.setColour(juce::Colour(0xFF9C988E));
    g.fillRoundedRectangle(static_cast<float>(kPanelX - 28), jackY, 22.0f, 22.0f, 3.0f);
    g.fillRoundedRectangle(static_cast<float>(kPanelX + kPanelW + 6), jackY, 22.0f, 22.0f, 3.0f);

    // 4. Chassis Rubber Feet + Contact Shadow on Desk
    g.setColour(juce::Colours::black.withAlpha(0.65f));
    g.fillRoundedRectangle(static_cast<float>(kPanelX - 8), static_cast<float>(kPanelY + kPanelH + 2),
                           static_cast<float>(kPanelW + 16), 24.0f, 10.0f);
    g.setColour(juce::Colour(0xFF191816));
    g.fillRoundedRectangle(static_cast<float>(kPanelX + 34), static_cast<float>(kPanelY + kPanelH - 2), 48.0f, 16.0f, 4.0f);
    g.fillRoundedRectangle(static_cast<float>(kPanelX + kPanelW - 82), static_cast<float>(kPanelY + kPanelH - 2), 48.0f, 16.0f, 4.0f);

    // 5. 3D Outer Vintage Beige/Sand-Grey Metal Chassis with Side Vents
    juce::Rectangle<float> outer(static_cast<float>(kPanelX - 14), static_cast<float>(kPanelY - 12),
                                 static_cast<float>(kPanelW + 28), static_cast<float>(kPanelH + 22));
    juce::ColourGradient chassisGrad(juce::Colour(0xFFCFC8B8), outer.getTopLeft(),
                                     juce::Colour(0xFF8C8575), outer.getBottomLeft(), false);
    g.setGradientFill(chassisGrad);
    g.fillRoundedRectangle(outer, 14.0f);
    g.setColour(juce::Colour(0xFF47433B));
    g.drawRoundedRectangle(outer, 14.0f, 2.0f);

    // Side ventilation slots leaking warm tube glow when saturating/compressing
    for (int i = 0; i < 8; ++i) {
        const float vy = outer.getY() + 140.0f + i * 26.0f;
        juce::Colour ventCol = juce::Colour(0xFF282521).interpolatedWith(juce::Colour(0xFFFF7A1A), warmth * 0.85f);
        g.setColour(ventCol);
        g.fillRoundedRectangle(outer.getX() + 3.0f, vy, 7.0f, 14.0f, 2.0f);
        g.fillRoundedRectangle(outer.getRight() - 10.0f, vy, 7.0f, 14.0f, 2.0f);
    }

    // 6. Flat, Crisp, Undistorted Vintage Front Faceplate
    juce::Rectangle<float> face(static_cast<float>(kPanelX), static_cast<float>(kPanelY),
                                static_cast<float>(kPanelW), static_cast<float>(kPanelH));
    juce::ColourGradient faceGrad(juce::Colour(0xFFF3EFE3), face.getTopLeft(),
                                  juce::Colour(0xFFE3DDD0), face.getBottomLeft(), false);
    g.setGradientFill(faceGrad);
    g.fillRoundedRectangle(face, 8.0f);
    g.setColour(juce::Colour(0xFF6B675C));
    g.drawRoundedRectangle(face, 8.0f, 1.5f);

    // Corner vintage metal screws
    auto drawScrew = [&](float sx, float sy) {
        g.setColour(juce::Colour(0xFF7A766B));
        g.fillEllipse(sx - 5.0f, sy - 5.0f, 10.0f, 10.0f);
        g.setColour(juce::Colour(0xFF33312C));
        g.drawEllipse(sx - 5.0f, sy - 5.0f, 10.0f, 10.0f, 1.0f);
        g.drawLine(sx - 3.5f, sy - 2.0f, sx + 3.5f, sy + 2.0f, 1.2f);
    };
    drawScrew(face.getX() + 14.0f, face.getY() + 14.0f);
    drawScrew(face.getRight() - 14.0f, face.getY() + 14.0f);
    drawScrew(face.getX() + 14.0f, face.getBottom() - 14.0f);
    drawScrew(face.getRight() - 14.0f, face.getBottom() - 14.0f);

    // Freeze cold cyan/green halo around CRT bezel
    if (params.freeze && pwrAnim > 0.1f) {
        g.setColour(juce::Colour(0xFF38FFD0).withAlpha(0.26f * pwrAnim));
        g.drawRoundedRectangle(crtScope.getBounds().toFloat().expanded(3.5f), 11.0f, 4.5f);
    }

    // === HEADER BRANDING & RETRO LCD PRESET VISOR ===
    g.setColour(juce::Colour(0xFF1D1C19));
    g.setFont(juce::Font(juce::FontOptions(20.0f, juce::Font::bold)));
    g.drawText("OSCILLO-GRAIN //", kPanelX + 26, kPanelY + 8, 195, 24, juce::Justification::centredLeft);
    g.setFont(juce::Font(juce::FontOptions(9.0f, juce::Font::bold)));
    g.setColour(juce::Colour(0xFF47443C));
    g.drawText("GRANULAR TEXTURE DELAY\n& TEXTURE GENERATOR", kPanelX + 216, kPanelY + 8, 155, 24, juce::Justification::centredLeft);

    // Green Retro LCD Display showing active preset name + dirty '*'
    juce::Rectangle<float> lcd(static_cast<float>(kPanelX + 26), static_cast<float>(kPanelY + 35), 240.0f, 22.0f);
    g.setColour(params.power ? juce::Colour(0xFF132D1F) : juce::Colour(0xFF111513));
    g.fillRoundedRectangle(lcd, 3.0f);
    g.setColour(juce::Colour(0xFF4F4C44));
    g.drawRoundedRectangle(lcd, 3.0f, 1.0f);
    if (params.power) {
        g.setColour(juce::Colour(0xFF8CFFB8));
        g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
        g.drawText(audioProcessor.getActivePresetDisplayName(), lcd.reduced(6.0f, 0.0f), juce::Justification::centredLeft);
    }

    // Header micro labels
    g.setColour(juce::Colour(0xFF282622));
    g.setFont(juce::Font(juce::FontOptions(8.5f, juce::Font::bold)));
    g.drawText("PRESET DIAL", kPanelX + 350, kPanelY + 6, 72, 12, juce::Justification::centred);
    g.drawText("A <-> B MORPH", kPanelX + 1046, kPanelY + 66, 130, 12, juce::Justification::centred);
    g.drawText("IN", kPanelX + 826, kPanelY + 86, 26, 12, juce::Justification::centredRight);
    g.drawText("OUT", kPanelX + 826, kPanelY + 106, 26, 12, juce::Justification::centredRight);
    g.drawText("INTENS", kPanelX + 610, kPanelY + 66, 52, 12, juce::Justification::centred);
    g.drawText("FOCUS", kPanelX + 670, kPanelY + 66, 52, 12, juce::Justification::centred);
    g.drawText("POWER", kPanelX + 736, kPanelY + 66, 52, 12, juce::Justification::centred);

    // === MODULE SECTION FRAMES ===
    drawSectionFrame(g, { kPanelX + 602, kPanelY + 144, 578, 250 }, "DELAY & GRANULAR");
    drawSectionFrame(g, { kPanelX + 20,  kPanelY + 412, 270, 198 }, "HALF-TIME + TAPE STOP");
    drawSectionFrame(g, { kPanelX + 300, kPanelY + 412, 336, 198 }, "COLOR & TEXTURA");
    drawSectionFrame(g, { kPanelX + 646, kPanelY + 412, 534, 198 }, "MODULACION & PITCH");
    drawSectionFrame(g, { kPanelX + 20,  kPanelY + 620, 210, 140 }, "ANALOG CHORUS (BBD)");
    drawSectionFrame(g, { kPanelX + 240, kPanelY + 620, 256, 140 }, "REVERB ESPACIAL");
    drawSectionFrame(g, { kPanelX + 506, kPanelY + 620, 412, 140 }, "EQ & DINAMICA");
    drawSectionFrame(g, { kPanelX + 928, kPanelY + 620, 252, 140 }, "ANALOG COMP");

    // === KNOB & CONTROL LABELS ===
    // Delay & Granular
    drawKnobLabel(g, kDelayType, "TIPO DELAY");
    drawKnobLabel(g, kSyncDiv, "SYNC / DIV");
    drawKnobLabel(g, kReverse, "REVERSA");
    drawKnobLabel(g, kGrain, "GRANO", "10-500ms");
    drawKnobLabel(g, kDensity, "DENSIDAD");
    drawKnobLabel(g, kSpray, "SPRAY");
    drawKnobLabel(g, kFeedback, "FEEDBACK", "0-120%");

    // Half-Time
    drawKnobLabel(g, kHtSpeed, "SPEED");
    drawKnobLabel(g, kHtSmooth, "SMOOTH");
    drawKnobLabel(g, kHtBand, "BAND");
    drawKnobLabel(g, kHtMix, "MIX");

    // Color & Textura
    drawKnobLabel(g, kSat, "SATURADOR");
    drawKnobLabel(g, kDist, "DISTORSION");
    drawKnobLabel(g, kCrush, "BITCRUSH");
    drawKnobLabel(g, kFoleyType, "FOLEY");
    drawKnobLabel(g, kFoleyMix, "RUIDO/TEX");
    drawKnobLabel(g, kColor, "COLOR");

    // Modulacion & Pitch
    drawKnobLabel(g, kPitch, "PITCH / OCT");
    drawKnobLabel(g, kModPitch, "MOD PITCH");
    drawKnobLabel(g, kLfoRate, "VEL LFO");
    drawKnobLabel(g, kLfoDepth, "PROF LFO");
    drawKnobLabel(g, kChord, "CHORD");
    g.setColour(juce::Colour(0xFF22201D));
    g.setFont(juce::Font(juce::FontOptions(8.5f, juce::Font::bold)));
    g.drawText("FILTRO", kPanelX + 1126, kPanelY + 474, 46, 12, juce::Justification::centredLeft);
    g.drawText("GRANO",  kPanelX + 1126, kPanelY + 515, 46, 12, juce::Justification::centredLeft);
    g.drawText("PITCH",  kPanelX + 1126, kPanelY + 556, 46, 12, juce::Justification::centredLeft);
    g.drawText("DESTINO", kPanelX + 1096, kPanelY + 586, 62, 12, juce::Justification::centred);

    // Analog Chorus
    drawKnobLabel(g, kChRate, "RATE");
    drawKnobLabel(g, kChDepth, "DEPTH");
    drawKnobLabel(g, kChMix, "MIX");

    // Reverb Espacial
    drawKnobLabel(g, kRevMix, "MIX");
    drawKnobLabel(g, kRevDecay, "DECAY");
    drawKnobLabel(g, kRevPre, "PRE-DELAY");

    // EQ & Dinamica
    drawKnobLabel(g, kEqLow, "LOW");
    drawKnobLabel(g, kEqMid, "MID");
    drawKnobLabel(g, kEqHigh, "HIGH");
    drawKnobLabel(g, kDucking, "DUCK");
    drawKnobLabel(g, kWidth, "WIDTH");
    drawKnobLabel(g, kDryWet, "MIX");
    drawKnobLabel(g, kOutput, "OUT");

    // Analog Comp
    drawKnobLabel(g, kCompPeak, "PEAK");
    drawKnobLabel(g, kCompMakeup, "MAKEUP");
    drawKnobLabel(g, kCompMix, "MIX");
}

void OscilloGrainAudioProcessorEditor::paintOverChildren(juce::Graphics& g) {
    if (!tooltipVisible || tooltipText.isEmpty()) return;
    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    const int tw = static_cast<int>(juce::GlyphArrangement::getStringWidth(g.getCurrentFont(), tooltipText)) + 18;
    const int th = 22;
    const int tx = juce::jlimit(12, getWidth() - tw - 12, tooltipPos.x - tw / 2);
    const int ty = juce::jlimit(12, getHeight() - th - 12, tooltipPos.y - 44);
    juce::Rectangle<float> box(static_cast<float>(tx), static_cast<float>(ty), static_cast<float>(tw), static_cast<float>(th));
    g.setColour(juce::Colour(0xEE0B2216));
    g.fillRoundedRectangle(box, 4.0f);
    g.setColour(juce::Colour(0xFF45FF99));
    g.drawRoundedRectangle(box, 4.0f, 1.2f);
    g.setColour(juce::Colour(0xFFD8FFE9));
    g.drawText(tooltipText, box.toNearestInt(), juce::Justification::centred);
}

void OscilloGrainAudioProcessorEditor::resized() {
    // === HEADER BAR ===
    kPresetDial.setBounds(kPanelX + 366, kPanelY + 18, 42, 42);
    btnPresets.setBounds(kPanelX + 416, kPanelY + 24, 72, 26);

    // 8 Quick-Access Hardware Preset Buttons
    for (int i = 0; i < 8; ++i)
        quickPresetBtns[i].setBounds(kPanelX + 494 + i * 62, kPanelY + 16, 59, 38);

    // Right Header Utilities (Fav, Random, Save, Imp/Exp, Lock, A/B)
    btnFav.setBounds(kPanelX + 994, kPanelY + 14, 34, 20);
    btnRandom.setBounds(kPanelX + 1031, kPanelY + 14, 42, 20);
    btnSave.setBounds(kPanelX + 1076, kPanelY + 14, 48, 20);
    btnLock.setBounds(kPanelX + 1127, kPanelY + 14, 48, 20);
    btnImpExp.setBounds(kPanelX + 994, kPanelY + 38, 80, 20);
    btnAB.setBounds(kPanelX + 1078, kPanelY + 38, 97, 20);

    // === UPPER ZONE ===
    // Left: Main 60 FPS CRT Oscilloscope + FREEZE / XY PAD / HOLD XY
    crtScope.setBounds(kPanelX + 20, kPanelY + 72, 566, 294);
    btnFreeze.setBounds(kPanelX + 188, kPanelY + 372, 74, 24);
    btnXyPad.setBounds(kPanelX + 268, kPanelY + 372, 74, 24);
    btnHoldXy.setBounds(kPanelX + 348, kPanelY + 372, 74, 24);

    // Right Top Master Strip: INTENS, FOCUS, POWER, IN/OUT LEDs, A<->B MORPH
    kIntens.setBounds(kPanelX + 614, kPanelY + 80, 46, 46);
    kFocus.setBounds(kPanelX + 674, kPanelY + 80, 46, 46);
    btnPower.setBounds(kPanelX + 744, kPanelY + 84, 36, 36);
    meterIn.setBounds(kPanelX + 858, kPanelY + 85, 174, 15);
    meterOut.setBounds(kPanelX + 858, kPanelY + 105, 174, 15);
    sMorph.setBounds(kPanelX + 1050, kPanelY + 84, 122, 34);

    // DELAY & GRANULAR (inside kPanelX + 602, kPanelY + 144, 578, 250)
    kDelayType.setBounds(kPanelX + 644, kPanelY + 174, 72, 72);
    kSyncDiv.setBounds(kPanelX + 798, kPanelY + 174, 72, 72);
    kReverse.setBounds(kPanelX + 954, kPanelY + 174, 72, 72);
    btnChop.setBounds(kPanelX + 1094, kPanelY + 194, 58, 34);

    kGrain.setBounds(kPanelX + 634, kPanelY + 286, 72, 72);
    kDensity.setBounds(kPanelX + 772, kPanelY + 286, 72, 72);
    kSpray.setBounds(kPanelX + 912, kPanelY + 286, 72, 72);
    kFeedback.setBounds(kPanelX + 1052, kPanelY + 286, 72, 72);

    // === MIDDLE ROW ===
    // HALF-TIME + TAPE STOP (kPanelX + 20, kPanelY + 412, 270, 198)
    btnHtOn.setBounds(kPanelX + 32, kPanelY + 444, 50, 26);
    for (int i = 0; i < 4; ++i)
        btnHtLoop[i].setBounds(kPanelX + 88 + i * 32, kPanelY + 444, 30, 26);
    kHtSpeed.setBounds(kPanelX + 224, kPanelY + 436, 48, 48);

    kHtSmooth.setBounds(kPanelX + 30, kPanelY + 518, 52, 52);
    kHtBand.setBounds(kPanelX + 88, kPanelY + 518, 52, 52);
    kHtMix.setBounds(kPanelX + 146, kPanelY + 518, 52, 52);
    btnTapeStop.setBounds(kPanelX + 210, kPanelY + 514, 66, 30);
    for (int i = 0; i < 3; ++i)
        btnTapeTime[i].setBounds(kPanelX + 206 + i * 25, kPanelY + 550, 23, 20);

    // COLOR & TEXTURA (kPanelX + 300, kPanelY + 412, 336, 198)
    kSat.setBounds(kPanelX + 318, kPanelY + 438, 60, 60);
    kDist.setBounds(kPanelX + 398, kPanelY + 438, 60, 60);
    kCrush.setBounds(kPanelX + 478, kPanelY + 438, 60, 60);
    kFoleyType.setBounds(kPanelX + 558, kPanelY + 438, 60, 60);

    kFoleyMix.setBounds(kPanelX + 328, kPanelY + 522, 60, 60);
    kColor.setBounds(kPanelX + 414, kPanelY + 522, 60, 60);
    btnFollow.setBounds(kPanelX + 506, kPanelY + 524, 110, 24);
    btnFxOrder.setBounds(kPanelX + 506, kPanelY + 556, 110, 24);

    // MODULACION & PITCH (kPanelX + 646, kPanelY + 412, 534, 198)
    kPitch.setBounds(kPanelX + 662, kPanelY + 444, 64, 64);
    kModPitch.setBounds(kPanelX + 748, kPanelY + 444, 64, 64);
    kLfoRate.setBounds(kPanelX + 834, kPanelY + 444, 64, 64);
    kLfoDepth.setBounds(kPanelX + 920, kPanelY + 444, 64, 64);
    kChord.setBounds(kPanelX + 1006, kPanelY + 444, 64, 64);

    btnVintageMod.setBounds(kPanelX + 668, kPanelY + 548, 126, 30);
    btnModSrc.setBounds(kPanelX + 812, kPanelY + 548, 92, 30);
    sModDest.setBounds(kPanelX + 1094, kPanelY + 468, 28, 112);

    // === BOTTOM ROW ===
    // ANALOG CHORUS (BBD) (kPanelX + 20, kPanelY + 620, 210, 140)
    kChRate.setBounds(kPanelX + 30, kPanelY + 668, 56, 56);
    kChDepth.setBounds(kPanelX + 96, kPanelY + 668, 56, 56);
    kChMix.setBounds(kPanelX + 162, kPanelY + 668, 56, 56);

    // REVERB ESPACIAL (kPanelX + 240, kPanelY + 620, 256, 140)
    kRevMix.setBounds(kPanelX + 250, kPanelY + 668, 54, 54);
    kRevDecay.setBounds(kPanelX + 310, kPanelY + 668, 54, 54);
    kRevPre.setBounds(kPanelX + 370, kPanelY + 668, 54, 54);
    btnRevReverse.setBounds(kPanelX + 430, kPanelY + 678, 58, 34);

    // EQ & DINAMICA (kPanelX + 506, kPanelY + 620, 412, 140)
    miniEq.setBounds(kPanelX + 516, kPanelY + 642, 332, 58);
    btnEqOn.setBounds(kPanelX + 854, kPanelY + 644, 56, 24);
    btnSideOnly.setBounds(kPanelX + 854, kPanelY + 674, 56, 24);

    kEqLow.setBounds(kPanelX + 514, kPanelY + 704, 42, 42);
    kEqMid.setBounds(kPanelX + 566, kPanelY + 704, 42, 42);
    kEqHigh.setBounds(kPanelX + 618, kPanelY + 704, 42, 42);
    kDucking.setBounds(kPanelX + 674, kPanelY + 704, 42, 42);
    kWidth.setBounds(kPanelX + 730, kPanelY + 704, 42, 42);
    kDryWet.setBounds(kPanelX + 786, kPanelY + 704, 42, 42);
    kOutput.setBounds(kPanelX + 846, kPanelY + 704, 42, 42);

    // ANALOG COMP + VU METER (kPanelX + 928, kPanelY + 620, 252, 140)
    btnCompMode.setBounds(kPanelX + 936, kPanelY + 644, 58, 24);
    btnScHpf.setBounds(kPanelX + 936, kPanelY + 674, 58, 24);
    vuMeter.setBounds(kPanelX + 1000, kPanelY + 642, 126, 56);
    btnVuMode.setBounds(kPanelX + 1132, kPanelY + 654, 40, 32);

    kCompPeak.setBounds(kPanelX + 952, kPanelY + 704, 44, 44);
    kCompMakeup.setBounds(kPanelX + 1030, kPanelY + 704, 44, 44);
    kCompMix.setBounds(kPanelX + 1108, kPanelY + 704, 44, 44);

    // Preset Browser Overlay covers full window
    presetBrowser.setBounds(getLocalBounds());
}
