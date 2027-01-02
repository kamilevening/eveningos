eveningos_library(eveningos_linux_drivers "${CMAKE_CURRENT_SOURCE_DIR}/.." storage.cpp terminal.cpp)
target_link_libraries(eveningos_linux_drivers PUBLIC eveningos_storage PRIVATE eveningos_terminal)
