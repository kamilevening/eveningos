#include <string>
#include <eveningos/shell.hpp>

using namespace evening;
struct Capture final : Console {
    std::string last;
    void write(std::string_view bytes) override { last = bytes; }
};

// Application command without a platform clock or system commands.
struct Calibrate {
    static constexpr CommandSpec spec{"calibrate", "Calibrate motor", true};

    static Action execute(int& calls, Console& out, std::string_view target) {
        ++calls;
        out.write(target);
        return Action::keep;
    }
};

int main() {
    Capture capture;
    int calls = 0;
    Shell shell(capture);
    if (shell.add(Command::bind<Calibrate>(calls)) != Registration::ok) return 1;
    int other = 0;
    if (shell.add(Command::bind<Calibrate>(other)) != Registration::duplicate) return 2;
    shell.execute("calibrate left motor");
    if (capture.last != "left motor" || calls != 1 || other != 0) return 3;
    Shell second(capture);
    if (second.add(Command::bind<Calibrate>(other)) != Registration::ok) return 4;
    second.execute("calibrate right motor");
    return capture.last == "right motor" && calls == 1 && other == 1 ? 0 : 5;
}
