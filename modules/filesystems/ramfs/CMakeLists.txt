# RamVolume is a header-only template parameterised by node and byte limits.
add_library(eveningos_ramfs INTERFACE)
target_include_directories(eveningos_ramfs INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(eveningos_ramfs INTERFACE eveningos_vfs)
