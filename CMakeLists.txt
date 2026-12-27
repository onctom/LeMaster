cmake_minimum_required(VERSION 3.22)

project(LeMaster
    VERSION 1.0.0
    DESCRIPTION "Analog-modeled tube stereo master compressor"
    LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures")
endif()

#===============================================================================
# Options
#===============================================================================
option(LEMASTER_BUILD_TESTS "Build the DSP, processor and editor tests" ON)
option(LEMASTER_BUILD_PREVIEW "Build the off-screen interface renderer" OFF)
option(LEMASTER_ENABLE_LV2 "Also build an LV2 plug-in on Linux" OFF)

set(JUCE_DIR "$ENV{JUCE_DIR}" CACHE PATH
    "Path to a local JUCE 9 source tree. If empty, ~/JUCE is used when present, otherwise JUCE is fetched.")
if(NOT JUCE_DIR)
    if(EXISTS "$ENV{HOME}/JUCE/CMakeLists.txt")
        set(JUCE_DIR "$ENV{HOME}/JUCE" CACHE PATH
            "Path to a local JUCE 9 source tree. If empty, ~/JUCE is used when present, otherwise JUCE is fetched." FORCE)
    elseif(DEFINED ENV{USERPROFILE} AND EXISTS "$ENV{USERPROFILE}/JUCE/CMakeLists.txt")
        set(JUCE_DIR "$ENV{USERPROFILE}/JUCE" CACHE PATH
            "Path to a local JUCE 9 source tree. If empty, ~/JUCE is used when present, otherwise JUCE is fetched." FORCE)
    endif()
endif()

if(JUCE_DIR)
    message(STATUS "LeMaster: using local JUCE from ${JUCE_DIR}")
    add_subdirectory("${JUCE_DIR}" "${CMAKE_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)
else()
    message(STATUS "LeMaster: fetching JUCE 9.0.7 from GitHub")
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.7
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

#===============================================================================
# Plug-in formats
#===============================================================================
set(LEMASTER_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND LEMASTER_FORMATS AU)
elseif(UNIX AND LEMASTER_ENABLE_LV2)
    list(APPEND LEMASTER_FORMATS LV2)
endif()

#===============================================================================
# Embedded artwork, brand assets and typefaces
#===============================================================================
juce_add_binary_data(LeMasterAssets
    HEADER_NAME LeMasterAssets.h
    NAMESPACE LeMasterAssets
    SOURCES
        Assets/LeMasterPanel.jpg
        Assets/onctom_lockup.png
        Assets/fonts/BarlowCondensed-Medium.ttf
        Assets/fonts/BarlowCondensed-SemiBold.ttf
        Assets/fonts/CormorantGaramond-Bold.ttf)

#===============================================================================
# Shared sources
#===============================================================================
set(LEMASTER_SOURCES
    Source/Version.h
    Source/Parameters.cpp
    Source/Parameters.h
    Source/dsp/TubeCompressor.cpp
    Source/dsp/TubeCompressor.h
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
    Source/ui/Theme.cpp
    Source/ui/Theme.h
    Source/ui/KnobComponent.cpp
    Source/ui/KnobComponent.h
    Source/ui/LampButton.cpp
    Source/ui/LampButton.h
    Source/ui/ToggleSwitch.cpp
    Source/ui/ToggleSwitch.h
    Source/ui/IndicatorLed.cpp
    Source/ui/IndicatorLed.h
    Source/ui/AnalogMeter.cpp
    Source/ui/AnalogMeter.h
    Source/ui/MainPanel.cpp
    Source/ui/MainPanel.h)

set(LEMASTER_COMMON_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

#===============================================================================
# Plug-in target (VST3 + Standalone; AU on macOS; optional LV2 on Linux)
#===============================================================================
juce_add_plugin(LeMaster
    COMPANY_NAME "oncTom"
    BUNDLE_ID "com.onctom.lemaster"
    PRODUCT_NAME "LeMaster"
    PLUGIN_NAME "LeMaster"
    DESCRIPTION "Analog-modeled tube stereo master compressor"
    VERSION ${PROJECT_VERSION}
    BUILD_VERSION ${PROJECT_VERSION}
    PLUGIN_MANUFACTURER_CODE Onct
    PLUGIN_CODE Lmst
    IS_SYNTH FALSE
    IS_MIDI_EFFECT FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES "Fx|Dynamics"
    AU_MAIN_TYPE "kAudioUnitType_Effect"
    LV2URI "urn:onctom:lemaster"
    ICON_BIG "Assets/onctom_icon.png"
    ICON_SMALL "Assets/onctom_icon.png"
    FORMATS ${LEMASTER_FORMATS}
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(LeMaster PRIVATE ${LEMASTER_SOURCES})
target_include_directories(LeMaster PRIVATE Source)
target_compile_definitions(LeMaster PRIVATE ${LEMASTER_COMMON_DEFINITIONS})
target_link_libraries(LeMaster
    PRIVATE
        LeMasterAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

#===============================================================================
# Off-screen preview renderer (documentation screenshots)
#===============================================================================
if(LEMASTER_BUILD_PREVIEW)
    juce_add_console_app(LeMasterPreview PRODUCT_NAME "LeMasterPreview")
    target_sources(LeMasterPreview PRIVATE Tools/PreviewRender.cpp ${LEMASTER_SOURCES})
    target_include_directories(LeMasterPreview PRIVATE Source)
    target_compile_definitions(LeMasterPreview PRIVATE
        ${LEMASTER_COMMON_DEFINITIONS}
        JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(LeMasterPreview
        PRIVATE
            LeMasterAssets
            juce::juce_audio_utils
            juce::juce_dsp
            juce::juce_gui_extra
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
endif()

#===============================================================================
# Tests
#===============================================================================
if(LEMASTER_BUILD_TESTS)
    juce_add_console_app(LeMasterTests PRODUCT_NAME "LeMasterTests")
    target_sources(LeMasterTests PRIVATE Tests/SmokeTests.cpp ${LEMASTER_SOURCES})
    target_include_directories(LeMasterTests PRIVATE Source)
    target_compile_definitions(LeMasterTests PRIVATE
        ${LEMASTER_COMMON_DEFINITIONS}
        JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(LeMasterTests
        PRIVATE
            LeMasterAssets
            juce::juce_audio_utils
            juce::juce_dsp
            juce::juce_gui_extra
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)

    enable_testing()
    add_test(NAME LeMasterTests COMMAND LeMasterTests)
endif()
