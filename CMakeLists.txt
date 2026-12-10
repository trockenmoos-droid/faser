cmake_minimum_required(VERSION 3.22)
project(FASER VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "" FORCE)
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    endif()
endif()

if(MSVC)
    # static runtime: no Visual C++ redistributable needed on the user's machine
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    # the sources are UTF-8 (umlauts in labels)
    add_compile_options(/utf-8)
endif()

option(FASER_BUILD_TESTS "Build the offline test tools" OFF)
set(FASER_JUCE_PATH "" CACHE PATH "Path to a local JUCE checkout (otherwise JUCE 8.0.15 is fetched)")

if(FASER_JUCE_PATH)
    add_subdirectory(${FASER_JUCE_PATH} JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.15
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(Faser
    COMPANY_NAME "trockenmoos"
    COMPANY_WEBSITE "https://www.trockenmoos.com"
    BUNDLE_ID "com.trockenmoos.faser"
    PLUGIN_MANUFACTURER_CODE Trkm
    PLUGIN_CODE Fasr
    FORMATS VST3 AU Standalone
    PRODUCT_NAME "FASER"
    DESCRIPTION "Texture synth - the sound of handmade paper"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    COPY_PLUGIN_AFTER_BUILD FALSE)

# ---------------------------------------------------------------------------
# Scans of Christoph's ink drawings (assets/drawings/*.jpg|png):
# accents in the interface, and extra "papers" to read in the paper menu.
# The handmade papers themselves are generated in code.
file(GLOB FASER_DRAWINGS CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/drawings/*.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/drawings/*.jpg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/drawings/*.jpeg")
file(GLOB FASER_PAPERS CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/papers/*.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/papers/*.jpg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/papers/*.jpeg")
juce_add_binary_data(FaserAssets
    NAMESPACE FaserAssets
    SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/assets/README.md" ${FASER_DRAWINGS} ${FASER_PAPERS})

target_sources(Faser PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Params.cpp
    Source/Paper.cpp
    Source/Engine.cpp
    Source/Presets.cpp)

target_include_directories(Faser PRIVATE Source)

target_compile_definitions(Faser PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Faser
    PRIVATE
        FaserAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(FASER_BUILD_TESTS)
    # links the plug-in code directly: audio torture tests, WAV renders, GUI snapshots
    juce_add_console_app(FaserTests PRODUCT_NAME "FaserTests")
    target_sources(FaserTests PRIVATE tests/Tests.cpp)
    target_include_directories(FaserTests PRIVATE $<TARGET_PROPERTY:Faser,INCLUDE_DIRECTORIES>)
    target_compile_definitions(FaserTests PRIVATE $<TARGET_PROPERTY:Faser,COMPILE_DEFINITIONS>)
    target_link_libraries(FaserTests PRIVATE Faser)

    # loads the built VST3 like a DAW would
    juce_add_console_app(FaserHostCheck PRODUCT_NAME "FaserHostCheck")
    target_sources(FaserHostCheck PRIVATE tests/HostCheck.cpp)
    target_compile_definitions(FaserHostCheck PRIVATE
        JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(FaserHostCheck PRIVATE
        juce::juce_audio_processors juce::juce_audio_utils
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
