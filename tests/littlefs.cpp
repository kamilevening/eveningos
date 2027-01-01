#include "common/entry.hpp"
#include "file_model.hpp"
#include "memory_flash.hpp"
#include <eveningos/littlefs/volume.hpp>
#include <array>
#include <cstdio>
#include <string>

namespace {
using namespace evening::vfs;
using namespace evening::storage;
using validation::MemoryFlash;

// Keep the checks active in release builds and report the failing expression.
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); return false; } } while (false)

struct Probe : MemoryFlash {
    Geometry layout = MemoryFlash::geometry();
    unsigned writes = 0;
    bool fail_read = false, fail_sync = false;
    MemoryFlash* snapshot = nullptr;

    Geometry geometry() const override { return layout; }
    Result read(Size b, Size off, void* dst, Size n) override {
        return fail_read ? Result::io : MemoryFlash::read(b, off, dst, n);
    }
    Result program(Size b, Size off, const void* src, Size n) override {
        ++writes;
        auto rc = MemoryFlash::program(b, off, src, n);
        if (snapshot && rc == Result::ok) {
            *snapshot = *this;
            snapshot = nullptr;
        }
        return rc;
    }
    Result erase(Size b) override {
        ++writes;
        return MemoryFlash::erase(b);
    }
    Result sync() override { return fail_sync ? Result::io : Result::ok; }
};

bool contents(Vfs& fs, View path, View expected) {
    std::string bytes;
    auto collect = [](void* dst, View chunk) { static_cast<std::string*>(dst)->append(chunk); };
    return fs.read(path, {collect, &bytes}) == Error::ok && bytes == expected;
}

bool failures() {
    Probe dev;
    LittleVolume volume;
    const auto good = dev.layout;
    for (Geometry invalid : {Geometry{4096,1,16,16}, {4096,16,0,16}, {4096,16,16,3}, {257,16,16,16}}) {
        dev.layout = invalid;
        CHECK(volume.format(dev) == Error::invalid);
        CHECK(volume.mount(dev) == Error::invalid);
    }
    CHECK(dev.writes == 0);
    dev.layout = good;
    CHECK(volume.format(dev) == Error::ok);
    const auto before = dev.writes;
    dev.fail_read = true;
    CHECK(volume.mount(dev) == Error::io);
    CHECK(dev.writes == before);
    dev.fail_read = false;
    CHECK(volume.mount(dev) == Error::ok);
    CHECK(volume.mount(dev) == Error::busy);
    CHECK(volume.format(dev) == Error::busy);
    Vfs fs;
    CHECK(fs.mount("f", volume) == Error::ok);
    auto f = fs.open("/f/test", Mode::truncate);
    CHECK(f && f.write("abc").count == 3);
    dev.fail_sync = true;
    CHECK(f.close() == Error::io);
    CHECK(!f && f.close() == Error::ok);
    dev.fail_sync = false;
    CHECK(fs.write("/f/test", "retry") == Error::ok);
    CHECK(contents(fs, "/f/test", "retry"));

    // Simulate a foreign image with an unclaimed path outside the VFS alphabet.
    // Use the backend directly only to prepare and inspect that fixture.
    Volume& raw = volume;
    CHECK(raw.access(Op::write, "~eveningos-save", "foreign", {}) == Error::ok);
    CHECK(fs.replace("/f/test", "lost") == Error::scratch_conflict);
    CHECK(contents(fs, "/f/test", "retry"));
    std::string foreign;
    auto collect = [](void* p, View data) { static_cast<std::string*>(p)->append(data); };
    CHECK(raw.access(Op::read, "~eveningos-save", {}, {collect, &foreign}) == Error::ok);
    CHECK(foreign == "foreign");
    return true;
}

bool interrupted() {
    Probe dev;
    MemoryFlash cut;
    LittleVolume volume;
    Vfs fs;
    CHECK(volume.format(dev) == Error::ok && volume.mount(dev) == Error::ok);
    CHECK(fs.mount("f", volume) == Error::ok);
    CHECK(fs.write("/f/state", "old") == Error::ok);
    const std::string next(8192, 'x');
    // Copy the medium just after the first data program, before metadata
    // commit. Reopen that copy with no in-memory cache or clean shutdown.
    dev.snapshot = &cut;
    CHECK(fs.write("/f/state", next) == Error::ok && !dev.snapshot);
    LittleVolume recovered;
    Vfs reboot;
    CHECK(recovered.mount(cut) == Error::ok && reboot.mount("f", recovered) == Error::ok);
    CHECK(contents(reboot, "/f/state", "old"));
    CHECK(contents(fs, "/f/state", next));
    return true;
}

