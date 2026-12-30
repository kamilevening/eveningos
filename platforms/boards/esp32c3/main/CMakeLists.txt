set(root "${CMAKE_CURRENT_LIST_DIR}/../../../..")
idf_component_register(
    SRCS "main.cpp"
         "${root}/core/runtime.cpp"
         "${root}/core/lifecycle.cpp"
         "${root}/ports/osal/freertos/time.cpp"
         "${root}/modules/shell/shell.cpp"
         "${root}/modules/system/commands.cpp"
    PRIV_INCLUDE_DIRS "${root}/include"
                      "${root}/modules/shell/include"
                      "${root}/modules/system/include"
    PRIV_REQUIRES freertos esp_driver_uart esp_system)
target_compile_features(${COMPONENT_LIB} PRIVATE cxx_std_17)
target_compile_definitions(${COMPONENT_LIB} PRIVATE EVENINGOS_COMMAND_CAPACITY=8)

set(EVENINGOS_PRODUCT "EveningOS")
set(EVENINGOS_PLATFORM "ESP32-C3")
set(EVENINGOS_PROMPT "evening@device:/$")
idf_build_get_property(EVENINGOS_VERSION PROJECT_VER)
configure_file("${root}/branding.hpp.in" generated/eveningos/branding.hpp @ONLY)
target_include_directories(${COMPONENT_LIB} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
