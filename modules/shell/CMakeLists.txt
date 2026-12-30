if(NOT DEFINED EVENINGOS_COMMAND_CAPACITY)
  set(EVENINGOS_COMMAND_CAPACITY 24 CACHE STRING "Maximum registered commands, including help")
endif()
if(NOT EVENINGOS_COMMAND_CAPACITY MATCHES "^[1-9][0-9]*$")
  message(FATAL_ERROR "EVENINGOS_COMMAND_CAPACITY must be a positive integer")
endif()

eveningos_library(eveningos_shell include shell.cpp session.cpp)
target_compile_definitions(eveningos_shell PUBLIC EVENINGOS_COMMAND_CAPACITY=${EVENINGOS_COMMAND_CAPACITY})
