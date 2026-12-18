cmake_minimum_required(VERSION 3.22)
project(PsyDrive VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.6
    GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

if(APPLE)
    set(PSY_FORMATS VST3 AU)
else()
    set(PSY_FORMATS VST3)
endif()

juce_add_plugin(PsyDrive
    COMPANY_NAME "Erreti"
    PLUGIN_MANUFACTURER_CODE Errt
    PLUGIN_CODE Pdrv
    FORMATS ${PSY_FORMATS}
    PRODUCT_NAME "PsyDrive"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx Distortion
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(PsyDrive PRIVATE
    DriveProcessor.cpp
    DriveProcessor.h
    DriveEditor.cpp
    DriveEditor.h
    DriveEngine.h
    PsyUI.h)
target_include_directories(PsyDrive PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

target_compile_definitions(PsyDrive PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(PsyDrive
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags
           juce::juce_recommended_warning_flags)
