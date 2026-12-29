eveningos_library(eveningos_procfs include volume.cpp)
target_link_libraries(eveningos_procfs PUBLIC eveningos_vfs)
target_include_directories(eveningos_procfs PRIVATE "${PROJECT_BINARY_DIR}/generated")
