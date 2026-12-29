#pragma once
#include <eveningos/vfs/vfs.hpp>
#include <type_traits>

namespace validation {
inline int streams(evening::vfs::Vfs& fs) {
    using namespace evening::vfs;
    static_assert(!std::is_copy_constructible_v<File> && std::is_move_constructible_v<File>);
    if (fs.mkdir("logs") != Error::ok || fs.open("absent").open_error() != Error::missing) return 20;
    constexpr View path = "logs/blob";
    char b[8]{};
    if (fs.open("logs").open_error() != Error::is_dir ||
        fs.open(path, Mode::update).open_error() != Error::missing ||
        fs.open(path, static_cast<Mode>(99)).open_error() != Error::mode) return 35;
    {
        auto seed = fs.open(path, Mode::append);
        if (!seed || seed.write("seed").count != 4) return 36;
    }
    {
        auto w = fs.open(path, Mode::truncate);
        if (!w || w.size() != 0 || w.write({"a\0c",3}).count != 3 || w.tell() != 3 || w.flush() != Error::ok) return 21;
        if (fs.move("logs","other") != Error::busy || fs.remove(path) != Error::busy ||
            fs.write(path,"bad") != Error::busy || fs.touch("logs/./blob") != Error::busy ||
            fs.open("logs//blob").open_error() != Error::busy) return 22;
        auto moved = std::move(w);
        if (w || w.seek(0) != Error::closed || moved.read(b,1).error != Error::mode) return 23;
    }
    auto a = fs.open(path, Mode::append);
    if (!a || a.seek(0) != Error::ok || a.write("d").count != 1 || a.tell()!=4 ||
        a.close()!=Error::ok || a.close()!=Error::ok) return 24;
    File f;
    f = fs.open(path, Mode::update);
    if (!f || f.seek(5) != Error::invalid || f.tell() != 0 ||
        f.read(b,2).count != 2 || b[0]!='a' || b[1]!=0) return 25;
    if (f.write("X").count != 1 || f.seek(0)!=Error::ok) return 26;
    auto r = f.read(b,sizeof b);
    if (!r.eof || r.count != 4 || View(b,4)!=View("a\0Xd",4) ||
        !f.read(b,1).eof || f.close()!=Error::ok) return 27;
    auto in = fs.open(path);
    if (!in || in.read(nullptr, 1).error != Error::invalid || in.tell() ||
        in.read(nullptr, 0).eof || in.write("x").error != Error::mode || in.close()!=Error::ok) return 28;
    // A zero-byte read is EOF only at the end. Moving a handle must not
    // reset its cursor or let the old owner release a later user's slot.
    auto original = fs.open(path);
    if (!original || original.seek(4) != Error::ok ||
        !original.read(nullptr, 0).eof || original.seek(1) != Error::ok) return 70;
    File owner;
    owner = std::move(original);
    if (original || original.close() != Error::ok || owner.tell() != 1 ||
        fs.open(path).open_error() != Error::busy) return 71;
    if (owner.read(b, 3).count != 3 || View(b, 3) != View("\0Xd", 3) ||
        owner.close() != Error::ok || owner.read(b, 1).error != Error::closed ||
        owner.write("x").error != Error::closed || owner.flush() != Error::closed) return 72;
    if (fs.remove(path)!=Error::ok || fs.remove("logs")!=Error::ok) return 29;
    return 0;
}
}
