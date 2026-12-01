# Copyright (C) 2026 aaackermannn
# SPDX-License-Identifier: GPL-3.0-or-later

# C++-only unit tests of the WDF core.
add_executable(wdf_unit_tests unit_tests.cpp)
target_link_libraries(wdf_unit_tests PRIVATE wdf_core)
add_test(NAME wdf_unit COMMAND wdf_unit_tests)

# Render of the reference signal (96 kHz, 440 Hz, 1.5 V, 1 s) to CSV.
add_executable(wdf_render render_reference.cpp)
target_link_libraries(wdf_render PRIVATE wdf_core)

set(WDF_RENDER_CSV "${CMAKE_CURRENT_BINARY_DIR}/cpp_reference_render.csv")
add_test(NAME wdf_render_reference COMMAND wdf_render "${WDF_RENDER_CSV}")
set_tests_properties(wdf_render_reference PROPERTIES FIXTURES_SETUP wdf_render)

# Comparison with the Python port and the Simscape ground truth.
# Needs the analysis venv (numpy, scipy, h5py), see analysis/README.md.
set(WDF_PYTHON "${CMAKE_CURRENT_SOURCE_DIR}/../../analysis/.venv/Scripts/python.exe"
    CACHE FILEPATH "Python interpreter with numpy, scipy and h5py for the comparison test")

if(EXISTS "${WDF_PYTHON}")
    add_test(NAME wdf_matches_python_reference
             COMMAND "${WDF_PYTHON}" "${CMAKE_CURRENT_SOURCE_DIR}/compare_render.py" "${WDF_RENDER_CSV}")
    set_tests_properties(wdf_matches_python_reference PROPERTIES FIXTURES_REQUIRED wdf_render)
else()
    message(WARNING "WDF_PYTHON not found (${WDF_PYTHON}): the C++ vs Python comparison test is disabled. "
                    "Create analysis/.venv or set -DWDF_PYTHON=<python>.")
endif()

# Headless tests of the JUCE processor. The processor source and the JUCE
# modules are compiled into the test itself (the plugin target links JUCE
# privately, so it cannot be reused without duplicate symbols).
add_executable(wdf_plugin_tests plugin_tests.cpp "${PROJECT_SOURCE_DIR}/src/PluginProcessor.cpp" "${PROJECT_SOURCE_DIR}/src/PluginEditor.cpp")
target_compile_definitions(wdf_plugin_tests PRIVATE
    JucePlugin_Name="WDF Distortion+"
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_STANDALONE_APPLICATION=1)
target_link_libraries(wdf_plugin_tests PRIVATE
    wdf_core
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_recommended_config_flags)
add_test(NAME wdf_plugin COMMAND wdf_plugin_tests)

# Phase 4: frequency response of the op-amp stage vs the analytic H(s).
add_executable(pedal_opamp_response render_opamp_response.cpp)
target_link_libraries(pedal_opamp_response PRIVATE wdf_core)
set(PEDAL_RESPONSE_CSV "${CMAKE_CURRENT_BINARY_DIR}/opamp_response.csv")
add_test(NAME pedal_opamp_render COMMAND pedal_opamp_response "${PEDAL_RESPONSE_CSV}")
set_tests_properties(pedal_opamp_render PROPERTIES FIXTURES_SETUP pedal_response)
if(EXISTS "${WDF_PYTHON}")
    add_test(NAME pedal_opamp_matches_analytic
             COMMAND "${WDF_PYTHON}" "${CMAKE_CURRENT_SOURCE_DIR}/../../analysis/pedal/freq_response.py" "${PEDAL_RESPONSE_CSV}")
    set_tests_properties(pedal_opamp_matches_analytic PROPERTIES FIXTURES_REQUIRED pedal_response)
endif()

# Phase 5: renders for the aliasing study (full processor, all oversampling factors).
add_executable(pedal_aliasing_render render_aliasing.cpp "${PROJECT_SOURCE_DIR}/src/PluginProcessor.cpp" "${PROJECT_SOURCE_DIR}/src/PluginEditor.cpp")
target_compile_definitions(pedal_aliasing_render PRIVATE
    JucePlugin_Name="WDF Distortion+"
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_STANDALONE_APPLICATION=1)
target_link_libraries(pedal_aliasing_render PRIVATE
    wdf_core
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_recommended_config_flags)
set(PEDAL_ALIASING_DIR "${CMAKE_CURRENT_BINARY_DIR}/aliasing")
file(MAKE_DIRECTORY "${PEDAL_ALIASING_DIR}")
add_test(NAME pedal_aliasing_render COMMAND pedal_aliasing_render "${PEDAL_ALIASING_DIR}")
set_tests_properties(pedal_aliasing_render PROPERTIES FIXTURES_SETUP pedal_aliasing)
if(EXISTS "${WDF_PYTHON}")
    add_test(NAME pedal_aliasing_decreases
             COMMAND "${WDF_PYTHON}" "${CMAKE_CURRENT_SOURCE_DIR}/../../analysis/aliasing/aliasing.py" "${PEDAL_ALIASING_DIR}")
    set_tests_properties(pedal_aliasing_decreases PROPERTIES FIXTURES_REQUIRED pedal_aliasing)
endif()

# Phase 6: accuracy and speed of the diode solvers.
add_executable(wdf_bench_solvers bench_solvers.cpp)
target_link_libraries(wdf_bench_solvers PRIVATE wdf_core)
set(WDF_SOLVERS_DIR "${CMAKE_CURRENT_BINARY_DIR}/solvers")
file(MAKE_DIRECTORY "${WDF_SOLVERS_DIR}")
add_test(NAME wdf_solvers_render COMMAND wdf_bench_solvers "${WDF_SOLVERS_DIR}")
set_tests_properties(wdf_solvers_render PROPERTIES FIXTURES_SETUP wdf_solvers)
if(EXISTS "${WDF_PYTHON}")
    add_test(NAME wdf_solvers_accuracy
             COMMAND "${WDF_PYTHON}" "${CMAKE_CURRENT_SOURCE_DIR}/../../analysis/solvers/solvers.py" "${WDF_SOLVERS_DIR}")
    set_tests_properties(wdf_solvers_accuracy PROPERTIES FIXTURES_REQUIRED wdf_solvers)
endif()

# Phase 7: offscreen snapshot of the editor + smoke test.
add_executable(wdf_render_editor render_editor.cpp "${PROJECT_SOURCE_DIR}/src/PluginProcessor.cpp" "${PROJECT_SOURCE_DIR}/src/PluginEditor.cpp")
target_compile_definitions(wdf_render_editor PRIVATE
    JucePlugin_Name="WDF Distortion+"
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_STANDALONE_APPLICATION=1)
target_link_libraries(wdf_render_editor PRIVATE
    wdf_core
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_recommended_config_flags)
add_test(NAME wdf_editor_smoke COMMAND wdf_render_editor "${CMAKE_CURRENT_BINARY_DIR}/editor.png")

# Phase 8: listening examples (not a test; run by analysis/audio_examples/make_examples.py).
add_executable(wdf_render_audio render_audio.cpp "${PROJECT_SOURCE_DIR}/src/PluginProcessor.cpp" "${PROJECT_SOURCE_DIR}/src/PluginEditor.cpp")
target_compile_definitions(wdf_render_audio PRIVATE
    JucePlugin_Name="WDF Distortion+"
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_STANDALONE_APPLICATION=1)
target_link_libraries(wdf_render_audio PRIVATE
    wdf_core
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_recommended_config_flags)
