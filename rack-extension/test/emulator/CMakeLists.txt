# Runs the real Rack Extension (Lua + C++) inside re-mock, an open-source Reason emulator.
#   cmake -B build -DRE_MOCK_DIR=/path/to/re-mock && cmake --build build -j2 && build/emulator_test
cmake_minimum_required(VERSION 3.17)
project(michigandrumline_emulator_test LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
if(NOT DEFINED RE_MOCK_DIR)
  message(FATAL_ERROR "Pass -DRE_MOCK_DIR=<path to a clone of https://github.com/pongasoft/re-mock>")
endif()
add_subdirectory("${RE_MOCK_DIR}" re-mock EXCLUDE_FROM_ALL)
set(ROOT "${CMAKE_CURRENT_LIST_DIR}/../..")
add_executable(emulator_test emulator_test.cpp "${ROOT}/src/cpp/Device.cpp" "${ROOT}/src/cpp/JukeboxExports.cpp")
target_include_directories(emulator_test PRIVATE "${ROOT}/src/cpp" "${ROOT}/src/dsp")
target_compile_definitions(emulator_test PRIVATE MICHIGANDRUMLINE_DIR="${ROOT}" TEST_DIR="${CMAKE_CURRENT_LIST_DIR}")
target_link_libraries(emulator_test PRIVATE re-mock)
