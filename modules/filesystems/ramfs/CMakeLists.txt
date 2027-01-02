eveningos_library(eveningos_ramfs "${EVENINGOS_INCLUDE_DIR}" volume.cpp)
target_link_libraries(eveningos_ramfs PUBLIC eveningos_vfs)
