cmake_minimum_required(VERSION 3.22)

# Must be set before project() so it applies to every target on macOS.
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

project(CompMan VERSION 0.7.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(COMPMAN_TESTS "Build the engine unit tests" ON)
option(COMPMAN_CLAP  "Also build a CLAP plugin (needs clap-juce-extensions, downloaded automatically)" OFF)
set(COMPMAN_JUCE_TAG "8.0.4" CACHE STRING "JUCE git tag to download")

# ---------------------------------------------------------------------------
# JUCE is downloaded automatically the first time you configure (needs git + internet).
# ---------------------------------------------------------------------------
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        ${COMPMAN_JUCE_TAG}
    GIT_SHALLOW    ON)
FetchContent_MakeAvailable(JUCE)

# Formats: VST3 everywhere, AU on macOS (Logic / GarageBand), Standalone app for testing.
set(COMPMAN_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND COMPMAN_FORMATS AU)
endif()

juce_add_plugin(CompMan
    COMPANY_NAME              "OCR Audio"
    BUNDLE_ID                 com.ocraudio.compman
    ICON_BIG                  "${CMAKE_CURRENT_SOURCE_DIR}/assets/ocr_crown_purple.png"
    PLUGIN_MANUFACTURER_CODE  Ocra
    PLUGIN_CODE               Cmp1
    FORMATS                   ${COMPMAN_FORMATS}
    PRODUCT_NAME              "CompMan"
    DESCRIPTION               "CompMan by OCR Audio"
    IS_SYNTH                  FALSE
    NEEDS_MIDI_INPUT          TRUE
    NEEDS_MIDI_OUTPUT         FALSE
    IS_MIDI_EFFECT            FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES           Fx Dynamics
    AU_MAIN_TYPE              kAudioUnitType_MusicEffect
    COPY_PLUGIN_AFTER_BUILD   FALSE)

# Logo and other images, compiled into the plugin
juce_add_binary_data(CompManAssets SOURCES assets/ocr_crown_purple.png docs/manual/CompMan-Manual.html)

target_sources(CompMan PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/CompManLookAndFeel.cpp
    Source/PresetManager.cpp
    Source/ocr_licensing/OCRLicensing.cpp)

target_include_directories(CompMan PRIVATE Source)

target_compile_definitions(CompMan PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_USE_MP3AUDIOFORMAT=1)

target_link_libraries(CompMan
    PRIVATE
        CompManAssets
        juce::juce_audio_utils
        juce::juce_cryptography
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Optional CLAP build (Bitwig, Reaper, FL Studio 2024+, Studio One 7+)
if(COMPMAN_CLAP)
    FetchContent_Declare(clap-juce-extensions
        GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
        GIT_TAG        main
        GIT_SUBMODULES_RECURSE ON)
    FetchContent_MakeAvailable(clap-juce-extensions)
    clap_juce_extensions_plugin(TARGET CompMan
        CLAP_ID "com.ocraudio.compman"
        CLAP_FEATURES audio-effect compressor stereo)
endif()

# ---------------------------------------------------------------------------
# Engine tests (no JUCE needed)
# ---------------------------------------------------------------------------
if(COMPMAN_TESTS)
    add_executable(CompManEngineTests tests/engine_test.cpp)
    target_include_directories(CompManEngineTests PRIVATE Source)
    enable_testing()
    add_test(NAME engine COMMAND CompManEngineTests)
endif()
