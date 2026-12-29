set(EVENINGOS_OPEN_FILES 4 CACHE STRING "Concurrent file limit per VFS")
if(NOT EVENINGOS_OPEN_FILES MATCHES "^[1-9][0-9]*$")
  message(FATAL_ERROR "Invalid open file limit")
endif()

# Only the adapter publishes this module's commands.hpp.
eveningos_library(eveningos_vfs "${PROJECT_SOURCE_DIR}/include" vfs.cpp file.cpp)
target_compile_definitions(eveningos_vfs PUBLIC EVENINGOS_OPEN_FILES=${EVENINGOS_OPEN_FILES})

if(TARGET eveningos_shell)
  eveningos_library(eveningos_vfs_commands "${PROJECT_SOURCE_DIR}/modules" commands.cpp)
  target_link_libraries(eveningos_vfs_commands PUBLIC eveningos_vfs eveningos_shell)
  set_target_properties(eveningos_vfs_commands PROPERTIES EXCLUDE_FROM_ALL TRUE)
endif()
