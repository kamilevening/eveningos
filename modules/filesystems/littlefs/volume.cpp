#include <eveningos/littlefs/volume.hpp>
#include <lfs.h>
#include <new>
#include <cstring>
#include <algorithm>

namespace evening::vfs {
namespace {
Error translate(int rc) {
    switch (rc) {
        case 0: return Error::ok;
        case LFS_ERR_NOENT: return Error::missing;
        case LFS_ERR_EXIST: return Error::exists;
        case LFS_ERR_NOTDIR: return Error::not_dir;
        case LFS_ERR_ISDIR: return Error::is_dir;
        case LFS_ERR_NOTEMPTY: return Error::not_empty;
        case LFS_ERR_FBIG: return Error::too_large;
        case LFS_ERR_INVAL: return Error::invalid;
        case LFS_ERR_NOSPC: return Error::full;
        case LFS_ERR_NAMETOOLONG: return Error::too_long;
        default: return Error::io;
    }
}
struct Name {
    char text[Vfs::max_path+1]{};
    explicit Name(View path) {
        if (path.empty()) text[0] = '/';
        else std::copy(path.begin(), path.end(), text);
    }
};
// The VFS rejects '~' in user paths. Claim this private root entry once,
// before creating it, so a cut even during file creation is recoverable.
constexpr char scratch[] = "~eveningos-save";
constexpr unsigned char owner_attr = 0xe5;
constexpr char owner_id[] = "EveningOS/save/1";

int claim_scratch(lfs_t& fs) {
    char id[sizeof owner_id];
    const auto n = lfs_getattr(&fs, "/", owner_attr, id, sizeof id);
    if (n < 0 && n != LFS_ERR_NOATTR) return n;
    const bool owned = n == int(sizeof id) && !std::memcmp(id, owner_id, sizeof id);
    if (!owned && n != LFS_ERR_NOATTR) return LFS_ERR_EXIST;

    lfs_info info{};
    const int rc = lfs_stat(&fs, scratch, &info);
    if (rc == LFS_ERR_NOENT)
        return owned ? 0 : lfs_setattr(&fs, "/", owner_attr, owner_id, sizeof owner_id);
    if (rc < 0) return rc;
    if (!owned || info.type != LFS_TYPE_REG) return LFS_ERR_EXIST;
    // Reclaim only this volume's reserved file on the next save. Legacy
    // .eos-save-N paths are ordinary user files and must remain untouched.
    return lfs_remove(&fs, scratch);
}

bool dot(const char* name) {
    return !std::strcmp(name,".") || !std::strcmp(name,"..");
}
}

struct LittleVolume::State {
    static constexpr unsigned cache_bytes = EVENINGOS_LFS_CACHE_BYTES;
    struct Handle {
        lfs_file_t file{};
        lfs_file_config config{};
        unsigned char cache[cache_bytes]{};
        bool used = false;
    };
    std::array<Handle,Vfs::max_open+1> handles{}; // spare for whole-file operations
    lfs_t fs{};
    lfs_config cfg{};
    unsigned char read_cache[cache_bytes]{}, write_cache[cache_bytes]{}, lookahead[16]{};
    bool mounted = false;
    Error access(Op, View, View, Output);
    Error rename(View, View, std::size_t);
    Error begin(Stream&, View);
    Transfer pull(Stream&, char*, std::size_t);
    Transfer push(Stream&, View);
    Error sync(Stream&);
    Error finish(Stream&);
    static Handle& handle(Stream& s) { return *static_cast<Handle*>(s.native); }
    Error check_tree(char*, std::size_t, std::size_t);
    Error configure(storage::BlockDevice&);
    ~State() { if (mounted) lfs_unmount(&fs); }
};

LittleVolume::LittleVolume() {
    static_assert(sizeof(State) <= sizeof memory, "Increase LittleFS inline storage");
    static_assert(alignof(State) <= alignof(std::max_align_t));
    // Construct in the volume itself. LittleFS keeps pointers to these
    // buffers and file configs, so the volume must stay at a stable address.
    new (memory) State{};
}

LittleVolume::State& LittleVolume::state() {
    return *std::launder(reinterpret_cast<State*>(memory));
}

LittleVolume::~LittleVolume() { state().~State(); }

namespace {
storage::BlockDevice& driver(const lfs_config* cfg) {
    return *static_cast<storage::BlockDevice*>(cfg->context);
}
int status(storage::Result result) {
    if (result == storage::Result::ok) return 0;
    return result == storage::Result::bad_block ? LFS_ERR_CORRUPT : LFS_ERR_IO;
}
}

Error LittleVolume::State::configure(storage::BlockDevice& device) {
    if (mounted) return Error::busy;
    const auto g = device.geometry();
    if (!g.read_size || !g.program_size || g.block_count < 2 ||
        g.block_size < 256 || g.block_size % cache_bytes ||
        cache_bytes % g.read_size || cache_bytes % g.program_size) return Error::invalid;
    cfg = {};
    cfg.context = &device;
    cfg.read = [](const lfs_config* c, lfs_block_t b, lfs_off_t off, void* dst, lfs_size_t n) {
        return status(driver(c).read(b, off, dst, n));
    };
    cfg.prog = [](const lfs_config* c, lfs_block_t b, lfs_off_t off, const void* src, lfs_size_t n) {
        return status(driver(c).program(b, off, src, n));
    };
    cfg.erase = [](const lfs_config* c, lfs_block_t b) { return status(driver(c).erase(b)); };
    cfg.sync = [](const lfs_config* c) { return status(driver(c).sync()); };
    cfg.read_size = g.read_size;
    cfg.prog_size = g.program_size;
    cfg.block_size = g.block_size;
    cfg.block_count = g.block_count;
    cfg.block_cycles = 100;
    cfg.read_buffer = read_cache;
    cfg.prog_buffer = write_cache;
    cfg.lookahead_buffer = lookahead;
    cfg.cache_size = sizeof read_cache;
    cfg.lookahead_size = sizeof lookahead;
    return Error::ok;
}

Error LittleVolume::format(storage::BlockDevice& device) {
    auto& s = state();
    auto rc = s.configure(device);
    if (rc != Error::ok) return rc;
    rc = translate(lfs_format(&s.fs, &s.cfg));
    if (rc == Error::ok && device.sync() != storage::Result::ok) return Error::io;
    return rc;
}

Error LittleVolume::mount(storage::BlockDevice& device) {
    auto& s = state();
    auto rc = s.configure(device);
    if (rc != Error::ok) return rc;
    rc = translate(lfs_mount(&s.fs, &s.cfg));
    s.mounted = rc == Error::ok;
    return rc;
}

Error LittleVolume::access(Op op, View path, View data, Output out) {
    return state().access(op, path, data, out);
}
Error LittleVolume::rename(View from, View to, std::size_t limit) {
    return state().rename(from, to, limit);
}
Error LittleVolume::begin(Stream& s, View path) { return state().begin(s, path); }
Transfer LittleVolume::pull(Stream& s, char* dst, std::size_t n) { return state().pull(s, dst, n); }
Transfer LittleVolume::push(Stream& s, View bytes) { return state().push(s, bytes); }
Error LittleVolume::sync(Stream& s) { return state().sync(s); }
Error LittleVolume::finish(Stream& s) { return state().finish(s); }

Error LittleVolume::State::begin(Stream& s, View path) {
    if (!mounted) return Error::io;
    int flags = LFS_O_RDONLY;
    switch (s.mode) {
        case Mode::read: break;
        case Mode::update: flags = LFS_O_RDWR; break;
        case Mode::truncate: flags = LFS_O_WRONLY | LFS_O_CREAT | LFS_O_TRUNC; break;
        case Mode::append: flags = LFS_O_WRONLY | LFS_O_CREAT | LFS_O_APPEND; break;
    }
    for (auto& h : handles) {
        if (h.used) continue;
        h.config.buffer = h.cache;
        const int rc = lfs_file_opencfg(&fs, &h.file, Name(path).text, flags, &h.config);
        if (rc < 0) return translate(rc);
        const auto size = lfs_file_size(&fs, &h.file);
        if (size < 0) {
            lfs_file_close(&fs, &h.file);
            return Error::io;
        }
        h.used = true;
        s.native = &h;
        s.length = size;
        return Error::ok;
    }
    return Error::handles;
}

// File::seek changes the VFS cursor only. Reconcile the native position
// before either transfer, including an append after a backwards seek.
Transfer LittleVolume::State::pull(Stream& s, char* dst, std::size_t n) {
    auto& f = handle(s).file;
    if (lfs_file_seek(&fs,&f,s.pos,LFS_SEEK_SET) < 0) return {Error::io,0};
    const auto rc = lfs_file_read(&fs,&f,dst,n);
    if (rc < 0) return {translate(rc),0};
    return {Error::ok,static_cast<std::size_t>(rc)};
}

Transfer LittleVolume::State::push(Stream& s, View bytes) {
    if (bytes.size() > LFS_FILE_MAX - s.pos) return {Error::too_large,0};
    auto& f = handle(s).file;
    if (lfs_file_seek(&fs,&f,s.pos,LFS_SEEK_SET) < 0) return {Error::io,0};
    const auto rc = lfs_file_write(&fs,&f,bytes.data(),bytes.size());
    if (rc < 0) return {translate(rc),0};
    return {static_cast<std::size_t>(rc) == bytes.size() ? Error::ok : Error::io,
            static_cast<std::size_t>(rc)};
}

Error LittleVolume::State::sync(Stream& s) {
    return translate(lfs_file_sync(&fs,&handle(s).file));
}

Error LittleVolume::State::finish(Stream& s) {
    auto& h = handle(s);
    const auto rc = lfs_file_close(&fs,&h.file);
    h.used = false;
    return translate(rc);
}

Error LittleVolume::State::access(Op op, View path, View data, Output out) {
    if (!mounted) return Error::io;
    Name name(path);
    if (op == Op::mkdir) return translate(lfs_mkdir(&fs,name.text));
    if (op == Op::remove) return translate(lfs_remove(&fs,name.text));
    if (op == Op::directory) {
        lfs_info info{};
        const int rc = lfs_stat(&fs,name.text,&info);
        if (rc < 0) return translate(rc);
        return info.type == LFS_TYPE_DIR ? Error::ok : Error::not_dir;
    }
    if (op == Op::list) {
        lfs_dir_t dir{};
        int rc = lfs_dir_open(&fs,&dir,name.text);
        if (rc < 0) return translate(rc);
        lfs_info info{};
        while ((rc = lfs_dir_read(&fs,&dir,&info)) > 0) {
            if (dot(info.name) || (path.empty() && !std::strcmp(info.name, scratch))) continue;
            if (!out.entry(info.name, info.type == LFS_TYPE_DIR)) break;
        }
        const int closed = lfs_dir_close(&fs,&dir);
        return translate(rc < 0 ? rc : closed);
    }
    Stream s{};
    if (op == Op::write) s.mode = Mode::truncate;
    if (op == Op::touch) s.mode = Mode::append;
    auto result = begin(s,path);
    if (result != Error::ok) return result;
    if (op == Op::write && !data.empty()) result = push(s,data).error;
    if (op == Op::read) {
        char buffer[128];
        while (s.pos < s.length) {
            auto part = pull(s,buffer,std::min(sizeof buffer,s.length-s.pos));
            if (!part.count || part.error != Error::ok) { result = Error::io; break; }
            out({buffer,part.count});
            s.pos += part.count;
        }
    }
    auto closed = finish(s);
    return result == Error::ok ? closed : result;
}

// Iterative traversal bounds stack usage even for deeply nested directories.
Error LittleVolume::State::check_tree(char* path, std::size_t root, std::size_t budget) {
    std::array<lfs_off_t,Vfs::max_path/2+1> resume{};
    std::size_t n = root, depth = 0;
    while (true) {
        lfs_dir_t dir{};
        int rc = lfs_dir_open(&fs,&dir,path);
        if (rc < 0) return translate(rc);
        if (resume[depth]) rc = lfs_dir_seek(&fs,&dir,resume[depth]);
        lfs_info entry{};
        bool descend = false;
        while (rc >= 0 && (rc = lfs_dir_read(&fs,&dir,&entry)) > 0) {
            if (dot(entry.name)) continue;
            auto end = n + 1 + std::strlen(entry.name);
            if (end-root > budget || end > Vfs::max_path) { rc = LFS_ERR_NAMETOOLONG; break; }
            if (entry.type != LFS_TYPE_DIR) continue;
            auto pos = lfs_dir_tell(&fs,&dir);
            if (pos < 0) { rc = pos; break; }
            // Save the next sibling before reusing the path buffer for the
            // child. This permits a single open directory at any depth.
            resume[depth] = pos;
            resume[++depth] = 0;
            path[n] = '/';
            std::memcpy(path+n+1,entry.name,end-n);
            n = end;
            descend = true;
            break;
        }
        lfs_dir_close(&fs,&dir);
        if (rc < 0) return translate(rc);
        if (descend) continue;
        if (!depth) return Error::ok;
        --depth;
        while (n > root && path[--n] != '/') {}
        path[n] = 0;
    }
}

Error LittleVolume::State::rename(View from, View to, std::size_t limit) {
    if (!mounted) return Error::io;
    Name a(from), b(to);
    lfs_info info{};
    int rc = lfs_stat(&fs,b.text,&info);
    if (rc != LFS_ERR_NOENT) return rc == 0 ? Error::exists : translate(rc);
    rc = lfs_stat(&fs,a.text,&info);
    if (rc < 0) return translate(rc);
    if (info.type == LFS_TYPE_DIR) {
        if (to.size()>from.size() && to.substr(0,from.size())==from && to[from.size()]=='/')
            return Error::invalid;
        if (to.size() > from.size()) {
            const auto error = check_tree(a.text,from.size(),limit-to.size());
            if (error != Error::ok) return error;
        }
    }
    return translate(lfs_rename(&fs,a.text,b.text));
}
}

