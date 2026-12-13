#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace {
    void setParamValue(juce::AudioProcessorValueTreeState& apvts, const char* id, float val) {
        if (auto* param = apvts.getParameter(id)) {
            param->setValueNotifyingHost(param->convertTo0to1(val));
        }
    }
    float getParamValue(const juce::AudioProcessorValueTreeState& apvts, const char* id) {
        if (auto* raw = apvts.getRawParameterValue(id)) return raw->load();
        return 0.0f;
    }
}

OscilloGrainAudioProcessor::OscilloGrainAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "OSCILLO_GRAIN_PARAMS", createParameterLayout())
{
    factoryPresets = oscillo::createFactoryPresets();
    loadPersistentUserData();
    slotA = factoryPresets[0].params;
    slotB = factoryPresets[1].params;
    applyParams(factoryPresets[0].params, false);
    lastLoadedParams = factoryPresets[0].params;
    activePresetIndex = 0;
}

juce::AudioProcessorValueTreeState::ParameterLayout OscilloGrainAudioProcessor::createParameterLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto addBool = [&](const char* id, const char* name, bool def) {
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ id, 1 }, name, def));
    };
    auto addFloat = [&](const char* id, const char* name, float lo, float hi, float def, float skew = 1.0f, float step = 0.01f) {
        juce::NormalisableRange<float> r(lo, hi, step, skew);
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ id, 1 }, name, r, def));
    };
    auto addChoice = [&](const char* id, const char* name, const juce::StringArray& choices, int def) {
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ id, 1 }, name, choices, def));
    };

    // Master & CRT
    addBool("power", "Power", true);
    addFloat("intens", "Intens", 0.0f, 100.0f, 75.0f, 1.0f, 0.1f);
    addFloat("focus", "Focus", 0.0f, 100.0f, 72.0f, 1.0f, 0.1f);
    addBool("freeze", "Freeze", false);
    addBool("xyPadOn", "XY Pad", false);
    addBool("xyHold", "Hold XY", false);
    addFloat("xyX", "XY_X", 0.0f, 1.0f, 0.5f, 1.0f, 0.001f);
    addFloat("xyY", "XY_Y", 0.0f, 1.0f, 0.5f, 1.0f, 0.001f);

    // Module 1: Half-Time + Tape Stop
    addBool("htOn", "Half-Time On", false);
    addChoice("htLoop", "Half-Time Loop", juce::StringArray{ "1/2", "1/4", "1/8", "1/16" }, 0);
    addChoice("htSpeed", "Half-Time Speed", juce::StringArray{ "1.5x", "2x", "4x" }, 1);
    addFloat("htSmooth", "Half-Time Smooth", 0.0f, 100.0f, 20.0f, 1.0f, 0.1f);
    addFloat("htBand", "Half-Time Band", 20.0f, 4000.0f, 20.0f, 0.35f, 1.0f);
    addFloat("htMix", "Half-Time Mix", 0.0f, 100.0f, 100.0f, 1.0f, 0.1f);
    addBool("tapeStop", "Tape Stop", false);
    addChoice("tapeStopTime", "Tape Stop Time", juce::StringArray{ "1/4", "1/2", "1B" }, 1);

    // Module 2: Delay & Granular
    addChoice("delayType", "Tipo Delay", juce::StringArray{ "MELODIAS", "VOCES", "TEXTURAS", "RITMICO", "AMBIENTE" }, 0);
    addChoice("syncDiv", "Sync Division", juce::StringArray{ "1/16", "1/8", "1/4", "1/8D" }, 1);
    addFloat("reverse", "Reversa", 0.0f, 100.0f, 0.0f, 1.0f, 0.1f);
    addFloat("grainMs", "Grano", 10.0f, 500.0f, 120.0f, 0.5f, 0.5f);
    addFloat("density", "Densidad", 0.0f, 100.0f, 45.0f, 1.0f, 0.1f);
    addFloat("spray", "Spray", 0.0f, 100.0f, 0.0f, 1.0f, 0.1f);
    addFloat("feedback", "Feedback", 0.0f, 120.0f, 30.0f, 1.0f, 0.1f);
    addBool("chop", "Chop", false);

    // Module 3: Color & Textura
    addFloat("saturator", "Saturador", 0.0f, 10.0f, 0.0f, 1.0f, 0.05f);
    addFloat("distortion", "Distorsion", 0.0f, 10.0f, 0.0f, 1.0f, 0.05f);
    addFloat("bitcrush", "Bitcrush", 0.0f, 100.0f, 0.0f, 1.0f, 0.1f);
    addChoice("foleyType", "Foley Type", juce::StringArray{ "VINYL", "TAPE", "RAIN", "STATIC" }, 0);
    addFloat("foleyMix", "Ruido Textura", 0.0f, 100.0f, 0.0f, 1.0f, 0.1f);
    addBool("foleyFollow", "Foley Follow", false);
    addFloat("colorTimbre", "Color Timbre", 0.0f, 100.0f, 0.0f, 1.0f, 0.1f);
    addChoice("fxOrder", "FX Order", juce::StringArray{ "PRE", "POST" }, 0);

    // Module 4: Modulacion & Pitch
    addFloat("pitch", "Pitch Octava", -24.0f, 24.0f, 0.0f, 1.0f, 0.1f);
    addChoice("chord", "Chord", juce::StringArray{ "SINGLE", "OCTAVES", "FIFTHS", "MIN 7", "MAJ 7", "SUS 2" }, 0);
    addFloat("modPitch", "Mod Pitch", 0.0f, 100.0f, 0.0f, 1.0f, 0.1f);
    addBool("vintageMod", "Vintage Mod", false);
    addFloat("lfoRate", "Velocidad LFO", 0.05f, 15.0f, 0.5f, 0.35f, 0.01f);
    addFloat("lfoDepth", "Profundidad LFO", 0.0f, 100.0f, 0.0f, 1.0f, 0.1f);
    addChoice("modSource", "Mod Source", juce::StringArray{ "LFO", "ENV" }, 0);
    addChoice("modDest", "Destino Mod", juce::StringArray{ "PITCH", "GRANO", "FILTRO" }, 0);

    // Module 5: Analog Chorus (BBD)
    addFloat("chorusRate", "Chorus Rate", 0.05f, 5.0f, 0.6f, 0.45f, 0.01f);
    addFloat("chorusDepth", "Chorus Depth", 0.0f, 100.0f, 0.0f, 1.0f, 0.1f);
    addFloat("chorusMix", "Chorus Mix", 0.0f, 100.0f, 0.0f, 1.0f, 0.1f);

    // Module 6: Reverb Espacial
    addFloat("reverbMix", "Reverb Mix", 0.0f, 100.0f, 0.0f, 1.0f, 0.1f);
    addFloat("reverbDecay", "Reverb Decay", 0.3f, 15.0f, 2.8f, 0.45f, 0.05f);
    addFloat("reverbPreDelay", "Reverb Pre-Delay", 0.0f, 150.0f, 18.0f, 0.7f, 0.5f);
    addBool("reverbReverse", "Reverb Reverse", false);

    // Module 7: EQ & Dinamica
    addBool("eqOn", "EQ On", true);
    addFloat("eqHpfFreq", "EQ HPF", 20.0f, 500.0f, 20.0f, 0.4f, 1.0f);
    addFloat("eqLowFreq", "EQ Low Freq", 50.0f, 350.0f, 110.0f, 0.5f, 1.0f);
    addFloat("eqLowGain", "EQ Low", -16.0f, 18.0f, 0.0f, 1.0f, 0.1f);
    addFloat("eqMidFreq", "EQ Mid Freq", 250.0f, 5000.0f, 1000.0f, 0.4f, 1.0f);
    addFloat("eqMidGain", "EQ Mid", -18.0f, 18.0f, 0.0f, 1.0f, 0.1f);
    addFloat("eqMidQ", "EQ Mid Q", 0.4f, 8.0f, 1.2f, 0.45f, 0.05f);
    addFloat("eqHighFreq", "EQ High Freq", 2500.0f, 14000.0f, 6500.0f, 0.5f, 10.0f);
    addFloat("eqHighGain", "EQ High", -16.0f, 18.0f, 0.0f, 1.0f, 0.1f);
    addFloat("eqLpfFreq", "EQ LPF", 1000.0f, 20000.0f, 20000.0f, 0.4f, 10.0f);
    addFloat("ducking", "Ducking", 0.0f, 100.0f, 0.0f, 1.0f, 0.1f);
    addFloat("width", "Width", 0.0f, 150.0f, 100.0f, 1.0f, 0.5f);
    addBool("sideOnly", "Side Only", false);
    addFloat("dryWet", "Dry Wet", 0.0f, 100.0f, 50.0f, 1.0f, 0.1f);
    addFloat("outputDb", "Output", -60.0f, 10.0f, 0.0f, 2.2f, 0.1f);

    // Module 8: Analog Comp + VU
    addChoice("compMode", "Comp Mode", juce::StringArray{ "OPTO 2A", "FET 76" }, 0);
    addFloat("compPeak", "Comp Peak", 0.0f, 100.0f, 0.0f, 1.0f, 0.1f);
    addFloat("compMakeup", "Comp Makeup", -6.0f, 12.0f, 0.0f, 1.0f, 0.1f);
    addFloat("compMix", "Comp Mix", 0.0f, 100.0f, 0.0f, 1.0f, 0.1f);
    addBool("compScHpf", "Comp SC HPF", true);
    addChoice("vuMode", "VU Mode", juce::StringArray{ "GR", "OUT" }, 0);

    return layout;
}

