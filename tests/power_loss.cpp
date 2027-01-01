#include "common/entry.hpp"
#include "memory_flash.hpp"
#include <eveningos/littlefs/volume.hpp>
#include <cstdio>
#include <string>

namespace {
using namespace evening::vfs;
using validation::MemoryFlash;

const std::string before(4200, 'A');
const std::string after(8500, 'B');

bool read_equals(Vfs& fs, View path, View expected) {
    std::string data;
    auto append = [](void* p, View v) { static_cast<std::string*>(p)->append(v); };
    return fs.read(path, {append, &data}) == Error::ok && data == expected;
}

// Only the copied flash is mounted here. No callback re-enters the live VFS.
struct Cuts : MemoryFlash {
    bool active = false, retry = false;
    unsigned erases = 0, programs = 0, old_seen = 0, new_seen = 0, failed = 0;

    void inspect(MemoryFlash& copy, const char* point) {
        LittleVolume recovered;
        Vfs reboot;
        if (recovered.mount(copy) == Error::ok && reboot.mount("f", recovered) == Error::ok &&
            read_equals(reboot, "/f/other", "untouched")) {
            const bool old = read_equals(reboot, "/f/data", before);
            if ((old || read_equals(reboot, "/f/data", after)) &&
                (!retry || (reboot.replace("/f/data", "retry") == Error::ok &&
                            read_equals(reboot, "/f/data", "retry") &&
                            read_equals(reboot, "/f/other", "untouched")))) {
                if (old) ++old_seen;
                else ++new_seen;
                return;
            }
        }
        std::fprintf(stderr, "Invalid recovery at %s (erase %u, program %u)\n",
                     point, erases, programs);
        ++failed;
    }

    Result erase(Size block) override {
        auto rc = MemoryFlash::erase(block);
        if (active && rc == Result::ok) {
            ++erases;
            MemoryFlash copy = *this;
            inspect(copy, "after erase");
        }
        return rc;
    }

    Result program(Size b, Size off, const void* src, Size n) override {
        if (!active) return MemoryFlash::program(b, off, src, n);
        ++programs;
        // Model a torn program by clearing bits in only the first half.
        MemoryFlash copy = *this;
        if (copy.program(b, off, src, n/2) != Result::ok) return Result::io;
        inspect(copy, "partial program");
        auto rc = MemoryFlash::program(b, off, src, n);
        if (rc == Result::ok) {
            copy = *this;
            inspect(copy, "after program");
        }
        return rc;
    }
};
}

static int exercise(bool replace) {
    Cuts flash;
    LittleVolume volume;
    Vfs fs;
    if (volume.format(flash) != Error::ok || volume.mount(flash) != Error::ok ||
        fs.mount("f", volume) != Error::ok || fs.write("/f/data", before) != Error::ok ||
        fs.write("/f/other", "untouched") != Error::ok) return 1;
    flash.retry = replace;
    flash.active = true;
    if ((replace ? fs.replace("/f/data", after) : fs.write("/f/data", after)) != Error::ok) return 2;
    flash.active = false;
    std::printf("%u erase, %u program, %u old, %u new, %u invalid\n",
                flash.erases, flash.programs, flash.old_seen, flash.new_seen, flash.failed);
    return flash.failed || !flash.erases || !flash.old_seen || !flash.new_seen ||
           flash.old_seen + flash.new_seen != flash.erases + 2*flash.programs ||
           !read_equals(fs, "/f/data", after);
}

TEST_ENTRY(power_loss)() {
    if (auto result = exercise(false)) return result;
    return exercise(true);
}
