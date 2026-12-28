#include <eveningos/osal.hpp>
#include <eveningos/shell.hpp>

namespace evening::osal {
std::uint64_t uptime_ms() { return 42; }
}

struct Capture final : evening::Console {
    bool number = false;
    void write(std::string_view bytes) override {
        if (bytes == "42") number = true;
    }
    void diagnostics(bool) override {}
};

int main() {
    Capture capture;
    evening::Shell shell(capture);
    shell.execute("uptime");
    return capture.number ? 0 : 1;
}
