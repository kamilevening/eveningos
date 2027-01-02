eveningos_library(eveningos_config "${EVENINGOS_INCLUDE_DIR}" config.cpp)
target_link_libraries(eveningos_config PUBLIC eveningos_vfs)
