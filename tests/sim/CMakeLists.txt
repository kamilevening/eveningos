find_package(Threads REQUIRED)
set(k "${PROJECT_SOURCE_DIR}/vendor/kernel")
add_library(sim_kernel STATIC ${k}/tasks.c ${k}/queue.c ${k}/list.c ${k}/heap_4.c
  ${k}/Posix/port.c ${k}/Posix/utils/wait_for_event.c)
target_include_directories(sim_kernel PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" ${k}/include ${k}/Posix ${k}/Posix/utils)
target_link_libraries(sim_kernel PUBLIC Threads::Threads)
target_link_libraries(eveningos_freertos PUBLIC sim_kernel)
