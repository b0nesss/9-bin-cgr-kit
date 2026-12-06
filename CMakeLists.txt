cmake_minimum_required(VERSION 3.20)
project(cgrkit VERSION 0.1.0 LANGUAGES CXX)

# ---------------------------------------------------------------------------
# cgrkit: generic multi-bin driven IFS / Chaos Game Representation toolkit.
# No external dependencies. Requires a C++20 compiler (GCC 13+, Clang 17+, MSVC 19.36+).
# ---------------------------------------------------------------------------

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(CGR_BUILD_TESTS "Build unit tests" ON)
option(CGR_BUILD_EXAMPLES "Build examples and command-line apps" ON)

file(GLOB_RECURSE CGR_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp)
add_library(cgr STATIC ${CGR_SOURCES})
add_library(cgr::cgr ALIAS cgr)
target_include_directories(cgr PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(cgr PUBLIC cxx_std_20)
if(MSVC)
  target_compile_options(cgr PRIVATE /W4 /permissive-)
else()
  target_compile_options(cgr PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(CGR_BUILD_EXAMPLES)
  add_executable(cgr_run apps/cgr_run.cpp)
  target_link_libraries(cgr_run PRIVATE cgr)
  add_executable(cgr_benchmark apps/cgr_benchmark.cpp)
  target_link_libraries(cgr_benchmark PRIVATE cgr)
  add_executable(cgr_grid_compare apps/cgr_grid_compare.cpp)
  target_link_libraries(cgr_grid_compare PRIVATE cgr)
  add_executable(cgr_demo examples/demo.cpp)
  target_link_libraries(cgr_demo PRIVATE cgr)
  add_executable(make_synthetic_quakes examples/make_synthetic_quakes.cpp)
  target_link_libraries(make_synthetic_quakes PRIVATE cgr)
  add_executable(custom_components examples/custom_components.cpp)
  target_link_libraries(custom_components PRIVATE cgr)
  add_executable(prepare_usgs_zones examples/prepare_usgs_zones.cpp)
  target_link_libraries(prepare_usgs_zones PRIVATE cgr)
endif()

if(CGR_BUILD_TESTS)
  enable_testing()
  file(GLOB CGR_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp)
  add_executable(cgr_tests ${CGR_TEST_SOURCES})
  target_link_libraries(cgr_tests PRIVATE cgr)
  add_test(NAME cgr_tests COMMAND cgr_tests)

  # Independent second opinion: does NOT link the cgr library (see verify/independent_check.cpp).
  add_executable(cgr_verify verify/independent_check.cpp)
  target_compile_features(cgr_verify PRIVATE cxx_std_20)
endif()
