#include "vfs.hpp"
using namespace evening;
struct Null : Console {
    void write(std::string_view) override {}
};
static Action noop(Console&, std::string_view, void*) { return Action::keep; }
int main() {
    Null out;
    Shell shell(out);
    vfs::Vfs fs;
    if (shell.add({"rm", "existing", noop}) != Registration::ok ||
        vfs::install(shell, fs) != Registration::duplicate ||
        shell.add({"pwd", "rolled back", noop}) != Registration::ok) return 11;
    if (vfs::message(vfs::Error::io) != "I/O error" ||
        vfs::message(vfs::Error::too_large) != "file too large" ||
        vfs::message(vfs::Error::ok) != "ok") return 18;
    return validation::check_vfs();
}
