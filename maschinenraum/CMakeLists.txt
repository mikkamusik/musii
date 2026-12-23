cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Aeltestes macOS")
project(Maschinenraum VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)

# JUCE: entweder ein vorhandener Ordner (-DMR_JUCE=/pfad) oder automatisch geladen
set(MR_JUCE "" CACHE PATH "Vorhandener JUCE-Ordner")
option(MR_PRUEFSTAND "Pruefprogramm mit Bildschirmfotos bauen" OFF)
set(MR_GERAETE "SOG;KANTE;LOT;WALZE;HALLE;STROM" CACHE STRING "Welche Maschinen gebaut werden")

if(MR_JUCE)
  add_subdirectory(${MR_JUCE} juce EXCLUDE_FROM_ALL)
else()
  include(FetchContent)
  FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.7 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(juce)
endif()

file(GLOB MR_SCHRIFTEN CONFIGURE_DEPENDS ui/fonts/*.ttf)
juce_add_binary_data(MrSchriften SOURCES ${MR_SCHRIFTEN})
set_target_properties(MrSchriften PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(MrGemeinsam INTERFACE)
target_compile_definitions(MrGemeinsam INTERFACE
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
  $<$<PLATFORM_ID:Windows>:_USE_MATH_DEFINES;NOMINMAX>)
target_compile_options(MrGemeinsam INTERFACE
  $<$<CXX_COMPILER_ID:MSVC>:/utf-8;/bigobj>
  $<$<AND:$<NOT:$<CXX_COMPILER_ID:MSVC>>,$<NOT:$<CONFIG:Debug>>>:-O3>
  $<$<AND:$<PLATFORM_ID:Linux>,$<STREQUAL:${CMAKE_SYSTEM_PROCESSOR},x86_64>>:-march=x86-64-v2>)
target_link_libraries(MrGemeinsam INTERFACE MrSchriften juce::juce_audio_utils juce::juce_recommended_config_flags)

if(APPLE)
  set(MR_FORMATE "VST3;AU" CACHE STRING "Plugin-Formate (zusaetzlich moeglich: Standalone)")
else()
  set(MR_FORMATE "VST3" CACHE STRING "Plugin-Formate (zusaetzlich moeglich: Standalone)")
endif()

# maschine(NAME Klasse Code Beschreibung ... weitere Angaben fuer juce_add_plugin)
function(maschine NAME DATEI KLASSE CODE TEXT)
  if(NOT NAME IN_LIST MR_GERAETE OR NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/plugins/${DATEI}")
    return()
  endif()
  set_property(GLOBAL APPEND PROPERTY MR_GEBAUT ${NAME})
  string(TOLOWER ${NAME} klein)
  juce_add_plugin(${NAME}
    PRODUCT_NAME "MUSII ${NAME}" PLUGIN_NAME "MUSII ${NAME}" DESCRIPTION "${TEXT}"
    COMPANY_NAME "MUSII" BUNDLE_ID "de.musii.maschinenraum.${klein}"
    PLUGIN_MANUFACTURER_CODE Musi PLUGIN_CODE ${CODE}
    FORMATS ${MR_FORMATE} COPY_PLUGIN_AFTER_BUILD FALSE NEEDS_WEB_BROWSER FALSE NEEDS_CURL FALSE
    ${ARGN})
  target_sources(${NAME} PRIVATE plugins/Eintritt.cpp)
  target_compile_definitions(${NAME} PRIVATE MR_DATEI="${DATEI}" MR_KLASSE=${KLASSE})
  target_link_libraries(${NAME} PRIVATE MrGemeinsam)
endfunction()

maschine(SOG   Sog.h   sog::Prozessor   Sogm "Rhythmisches Ducking"      IS_SYNTH FALSE NEEDS_MIDI_INPUT TRUE  VST3_CATEGORIES Fx Dynamics)
maschine(KANTE Kante.h kante::Prozessor Kant "Clipper und Limiter"       IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE VST3_CATEGORIES Fx Dynamics Mastering)
maschine(LOT   Lot.h   lot::Prozessor   Lotm "EQ mit Grundtonanzeige"    IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE VST3_CATEGORIES Fx EQ Analyzer)
maschine(WALZE Walze.h walze::Prozessor Walz "Bassline-Generator"        IS_SYNTH TRUE  NEEDS_MIDI_INPUT TRUE NEEDS_MIDI_OUTPUT TRUE VST3_CATEGORIES Instrument Generator)
maschine(HALLE Halle.h halle::Prozessor Hall "Rave-Instrument"           IS_SYNTH TRUE  NEEDS_MIDI_INPUT TRUE  VST3_CATEGORIES Instrument Synth)
maschine(STROM Strom.h strom::Prozessor Strm "Synthesizer"               IS_SYNTH TRUE  NEEDS_MIDI_INPUT TRUE  VST3_CATEGORIES Instrument Synth)

if(MR_PRUEFSTAND)
  juce_add_console_app(Pruefstand PRODUCT_NAME "Pruefstand")
  target_sources(Pruefstand PRIVATE tests/Pruefstand.cpp)
  get_property(gebaut GLOBAL PROPERTY MR_GEBAUT)
  foreach(G IN LISTS gebaut)
    target_compile_definitions(Pruefstand PRIVATE MR_MIT_${G}=1)
  endforeach()
  target_compile_definitions(Pruefstand PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1)
  target_link_libraries(Pruefstand PRIVATE MrGemeinsam)
endif()
