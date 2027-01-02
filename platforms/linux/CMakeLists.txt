add_executable(eveningos main.cpp platform.cpp)
target_link_libraries(eveningos PRIVATE eveningos_console eveningos_linux_drivers)
add_executable(minimal main.cpp platform.cpp)
target_link_libraries(minimal PRIVATE eveningos_minimal_console eveningos_linux_drivers)
# Keep the CLI location unchanged for make run and external scripts.
set_target_properties(eveningos minimal PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
