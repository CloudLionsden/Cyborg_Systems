cmake_minimum_required(VERSION 3.22)
project(CYBORG VERSION 4.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Use a local JUCE checkout if provided, otherwise download JUCE 8.0.4
if(DEFINED JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(CYBORG
    COMPANY_NAME "Brian Reed"
    PLUGIN_MANUFACTURER_CODE Brrd
    PLUGIN_CODE Cybg
    FORMATS VST3 AU Standalone
    PRODUCT_NAME "CYBORG"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Delay Reverb Distortion)

target_sources(CYBORG PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)

target_compile_definitions(CYBORG PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(CYBORG
    PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# ---------------- CYBORG STATION: chord + melody instrument with the CYBORG rack built in ----------------
juce_add_plugin(CYBORG_STATION
    COMPANY_NAME "Brian Reed"
    PLUGIN_MANUFACTURER_CODE Brrd
    PLUGIN_CODE Cyst
    FORMATS VST3 AU Standalone
    PRODUCT_NAME "CYBORG STATION"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice)

target_sources(CYBORG_STATION PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/Station/StationProcessor.cpp Source/Station/StationEditor.cpp Source/Station/SoundPage.cpp)
target_compile_definitions(CYBORG_STATION PUBLIC
    CYBORG_STATION=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(CYBORG_STATION
    PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# ---------------- CYBORG TITAN: 4-layer synth (2,888 sounds) with the CYBORG rack built in ----------------
juce_add_plugin(CYBORG_TITAN
    COMPANY_NAME "Brian Reed"
    PLUGIN_MANUFACTURER_CODE Brrd
    PLUGIN_CODE Cytn
    FORMATS VST3 AU Standalone
    PRODUCT_NAME "CYBORG TITAN"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice)

target_sources(CYBORG_TITAN PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/Titan/TitanProcessor.cpp Source/Titan/TitanEditor.cpp)
target_compile_definitions(CYBORG_TITAN PUBLIC
    CYBORG_TITAN=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(CYBORG_TITAN
    PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# Offline test harness: renders audio through every effect and checks the output is sane
if(CYBORG_BUILD_TEST)
    juce_add_console_app(CyborgTest PRODUCT_NAME "CyborgTest")
    target_sources(CyborgTest PRIVATE Tests/RenderTest.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/Station/StationProcessor.cpp Source/Station/StationEditor.cpp Source/Station/SoundPage.cpp Source/Titan/TitanProcessor.cpp Source/Titan/TitanEditor.cpp)
    target_compile_definitions(CyborgTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="CYBORG")
    target_link_libraries(CyborgTest PRIVATE juce::juce_audio_utils juce::juce_dsp)
endif()
