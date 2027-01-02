set(EVENINGOS_OPEN_FILES 4 CACHE STRING "Concurrent file limit per VFS")
if(NOT EVENINGOS_OPEN_FILES MATCHES "^[1-9][0-9]*$")
  message(FATAL_ERROR "Invalid open file limit")
endif()

eveningos_library(eveningos_vfs "${EVENINGOS_INCLUDE_DIR}" vfs.cpp file.cpp layout.cpp)
target_compile_definitions(eveningos_vfs PUBLIC EVENINGOS_OPEN_FILES=${EVENINGOS_OPEN_FILES})

if(TARGET eveningos_commands)
  eveningos_library(eveningos_vfs_commands "${EVENINGOS_INCLUDE_DIR}" commands.cpp)
  target_link_libraries(eveningos_vfs_commands PUBLIC eveningos_vfs eveningos_commands)
  set_target_properties(eveningos_vfs_commands PROPERTIES EXCLUDE_FROM_ALL TRUE)
endif()
