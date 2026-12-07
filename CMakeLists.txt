cmake_minimum_required(VERSION 3.25) # 3.25: FetchContent_Declare(... SYSTEM)
project(EcosystemSimulation VERSION 0.1.0 LANGUAGES CXX)

option(ECOSIM_BUILD_TESTS "Compile tests" ON)
option(ECOSIM_ENABLE_SANITIZERS "Activate ASan/UBSan" OFF)
option(ECOSIM_BUILD_BENCHMARKS "Compile benchmarks" ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(CompilerWarnings)

add_subdirectory(src)
add_subdirectory(app)
if(ECOSIM_BUILD_BENCHMARKS)
  add_subdirectory(bench)
endif()
if(ECOSIM_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()