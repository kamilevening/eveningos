#include <eveningos/ram/volume.hpp>
#include <algorithm>
#include <cstring>

namespace evening::vfs::detail {
namespace {
View parent(View key) {
    auto slash = key.rfind('/');
    return slash == View::npos ? View{} : key.substr(0, slash);
}
bool in_tree(View name, View root) {
    return name == root || (name.size() > root.size() && name[root.size()] == '/' &&
                            name.substr(0, root.size()) == root);
}
}

RamVolumeBase::RamVolumeBase(RamNode* slots, std::size_t n, char* data,
                             std::size_t limit, bool projected)
    : nodes(slots), count(n), bytes(data), capacity(limit), virtual_roots(projected) {}

char* RamVolumeBase::payload(RamNode& node) {
    return bytes + (static_cast<std::size_t>(&node - nodes) * capacity);
}

RamNode* RamVolumeBase::find(View key) {
    for (std::size_t i = 0; i < count; ++i)
        if (nodes[i].name() == key) return &nodes[i];
    return nullptr;
}

Error RamVolumeBase::check_parent(View path) {
    const auto dir = parent(path);
    if (dir.empty() || (virtual_roots && parent(dir).empty())) return Error::ok;
    auto* entry = find(dir);
    if (!entry) return Error::missing;
    return entry->directory ? Error::ok : Error::not_dir;
}

Error RamVolumeBase::rename(View from, View to, std::size_t limit) {
    if (from.empty() || to.empty()) return Error::read_only;
    if (!find(from)) return Error::missing;
    if (find(to)) return Error::exists;
    if (in_tree(to, from)) return Error::invalid;
    const auto error = check_parent(to);
    if (error != Error::ok) return error;

    // No entry can already exist below an absent destination. Check every
    // suffix before rewriting any path, including on a completely full volume.
    for (std::size_t i = 0; i < count; ++i) {
        const auto& node = nodes[i];
        const auto key = node.name();
        if (!in_tree(key, from)) continue;
        const auto size = to.size() + (key.size() - from.size());
        if (size > limit || size >= node.key.size()) return Error::too_long;
    }
    for (std::size_t i = 0; i < count; ++i) {
        auto& node = nodes[i];
        const auto key = node.name();
        if (!in_tree(key, from)) continue;
        auto* chars = node.key.data();
        std::memmove(chars + to.size(), chars + from.size(), key.size() - from.size() + 1);
        std::copy(to.begin(), to.end(), chars);
    }
    return Error::ok;
}

Error RamVolumeBase::begin(Stream& s, View path) {
    if (s.mode == Mode::append || s.mode == Mode::truncate) {
        auto rc = access(s.mode == Mode::append ? Op::touch : Op::write, path, {}, {});
        if (rc != Error::ok) return rc;
    }
    auto* node = find(path);
    if (!node) return Error::missing;
    if (node->directory) return Error::is_dir;
    s.native = node;
    s.length = node->size;
    return Error::ok;
}

Transfer RamVolumeBase::pull(Stream& s, char* dst, std::size_t n) {
    auto& node = *static_cast<RamNode*>(s.native);
    std::memcpy(dst, payload(node) + s.pos, n);
    return {Error::ok, n};
}

Transfer RamVolumeBase::push(Stream& s, View data) {
    auto& node = *static_cast<RamNode*>(s.native);
    if (data.size() > capacity - s.pos) return {Error::too_large, 0};
    std::memmove(payload(node) + s.pos, data.data(), data.size());
    node.size = std::max(node.size, s.pos + data.size());
    return {Error::ok, data.size()};
}

Error RamVolumeBase::create_from(View path, CopySource source) {
    if (path.empty() || path.size() >= Vfs::max_path) return Error::invalid;
    if (find(path)) return Error::exists;
    const auto rc = check_parent(path);
    if (rc != Error::ok) return rc;
    auto* node = find({});
    if (!node) return Error::full;
    // Leave the key empty until the source has closed successfully.
    struct Pending { char* data; std::size_t remaining; Error error; };
    Pending pending{payload(*node), capacity, Error::ok};
    auto append = [](void* ctx, View part) {
        auto& dest = *static_cast<Pending*>(ctx);
        if (part.size() > dest.remaining) dest.error = Error::too_large;
        if (dest.error != Error::ok) return;
        dest.data = std::copy(part.begin(), part.end(), dest.data);
        dest.remaining -= part.size();
    };
    const auto result = source.read({append, &pending});
    if (result != Error::ok) return result;
    if (pending.error != Error::ok) return pending.error;
    node->size = capacity - pending.remaining;
    node->directory = false;
    std::copy(path.begin(), path.end(), node->key.begin());
    node->key[path.size()] = 0;
    return Error::ok;
}

Error RamVolumeBase::replace(View path, View data) { return access(Op::write, path, data, {}); }

Error RamVolumeBase::access(Op op, View path, View data, Output out) {
    if (path.size() >= Vfs::max_path) return Error::too_long;
    RamNode* node = path.empty() ? nullptr : find(path);
    if (op == Op::write || op == Op::mkdir || op == Op::touch) {
        if (path.empty()) return Error::read_only;
        if (node && op == Op::mkdir) return Error::exists;
        if (node && node->directory) return Error::is_dir;
        if (op == Op::write && data.size() > capacity) return Error::too_large;
        if (!node) {
            const auto error = check_parent(path);
            if (error != Error::ok) return error;
            // An empty key marks a free slot. RamNode addresses stay stable
            // while streams hold native pointers into this fixed array.
            node = find({});
            if (!node) return Error::full;
            std::copy(path.begin(), path.end(), node->key.begin());
            node->key[path.size()] = 0;
            node->directory = op == Op::mkdir;
        }
        if (op == Op::write) {
            if (!data.empty()) std::copy(data.begin(), data.end(), payload(*node));
            node->size = data.size();
        }
        return Error::ok;
    }
    // Projected top-level directories need no RAM file slots.
    if (!node && !path.empty() && !(virtual_roots && parent(path).empty() &&
        (op == Op::directory || op == Op::list))) return Error::missing;
    if (op == Op::read) {
        if (!node || node->directory) return Error::is_dir;
        if (node->size) out({payload(*node), node->size});
        return Error::ok;
    }
    if (op == Op::remove) {
        if (!node) return Error::read_only;
        for (std::size_t i = 0; i < count; ++i)
            if (parent(nodes[i].name()) == path) return Error::not_empty;
        node->key[0] = 0;
        node->size = 0;
        return Error::ok;
    }
    if (node && !node->directory) return Error::not_dir;
    if (op == Op::list) {
        for (std::size_t i = 0; i < count; ++i) {
            const auto& child = nodes[i];
            auto key = child.name();
            if (key.empty() || parent(key) != path) continue;
            if (!out.entry(key.substr(path.empty() ? 0 : path.size()+1), child.directory)) break;
        }
    }
    return Error::ok;
}
}
