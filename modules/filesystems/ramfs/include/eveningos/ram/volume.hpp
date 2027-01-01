#pragma once
#include <eveningos/vfs/vfs.hpp>
#include <algorithm>
#include <cstring>

namespace evening::vfs {
template<std::size_t Nodes = 12, std::size_t Bytes = 256, bool VirtualRoots = false>
class RamVolume final : public Volume {
    struct Node {
        std::array<char, Vfs::max_path> key{};
        std::array<char, Bytes> bytes{};
        std::size_t size = 0;
        bool directory = false;
        View name() const { return key.data(); }
    };
    std::array<Node, Nodes> nodes{};
    Node* find(View key) {
        for (auto& node : nodes) if (node.name() == key) return &node;
        return nullptr;
    }
    static View parent(View key) {
        auto slash = key.rfind('/');
        return slash == View::npos ? View{} : key.substr(0, slash);
    }
    static bool in_tree(View name, View root) {
        return name == root || (name.size() > root.size() && name[root.size()] == '/' &&
                                name.substr(0, root.size()) == root);
    }
    Error check_parent(View path) {
        const auto dir = parent(path);
        if (dir.empty() || (VirtualRoots && parent(dir).empty())) return Error::ok;
        auto* entry = find(dir);
        if (!entry) return Error::missing;
        return entry->directory ? Error::ok : Error::not_dir;
    }
    Error rename(View from, View to, std::size_t limit) override {
        if (from.empty() || to.empty()) return Error::read_only;
        if (!find(from)) return Error::missing;
        if (find(to)) return Error::exists;
        if (in_tree(to, from)) return Error::invalid;
        const auto error = check_parent(to);
        if (error != Error::ok) return error;

        // No entry can already exist below an absent destination. Check every
        // suffix before rewriting any path, including on a completely full volume.
        for (const auto& node : nodes) {
            const auto key = node.name();
            if (!in_tree(key, from)) continue;
            const auto size = to.size() + (key.size() - from.size());
            if (size > limit || size >= node.key.size()) return Error::too_long;
        }
        for (auto& node : nodes) {
            const auto key = node.name();
            if (!in_tree(key, from)) continue;
            auto* chars = node.key.data();
            std::memmove(chars + to.size(), chars + from.size(), key.size() - from.size() + 1);
            std::copy(to.begin(), to.end(), chars);
        }
        return Error::ok;
    }
    Error begin(Stream& s, View path) override {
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
    Transfer pull(Stream& s, char* dst, std::size_t n) override {
        auto& node = *static_cast<Node*>(s.native);
        std::memcpy(dst, node.bytes.data() + s.pos, n);
        return {Error::ok, n};
    }
    Transfer push(Stream& s, View data) override {
        auto& node = *static_cast<Node*>(s.native);
        if (data.size() > Bytes - s.pos) return {Error::too_large, 0};
        std::memmove(node.bytes.data() + s.pos, data.data(), data.size());
        node.size = std::max(node.size, s.pos + data.size());
        return {Error::ok, data.size()};
    }
    Error create_from(View path, CopySource source) override {
        if (path.empty() || path.size() >= Vfs::max_path) return Error::invalid;
        if (find(path)) return Error::exists;
        const auto rc = check_parent(path);
        if (rc != Error::ok) return rc;
        auto* node = find({});
        if (!node) return Error::full;
        // Leave the key empty until the source has closed successfully.
        struct Pending { Node& node; std::size_t size; Error error; } pending{*node, 0, Error::ok};
        auto append = [](void* ctx, View part) {
            auto& dest = *static_cast<Pending*>(ctx);
            if (part.size() > Bytes - dest.size) dest.error = Error::too_large;
            if (dest.error != Error::ok) return;
            std::copy(part.begin(), part.end(), dest.node.bytes.begin() + dest.size);
            dest.size += part.size();
        };
        const auto result = source.read({append, &pending});
        if (result != Error::ok) return result;
        if (pending.error != Error::ok) return pending.error;
        node->size = pending.size;
        node->directory = false;
        std::copy(path.begin(), path.end(), node->key.begin());
        node->key[path.size()] = 0;
        return Error::ok;
    }
    Error replace(View path, View data) override { return access(Op::write, path, data, {}); }
    Error access(Op op, View path, View data, Output out) override {
        if (path.size() >= Vfs::max_path) return Error::too_long;
        Node* node = path.empty() ? nullptr : find(path);
        if (op == Op::write || op == Op::mkdir || op == Op::touch) {
            if (path.empty()) return Error::read_only;
            if (node && op == Op::mkdir) return Error::exists;
            if (node && node->directory) return Error::is_dir;
            if (op == Op::write && data.size() > Bytes) return Error::too_large;
            if (!node) {
                const auto error = check_parent(path);
                if (error != Error::ok) return error;
                // An empty key marks a free slot. Node addresses stay stable
                // while streams hold native pointers into this fixed array.
                node = find({});
                if (!node) return Error::full;
                std::copy(path.begin(), path.end(), node->key.begin());
                node->key[path.size()] = 0;
                node->directory = op == Op::mkdir;
            }
            if (op == Op::write) {
                if (!data.empty()) std::copy(data.begin(), data.end(), node->bytes.begin());
                node->size = data.size();
            }
            return Error::ok;
        }
        // Projected top-level directories need no RAM file slots.
        if (!node && !path.empty() && !(VirtualRoots && parent(path).empty() &&
            (op == Op::directory || op == Op::list))) return Error::missing;
        if (op == Op::read) {
            if (!node || node->directory) return Error::is_dir;
            if (node->size) out({node->bytes.data(), node->size});
            return Error::ok;
        }
        if (op == Op::remove) {
            if (!node) return Error::read_only;
            for (const auto& child : nodes)
                if (parent(child.name()) == path) return Error::not_empty;
            node->key[0] = 0;
            node->size = 0;
            return Error::ok;
        }
        if (node && !node->directory) return Error::not_dir;
        if (op == Op::list) {
            for (const auto& child : nodes) {
                auto key = child.name();
                if (key.empty() || parent(key) != path) continue;
                if (!out.entry(key.substr(path.empty() ? 0 : path.size()+1), child.directory)) break;
            }
        }
        return Error::ok;
    }
};
}
