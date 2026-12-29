#include <eveningos/services/commands.hpp>
#include <cstdio>
#include <eveningos/shell.hpp>
#include <eveningos/runtime.hpp>
#include <string>

namespace evening::osal {
void reset_epoch() {}
std::uint64_t uptime_ms() { return UINT64_MAX; }
}

using namespace evening;
struct Capture : Console {
    std::string text;
    void write(std::string_view bytes) override { text += bytes; }
};

static Action echo(Console& out, std::string_view args, void*) {
    out.write(args);
    return Action::keep;
}

struct Failing final : Service {
    bool start() override { return false; }
    bool healthy() const override { return false; }
    void stop() override {}
};

static bool check_service_errors() {
    Capture out;
    Failing a, b;
    Services<2> services;
    Shell shell(out);
    if (!services.add("a", a, {&b}) ||
        register_services(shell, services) != Registration::ok) return false;
    shell.execute("service start a");
    if (!services.add("b", b, {&a})) return false;
    shell.execute("service start");
    Services<1> single;
    Shell other(out);
    if (!single.add("bad", a) || register_services(other, single) != Registration::ok) return false;
    other.execute("service start bad");
    return out.text == "Missing dependency\nDependency cycle\nStartup failed: bad\n";
}

static bool command_names() {
    Capture out;
    for (int value = 0; value < 256; ++value) {
        const char name[] = {'x', static_cast<char>(value)};
        Shell shell(out);
        auto result = shell.add({{name, sizeof name}, "byte test", echo, nullptr, true});
        if (value < 33 || value > 126) {
            if (result != Registration::invalid) return false;
        } else {
            if (result != Registration::ok) return false;
            out.text.clear();
            shell.execute(std::string(name, sizeof name) + " arg");
            if (out.text != "arg") return false;
        }
    }
    return true;
}

static bool session_exit() {
    struct Worker final : Service {
        bool online = false;
        bool start() override { online = true; return true; }
        bool healthy() const override { return online; }
        void stop() override { online = false; }
    } worker;
    Services<1> services;
    Runtime runtime(services);
    if (!services.add("worker", worker) || !runtime.boot()) return false;
    {
        Capture out;
        Shell console(out);
        if (!register_system(console) || console.execute("exit") != Action::quit) return false;
    }
    return runtime.process() && runtime.state() == SystemState::running &&
           worker.online && runtime.shutdown() && !worker.online;
}

int main() {
    if (!session_exit()) return 19;
    if (!command_names()) return 18;
    if (!check_service_errors()) return 15;
    Capture out;
    Shell shell(out);
    if (shell.add({"help", "shadow", echo}) != Registration::duplicate) return 1;
    if (shell.add({"bad name", "bad", echo}) != Registration::invalid ||
        shell.add({"bad", "bad", nullptr}) != Registration::invalid ||
        shell.add({"", "bad", echo}) != Registration::invalid) return 2;
    if (shell.add({"echo", "Echo text", echo, nullptr, true}) != Registration::ok) return 3;
    shell.execute("  echo\t  hello   world  ");
    if (out.text != "hello   world") return 4;
    out.text.clear();
    shell.execute("help");
    if (out.text != "help - List registered commands\necho - Echo text\n") return 5;

    char names[Shell::capacity][32]{};
    for (std::size_t i = 2; i < Shell::capacity; ++i) {
        std::snprintf(names[i], sizeof names[i], "cmd%zu", i);
        if (shell.add({names[i], "test", echo}) != Registration::ok) return 6;
    }
    if (shell.add({"extra", "test", echo}) != Registration::full) return 7;
    out.text.clear();
    shell.execute("echo ok");
    if (out.text != "ok") return 8;

    Shell atomic(out);
    const Command group[] = {{"first", "temporary", echo}, {"bad name", "fails", echo}};
    if (atomic.add_group(group) != Registration::invalid ||
        atomic.add(group[0]) != Registration::ok) return 16;
    out.text.clear();
    atomic.execute("help");
    if (out.text != "help - List registered commands\nfirst - temporary\n") return 17;

    Shell second(out);
    if (!register_system(second)) return 9;
    out.text.clear();
    second.execute("uptime");
    if (out.text != "18446744073709551615 ms\n") return 10;
    if (second.execute("exit now") != Action::keep ||
        second.execute("reboot now") != Action::keep) return 11;
    Shell limited(out);
    for (std::size_t i = 0; i < Shell::capacity - 4; ++i) {
        std::snprintf(names[i], sizeof names[i], "limited%zu", i);
        if (limited.add({names[i], "reserved", echo}) != Registration::ok) return 12;
    }
    if (register_system(limited)) return 13;
    if (limited.add({"version", "available after rollback", echo}) != Registration::ok) return 14;
    return 0;
}
