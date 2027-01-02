eveningos_library(eveningos_system_commands "${EVENINGOS_INCLUDE_DIR}" commands.cpp)
target_include_directories(eveningos_system_commands
  PUBLIC "${PROJECT_BINARY_DIR}/generated")
target_link_libraries(eveningos_system_commands PUBLIC eveningos_commands)
