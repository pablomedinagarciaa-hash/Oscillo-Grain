#pragma once
#include <JuceHeader.h>
#include "DSP/OscilloGrainEngine.h"
#include "Presets/PresetData.h"
#include "Presets/FactoryPresets.h"
#include <set>

class OscilloGrainAudioProcessor : public juce::AudioProcessor {
public:
    OscilloGrainAudioProcessor();
    ~OscilloGrainAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Oscillo-Grain"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // Public APVTS & DSP Engine access for 60 FPS UI
    juce::AudioProcessorValueTreeState apvts;
    oscillo::OscilloGrainEngine engine;

    // Preset / State Management
    oscillo::PluginParams readCurrentParams() const;
    void applyParams(const oscillo::PluginParams& p, bool respectLock);

    const std::vector<oscillo::PresetEntry>& getFactoryPresets() const { return factoryPresets; }
    const std::vector<oscillo::PresetEntry>& getUserPresets() const { return userPresets; }

    void loadPresetByIndex(int combinedIndex);
    int getTotalPresetCount() const { return static_cast<int>(factoryPresets.size() + userPresets.size()); }
    int getActivePresetIndex() const { return activePresetIndex; }
    juce::String getPresetNameSafe(int index) const;
    juce::String getActivePresetDisplayName() const;

    void saveUserPreset(const juce::String& name);
    void renameUserPreset(int userIdx, const juce::String& newName);
    void deleteUserPreset(int userIdx);

    bool isFavorite(const juce::String& presetName) const;
    void toggleFavorite(const juce::String& presetName);

    void triggerMusicalRandomize();

    // Lock DRY/WET & OUTPUT
    void setMixOutputLock(bool locked) { mixOutputLocked.store(locked); }
    bool isMixOutputLock() const { return mixOutputLocked.load(); }

    // A/B Comparator & Continuous Morph
    void selectSlotAB(bool useSlotB);
    bool isSlotB() const { return activeSlotB; }
    void setMorphPosition(float t); // 0.0 = A, 1.0 = B
    float getMorphPosition() const { return morphPosition; }

    // JSON Import / Export
    juce::String exportPresetToJson(bool exportAllUser) const;
    bool importPresetFromJson(const juce::String& jsonText);

    double getLastKnownSampleRate() const { return currentSampleRate; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    juce::File getStorageDir() const;
    void loadPersistentUserData();
    void savePersistentUserData() const;

    static juce::var paramsToVar(const oscillo::PluginParams& p);
    static oscillo::PluginParams varToParams(const juce::var& v);

    std::vector<oscillo::PresetEntry> factoryPresets;
    std::vector<oscillo::PresetEntry> userPresets;
    std::set<juce::String> favorites;

    int activePresetIndex = 0;
    oscillo::PluginParams lastLoadedParams;
    std::atomic<bool> mixOutputLocked{ false };

    oscillo::PluginParams slotA, slotB;
    bool activeSlotB = false;
    float morphPosition = 0.0f;
    double currentSampleRate = 44100.0;
    uint32_t randCounter = 104729u;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OscilloGrainAudioProcessor)
};
