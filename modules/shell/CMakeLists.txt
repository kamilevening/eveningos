set(EVENINGOS_COMMAND_CAPACITY 24 CACHE STRING "Maximum registered commands, including help")
if(NOT EVENINGOS_COMMAND_CAPACITY MATCHES "^[1-9][0-9]*$")
  message(FATAL_ERROR "EVENINGOS_COMMAND_CAPACITY must be a positive integer")
endif()

eveningos_library(eveningos_shell shell.cpp)
target_sources(eveningos_shell PRIVATE system.cpp)
target_compile_definitions(eveningos_shell PUBLIC EVENINGOS_COMMAND_CAPACITY=${EVENINGOS_COMMAND_CAPACITY})

if(TARGET eveningos_vfs)
  eveningos_library(eveningos_shell_vfs vfs.cpp)
  target_link_libraries(eveningos_shell_vfs PUBLIC eveningos_shell eveningos_vfs)
endif()