void OscilloGrainAudioProcessor::prepareToPlay(double sampleRate, int /*samplesPerBlock*/) {
    currentSampleRate = sampleRate;
    engine.prepare(sampleRate);
}

void OscilloGrainAudioProcessor::releaseResources() {}

bool OscilloGrainAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    if (layouts.getMainInputChannelSet() != out)
        return false;
    return true;
}

oscillo::PluginParams OscilloGrainAudioProcessor::readCurrentParams() const {
    oscillo::PluginParams p;
    p.power = getParamValue(apvts, "power") > 0.5f;
    p.intens = getParamValue(apvts, "intens");
    p.focus = getParamValue(apvts, "focus");
    p.freeze = getParamValue(apvts, "freeze") > 0.5f;
    p.xyPadOn = getParamValue(apvts, "xyPadOn") > 0.5f;
    p.xyHold = getParamValue(apvts, "xyHold") > 0.5f;
    p.xyX = getParamValue(apvts, "xyX");
    p.xyY = getParamValue(apvts, "xyY");

    p.htOn = getParamValue(apvts, "htOn") > 0.5f;
    p.htLoop = static_cast<int>(std::round(getParamValue(apvts, "htLoop")));
    p.htSpeed = static_cast<int>(std::round(getParamValue(apvts, "htSpeed")));
    p.htSmooth = getParamValue(apvts, "htSmooth");
    p.htBand = getParamValue(apvts, "htBand");
    p.htMix = getParamValue(apvts, "htMix");
    p.tapeStop = getParamValue(apvts, "tapeStop") > 0.5f;
    p.tapeStopTime = static_cast<int>(std::round(getParamValue(apvts, "tapeStopTime")));

    p.delayType = static_cast<int>(std::round(getParamValue(apvts, "delayType")));
    p.syncDiv = static_cast<int>(std::round(getParamValue(apvts, "syncDiv")));
    p.reverse = getParamValue(apvts, "reverse");
    p.grainMs = getParamValue(apvts, "grainMs");
    p.density = getParamValue(apvts, "density");
    p.spray = getParamValue(apvts, "spray");
    p.feedback = getParamValue(apvts, "feedback");
    p.chop = getParamValue(apvts, "chop") > 0.5f;

    p.saturator = getParamValue(apvts, "saturator");
    p.distortion = getParamValue(apvts, "distortion");
    p.bitcrush = getParamValue(apvts, "bitcrush");
    p.foleyType = static_cast<int>(std::round(getParamValue(apvts, "foleyType")));
    p.foleyMix = getParamValue(apvts, "foleyMix");
    p.foleyFollow = getParamValue(apvts, "foleyFollow") > 0.5f;
    p.colorTimbre = getParamValue(apvts, "colorTimbre");
    p.fxOrder = static_cast<int>(std::round(getParamValue(apvts, "fxOrder")));

    p.pitch = getParamValue(apvts, "pitch");
    p.chord = static_cast<int>(std::round(getParamValue(apvts, "chord")));
    p.modPitch = getParamValue(apvts, "modPitch");
    p.vintageMod = getParamValue(apvts, "vintageMod") > 0.5f;
    p.lfoRate = getParamValue(apvts, "lfoRate");
    p.lfoDepth = getParamValue(apvts, "lfoDepth");
    p.modSource = static_cast<int>(std::round(getParamValue(apvts, "modSource")));
    p.modDest = static_cast<int>(std::round(getParamValue(apvts, "modDest")));

    p.chorusRate = getParamValue(apvts, "chorusRate");
    p.chorusDepth = getParamValue(apvts, "chorusDepth");
    p.chorusMix = getParamValue(apvts, "chorusMix");

    p.reverbMix = getParamValue(apvts, "reverbMix");
    p.reverbDecay = getParamValue(apvts, "reverbDecay");
    p.reverbPreDelay = getParamValue(apvts, "reverbPreDelay");
    p.reverbReverse = getParamValue(apvts, "reverbReverse") > 0.5f;

    p.eqOn = getParamValue(apvts, "eqOn") > 0.5f;
    p.eqHpfFreq = getParamValue(apvts, "eqHpfFreq");
    p.eqLowFreq = getParamValue(apvts, "eqLowFreq");
    p.eqLowGain = getParamValue(apvts, "eqLowGain");
    p.eqMidFreq = getParamValue(apvts, "eqMidFreq");
    p.eqMidGain = getParamValue(apvts, "eqMidGain");
    p.eqMidQ = getParamValue(apvts, "eqMidQ");
    p.eqHighFreq = getParamValue(apvts, "eqHighFreq");
    p.eqHighGain = getParamValue(apvts, "eqHighGain");
    p.eqLpfFreq = getParamValue(apvts, "eqLpfFreq");
    p.ducking = getParamValue(apvts, "ducking");
    p.width = getParamValue(apvts, "width");
    p.sideOnly = getParamValue(apvts, "sideOnly") > 0.5f;
    p.dryWet = getParamValue(apvts, "dryWet");
    p.outputDb = getParamValue(apvts, "outputDb");

    p.compMode = static_cast<int>(std::round(getParamValue(apvts, "compMode")));
    p.compPeak = getParamValue(apvts, "compPeak");
    p.compMakeup = getParamValue(apvts, "compMakeup");
    p.compMix = getParamValue(apvts, "compMix");
    p.compScHpf = getParamValue(apvts, "compScHpf") > 0.5f;
    p.vuMode = static_cast<int>(std::round(getParamValue(apvts, "vuMode")));
    return p;
}

