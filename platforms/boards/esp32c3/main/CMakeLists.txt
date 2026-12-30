set(root "${CMAKE_CURRENT_LIST_DIR}/../../../..")
idf_component_register(
    SRCS "main.cpp"
         "${root}/core/runtime.cpp"
         "${root}/core/lifecycle.cpp"
         "${root}/ports/osal/freertos/time.cpp"
    PRIV_INCLUDE_DIRS "${root}/include"
    PRIV_REQUIRES freertos)
target_compile_features(${COMPONENT_LIB} PRIVATE cxx_std_17)
