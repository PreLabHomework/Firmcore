add_executable(firmcore_bench bench.cpp)
target_link_libraries(firmcore_bench PRIVATE firmcore firmcore_warnings)
# Benchmarks are always optimized and never sanitized, whatever the build type.
target_compile_options(firmcore_bench PRIVATE -O2 -DNDEBUG)
