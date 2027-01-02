eveningos_library(eveningos_linux_drivers "${CMAKE_CURRENT_SOURCE_DIR}/.." storage.cpp terminal.cpp)
target_link_libraries(eveningos_linux_drivers PUBLIC eveningos_storage PRIVATE eveningos_terminal)

# Compile the hooks with the consuming executable's storage feature flags.
add_library(eveningos_linux_platform INTERFACE)
target_sources(eveningos_linux_platform INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/platform.cpp")
target_link_libraries(eveningos_linux_platform INTERFACE eveningos_linux_drivers eveningos_core)