namespace evening::vfs {
Error LittleVolume::replace(View path, View bytes) {
    return save(path, bytes, nullptr);
}

Error LittleVolume::create_from(View path, CopySource source) {
    return save(path, {}, &source);
}

Error LittleVolume::save(View path, View bytes, const CopySource* source) {
    auto& s = state();
    if (!s.mounted) return Error::io;
    if (path.empty()) return Error::read_only;
    if (path.size() > Vfs::max_path) return Error::too_long;
    if (bytes.size() > LFS_FILE_MAX) return Error::too_large;
    Name target(path);
    lfs_info info{};
    const int stat = lfs_stat(&s.fs, target.text, &info);
    if (stat < 0 && stat != LFS_ERR_NOENT) return translate(stat);
    if (!stat && source) return Error::exists;
    if (!stat && info.type == LFS_TYPE_DIR) return Error::is_dir;

    auto& h = s.handles.back();
    if (h.used) return Error::busy;
    int rc = claim_scratch(s.fs);
    if (rc == LFS_ERR_EXIST) return Error::scratch_conflict;
    if (rc < 0) return translate(rc);
    h.config.buffer = h.cache;
    rc = lfs_file_opencfg(&s.fs, &h.file, scratch,
        LFS_O_WRONLY | LFS_O_CREAT | LFS_O_EXCL, &h.config);
    if (rc < 0) return translate(rc);
    h.used = true;
    struct Writer { lfs_t& fs; lfs_file_t& file; int error; } writer{s.fs, h.file, 0};
    auto append = [](void* ctx, View part) {
        auto& w = *static_cast<Writer*>(ctx);
        if (w.error || part.empty()) return;
        const auto n = lfs_file_write(&w.fs, &w.file, part.data(), part.size());
        if (n < 0) w.error = n;
        else if (static_cast<std::size_t>(n) != part.size()) w.error = LFS_ERR_IO;
    };
    Error read = Error::ok;
    if (source) read = source->read({append, &writer});
    else append(&writer, bytes);
    rc = writer.error;
    const int closed = lfs_file_close(&s.fs, &h.file);
    h.used = false;
    if (read != Error::ok) {
        lfs_remove(&s.fs, scratch);
        return read;
    }
    if (!rc) rc = closed;
    if (!rc) rc = lfs_rename(&s.fs, scratch, target.text);
    if (rc < 0) lfs_remove(&s.fs, scratch);
    return translate(rc);
}
}
