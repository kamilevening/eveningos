# RamVolume is a header-only template parameterised by node and byte limits.
add_library(eveningos_ramfs INTERFACE)
target_link_libraries(eveningos_ramfs INTERFACE eveningos_vfs)