void OscilloGrainAudioProcessor::applyParams(const oscillo::PluginParams& p, bool respectLock) {
    const bool locked = respectLock && mixOutputLocked.load();
    setParamValue(apvts, "power", p.power ? 1.0f : 0.0f);
    setParamValue(apvts, "freeze", p.freeze ? 1.0f : 0.0f);

    setParamValue(apvts, "htOn", p.htOn ? 1.0f : 0.0f);
    setParamValue(apvts, "htLoop", static_cast<float>(p.htLoop));
    setParamValue(apvts, "htSpeed", static_cast<float>(p.htSpeed));
    setParamValue(apvts, "htSmooth", p.htSmooth);
    setParamValue(apvts, "htBand", p.htBand);
    setParamValue(apvts, "htMix", p.htMix);
    setParamValue(apvts, "tapeStop", p.tapeStop ? 1.0f : 0.0f);
    setParamValue(apvts, "tapeStopTime", static_cast<float>(p.tapeStopTime));

    setParamValue(apvts, "delayType", static_cast<float>(p.delayType));
    setParamValue(apvts, "syncDiv", static_cast<float>(p.syncDiv));
    setParamValue(apvts, "reverse", p.reverse);
    setParamValue(apvts, "grainMs", p.grainMs);
    setParamValue(apvts, "density", p.density);
    setParamValue(apvts, "spray", p.spray);
    setParamValue(apvts, "feedback", p.feedback);
    setParamValue(apvts, "chop", p.chop ? 1.0f : 0.0f);

    setParamValue(apvts, "saturator", p.saturator);
    setParamValue(apvts, "distortion", p.distortion);
    setParamValue(apvts, "bitcrush", p.bitcrush);
    setParamValue(apvts, "foleyType", static_cast<float>(p.foleyType));
    setParamValue(apvts, "foleyMix", p.foleyMix);
    setParamValue(apvts, "foleyFollow", p.foleyFollow ? 1.0f : 0.0f);
    setParamValue(apvts, "colorTimbre", p.colorTimbre);
    setParamValue(apvts, "fxOrder", static_cast<float>(p.fxOrder));

    setParamValue(apvts, "pitch", p.pitch);
    setParamValue(apvts, "chord", static_cast<float>(p.chord));
    setParamValue(apvts, "modPitch", p.modPitch);
    setParamValue(apvts, "vintageMod", p.vintageMod ? 1.0f : 0.0f);
    setParamValue(apvts, "lfoRate", p.lfoRate);
    setParamValue(apvts, "lfoDepth", p.lfoDepth);
    setParamValue(apvts, "modSource", static_cast<float>(p.modSource));
    setParamValue(apvts, "modDest", static_cast<float>(p.modDest));

    setParamValue(apvts, "chorusRate", p.chorusRate);
    setParamValue(apvts, "chorusDepth", p.chorusDepth);
    setParamValue(apvts, "chorusMix", p.chorusMix);

    setParamValue(apvts, "reverbMix", p.reverbMix);
    setParamValue(apvts, "reverbDecay", p.reverbDecay);
    setParamValue(apvts, "reverbPreDelay", p.reverbPreDelay);
    setParamValue(apvts, "reverbReverse", p.reverbReverse ? 1.0f : 0.0f);

    setParamValue(apvts, "eqOn", p.eqOn ? 1.0f : 0.0f);
    setParamValue(apvts, "eqHpfFreq", p.eqHpfFreq);
    setParamValue(apvts, "eqLowFreq", p.eqLowFreq);
    setParamValue(apvts, "eqLowGain", p.eqLowGain);
    setParamValue(apvts, "eqMidFreq", p.eqMidFreq);
    setParamValue(apvts, "eqMidGain", p.eqMidGain);
    setParamValue(apvts, "eqMidQ", p.eqMidQ);
    setParamValue(apvts, "eqHighFreq", p.eqHighFreq);
    setParamValue(apvts, "eqHighGain", p.eqHighGain);
    setParamValue(apvts, "eqLpfFreq", p.eqLpfFreq);

    setParamValue(apvts, "ducking", p.ducking);
    setParamValue(apvts, "width", p.width);
    setParamValue(apvts, "sideOnly", p.sideOnly ? 1.0f : 0.0f);

    if (!locked) {
        setParamValue(apvts, "dryWet", p.dryWet);
        setParamValue(apvts, "outputDb", p.outputDb);
    }

    setParamValue(apvts, "compMode", static_cast<float>(p.compMode));
    setParamValue(apvts, "compPeak", p.compPeak);
    setParamValue(apvts, "compMakeup", p.compMakeup);
    setParamValue(apvts, "compMix", p.compMix);
    setParamValue(apvts, "compScHpf", p.compScHpf ? 1.0f : 0.0f);
}

void OscilloGrainAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    if (numSamples <= 0) return;

    double bpm = 120.0;
    if (auto* ph = getPlayHead()) {
        if (auto pos = ph->getPosition()) {
            if (auto b = pos->getBpm()) bpm = *b;
        }
    }

    auto params = readCurrentParams();
    engine.updateParameters(params, bpm);

    if (buffer.getNumChannels() == 1) {
        auto* ch0 = buffer.getWritePointer(0);
        float tmpR[512];
        int offset = 0;
        while (offset < numSamples) {
            const int n = std::min(512, numSamples - offset);
            std::memcpy(tmpR, ch0 + offset, sizeof(float) * static_cast<size_t>(n));
            engine.processBlock(ch0 + offset, tmpR, n);
            for (int i = 0; i < n; ++i) ch0[offset + i] = 0.5f * (ch0[offset + i] + tmpR[i]);
            offset += n;
        }
    } else if (buffer.getNumChannels() >= 2) {
        engine.processBlock(buffer.getWritePointer(0), buffer.getWritePointer(1), numSamples);
    }
}

int OscilloGrainAudioProcessor::getNumPrograms() { return getTotalPresetCount(); }
int OscilloGrainAudioProcessor::getCurrentProgram() { return activePresetIndex; }
void OscilloGrainAudioProcessor::setCurrentProgram(int index) { loadPresetByIndex(index); }

