cmake_minimum_required(VERSION 3.22)

# MM-FILTER, l'autofiltre de Maudite Machine en plugin VST3 (2026-12-07). Face JUCE native (cuir, bois, knobs Moog de MM-ARP,
# ecran du filtre : courbe, courbes modulees, spectre), moteur dans src/Engine.*, aucun npm. Bus sidechain optionnel.
project(MM_FILTER VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "macOS minimum")
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(MM_FACE_TEST "Le banc (tests/face_test.cpp) : son, CPU et capture de la face, sans hote" OFF)

set(JUCE_DIR "" CACHE PATH "Un clone de JUCE deja present (sinon FetchContent)")
if(JUCE_DIR)
  add_subdirectory(${JUCE_DIR} juce)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.9 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()

juce_add_binary_data(mmfilter_fonts HEADER_NAME FontData.h NAMESPACE FontData SOURCES
  fonts/SFProDisplay-Medium.otf fonts/SFProDisplay-Semibold.otf fonts/SFProDisplay-Bold.otf)
set_target_properties(mmfilter_fonts PROPERTIES POSITION_INDEPENDENT_CODE ON)

file(GLOB MMFILTER_ART CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/assets/out/*.png ${CMAKE_CURRENT_SOURCE_DIR}/assets/out/*.jpg ${CMAKE_CURRENT_SOURCE_DIR}/assets/out/*.svg)
juce_add_binary_data(mmfilter_art HEADER_NAME ArtData.h NAMESPACE ArtData SOURCES ${MMFILTER_ART})
set_target_properties(mmfilter_art PROPERTIES POSITION_INDEPENDENT_CODE ON)

set(MMFILTER_SOURCES src/PluginProcessor.cpp src/PluginEditor.cpp src/Engine.cpp src/Modules.cpp)
set(MMFILTER_DEFS JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)

if(MM_FACE_TEST)
  juce_add_console_app(mmfilter_face_test PRODUCT_NAME "mmfilter_face_test")
  target_sources(mmfilter_face_test PRIVATE ${MMFILTER_SOURCES} tests/face_test.cpp)
  target_compile_definitions(mmfilter_face_test PRIVATE ${MMFILTER_DEFS} JUCE_STANDALONE_APPLICATION=1 JUCE_PLUGINHOST_VST3=0 JUCE_MODAL_LOOPS_PERMITTED=1)
  target_link_libraries(mmfilter_face_test PRIVATE mmfilter_fonts mmfilter_art juce::juce_audio_utils juce::juce_audio_processors juce::juce_dsp juce::juce_gui_extra
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
  return()
endif()

juce_add_plugin(MM_FILTER
  COMPANY_NAME "Maudite Machine"
  BUNDLE_ID "com.mauditemachine.mmfilter"
  PLUGIN_MANUFACTURER_CODE Mmch
  PLUGIN_CODE Mmft
  PRODUCT_NAME "MM-FILTER"
  FORMATS VST3
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  VST3_CATEGORIES Fx Filter
  COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(MM_FILTER PRIVATE ${MMFILTER_SOURCES})
target_compile_definitions(MM_FILTER PUBLIC ${MMFILTER_DEFS})
target_link_libraries(MM_FILTER
  PRIVATE mmfilter_fonts mmfilter_art juce::juce_audio_utils juce::juce_audio_processors juce::juce_dsp juce::juce_gui_extra
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