bool capacity() {
    MemoryFlash dev;
    LittleVolume volume;
    Vfs fs;
    CHECK(volume.format(dev) == Error::ok && volume.mount(dev) == Error::ok);
    CHECK(fs.mount("f", volume) == Error::ok);
    CHECK(fs.write("/f/keep", "committed") == Error::ok);
    auto f = fs.open("/f/big", Mode::truncate);
    CHECK(f);
    std::array<char,4096> bytes{};
    Error rc = Error::ok;
    for (unsigned i = 0; i <= dev.geometry().block_count && rc == Error::ok; ++i)
        rc = f.write({bytes.data(), bytes.size()}).error;
    CHECK(rc == Error::full);
    f.close();
    CHECK(contents(fs, "/f/keep", "committed"));
    CHECK(fs.remove("/f/big") == Error::ok);
    CHECK(fs.write("/f/reused", {bytes.data(), bytes.size()}) == Error::ok);

    // Exhaust real storage with committed files, then check that an atomic
    // replacement cannot truncate its destination on a full device.
    CHECK(fs.replace("/f/keep", "committed") == Error::ok);
    rc = Error::ok;
    for (unsigned i = 0; i <= dev.geometry().block_count && rc == Error::ok; ++i)
        rc = fs.write("/f/fill" + std::to_string(i), {bytes.data(), bytes.size()});
    CHECK(rc == Error::full);
    CHECK(fs.replace("/f/keep", {bytes.data(), bytes.size()}) == Error::full);
    CHECK(contents(fs, "/f/keep", "committed"));
    CHECK(fs.remove("/f/reused") == Error::ok);
    CHECK(fs.replace("/f/keep", "recovered") == Error::ok);
    CHECK(contents(fs, "/f/keep", "recovered"));
    return true;
}

bool durability() {
    MemoryFlash dev;
    LittleVolume volume;
    Vfs fs;
    CHECK(volume.format(dev) == Error::ok && volume.mount(dev) == Error::ok);
    CHECK(fs.mount("f", volume) == Error::ok);
    for (int i = 0; i < 10; ++i)
        CHECK(fs.write("/f/.eos-save-" + std::to_string(i), "keep") == Error::ok);
    CHECK(fs.write("/f/~eveningos-save", "user") == Error::invalid);
    CHECK(fs.replace("/f/log", "longer") == Error::ok);
    CHECK(fs.replace("/f/log", "ok") == Error::ok);
    CHECK(contents(fs, "/f/log", "ok"));
    for (int i = 0; i < 10; ++i)
        CHECK(contents(fs, "/f/.eos-save-" + std::to_string(i), "keep"));
    CHECK(fs.replace("/f/.eos-save-0", "") == Error::ok);
    CHECK(contents(fs, "/f/.eos-save-0", ""));
    auto writer = fs.open("/f/log", Mode::truncate);
    const std::string record(4100, 'r');
    CHECK(writer && writer.write(record).count == record.size());
    CHECK(writer.flush() == Error::ok);
    // The copied medium must stand on its own while the original stays open.
    MemoryFlash saved = dev;
    LittleVolume recovered;
    Vfs reboot;
    CHECK(recovered.mount(saved) == Error::ok && reboot.mount("f", recovered) == Error::ok);
    CHECK(contents(reboot, "/f/log", record));
    CHECK(writer.write("tail").count == 4 && writer.close() == Error::ok);
    CHECK(contents(fs, "/f/log", record + "tail"));
    CHECK(contents(reboot, "/f/log", record));
    return true;
}

bool model() {
    MemoryFlash dev;
    std::string expected;
    {
        LittleVolume volume;
        Vfs fs;
        CHECK(volume.format(dev) == Error::ok && volume.mount(dev) == Error::ok);
        CHECK(fs.mount("f", volume) == Error::ok);
        CHECK(validation::file_model(fs, expected));
    }
    LittleVolume volume;
    Vfs fs;
    CHECK(volume.mount(dev) == Error::ok && fs.mount("f", volume) == Error::ok);
    CHECK(contents(fs, "/f/blob", expected));
    return true;
}

bool paths() {
    MemoryFlash dev;
    LittleVolume volume;
    Vfs fs;
    CHECK(volume.format(dev) == Error::ok && volume.mount(dev) == Error::ok);
    CHECK(fs.mount("f", volume) == Error::ok && fs.cd("/f") == Error::ok);
    CHECK(fs.mkdir("a") == Error::ok && fs.mkdir("a/b") == Error::ok);
    CHECK(fs.mkdir("a/c") == Error::ok);
    CHECK(fs.mkdir("a/b") == Error::exists);
    CHECK(fs.remove("a") == Error::not_empty);
    CHECK(fs.write("a/file", "kept") == Error::ok);
    CHECK(fs.cd("a/file") == Error::not_dir && fs.cwd() == "/f");
    CHECK(fs.open("a/file/child").open_error() == Error::not_dir);
    CHECK(contents(fs, "a/file", "kept"));
    std::string leaf(Vfs::max_path - View("/f/a/c/").size(), 'x');
    CHECK(fs.write("a/c/"+leaf, "safe") == Error::ok);
    CHECK(fs.move("a", "longer") == Error::too_long);
    CHECK(contents(fs, "a/c/"+leaf, "safe"));
    CHECK(fs.cd("longer") == Error::missing);
    CHECK(fs.move("a", "a/b") == Error::invalid);
    CHECK(fs.write("first", "1") == Error::ok && fs.write("second", "2") == Error::ok);
    CHECK(fs.move("first", "second") == Error::exists);
    CHECK(contents(fs, "first", "1") && contents(fs, "second", "2"));
    return true;
}
}

TEST_ENTRY(littlefs)(int argc, TestArg* argv) {
    if (argc != 2) return 2;
    const View test = argv[1];
    if (test == "failures") return !failures();
    if (test == "interrupted") return !interrupted();
    if (test == "capacity") return !capacity();
    if (test == "durability") return !durability();
    if (test == "model") return !model();
    if (test == "paths") return !paths();
    return 2;
}
