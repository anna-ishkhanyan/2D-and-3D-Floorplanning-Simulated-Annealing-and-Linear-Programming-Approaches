cmake_minimum_required(VERSION 3.16)
project(floorplanner LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(floorplanner
    src/main.cpp
    src/representation/SequencePair.cpp
    src/representation/SequenceTriple.cpp
    src/constraint/OutlineConstraint.cpp
    src/constraint/WirelengthConstraint.cpp
    src/constraint/TSVConstraint.cpp
    src/constraint/ThermalConstraint.cpp
    src/constraint/HardTSVConstraint.cpp
    src/constraint/CriticalWirelengthConstraint.cpp
    src/constraint/PowerAwareThermalConstraint.cpp
    src/algorithm/SimulatedAnnealing.cpp
    src/evaluation/Evaluator.cpp
    src/io/Parser.cpp
)

target_include_directories(floorplanner PRIVATE include)

# ── Output directories ────────────────────────────────────────────────────────
# Create at configure time so the directories always exist before the first run.
file(MAKE_DIRECTORY "${CMAKE_SOURCE_DIR}/output_pa2/plots")
file(MAKE_DIRECTORY "${CMAKE_SOURCE_DIR}/output_3d/plots")

# Also recreate them after every build so a clean-outputs followed by build
# doesn't leave the executable without its output targets.
add_custom_command(TARGET floorplanner POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_SOURCE_DIR}/output_pa2/plots"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_SOURCE_DIR}/output_3d/plots"
    COMMENT "Ensuring output directories exist"
)

# ── Custom targets ────────────────────────────────────────────────────────────

# make dirs  — (re)create all output directories
add_custom_target(dirs
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_SOURCE_DIR}/output_pa2/plots"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_SOURCE_DIR}/output_3d/plots"
    COMMENT "Creating output directories"
)

# make clean-outputs  — remove generated .out / .csv / .png files, keep dirs
add_custom_target(clean-outputs
    COMMAND ${CMAKE_COMMAND} -E remove_directory "${CMAKE_SOURCE_DIR}/output_pa2/plots"
    COMMAND ${CMAKE_COMMAND} -E remove_directory "${CMAKE_SOURCE_DIR}/output_3d/plots"
    COMMAND ${CMAKE_COMMAND} -E remove "${CMAKE_SOURCE_DIR}/output_pa2/results_summary.csv"
    COMMAND ${CMAKE_COMMAND} -E remove "${CMAKE_SOURCE_DIR}/output_3d/results_summary.csv"
    COMMAND ${CMAKE_COMMAND}
        -DDIR1="${CMAKE_SOURCE_DIR}/output_pa2"
        -DDIR2="${CMAKE_SOURCE_DIR}/output_3d"
        -P "${CMAKE_SOURCE_DIR}/cmake/remove_out_files.cmake"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_SOURCE_DIR}/output_pa2/plots"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_SOURCE_DIR}/output_3d/plots"
    COMMENT "Removing generated output files"
)
