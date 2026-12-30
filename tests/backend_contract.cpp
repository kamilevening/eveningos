#include "common/entry.hpp"
#include <eveningos/vfs/vfs.hpp>
#include <limits>

namespace {
using namespace evening::vfs;

// Existing callback-only volumes must still work without stream hooks.
struct Legacy : Volume {
    Error access(Op op, View path, View, Output out) override {
        if (op != Op::read || path != "sample") return Error::missing;
        out("ok");
        return Error::ok;
    }
};

struct Limited final : Legacy {
    Error begin(Stream& stream, View path) override {
        stream.length = path == "huge" ? std::numeric_limits<std::size_t>::max() : 2;
        return Error::ok;
    }
};

struct Faulty final : Legacy {
    Error begin(Stream& stream, View) override {
        stream.length = 3;
        return Error::ok;
    }
    Transfer pull(Stream& stream, char* dst, std::size_t n) override {
        if (stream.pos) return {Error::ok, n + 1};
        dst[0] = 'x';
        return {Error::io, 1};
    }
};
}

TEST_ENTRY(backend_contract)() {
    Legacy legacy;
    Limited limited;
    Faulty faulty;
    Vfs fs;
    if (fs.mount("old", legacy) != Error::ok || fs.mount("limited", limited) != Error::ok ||
        fs.mount("fault", faulty) != Error::ok) return 1;
    bool seen = false;
    auto capture = [](void* ctx, View text) { *static_cast<bool*>(ctx) = text == "ok"; };
    if (fs.open("/old/sample").open_error() != Error::unsupported ||
        fs.read("/old/sample", {capture, &seen}) != Error::ok || !seen) return 2;
    char data[3]{};
    {
        auto f = fs.open("/limited/short", Mode::update);
        if (!f || f.read(data, 1).error != Error::unsupported ||
            f.write("a").error != Error::unsupported || f.tell() || f.size() != 2) return 3;
    }
    {
        auto f = fs.open("/limited/huge", Mode::append);
        if (!f || f.write("x").error != Error::too_large || f.tell() != f.size()) return 4;
    }
    auto f = fs.open("/fault/item");
    auto partial = f.read(data, 3);
    if (partial.error != Error::io || partial.count != 1 || partial.eof ||
        data[0] != 'x' || f.tell() != 1) return 5;
    auto invalid = f.read(data, 2);
    if (invalid.error != Error::io || invalid.count || invalid.eof || f.tell() != 1) return 6;
    if (message(Error::closed) != "closed file" || message(Error::mode) != "wrong open mode" ||
        message(Error::unsupported) != "unsupported operation" ||
        message(Error::handles) != "open file limit" ||
        message(static_cast<Error>(999)) != "unknown error") return 7;
    return 0;
}
