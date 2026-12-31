cmake_minimum_required(VERSION 3.22)
project(TITREVERB VERSION 0.1.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.6 GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)
juce_add_binary_data(TITREVERBAssets SOURCES assets/bg_v1.jpg)
set(TITREVERB_FORMATS VST3)
if(APPLE)
    list(APPEND TITREVERB_FORMATS AU)
endif()
juce_add_plugin(TITREVERB
    COMPANY_NAME "TIT Audio" PLUGIN_MANUFACTURER_CODE Titr PLUGIN_CODE Trev
    FORMATS ${TITREVERB_FORMATS} AU_MAIN_TYPE kAudioUnitType_Effect PRODUCT_NAME "TIT REVERB"
    IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Reverb)
target_sources(TITREVERB PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/TitReverbCore.cpp)
target_compile_definitions(TITREVERB PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(TITREVERB PRIVATE TITREVERBAssets juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
