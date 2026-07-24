add_executable(telemetry_demo telemetry_demo.cpp)
target_link_libraries(telemetry_demo PRIVATE
  firmcore firmcore_warnings firmcore_sanitizers)

add_test(NAME telemetry_demo_runs COMMAND telemetry_demo)
