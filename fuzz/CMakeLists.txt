# Fuzzers require Clang (libFuzzer). Enabled via -DFIRMCORE_FUZZ=ON.
if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  message(FATAL_ERROR "FIRMCORE_FUZZ requires Clang (libFuzzer)")
endif()

foreach(target fuzz_cobs fuzz_deframer)
  add_executable(${target} ${target}.cpp)
  target_link_libraries(${target} PRIVATE firmcore firmcore_warnings)
  target_compile_options(${target} PRIVATE
    -fsanitize=fuzzer,address,undefined -fno-omit-frame-pointer -O1 -g)
  target_link_options(${target} PRIVATE -fsanitize=fuzzer,address,undefined)
endforeach()
