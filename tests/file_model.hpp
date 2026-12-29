#pragma once
#include <eveningos/vfs/vfs.hpp>
#include <algorithm>
#include <array>
#include <cstdio>
#include <random>
#include <string>

namespace validation {
// A fixed seed gives both backends the same binary payloads, offsets and modes.
// Use an independent byte string as the oracle, including for overlapping writes.
inline bool file_model(evening::vfs::Vfs& fs, std::string& expected) {
    using namespace evening::vfs;
    constexpr View path = "/f/blob";
    constexpr unsigned seed = 0x503;
    std::mt19937 rng(seed);
    unsigned step = 0;
    auto fail = [&](const char* operation) {
        std::fprintf(stderr, "seed=%u step=%u: %s\n", seed, step, operation);
        return false;
    };
    expected.assign(4101, '\0');
    if (fs.write(path, expected) != Error::ok) return fail("initial write");
    for (; step < 512; ++step) {
        const bool append = step % 11 == 0;
        auto file = fs.open(path, append ? Mode::append : Mode::update);
        if (!file || file.size() != expected.size()) return fail("open");
        std::size_t offset = rng() % (expected.size() + 1);
        if (file.seek(offset) != Error::ok) return fail("seek");
        if (append || step % 3 != 0) {
            if (append) offset = expected.size();
            std::string bytes(1 + rng() % 97, '\0');
            for (char& byte : bytes) byte = static_cast<char>(rng() & 255);
            auto part = file.write(bytes);
            if (part.error != Error::ok || part.count != bytes.size()) return fail("write");
            expected.replace(offset, bytes.size(), bytes);
            offset += bytes.size();
        } else {
            std::array<char, 137> data{};
            auto part = file.read(data.data(), data.size());
            auto n = std::min(data.size(), expected.size() - offset);
            if (part.error != Error::ok || part.count != n ||
                View(data.data(), n) != View(expected).substr(offset, n) ||
                part.eof != (offset + n == expected.size())) return fail("read");
            offset += n;
        }
        if (file.tell() != offset || file.size() != expected.size()) return fail("cursor");
        if (step % 17 == 0 && file.flush() != Error::ok) return fail("flush");
        if (file.close() != Error::ok) return fail("close");
        if (step % 16 == 15) {
            std::string actual;
            auto collect = [](void* p, View chunk) { static_cast<std::string*>(p)->append(chunk); };
            if (fs.read(path, {collect, &actual}) != Error::ok || actual != expected)
                return fail("whole-file comparison");
        }
    }
    return true;
}
}
