cmake_minimum_required(VERSION 3.22)

# MM-DECKS, les platines et la table de mixage du site en plugin VST3 (2026-11-28). Face JUCE native, plate, d'apres
# l'image de MM-DECKS, matieres realistes (assets/) ; glisser-deposer de fichiers audio sur les platines.
project(MM_DECKS VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "macOS minimum")
# Windows : le runtime C++ de MSVC lie dans le plugin (/MT), comme MM-RYTM et MM-ARP
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(MM_FACE_TEST "Le banc (tests/face_test.cpp) : son, tempo, tonalite et capture de la face, sans hote" OFF)

# --- l'analyse, sans JUCE, et son test ---
add_library(mmdecks_analysis STATIC src/Analysis.cpp)
target_include_directories(mmdecks_analysis PUBLIC src)
set_target_properties(mmdecks_analysis PROPERTIES POSITION_INDEPENDENT_CODE ON)

# --- JUCE : un dossier local (JUCE_DIR) ou telecharge a la version figee (la meme que MM-ARP) ---
set(JUCE_DIR "" CACHE PATH "Un clone de JUCE deja present (sinon FetchContent)")
if(JUCE_DIR)
  add_subdirectory(${JUCE_DIR} juce)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.9 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()

# Les polices de la face (SF Pro Display, celles du site : public/fonts, converties de woff2 en otf)
juce_add_binary_data(mmdecks_fonts HEADER_NAME FontData.h NAMESPACE FontData SOURCES
  fonts/SFProDisplay-Medium.otf fonts/SFProDisplay-Semibold.otf fonts/SFProDisplay-Bold.otf)
set_target_properties(mmdecks_fonts PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Les matieres de la face (assets/render.py : aluminium brosse, jog, pads, faders ; les knobs Moog de MM-ARP)
file(GLOB MMDECKS_ART CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/assets/out/*.png ${CMAKE_CURRENT_SOURCE_DIR}/assets/out/*.jpg)
juce_add_binary_data(mmdecks_art HEADER_NAME ArtData.h NAMESPACE ArtData SOURCES ${MMDECKS_ART})
set_target_properties(mmdecks_art PROPERTIES POSITION_INDEPENDENT_CODE ON)

set(MMDECKS_SOURCES src/PluginProcessor.cpp src/PluginEditor.cpp src/Deck.cpp)
set(MMDECKS_DEFS
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_DISPLAY_SPLASH_SCREEN=0
  JUCE_USE_MP3AUDIOFORMAT=1
  JUCE_USE_FLAC=1
  JUCE_USE_OGGVORBIS=1
  JUCE_USE_WINDOWS_MEDIA_FORMAT=1)

if(MM_FACE_TEST)
  juce_add_console_app(mmdecks_face_test PRODUCT_NAME "mmdecks_face_test")
  target_sources(mmdecks_face_test PRIVATE ${MMDECKS_SOURCES} tests/face_test.cpp)
  target_compile_definitions(mmdecks_face_test PRIVATE ${MMDECKS_DEFS} JUCE_STANDALONE_APPLICATION=1 JUCE_PLUGINHOST_VST3=0 JUCE_MODAL_LOOPS_PERMITTED=1)
  target_link_libraries(mmdecks_face_test PRIVATE mmdecks_analysis mmdecks_fonts mmdecks_art juce::juce_audio_utils juce::juce_audio_processors juce::juce_gui_extra
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
  return()
endif()

juce_add_plugin(MM_DECKS
  COMPANY_NAME "Maudite Machine"
  BUNDLE_ID "com.mauditemachine.mmdecks"
  PLUGIN_MANUFACTURER_CODE Mmch
  PLUGIN_CODE Mmdk
  PRODUCT_NAME "MM-DECKS"
  FORMATS VST3
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT FALSE
  NEEDS_MIDI_OUTPUT FALSE
  IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS TRUE
  VST3_CATEGORIES Fx Tools
  COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(MM_DECKS PRIVATE ${MMDECKS_SOURCES})
target_compile_definitions(MM_DECKS PUBLIC ${MMDECKS_DEFS})
target_link_libraries(MM_DECKS
  PRIVATE mmdecks_analysis mmdecks_fonts mmdecks_art juce::juce_audio_utils juce::juce_audio_processors juce::juce_audio_formats juce::juce_gui_extra
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
