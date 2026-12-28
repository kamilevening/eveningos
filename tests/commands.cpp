#include <cstdio>
#include <eveningos/shell.hpp>
#include <eveningos/osal.hpp>
#include <string>

namespace evening::osal {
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

int main() {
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

    Shell second(out);
    if (!register_system(second)) return 9;
    out.text.clear();
    second.execute("uptime");
    if (out.text != "18446744073709551615 ms\n") return 10;
    if (second.execute("exit now") != Action::keep ||
        second.execute("reboot now") != Action::keep) return 11;
    return 0;
}
