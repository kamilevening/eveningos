eveningos_library(eveningos_services "${EVENINGOS_INCLUDE_DIR}" registry.cpp)

if(TARGET eveningos_commands)
  eveningos_library(eveningos_service_commands "${EVENINGOS_INCLUDE_DIR}" commands.cpp)
  target_link_libraries(eveningos_service_commands PUBLIC eveningos_services eveningos_commands)
endif()
