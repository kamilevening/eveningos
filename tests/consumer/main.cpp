#include <eveningos/shell.hpp>

using namespace evening;
struct Capture final : Console {
    bool seen = false;
    void write(std::string_view bytes) override { seen = bytes == "left motor"; }
};

// Application command without a platform clock or system commands.
Action calibrate(Console& out, std::string_view target, void* context) {
    ++*static_cast<int*>(context);
    out.write(target);
    return Action::keep;
}

int main() {
    Capture capture;
    int calls = 0;
    Shell shell(capture);
    if (shell.add({"calibrate", "Calibrate motor", calibrate, &calls, true}) != Registration::ok)
        return 1;
    shell.execute("calibrate left motor");
    return capture.seen && calls == 1 ? 0 : 2;
}
