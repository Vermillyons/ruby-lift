cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "13.0" CACHE STRING "")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
project(RubyLift VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(JUCE_DIR "" CACHE PATH "Local JUCE checkout; downloaded when empty")
if(JUCE_DIR)
  add_subdirectory(${JUCE_DIR} JUCE EXCLUDE_FROM_ALL)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.7 GIT_SHALLOW ON)
  FetchContent_MakeAvailable(JUCE)
endif()

set(RL_FORMATS VST3 Standalone)
if(APPLE)
  list(APPEND RL_FORMATS AU)
endif()

juce_add_binary_data(RLAssets SOURCES
  Assets/TenorSans_400Regular.ttf Assets/Barlow_500Medium.ttf Assets/Barlow_600SemiBold.ttf)
set_target_properties(RLAssets PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Both editions share all code; RL_MASTER picks the ranges, clipper modes and presets.
function(ruby_lift target name id code master)
  juce_add_plugin(${target}
    PRODUCT_NAME "${name}"
    COMPANY_NAME "Vermillyons"
    BUNDLE_ID com.vermillyons.${id}
    PLUGIN_MANUFACTURER_CODE Vrml
    PLUGIN_CODE ${code}
    FORMATS ${RL_FORMATS}
    IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx Dynamics
    AU_MAIN_TYPE kAudioUnitType_Effect
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "${name} processes sound from your audio input."
    COPY_PLUGIN_AFTER_BUILD FALSE)
  target_sources(${target} PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
  target_include_directories(${target} PUBLIC Source)
  target_compile_definitions(${target} PUBLIC RL_MASTER=${master}
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_REPORT_APP_USAGE=0)
  target_link_libraries(${target}
    PRIVATE RLAssets juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
endfunction()
ruby_lift(RubyLiftMix "Ruby Lift Mix" rubyliftmix Rlx1 0)
ruby_lift(RubyLiftMaster "Ruby Lift Master" rubyliftmaster Rlm1 1)

option(RL_TESTS "Build the test programs" OFF)
if(RL_TESTS)
  juce_add_console_app(RLTests PRODUCT_NAME "RLTests")
  target_sources(RLTests PRIVATE Tests/Tests.cpp)
  target_include_directories(RLTests PRIVATE Source)
  target_compile_definitions(RLTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
  target_link_libraries(RLTests PRIVATE juce::juce_dsp juce::juce_audio_basics juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
  juce_add_console_app(RLPluginTests PRODUCT_NAME "RLPluginTests")
  target_sources(RLPluginTests PRIVATE Tests/PluginTests.cpp)
  target_link_libraries(RLPluginTests PRIVATE RubyLiftMix)
  target_include_directories(RLPluginTests PRIVATE $<TARGET_PROPERTY:RubyLiftMix,INCLUDE_DIRECTORIES>)
  target_compile_definitions(RLPluginTests PRIVATE $<TARGET_PROPERTY:RubyLiftMix,COMPILE_DEFINITIONS>)
endif()
