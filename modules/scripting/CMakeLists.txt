eveningos_library(eveningos_scripting "${EVENINGOS_INCLUDE_DIR}" engine.cpp commands.cpp)
target_link_libraries(eveningos_scripting PUBLIC eveningos_commands eveningos_vfs)
