# Copyright (C) 2026 aaackermannn
# SPDX-License-Identifier: GPL-3.0-or-later

cmake_minimum_required(VERSION 3.22)

project(WDFDistortionPlus VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(WDF_BUILD_TESTS "Build the WDF core tests (CTest)" ON)

# ---- WDF core: plain C++, no JUCE dependency --------------------------------
add_library(wdf_core STATIC
    src/wdf/DiodeClipperWDF.cpp
    src/wdf/DiodeSolver.cpp
    src/wdf/LambertW.cpp
    src/wdf/DiodeSolvers.cpp
    src/pedal/OpAmpStage.cpp
    src/pedal/DistortionPlus.cpp)
target_include_directories(wdf_core PUBLIC src)

# Diode solver of the pedal (phase 6, see analysis/solvers/README.md).
set(WDF_DIODE_SOLVER "table" CACHE STRING "Diode solver: lambert_fritsch, omega3, omega4, newton, table")
set_property(CACHE WDF_DIODE_SOLVER PROPERTY STRINGS lambert_fritsch omega3 omega4 newton table)
set(_wdf_solvers lambert_fritsch omega3 omega4 newton table)
list(FIND _wdf_solvers "${WDF_DIODE_SOLVER}" _wdf_solver_index)
if(_wdf_solver_index LESS 0)
    message(FATAL_ERROR "Unknown WDF_DIODE_SOLVER '${WDF_DIODE_SOLVER}'")
endif()
target_compile_definitions(wdf_core PUBLIC WDF_DEFAULT_SOLVER=${_wdf_solver_index})
target_compile_features(wdf_core PUBLIC cxx_std_20)
# No fast-math: the port must match the MATLAB/Python reference bit for bit.
if(MSVC)
    target_compile_options(wdf_core PRIVATE /W4 /WX /permissive- /fp:precise)
else()
    target_compile_options(wdf_core PRIVATE -Wall -Wextra -Wpedantic -Werror -ffp-contract=off)
endif()

# ---- Plugin -------------------------------------------------------------------
add_subdirectory(lib/JUCE)

juce_add_plugin(WDFDistortionPlus
    COMPANY_NAME "aaackermannn"
    PRODUCT_NAME "WDF Distortion+"
    PLUGIN_MANUFACTURER_CODE Aack
    PLUGIN_CODE WdDp
    FORMATS VST3 Standalone
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Distortion)

target_sources(WDFDistortionPlus
    PRIVATE
        src/PluginProcessor.cpp
        src/PluginEditor.cpp)

target_compile_definitions(WDFDistortionPlus
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(WDFDistortionPlus
    PRIVATE
        wdf_core
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---- Tests ----------------------------------------------------------------------
if(WDF_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
