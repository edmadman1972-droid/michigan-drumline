cmake_minimum_required(VERSION 3.22)

# Build one plugin that runs on both Apple Silicon and Intel Macs
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Mac architectures")
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

project(MichiganDrumline VERSION 1.0.0)

# Download the JUCE framework automatically
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    ON)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(MichiganDrumline
    COMPANY_NAME               "Outcold Records"
    BUNDLE_ID                  com.outcoldrecords.michigandrumline
    PRODUCT_NAME               "Michigan Drumline"
    IS_SYNTH                   TRUE
    NEEDS_MIDI_INPUT           TRUE
    NEEDS_MIDI_OUTPUT          FALSE
    IS_MIDI_EFFECT             FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD    TRUE
    PLUGIN_MANUFACTURER_CODE   Otcd
    PLUGIN_CODE                Mdl1
    VST3_CATEGORIES            Instrument Drum
    ICON_BIG                   "${CMAKE_CURRENT_LIST_DIR}/Resources/Images/outcold_logo_1024.png"
    FORMATS                    VST3 AU Standalone)

# The factory drum recordings (CC0, Versilian Community Sample Library)
file(GLOB KIT_WAVS CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/Resources/Kit/*.wav")
juce_add_binary_data(MichiganDrumlineKit SOURCES ${KIT_WAVS})

# Outcold Records logo (shown in the plugin window)
juce_add_binary_data(MichiganDrumlineArt HEADER_NAME ArtData.h NAMESPACE ArtData
    SOURCES "${CMAKE_CURRENT_LIST_DIR}/Resources/Images/outcold_logo.png")

target_sources(MichiganDrumline PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(MichiganDrumline PRIVATE Source/dsp)
target_compile_features(MichiganDrumline PRIVATE cxx_std_17)

target_compile_definitions(MichiganDrumline PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(MichiganDrumline
    PRIVATE
        MichiganDrumlineKit
        MichiganDrumlineArt
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