juce::String OscilloGrainAudioProcessor::getPresetNameSafe(int index) const {
    if (index >= 0 && index < static_cast<int>(factoryPresets.size()))
        return factoryPresets[static_cast<size_t>(index)].name;
    const int uIdx = index - static_cast<int>(factoryPresets.size());
    if (uIdx >= 0 && uIdx < static_cast<int>(userPresets.size()))
        return userPresets[static_cast<size_t>(uIdx)].name;
    return "Init Clean";
}

const juce::String OscilloGrainAudioProcessor::getProgramName(int index) {
    return getPresetNameSafe(index);
}

void OscilloGrainAudioProcessor::changeProgramName(int index, const juce::String& newName) {
    const int uIdx = index - static_cast<int>(factoryPresets.size());
    if (uIdx >= 0 && uIdx < static_cast<int>(userPresets.size()))
        renameUserPreset(uIdx, newName);
}

void OscilloGrainAudioProcessor::loadPresetByIndex(int combinedIndex) {
    const int total = getTotalPresetCount();
    if (total <= 0) return;
    combinedIndex = juce::jlimit(0, total - 1, combinedIndex);
    activePresetIndex = combinedIndex;
    const oscillo::PluginParams& target = (combinedIndex < static_cast<int>(factoryPresets.size()))
        ? factoryPresets[static_cast<size_t>(combinedIndex)].params
        : userPresets[static_cast<size_t>(combinedIndex - static_cast<int>(factoryPresets.size()))].params;

    applyParams(target, true);
    lastLoadedParams = readCurrentParams();
    if (activeSlotB) slotB = lastLoadedParams; else slotA = lastLoadedParams;
}

juce::String OscilloGrainAudioProcessor::getActivePresetDisplayName() const {
    juce::String base = getPresetNameSafe(activePresetIndex);
    auto cur = readCurrentParams();
    bool modified = std::fabs(cur.grainMs - lastLoadedParams.grainMs) > 1.5f
                 || std::fabs(cur.feedback - lastLoadedParams.feedback) > 1.0f
                 || std::fabs(cur.saturator - lastLoadedParams.saturator) > 0.2f
                 || std::fabs(cur.reverbMix - lastLoadedParams.reverbMix) > 1.0f
                 || std::fabs(cur.pitch - lastLoadedParams.pitch) > 0.3f
                 || cur.htOn != lastLoadedParams.htOn
                 || cur.delayType != lastLoadedParams.delayType;
    return modified ? (base + " *") : base;
}

