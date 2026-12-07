cmake_minimum_required(VERSION 3.22)
project(Fennary VERSION 1.0.0 LANGUAGES C CXX)

# Statically link the MSVC runtime so the plugin does not need the Visual C++ redistributable
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(FENNARY_BUILD_TESTS "Build the offline audio/GUI test program" OFF)
set(FENNARY_JUCE_DIR "" CACHE PATH "Optional path to a local JUCE checkout (otherwise it is downloaded)")

if(FENNARY_JUCE_DIR)
    add_subdirectory(${FENNARY_JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_binary_data(FennaryAssets SOURCES Assets/logo.png)
set_target_properties(FennaryAssets PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

set(FENNARY_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

juce_add_plugin(Fennary
    COMPANY_NAME "Fennary"
    PLUGIN_MANUFACTURER_CODE Fnry
    PLUGIN_CODE Fdrm
    FORMATS VST3 Standalone
    PRODUCT_NAME "Fennary Drum Sampler"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Drum Sampler)

target_sources(Fennary PRIVATE ${FENNARY_SOURCES})

target_compile_definitions(Fennary PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=1)

target_link_libraries(Fennary
    PRIVATE
        FennaryAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(MSVC)
    target_compile_options(Fennary PRIVATE /utf-8)
endif()

if(FENNARY_BUILD_TESTS)
    juce_add_console_app(FennaryTest PRODUCT_NAME "FennaryTest")
    target_sources(FennaryTest PRIVATE ${FENNARY_SOURCES} Tests/TestMain.cpp)
    target_include_directories(FennaryTest PRIVATE Source)
    target_compile_definitions(FennaryTest PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1
        JucePlugin_Name="Fennary" JucePlugin_WantsMidiInput=1 JucePlugin_ProducesMidiOutput=0
        JucePlugin_IsMidiEffect=0 JucePlugin_IsSynth=1 JucePlugin_EditorRequiresKeyboardFocus=0)
    target_link_libraries(FennaryTest PRIVATE
        FennaryAssets juce::juce_audio_utils juce::juce_dsp
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
