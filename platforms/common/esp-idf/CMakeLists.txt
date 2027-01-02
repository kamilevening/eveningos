# The IDF project directory is the platform. This component is shared by boards.
idf_component_register(SRCS "${PROJECT_DIR}/main.cpp" "${PROJECT_DIR}/platform.cpp" terminal.cpp storage.cpp
                       PRIV_INCLUDE_DIRS ".."
                       PRIV_REQUIRES freertos esp_driver_uart esp_system esp_partition)

set(EVENINGOS_PROCFS OFF)
set(EVENINGOS_LITTLEFS ${EVENINGOS_FLASH})
set(EVENINGOS_RAMFS ON)
option(EVENINGOS_RESOURCE_PROBE "Report heap and main task stack after the session" OFF)
if(EVENINGOS_RESOURCE_PROBE)
  target_compile_definitions(${COMPONENT_LIB} PRIVATE EVENINGOS_RESOURCE_PROBE)
endif()
option(EVENINGOS_STATIC_COMMANDS "Omit runtime callback descriptors" ON)
set(EVENINGOS_COMPACT_CONSOLE ON)
add_subdirectory("../../.." eveningos EXCLUDE_FROM_ALL)
target_link_libraries(eveningos_freertos PRIVATE idf::freertos)
target_include_directories(eveningos_freertos SYSTEM PRIVATE
  "$<TARGET_PROPERTY:idf::freertos,INTERFACE_INCLUDE_DIRECTORIES>")
target_link_libraries(${COMPONENT_LIB} PRIVATE eveningos_console eveningos_freertos)
