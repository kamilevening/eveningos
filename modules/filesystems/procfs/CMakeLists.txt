eveningos_library(eveningos_procfs "${EVENINGOS_INCLUDE_DIR}" volume.cpp)
target_link_libraries(eveningos_procfs PUBLIC eveningos_vfs)
target_include_directories(eveningos_procfs PRIVATE "${PROJECT_BINARY_DIR}/generated")
