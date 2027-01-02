#include <eveningos/vfs/vfs.hpp>
#include <algorithm>
#include <limits>
#include <utility>

namespace evening::vfs {
bool Vfs::locked(View path, bool path_read) const {
    for (const auto& file : files) {
        if (!file.stream.owner) continue;
        View key{file.name.data(), file.length};
        // A callback read may coexist with a reader. Writers keep the path
        // exclusive even after flush, since a subsequent write may be buffered.
        if (path_read) {
            if (key == path && file.stream.mode != Mode::read) return true;
            continue;
        }
        if (key == path || (key.size() > path.size() && key[path.size()] == '/' &&
                            key.substr(0, path.size()) == path)) return true;
    }
    return false;
}

File Vfs::open(View name, Mode mode) {
    if (mode != Mode::read && mode != Mode::truncate &&
        mode != Mode::append && mode != Mode::update) return File(Error::mode);
    Path p;
    const auto rc = resolve(name, p);
    if (rc != Error::ok) return File(rc);
    if (p.directory_only || p.root()) return File(Error::is_dir);
    if (locked(p.full())) return File(Error::busy);
    // Find capacity before begin(): the backend may create or truncate a
    // file. Publish the slot only after the backend returns a live stream.
    for (auto& file : files) {
        if (file.stream.owner) continue;
        if (mode == Mode::truncate || mode == Mode::append) {
            const auto ready = prepare_parent(p);
            if (ready != Error::ok) return File(ready);
        }
        Stream stream{};
        stream.mode = mode;
        const auto result = p.volume->begin(stream, p.relative());
        if (result != Error::ok) return File(result);
        stream.owner = p.volume;
        if (mode == Mode::append) stream.pos = stream.length;
        file.name = p.buffer;
        file.length = p.size;
        file.stream = stream;
        return File(file.stream);
    }
    return File(Error::handles);
}

File::~File() { close(); }

File::File(File&& other) noexcept
    : slot(std::exchange(other.slot, nullptr)),
      status(std::exchange(other.status, Error::closed)) {}
File& File::operator=(File&& other) noexcept {
    if (this != &other) {
        close();
        slot = std::exchange(other.slot, nullptr);
        status = std::exchange(other.status, Error::closed);
    }
    return *this;
}

Error File::seek(std::size_t offset) {
    if (!slot) return Error::closed;
    if (offset > slot->length) return Error::invalid;
    slot->pos = offset;
    return Error::ok;
}

Transfer File::read(char* dst, std::size_t capacity) {
    if (!slot) return {Error::closed, 0};
    if (slot->mode != Mode::read && slot->mode != Mode::update) return {Error::mode, 0};
    const auto n = std::min(capacity, slot->length - slot->pos);
    if (!n) return {Error::ok, 0, slot->pos == slot->length};
    if (!dst) return {Error::invalid, 0};
    auto result = slot->owner->pull(*slot, dst, n);
    if (result.count > n) return {Error::io, 0};
    slot->pos += result.count;
    result.eof = result.error == Error::ok && slot->pos == slot->length;
    return result;
}

Transfer File::write(View bytes) {
    if (!slot) return {Error::closed, 0};
    if (slot->mode == Mode::read) return {Error::mode, 0};
    if (bytes.empty()) return {Error::ok, 0};
    if (slot->mode == Mode::append) slot->pos = slot->length;
    if (bytes.size() > std::numeric_limits<std::size_t>::max() - slot->pos)
        return {Error::too_large, 0};
    auto result = slot->owner->push(*slot, bytes);
    if (result.count > bytes.size()) return {Error::io, 0};
    slot->pos += result.count;
    slot->length = std::max(slot->length, slot->pos);
    return result;
}

Error File::flush() { return slot ? slot->owner->sync(*slot) : Error::closed; }

Error File::close() {
    if (!slot) return Error::ok;
    // finish consumes the backend handle even on a delayed write error.
    // Preserve that error for the caller but never retry close on this slot.
    const auto rc = slot->owner->finish(*slot);
    *slot = {};
    slot = nullptr;
    status = Error::closed;
    return rc;
}
}
