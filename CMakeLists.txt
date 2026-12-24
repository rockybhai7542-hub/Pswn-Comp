cmake_minimum_required(VERSION 3.22)
project(PswnComp VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")

option(PSWN_BUILD_TESTS "Build DSP and plugin tests" ON)
set(JUCE_PATH "" CACHE PATH "Use a local JUCE checkout instead of downloading it")

if(JUCE_PATH)
  add_subdirectory(${JUCE_PATH} ${CMAKE_BINARY_DIR}/JUCE)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
                            GIT_TAG 8.0.15 GIT_SHALLOW ON)
  FetchContent_MakeAvailable(JUCE)
endif()

set(PSWN_FORMATS VST3)
if(APPLE)
  list(APPEND PSWN_FORMATS AU)
endif()

juce_add_plugin(PswnComp
  PRODUCT_NAME "Pswn Comp"
  COMPANY_NAME "Pswn"
  PLUGIN_MANUFACTURER_CODE Pswn
  PLUGIN_CODE Pcmp
  FORMATS ${PSWN_FORMATS}
  VST3_CATEGORIES Fx Dynamics
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE)

set(PSWN_DEFS
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_DISPLAY_SPLASH_SCREEN=0)
# Optional X11 extensions that are not needed by this plugin.
if(UNIX AND NOT APPLE)
  list(APPEND PSWN_DEFS JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0)
endif()

target_sources(PswnComp PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_compile_definitions(PswnComp PUBLIC ${PSWN_DEFS})
target_link_libraries(PswnComp
  PRIVATE juce::juce_audio_processors juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags
         juce::juce_recommended_warning_flags)

if(PSWN_BUILD_TESTS)
  enable_testing()
  add_executable(dsp_tests tests/dsp_tests.cpp)
  add_test(NAME dsp COMMAND dsp_tests)

  # Loads the built VST3 the way a DAW would and runs audio through it.
  juce_add_console_app(host_test)
  target_sources(host_test PRIVATE tests/host_test.cpp)
  target_compile_definitions(host_test PRIVATE ${PSWN_DEFS} JUCE_PLUGINHOST_VST3=1)
  target_link_libraries(host_test PRIVATE juce::juce_audio_processors juce::juce_recommended_config_flags)
  add_dependencies(host_test PswnComp_VST3)
endif()
