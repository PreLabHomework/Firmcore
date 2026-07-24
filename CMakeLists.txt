cmake_minimum_required(VERSION 3.20)
project(firmcore VERSION 0.1.0 LANGUAGES CXX)

# Header-only interface library.
add_library(firmcore INTERFACE)
target_include_directories(firmcore INTERFACE
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>)
target_compile_features(firmcore INTERFACE cxx_std_20)

option(FIRMCORE_BUILD_TESTS "Build unit tests" ON)
option(FIRMCORE_BUILD_EXAMPLES "Build examples" ON)
option(FIRMCORE_SANITIZE "Build tests/examples with ASan + UBSan" OFF)
option(FIRMCORE_BUILD_BENCH "Build benchmarks" ON)
option(FIRMCORE_FUZZ "Build libFuzzer harnesses (Clang only)" OFF)

if(PROJECT_IS_TOP_LEVEL)
  set(CMAKE_CXX_STANDARD 20)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
  set(CMAKE_CXX_EXTENSIONS OFF)

  add_library(firmcore_warnings INTERFACE)
  target_compile_options(firmcore_warnings INTERFACE
    -Wall -Wextra -Wpedantic -Werror)

  add_library(firmcore_sanitizers INTERFACE)
  if(FIRMCORE_SANITIZE)
    target_compile_options(firmcore_sanitizers INTERFACE
      -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(firmcore_sanitizers INTERFACE
      -fsanitize=address,undefined)
  endif()

  # Prove the headers build under a typical MCU configuration.
  add_library(firmcore_freestanding_check OBJECT tests/freestanding_check.cpp)
  target_link_libraries(firmcore_freestanding_check PRIVATE firmcore firmcore_warnings)
  target_compile_options(firmcore_freestanding_check PRIVATE -fno-exceptions -fno-rtti)

  if(FIRMCORE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
  endif()
  if(FIRMCORE_BUILD_EXAMPLES)
    add_subdirectory(examples)
  endif()
  if(FIRMCORE_BUILD_BENCH)
    add_subdirectory(bench)
  endif()
  if(FIRMCORE_FUZZ)
    add_subdirectory(fuzz)
  endif()
endif()