void OscilloGrainAudioProcessor::saveUserPreset(const juce::String& name) {
    juce::String clean = name.trim();
    if (clean.isEmpty()) clean = "User Texture " + juce::String(static_cast<int>(userPresets.size()) + 1);
    oscillo::PresetEntry e;
    e.name = clean.toStdString();
    e.category = "Usuario";
    e.isUser = true;
    e.params = readCurrentParams();
    userPresets.push_back(e);
    activePresetIndex = static_cast<int>(factoryPresets.size() + userPresets.size()) - 1;
    lastLoadedParams = e.params;
    savePersistentUserData();
}

void OscilloGrainAudioProcessor::renameUserPreset(int userIdx, const juce::String& newName) {
    if (userIdx >= 0 && userIdx < static_cast<int>(userPresets.size()) && newName.trim().isNotEmpty()) {
        userPresets[static_cast<size_t>(userIdx)].name = newName.trim().toStdString();
        savePersistentUserData();
    }
}

void OscilloGrainAudioProcessor::deleteUserPreset(int userIdx) {
    if (userIdx >= 0 && userIdx < static_cast<int>(userPresets.size())) {
        userPresets.erase(userPresets.begin() + static_cast<std::ptrdiff_t>(userIdx));
        activePresetIndex = juce::jlimit(0, getTotalPresetCount() - 1, activePresetIndex);
        savePersistentUserData();
    }
}

bool OscilloGrainAudioProcessor::isFavorite(const juce::String& presetName) const {
    return favorites.find(presetName) != favorites.end();
}

void OscilloGrainAudioProcessor::toggleFavorite(const juce::String& presetName) {
    if (isFavorite(presetName)) favorites.erase(presetName);
    else favorites.insert(presetName);
    savePersistentUserData();
}

void OscilloGrainAudioProcessor::triggerMusicalRandomize() {
    randCounter = randCounter * 1664525u + 1013904223u + static_cast<uint32_t>(juce::Time::getMillisecondCounter());
    auto rp = oscillo::randomizeMusical(readCurrentParams(), mixOutputLocked.load(), randCounter);
    applyParams(rp, true);
}

void OscilloGrainAudioProcessor::selectSlotAB(bool useSlotB) {
    if (activeSlotB == useSlotB) return;
    if (activeSlotB) slotB = readCurrentParams();
    else slotA = readCurrentParams();
    activeSlotB = useSlotB;
    morphPosition = activeSlotB ? 1.0f : 0.0f;
    applyParams(activeSlotB ? slotB : slotA, true);
}

void OscilloGrainAudioProcessor::setMorphPosition(float t) {
    morphPosition = juce::jlimit(0.0f, 1.0f, t);
    auto m = oscillo::morphParams(slotA, slotB, morphPosition);
    applyParams(m, true);
}

juce::File OscilloGrainAudioProcessor::getStorageDir() const {
    auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Oscillo-Grain");
    if (!dir.exists()) dir.createDirectory();
    return dir;
}

juce::var OscilloGrainAudioProcessor::paramsToVar(const oscillo::PluginParams& p) {
    auto* obj = new juce::DynamicObject();
    obj->setProperty("htOn", p.htOn); obj->setProperty("htLoop", p.htLoop); obj->setProperty("htSpeed", p.htSpeed);
    obj->setProperty("htSmooth", p.htSmooth); obj->setProperty("htBand", p.htBand); obj->setProperty("htMix", p.htMix);
    obj->setProperty("tapeStopTime", p.tapeStopTime);
    obj->setProperty("delayType", p.delayType); obj->setProperty("syncDiv", p.syncDiv); obj->setProperty("reverse", p.reverse);
    obj->setProperty("grainMs", p.grainMs); obj->setProperty("density", p.density); obj->setProperty("spray", p.spray);
    obj->setProperty("feedback", p.feedback); obj->setProperty("chop", p.chop);
    obj->setProperty("saturator", p.saturator); obj->setProperty("distortion", p.distortion); obj->setProperty("bitcrush", p.bitcrush);
    obj->setProperty("foleyType", p.foleyType); obj->setProperty("foleyMix", p.foleyMix); obj->setProperty("foleyFollow", p.foleyFollow);
    obj->setProperty("colorTimbre", p.colorTimbre); obj->setProperty("fxOrder", p.fxOrder);
    obj->setProperty("pitch", p.pitch); obj->setProperty("chord", p.chord); obj->setProperty("modPitch", p.modPitch);
    obj->setProperty("vintageMod", p.vintageMod); obj->setProperty("lfoRate", p.lfoRate); obj->setProperty("lfoDepth", p.lfoDepth);
    obj->setProperty("modSource", p.modSource); obj->setProperty("modDest", p.modDest);
    obj->setProperty("chorusRate", p.chorusRate); obj->setProperty("chorusDepth", p.chorusDepth); obj->setProperty("chorusMix", p.chorusMix);
    obj->setProperty("reverbMix", p.reverbMix); obj->setProperty("reverbDecay", p.reverbDecay);
    obj->setProperty("reverbPreDelay", p.reverbPreDelay); obj->setProperty("reverbReverse", p.reverbReverse);
    obj->setProperty("eqOn", p.eqOn); obj->setProperty("eqHpfFreq", p.eqHpfFreq);
    obj->setProperty("eqLowFreq", p.eqLowFreq); obj->setProperty("eqLowGain", p.eqLowGain);
    obj->setProperty("eqMidFreq", p.eqMidFreq); obj->setProperty("eqMidGain", p.eqMidGain); obj->setProperty("eqMidQ", p.eqMidQ);
    obj->setProperty("eqHighFreq", p.eqHighFreq); obj->setProperty("eqHighGain", p.eqHighGain); obj->setProperty("eqLpfFreq", p.eqLpfFreq);
    obj->setProperty("ducking", p.ducking); obj->setProperty("width", p.width); obj->setProperty("sideOnly", p.sideOnly);
    obj->setProperty("dryWet", p.dryWet); obj->setProperty("outputDb", p.outputDb);
    obj->setProperty("compMode", p.compMode); obj->setProperty("compPeak", p.compPeak);
    obj->setProperty("compMakeup", p.compMakeup); obj->setProperty("compMix", p.compMix); obj->setProperty("compScHpf", p.compScHpf);
    return juce::var(obj);
}

