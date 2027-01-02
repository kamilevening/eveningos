add_library(eveningos_services INTERFACE)
target_include_directories(eveningos_services INTERFACE "${EVENINGOS_INCLUDE_DIR}")
target_compile_features(eveningos_services INTERFACE cxx_std_17)

if(TARGET eveningos_commands)
  # Service commands are templates parameterised by the registry capacity.
  add_library(eveningos_service_commands INTERFACE)
  target_link_libraries(eveningos_service_commands INTERFACE eveningos_services eveningos_commands)
endif()
