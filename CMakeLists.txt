cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Oldest supported macOS")
project(MORPHOS VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

option(MORPHOS_PLUGIN     "Build the JUCE plugin and standalone app" ON)
option(MORPHOS_VST3       "Build the VST3 plugin" ON)
option(MORPHOS_AU         "Build the Audio Unit (macOS only)" ON)
option(MORPHOS_STANDALONE "Build the standalone application" ON)
option(MORPHOS_TESTS      "Build the automated tests" ON)
option(MORPHOS_INSTALL    "Copy plugins to the system plugin folders after building" OFF)
set(JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout; empty = download JUCE 8.0.10")

# --- MorphosCore: the complete instrument, plain C++20, no dependencies ---------------------
add_library(MorphosCore STATIC Source/Parameters/Parameters.cpp Source/DSP/Voice/Engine.cpp Source/Presets/Factory.cpp)
set_target_properties(MorphosCore PROPERTIES POSITION_INDEPENDENT_CODE ON CXX_VISIBILITY_PRESET hidden)
if(MSVC)
  target_compile_options(MorphosCore PRIVATE /W3 /O2 $<$<CONFIG:Debug>:/Od>)
  target_compile_definitions(MorphosCore PUBLIC NOMINMAX _USE_MATH_DEFINES)
else()
  target_compile_options(MorphosCore PRIVATE -Wall -Wextra $<$<NOT:$<CONFIG:Debug>>:-O3>)
endif()

if(MORPHOS_TESTS)
  enable_testing()
  add_executable(MorphosEngineTests Tests/EngineTests.cpp)
  add_executable(MorphosPresetTests Tests/PresetTests.cpp)
  target_link_libraries(MorphosEngineTests PRIVATE MorphosCore)
  target_link_libraries(MorphosPresetTests PRIVATE MorphosCore)
  add_test(NAME engine COMMAND MorphosEngineTests)
  add_test(NAME presets COMMAND MorphosPresetTests)
endif()

if(NOT MORPHOS_PLUGIN)
  return()
endif()

# --- Plugin -------------------------------------------------------------------------------------
if(JUCE_DIR)
  add_subdirectory("${JUCE_DIR}" JUCE EXCLUDE_FROM_ALL)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.10 GIT_SHALLOW ON)
  FetchContent_MakeAvailable(JUCE)
endif()

set(formats "")
if(MORPHOS_VST3)
  list(APPEND formats VST3)
endif()
if(MORPHOS_AU AND APPLE)
  list(APPEND formats AU)
endif()
if(MORPHOS_STANDALONE)
  list(APPEND formats Standalone)
endif()

juce_add_plugin(MORPHOS
  PRODUCT_NAME "MORPHOS" COMPANY_NAME "MORPHOS Audio" BUNDLE_ID com.morphosaudio.morphos
  PLUGIN_MANUFACTURER_CODE Mphs PLUGIN_CODE Mrf1 FORMATS ${formats}
  IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE NEEDS_MIDI_OUTPUT FALSE IS_MIDI_EFFECT FALSE
  VST3_CATEGORIES Instrument Synth AU_MAIN_TYPE kAudioUnitType_MusicDevice
  MICROPHONE_PERMISSION_ENABLED FALSE COPY_PLUGIN_AFTER_BUILD ${MORPHOS_INSTALL})
juce_add_binary_data(MorphosData SOURCES Resources/InterMedium.otf Resources/InterSemiBold.otf Resources/BigShouldersBold.ttf)
target_sources(MORPHOS PRIVATE Source/Plugin/PluginProcessor.cpp Source/GUI/Theme.cpp Source/GUI/Controls.cpp Source/GUI/Editor.cpp)
target_compile_definitions(MORPHOS PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(MORPHOS PRIVATE MorphosCore MorphosData juce::juce_audio_utils
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)

if(MORPHOS_TESTS)
  juce_add_console_app(MorphosPluginTests PRODUCT_NAME "MorphosPluginTests")
  target_sources(MorphosPluginTests PRIVATE Tests/PluginTests.cpp)
  target_compile_definitions(MorphosPluginTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1
    JucePlugin_Name="MORPHOS")
  target_sources(MorphosPluginTests PRIVATE Source/Plugin/PluginProcessor.cpp Source/GUI/Theme.cpp Source/GUI/Controls.cpp Source/GUI/Editor.cpp)
  target_link_libraries(MorphosPluginTests PRIVATE MorphosCore MorphosData juce::juce_audio_utils juce::juce_recommended_config_flags)
  add_test(NAME plugin COMMAND MorphosPluginTests)
endif()
