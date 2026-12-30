idf_component_register(SRCS "main.cpp" PRIV_REQUIRES freertos esp_driver_uart esp_system)

# Consume the same module targets as Linux. Keep board defaults local.
set(EVENINGOS_PLATFORM "ESP32-C3")
option(EVENINGOS_VFS "Mount a volatile /data volume" ON)
set(EVENINGOS_PROCFS OFF)
set(EVENINGOS_LITTLEFS OFF)
set(EVENINGOS_RAMFS ON)
set(EVENINGOS_COMMAND_CAPACITY 8)
if(EVENINGOS_VFS)
  set(EVENINGOS_COMMAND_CAPACITY 15)
endif()
add_subdirectory("../../../.." eveningos EXCLUDE_FROM_ALL)
target_link_libraries(eveningos_freertos PRIVATE idf::freertos)
# ESP-IDF headers use GNU extensions. Keep -Wpedantic on our port sources.
target_include_directories(eveningos_freertos SYSTEM PRIVATE
  "$<TARGET_PROPERTY:idf::freertos,INTERFACE_INCLUDE_DIRECTORIES>")
target_link_libraries(${COMPONENT_LIB} PRIVATE eveningos_core eveningos_system_commands eveningos_freertos)
if(EVENINGOS_VFS)
  target_link_libraries(${COMPONENT_LIB} PRIVATE eveningos_vfs_commands eveningos_ramfs)
  target_compile_definitions(${COMPONENT_LIB} PRIVATE EVENINGOS_WITH_VFS)
endif()
