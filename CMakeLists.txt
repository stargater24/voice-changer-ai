cmake_minimum_required(VERSION 3.22)

if(APPLE AND NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
endif()

project(VoiceChangerAI VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        9.0.7
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

# ---------------------------------------------------------------------------
# The app and plugins: one codebase builds Standalone, VST3 and (on Mac) AU.
# ---------------------------------------------------------------------------
set(VCAI_FORMATS Standalone VST3)
if(APPLE)
    list(APPEND VCAI_FORMATS AU)
endif()

juce_add_plugin(VoiceChangerAI
    COMPANY_NAME                  "Voice Mode"
    BUNDLE_ID                     "io.github.stargater24.voicechangerai"
    PLUGIN_MANUFACTURER_CODE      Vcai
    PLUGIN_CODE                   Vch1
    FORMATS                       ${VCAI_FORMATS}
    PRODUCT_NAME                  "Voice Mode"
    IS_SYNTH                      FALSE
    NEEDS_MIDI_INPUT              FALSE
    NEEDS_MIDI_OUTPUT             FALSE
    IS_MIDI_EFFECT                FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT    "Voice Mode processes your microphone in real time."
    COPY_PLUGIN_AFTER_BUILD       FALSE)

target_sources(VoiceChangerAI PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/DeviceBar.cpp
    Source/InputBridge.cpp
    Source/PitchFormantShifter.cpp)

target_compile_definitions(VoiceChangerAI PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(VoiceChangerAI
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Headless DSP tests (no audio device needed). Run with: ctest --test-dir build
# ---------------------------------------------------------------------------
juce_add_console_app(DspTests PRODUCT_NAME "DspTests")

target_sources(DspTests PRIVATE
    Tests/DspTests.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/DeviceBar.cpp
    Source/InputBridge.cpp
    Source/PitchFormantShifter.cpp)

target_compile_definitions(DspTests PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JucePlugin_Name="Voice Mode")

target_link_libraries(DspTests
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

enable_testing()
add_test(NAME DspTests COMMAND DspTests)

# ---------------------------------------------------------------------------
# Renders the plugin window to a PNG (handy for checking the layout headless).
# ---------------------------------------------------------------------------
juce_add_console_app(EditorSnapshot PRODUCT_NAME "EditorSnapshot")
target_sources(EditorSnapshot PRIVATE
    Tools/EditorSnapshot.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/DeviceBar.cpp
    Source/InputBridge.cpp
    Source/PitchFormantShifter.cpp)
target_compile_definitions(EditorSnapshot PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JucePlugin_Name="Voice Mode")
target_link_libraries(EditorSnapshot
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags)
