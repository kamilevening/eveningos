add_library(common_checks STATIC
    suite.cpp ../composition.cpp ../arguments.cpp ../history.cpp ../terminal.cpp ../headless.cpp ../runtime.cpp ../commands.cpp ../session.cpp
    ../service_diamond.cpp ../service_graph.cpp ../backend_contract.cpp
    ../layout.cpp ../copy_tree.cpp ../vfs.cpp ../ownership.cpp ../littlefs.cpp ../power_loss.cpp)
target_compile_definitions(common_checks PRIVATE
    EVENINGOS_COMMON EVENINGOS_RAMFS EVENINGOS_WITH_VFS CHECK_RAM CHECK_FLASH)
target_link_libraries(common_checks PRIVATE eveningos_console
    eveningos_service_commands eveningos_vfs_commands eveningos_ramfs eveningos_littlefs)
target_include_directories(common_checks PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
if(TARGET eveningos_vi)
    target_sources(common_checks PRIVATE ../vi.cpp)
    target_link_libraries(common_checks PRIVATE eveningos_vi)
    target_compile_definitions(common_checks PRIVATE EVENINGOS_WITH_VI)
endif()
if(TARGET eveningos_config)
    target_sources(common_checks PRIVATE ../config.cpp ../console_config.cpp)
    target_link_libraries(common_checks PRIVATE eveningos_config)
    target_compile_definitions(common_checks PRIVATE EVENINGOS_WITH_CONFIG)
endif()
if(TARGET eveningos_startup)
    target_sources(common_checks PRIVATE ../scripting.cpp)
endif()
if(EVENINGOS_LUA)
    target_sources(common_checks PRIVATE ../lua.cpp)
    target_compile_definitions(common_checks PRIVATE CHECK_LUA)
endif()
