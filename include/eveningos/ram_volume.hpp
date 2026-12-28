#pragma once
#include "vfs.hpp"
#include <algorithm>

namespace evening::vfs {
template<std::size_t Nodes = 12, std::size_t Bytes = 256>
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
    Error access(Op op, View path, View data, Output out) override {
        if (path.size() >= Vfs::max_path) return Error::too_long;
        Node* node = path.empty() ? nullptr : find(path);
        if (op == Op::write || op == Op::mkdir) {
            if (path.empty()) return Error::read_only;
            if (node && op == Op::mkdir) return Error::exists;
            if (node && node->directory) return Error::is_dir;
            if (op == Op::write && data.size() > Bytes) return Error::too_large;
            if (!node) {
                if (!parent(path).empty()) {
                    auto* dir = find(parent(path));
                    if (!dir) return Error::missing;
                    if (!dir->directory) return Error::not_dir;
                }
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
        if (!node && !path.empty()) return Error::missing;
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
                out(key.substr(path.empty() ? 0 : path.size()+1));
                out(child.directory ? "/\n" : "\n");
            }
        }
        return Error::ok;
    }
};
}
