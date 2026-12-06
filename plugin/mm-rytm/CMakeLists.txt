cmake_minimum_required(VERSION 3.22)

# MM-RYTM, la boite a rythmes du site en plugin VST3. Usage perso.
project(MM_RYTM VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "macOS minimum")
# Windows : le runtime C++ de MSVC lie dans le plugin (/MT), sinon un PC sans le "Visual C++ Redistributable" ne le
# charge pas (MSVCP140.dll, VCRUNTIME140.dll). Pour toutes les cibles, JUCE et le DSP compris.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(MM_BUILD_PLUGIN "Construire le plugin JUCE (sinon : seulement le DSP et ses tests)" ON)

# --- le DSP, sans JUCE ---
add_library(mm_dsp STATIC dsp/Shots.cpp dsp/Engine.cpp dsp/Program.cpp dsp/Fx.cpp dsp/MidiExport.cpp)
target_include_directories(mm_dsp PUBLIC dsp)
set_target_properties(mm_dsp PROPERTIES POSITION_INDEPENDENT_CODE ON)

enable_testing()
add_executable(mm_compare tests/compare.cpp)
target_link_libraries(mm_compare PRIVATE mm_dsp)
add_executable(mm_engine_test tests/engine_test.cpp)
target_link_libraries(mm_engine_test PRIVATE mm_dsp)
add_test(NAME engine COMMAND mm_engine_test)
# Les tests posent des mm::Engine (2 Mo chacun depuis 2026-12-06) sur la pile : MSVC n'en donne que 1 Mo par defaut
# et ne recycle pas les emplacements d'un bloc a l'autre : 256 Mo reserves (16 Mo plantaient sans un mot).
# Le plugin, lui, le garde dans le processeur, sur le tas.
if(MSVC)
  target_link_options(mm_engine_test PRIVATE /STACK:268435456)
  target_link_options(mm_compare PRIVATE /STACK:268435456)
endif()

if(NOT MM_BUILD_PLUGIN)
  # 2026-11-25 : le moteur du navigateur (web-engine/RytmEngine.cpp : le processeur du VST3 sans JUCE, l'API C du wasm
  # de /mm-rytm/play/) et son banc (la banque de public/samples/rytm, le mode du navigateur contre celui du VST3)
  add_library(mm_engine_web STATIC web-engine/RytmEngine.cpp)
  target_include_directories(mm_engine_web PUBLIC web-engine)
  target_link_libraries(mm_engine_web PUBLIC mm_dsp)
  add_executable(mm_engine_web_test tests/engine_web_test.cpp)
  target_link_libraries(mm_engine_web_test PRIVATE mm_engine_web)
  target_compile_definitions(mm_engine_web_test PRIVATE MM_SAMPLES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../../public/samples/rytm")
  add_test(NAME engine_web COMMAND mm_engine_web_test)
  return()
endif()

# --- JUCE : un dossier local (JUCE_DIR) ou telecharge a la version figee ---
set(JUCE_DIR "" CACHE PATH "Un clone de JUCE deja present (sinon FetchContent)")
if(JUCE_DIR)
  add_subdirectory(${JUCE_DIR} juce)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.9 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(MM_RYTM
  COMPANY_NAME "Maudite Machine"
  BUNDLE_ID "com.mauditemachine.mmrytm"
  PLUGIN_MANUFACTURER_CODE Mmch
  PLUGIN_CODE Mmry
  PRODUCT_NAME "MM-RYTM"
  FORMATS VST3
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS TRUE
  VST3_CATEGORIES Instrument Drum
  # Windows (2026-11-24) : la face passe par WebView2, lie en statique (pas de WebView2Loader.dll a cote du .vst3)
  NEEDS_WEBVIEW2 TRUE
  COPY_PLUGIN_AFTER_BUILD FALSE)

# Les samples de Mika (public/samples/rytm), embarques dans le binaire ; et ceux du plugin seul (samples/<famille>/,
# 2026-11-16 : le 808 SUB BOOM du site, rendu en fichier), le prefixe du nom dit leur famille (Bd ...)
file(GLOB_RECURSE MM_SAMPLE_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../../public/samples/rytm/*.wav" "${CMAKE_CURRENT_SOURCE_DIR}/samples/*.wav")
juce_add_binary_data(mm_samples SOURCES ${MM_SAMPLE_FILES})

# La face (2026-11-08) : le build de src/v4/plugin (npm run plugin:web -> build-web), en un zip dans le binaire
set(MM_WEB_DIR "${CMAKE_CURRENT_SOURCE_DIR}/build-web")
if(NOT EXISTS "${MM_WEB_DIR}/index.html")
  message(FATAL_ERROR "La face n'est pas construite : lance `npm ci && npm run plugin:web` a la racine du depot")
endif()
set(MM_WEB_ZIP "${CMAKE_CURRENT_BINARY_DIR}/web.zip")
file(REMOVE "${MM_WEB_ZIP}")
execute_process(COMMAND "${CMAKE_COMMAND}" -E tar cf "${MM_WEB_ZIP}" --format=zip .
  WORKING_DIRECTORY "${MM_WEB_DIR}" RESULT_VARIABLE MM_ZIP_RES)
if(NOT MM_ZIP_RES EQUAL 0)
  message(FATAL_ERROR "Zip de la face impossible")
endif()
juce_add_binary_data(mm_web HEADER_NAME WebData.h NAMESPACE WebData SOURCES "${MM_WEB_ZIP}")

target_sources(MM_RYTM PRIVATE src/PluginProcessor.cpp src/PluginEditor.cpp src/SampleBank.cpp)
# Le glisser d'un fichier vers Ableton (macOS, Objective-C++ : src/MacFileDrag.mm)
if(APPLE)
  enable_language(OBJCXX)
  target_sources(MM_RYTM PRIVATE src/MacFileDrag.mm)
  target_link_libraries(MM_RYTM PRIVATE "-framework AppKit")
endif()

target_compile_definitions(MM_RYTM PUBLIC
  JUCE_WEB_BROWSER=1
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_DISPLAY_SPLASH_SCREEN=0
  JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1)

target_link_libraries(MM_RYTM
  PRIVATE mm_dsp mm_samples mm_web
    juce::juce_audio_utils juce::juce_audio_processors juce::juce_gui_extra
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
