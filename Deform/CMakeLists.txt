cmake_minimum_required(VERSION 3.22)
project(Deform VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")
endif()

option(DEFORM_COPY_AFTER_BUILD "Copy the plugin into the system plugin folder after building" OFF)

include(FetchContent)
FetchContent_Declare(juce
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(juce)

if(APPLE)
    set(DEFORM_FORMATS VST3 AU)
else()
    set(DEFORM_FORMATS VST3)
endif()

juce_add_plugin(Deform
    COMPANY_NAME "Deform Audio"
    BUNDLE_ID com.deformaudio.deform
    PLUGIN_MANUFACTURER_CODE Dfrm
    PLUGIN_CODE Dfm1
    FORMATS ${DEFORM_FORMATS}
    PRODUCT_NAME "Deform"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx Distortion
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD ${DEFORM_COPY_AFTER_BUILD})

target_sources(Deform PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(Deform PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Deform
    PRIVATE
        juce::juce_audio_processors
        juce::juce_dsp
        juce::juce_gui_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
