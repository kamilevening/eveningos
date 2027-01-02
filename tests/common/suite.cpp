#include "suite.hpp"
#include "../services.hpp"
#include "persistence.hpp"
#include <cstdio>

#ifdef EVENINGOS_WITH_SCRIPTING
int check_scripting();
#endif
#if defined(CHECK_LUA) != defined(EVENINGOS_WITH_LUA)
#error "Lua test profile and system command registration disagree"
#endif
#ifdef CHECK_LUA
int check_lua();
#endif
int check_runtime();
int check_headless();
int check_commands();
int check_composition();
int check_session();
int check_history();
int check_arguments();
int check_terminal();
#ifdef EVENINGOS_WITH_CONFIG
int check_config();
int check_console_config();
#endif
#ifdef EVENINGOS_WITH_VI
int check_vi();
#endif
int check_service_graph();
int check_service_diamond();
int check_backend_contract();
int check_power_loss();
int check_copy_tree();
int check_layout();
int check_vfs(int, const char**);
int check_littlefs(int, const char**);
int check_ownership(int, const char**);

namespace {
using Scenario = int (*)(int, const char**);
int scenario(Scenario run, const char* first = nullptr, const char* second = nullptr) {
    const char* args[] = {"checks", first, second, nullptr};
    return run(second ? 3 : first ? 2 : 1, args);
}
struct Test {
    const char* name;
    int (*run)();
};
constexpr Test tests[] = {
    {"runtime", check_runtime},
#ifdef CHECK_LUA
    {"lua", check_lua},
#endif
#ifdef EVENINGOS_WITH_SCRIPTING
    {"scripting", check_scripting},
#endif
    {"headless_ram", check_headless},
    {"services", validation::check_services},
    {"service_graph", check_service_graph},
    {"service_diamond", check_service_diamond},
    {"commands", check_commands},
    {"composition", check_composition},
    {"session", check_session},
    {"history", check_history},
    {"arguments", check_arguments},
    {"terminal", check_terminal},
#ifdef EVENINGOS_WITH_CONFIG
    {"config", check_config},
    {"console_config", check_console_config},
#endif
#ifdef EVENINGOS_WITH_VI
    {"vi", check_vi},
#endif
    {"backend_contract", check_backend_contract},
    {"copy_tree", check_copy_tree},
    {"layout", check_layout},
    {"vfs", [] { return scenario(check_vfs); }},
    {"ramfs_model", [] { return scenario(check_vfs, "model"); }},
    {"ramfs_ownership", [] { return scenario(check_ownership, "ram", "ownership"); }},
    {"ramfs_visibility", [] { return scenario(check_ownership, "ram", "visibility"); }},
    {"littlefs_mount", validation::check_flash},
    {"littlefs_ownership", [] { return scenario(check_ownership, "flash", "ownership"); }},
    {"littlefs_visibility", [] { return scenario(check_ownership, "flash", "visibility"); }},
    {"littlefs_failures", [] { return scenario(check_littlefs, "failures"); }},
    {"littlefs_interrupted", [] { return scenario(check_littlefs, "interrupted"); }},
    {"littlefs_capacity", [] { return scenario(check_littlefs, "capacity"); }},
    {"littlefs_paths", [] { return scenario(check_littlefs, "paths"); }},
    {"littlefs_model", [] { return scenario(check_littlefs, "model"); }},
    {"littlefs_durability", [] { return scenario(check_littlefs, "durability"); }},
    {"littlefs_power_loss", check_power_loss},
};
}

int run_common_checks() {
    unsigned passed = 0;
    for (const auto& test : tests) {
        std::printf("RUN %s\n", test.name);
        if (int result = test.run()) {
            std::printf("FAIL %s (%d)\n", test.name, result);
            return result;
        }
        ++passed;
    }
    std::printf("PASS %u common checks\n", passed);
    return 0;
}