oscillo::PluginParams OscilloGrainAudioProcessor::varToParams(const juce::var& v) {
    oscillo::PluginParams p;
    auto* o = v.getDynamicObject();
    if (!o) return p;
    auto gf = [&](const char* k, float def) { return o->hasProperty(k) ? static_cast<float>(o->getProperty(k)) : def; };
    auto gi = [&](const char* k, int def) { return o->hasProperty(k) ? static_cast<int>(o->getProperty(k)) : def; };
    auto gb = [&](const char* k, bool def) { return o->hasProperty(k) ? static_cast<bool>(o->getProperty(k)) : def; };

    p.htOn = gb("htOn", p.htOn); p.htLoop = gi("htLoop", p.htLoop); p.htSpeed = gi("htSpeed", p.htSpeed);
    p.htSmooth = gf("htSmooth", p.htSmooth); p.htBand = gf("htBand", p.htBand); p.htMix = gf("htMix", p.htMix);
    p.tapeStopTime = gi("tapeStopTime", p.tapeStopTime);
    p.delayType = gi("delayType", p.delayType); p.syncDiv = gi("syncDiv", p.syncDiv); p.reverse = gf("reverse", p.reverse);
    p.grainMs = gf("grainMs", p.grainMs); p.density = gf("density", p.density); p.spray = gf("spray", p.spray);
    p.feedback = gf("feedback", p.feedback); p.chop = gb("chop", p.chop);
    p.saturator = gf("saturator", p.saturator); p.distortion = gf("distortion", p.distortion); p.bitcrush = gf("bitcrush", p.bitcrush);
    p.foleyType = gi("foleyType", p.foleyType); p.foleyMix = gf("foleyMix", p.foleyMix); p.foleyFollow = gb("foleyFollow", p.foleyFollow);
    p.colorTimbre = gf("colorTimbre", p.colorTimbre); p.fxOrder = gi("fxOrder", p.fxOrder);
    p.pitch = gf("pitch", p.pitch); p.chord = gi("chord", p.chord); p.modPitch = gf("modPitch", p.modPitch);
    p.vintageMod = gb("vintageMod", p.vintageMod); p.lfoRate = gf("lfoRate", p.lfoRate); p.lfoDepth = gf("lfoDepth", p.lfoDepth);
    p.modSource = gi("modSource", p.modSource); p.modDest = gi("modDest", p.modDest);
    p.chorusRate = gf("chorusRate", p.chorusRate); p.chorusDepth = gf("chorusDepth", p.chorusDepth); p.chorusMix = gf("chorusMix", p.chorusMix);
    p.reverbMix = gf("reverbMix", p.reverbMix); p.reverbDecay = gf("reverbDecay", p.reverbDecay);
    p.reverbPreDelay = gf("reverbPreDelay", p.reverbPreDelay); p.reverbReverse = gb("reverbReverse", p.reverbReverse);
    p.eqOn = gb("eqOn", p.eqOn); p.eqHpfFreq = gf("eqHpfFreq", p.eqHpfFreq);
    p.eqLowFreq = gf("eqLowFreq", p.eqLowFreq); p.eqLowGain = gf("eqLowGain", p.eqLowGain);
    p.eqMidFreq = gf("eqMidFreq", p.eqMidFreq); p.eqMidGain = gf("eqMidGain", p.eqMidGain); p.eqMidQ = gf("eqMidQ", p.eqMidQ);
    p.eqHighFreq = gf("eqHighFreq", p.eqHighFreq); p.eqHighGain = gf("eqHighGain", p.eqHighGain); p.eqLpfFreq = gf("eqLpfFreq", p.eqLpfFreq);
    p.ducking = gf("ducking", p.ducking); p.width = gf("width", p.width); p.sideOnly = gb("sideOnly", p.sideOnly);
    p.dryWet = gf("dryWet", p.dryWet); p.outputDb = gf("outputDb", p.outputDb);
    p.compMode = gi("compMode", p.compMode); p.compPeak = gf("compPeak", p.compPeak);
    p.compMakeup = gf("compMakeup", p.compMakeup); p.compMix = gf("compMix", p.compMix); p.compScHpf = gb("compScHpf", p.compScHpf);
    return p;
}

