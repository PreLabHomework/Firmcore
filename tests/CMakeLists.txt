find_package(Threads REQUIRED)

add_executable(firmcore_tests
  main.cpp
  test_core.cpp
  test_cobs.cpp
  test_ring_buffer.cpp
  test_function_fixed.cpp
  test_filters.cpp
  test_packet_scheduler.cpp
  test_memory_pool.cpp
  test_voxel_grid.cpp)

target_link_libraries(firmcore_tests PRIVATE
  firmcore firmcore_warnings firmcore_sanitizers Threads::Threads)

add_test(NAME unit_tests COMMAND firmcore_tests)
