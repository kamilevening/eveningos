add_executable(linux_clock linux.cpp)
target_link_libraries(linux_clock PRIVATE eveningos_linux)
add_test(NAME linux_clock COMMAND linux_clock)

# Recompile only the real time adapter against deterministic kernel calls.
function(check_tick_rate width rate)
  set(target clock_${width}_${rate})
  add_executable(${target} rtos.cpp ../../ports/osal/freertos/time.cpp)
  target_link_libraries(${target} PRIVATE eveningos_core)
  target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
  target_compile_definitions(${target} PRIVATE TEST_TICK_TYPE=std::uint${width}_t TEST_TICK_HZ=${rate})
  add_test(NAME ${target} COMMAND ${target})
  set_tests_properties(${target} PROPERTIES TIMEOUT 5)
endfunction()

check_tick_rate(16 100)
check_tick_rate(16 128)
check_tick_rate(32 1000)
check_tick_rate(32 1024)
