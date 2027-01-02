eveningos_library(eveningos_system_commands include commands.cpp)
target_include_directories(eveningos_system_commands
  PRIVATE "${PROJECT_SOURCE_DIR}/include"
  PUBLIC "${PROJECT_BINARY_DIR}/generated")
target_link_libraries(eveningos_system_commands PUBLIC eveningos_commands)
