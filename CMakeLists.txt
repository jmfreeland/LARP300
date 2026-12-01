cmake_minimum_required(VERSION 3.22)
project(LARP300 VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")

add_subdirectory(external/JUCE)

juce_add_plugin(LARP300
    COMPANY_NAME "LARP"
    PRODUCT_NAME "LARP 300"
    BUNDLE_ID "com.larp.larp300"
    PLUGIN_MANUFACTURER_CODE Larp
    PLUGIN_CODE L300
    FORMATS VST3 AU Standalone
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD TRUE
    VST3_CATEGORIES Fx Tools
    AU_MAIN_TYPE kAudioUnitType_Effect)

target_sources(LARP300 PRIVATE
    Source/M300Data.cpp
    Source/M300Protocol.cpp
    Source/DeviceLink.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/PresetBrowser.cpp
    Source/PresetText.cpp
    Source/PresetLibrary.cpp)

target_compile_definitions(LARP300 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(LARP300
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags
           juce::juce_recommended_lto_flags
           juce::juce_recommended_warning_flags)

# Offscreen editor renderer used for visual checks (not shipped)
juce_add_console_app(LARP300Snapshot PRODUCT_NAME "LARP300Snapshot")
target_sources(LARP300Snapshot PRIVATE
    tools/Snapshot.cpp
    Source/M300Data.cpp
    Source/M300Protocol.cpp
    Source/DeviceLink.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/PresetBrowser.cpp
    Source/PresetText.cpp
    Source/PresetLibrary.cpp)
target_compile_definitions(LARP300Snapshot PRIVATE
    JucePlugin_Name="LARP 300" JucePlugin_Build_Standalone=0
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(LARP300Snapshot PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)

# ---- Tests ---------------------------------------------------------------------------
# Offline protocol/processor tests against bytes captured from a real 300:  ctest --test-dir build -C Release
# Hardware test (needs the 300 connected):  LARP300HwTest --list, then --port N [--ch 1] [--write] [--tables]
set(LARP300_CORE_SOURCES
    Source/M300Data.cpp
    Source/M300Protocol.cpp
    Source/DeviceLink.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/PresetBrowser.cpp
    Source/PresetText.cpp
    Source/PresetLibrary.cpp)
foreach(tool LARP300Tests LARP300HwTest)
    juce_add_console_app(${tool} PRODUCT_NAME "${tool}")
    target_sources(${tool} PRIVATE ${LARP300_CORE_SOURCES})
    target_compile_definitions(${tool} PRIVATE
        JucePlugin_Name="LARP 300" JucePlugin_Build_Standalone=0
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(${tool} PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
endforeach()
target_sources(LARP300Tests PRIVATE tests/ProtocolTests.cpp)
target_sources(LARP300HwTest PRIVATE tools/HwTest.cpp)

enable_testing()
add_test(NAME protocol COMMAND LARP300Tests)
