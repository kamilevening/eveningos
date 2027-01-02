# Compile each session with exactly the features its consumers see.
function(eveningos_session_target target)
  eveningos_library(${target} include console.cpp storage.cpp)
  target_link_libraries(${target} PUBLIC eveningos_core eveningos_system_commands)
endfunction()

eveningos_session_target(eveningos_minimal_console)
eveningos_session_target(eveningos_console)

function(eveningos_feature module flag)
  if(TARGET ${module})
    target_link_libraries(eveningos_console PUBLIC ${module})
    target_compile_definitions(eveningos_console PUBLIC ${flag})
  endif()
endfunction()

eveningos_feature(eveningos_vfs_commands EVENINGOS_WITH_VFS)
eveningos_feature(eveningos_ramfs EVENINGOS_RAMFS)
eveningos_feature(eveningos_procfs EVENINGOS_PROCFS)
eveningos_feature(eveningos_littlefs EVENINGOS_FLASH)
if(TARGET eveningos_littlefs AND TARGET eveningos_config)
  eveningos_feature(eveningos_config EVENINGOS_WITH_CONFIG)
endif()
eveningos_feature(eveningos_vi_commands EVENINGOS_WITH_VI)
