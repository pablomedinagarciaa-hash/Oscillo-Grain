cmake_minimum_required(VERSION 3.22)
project(OscilloGrain VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.16-security
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

set(OSCILLO_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND OSCILLO_FORMATS AU)
endif()

juce_add_plugin(OscilloGrain
    COMPANY_NAME "PMG Audio"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Pmga
    PLUGIN_CODE Oscg
    FORMATS \${OSCILLO_FORMATS}
    PRODUCT_NAME "OSCILLO-GRAIN"
    VST3_CATEGORIES Fx Delay Distortion Reverb
)

juce_generate_juce_header(OscilloGrain)

target_sources(OscilloGrain PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
    Source/DSP/DspUtils.h
    Source/DSP/HalfTimeTapeStop.h
    Source/DSP/GranularDelay.h
    Source/DSP/ColorTexture.h
    Source/DSP/AnalogChorus.h
    Source/DSP/SpatialReverb.h
    Source/DSP/ParametricEQ.h
    Source/DSP/AnalogCompressor.h
    Source/DSP/OscilloGrainEngine.h
    Source/Presets/PresetData.h
    Source/Presets/FactoryPresets.h
    Source/UI/RetroLookAndFeel.h
    Source/UI/CrtOscilloscope.h
    Source/UI/MiniCrtEQ.h
    Source/UI/AnalogVuMeter.h
    Source/UI/PresetBrowserOverlay.h
)

target_compile_definitions(OscilloGrain PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_MODAL_LOOPS_PERMITTED=0
)

if(MSVC)
    target_compile_options(OscilloGrain PRIVATE /utf-8 /bigobj)
endif()

target_link_libraries(OscilloGrain PRIVATE
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_gui_extra
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
)