juce::String OscilloGrainAudioProcessor::exportPresetToJson(bool exportAllUser) const {
    auto* root = new juce::DynamicObject();
    root->setProperty("plugin", "OSCILLO-GRAIN");
    root->setProperty("version", "1.0.0");
    juce::Array<juce::var> arr;
    if (exportAllUser && !userPresets.empty()) {
        for (const auto& up : userPresets) {
            auto* item = new juce::DynamicObject();
            item->setProperty("name", juce::String(up.name));
            item->setProperty("params", paramsToVar(up.params));
            arr.add(juce::var(item));
        }
    } else {
        auto* item = new juce::DynamicObject();
        item->setProperty("name", getPresetNameSafe(activePresetIndex));
        item->setProperty("params", paramsToVar(readCurrentParams()));
        arr.add(juce::var(item));
    }
    root->setProperty("presets", arr);
    return juce::JSON::toString(juce::var(root), false);
}

bool OscilloGrainAudioProcessor::importPresetFromJson(const juce::String& jsonText) {
    auto parsed = juce::JSON::parse(jsonText);
    auto* root = parsed.getDynamicObject();
    if (!root) return false;
    if (root->hasProperty("presets") && root->getProperty("presets").isArray()) {
        auto* arr = root->getProperty("presets").getArray();
        if (arr == nullptr || arr->isEmpty()) return false;
        for (const auto& item : *arr) {
            if (auto* io = item.getDynamicObject()) {
                oscillo::PresetEntry e;
                e.name = io->getProperty("name").toString().toStdString();
                if (e.name.empty()) e.name = "Imported Preset";
                e.category = "Usuario";
                e.isUser = true;
                e.params = varToParams(io->getProperty("params"));
                userPresets.push_back(e);
            }
        }
        if (userPresets.empty()) return false;
        activePresetIndex = static_cast<int>(factoryPresets.size() + userPresets.size()) - 1;
        applyParams(userPresets.back().params, true);
        savePersistentUserData();
        return true;
    }
    if (root->hasProperty("params")) {
        auto p = varToParams(root->getProperty("params"));
        applyParams(p, true);
        return true;
    }
    return false;
}

void OscilloGrainAudioProcessor::loadPersistentUserData() {
    auto file = getStorageDir().getChildFile("user_bank.json");
    if (!file.existsAsFile()) return;
    auto parsed = juce::JSON::parse(file.loadFileAsString());
    auto* root = parsed.getDynamicObject();
    if (!root) return;
    if (auto* favArr = root->getProperty("favorites").getArray()) {
        for (const auto& f : *favArr) favorites.insert(f.toString());
    }
    if (auto* uArr = root->getProperty("userPresets").getArray()) {
        for (const auto& item : *uArr) {
            if (auto* io = item.getDynamicObject()) {
                oscillo::PresetEntry e;
                e.name = io->getProperty("name").toString().toStdString();
                e.category = "Usuario";
                e.isUser = true;
                e.params = varToParams(io->getProperty("params"));
                userPresets.push_back(e);
            }
        }
    }
}

void OscilloGrainAudioProcessor::savePersistentUserData() const {
    auto* root = new juce::DynamicObject();
    juce::Array<juce::var> favArr;
    for (const auto& f : favorites) favArr.add(f);
    root->setProperty("favorites", favArr);

    juce::Array<juce::var> uArr;
    for (const auto& up : userPresets) {
        auto* item = new juce::DynamicObject();
        item->setProperty("name", juce::String(up.name));
        item->setProperty("params", paramsToVar(up.params));
        uArr.add(juce::var(item));
    }
    root->setProperty("userPresets", uArr);
    getStorageDir().getChildFile("user_bank.json").replaceWithText(juce::JSON::toString(juce::var(root), false));
}

void OscilloGrainAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    if (xml != nullptr) copyXmlToBinary(*xml, destData);
}

void OscilloGrainAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType())) {
        apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
    }
}

juce::AudioProcessorEditor* OscilloGrainAudioProcessor::createEditor() {
    return new OscilloGrainAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new OscilloGrainAudioProcessor();
}
