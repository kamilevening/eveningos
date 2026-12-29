#pragma once
#include <array>
#include <cstddef>
#include <string_view>

namespace evening {
// Call from one owner task. Services and names must outlive the registry.
struct Service {
    virtual bool start() = 0;
    virtual bool healthy() const = 0;
    virtual void stop() = 0;
protected:
    ~Service() = default;
};

enum class StartResult { ok, missing, cycle, failed, unknown, in_use };

// The runtime only needs whole-registry operations, independent of capacity.
struct ServiceRegistry {
    virtual StartResult start() = 0;
    virtual void stop() = 0;
    virtual std::string_view error_service() const = 0;
protected:
    ~ServiceRegistry() = default;
};

template<std::size_t Capacity>
class Services final : public ServiceRegistry {
    struct Entry {
        std::string_view name;
        Service* service;
        std::array<Service*, 3> requires_list;
        bool scheduled = false;
        bool running = false;
        bool enabled = true;
    };
    std::array<Entry, Capacity> entries{};
    std::array<std::size_t, Capacity> order{};
    std::size_t count = 0;
    bool planned = false;
    std::string_view detail{};

    Entry* named(std::string_view name) {
        for (std::size_t i = 0; i < count; ++i)
            if (entries[i].name == name) return &entries[i];
        return nullptr;
    }

    void halt(Entry& e) {
        if (e.running) e.service->stop();
        e.running = false;
    }

    Entry* find(Service* service) {
        for (std::size_t i = 0; i < count; ++i)
            if (entries[i].service == service) return &entries[i];
        return nullptr;
    }

    // Resolve the entire graph before invoking any callbacks.
    StartResult plan() {
        for (std::size_t i = 0; i < count; ++i) {
            entries[i].scheduled = false;
            for (auto* dep : entries[i].requires_list)
                if (dep && !find(dep)) return StartResult::missing;
        }
        std::size_t placed = 0;
        while (placed < count) {
            const auto before = placed;
            for (std::size_t i = 0; i < count; ++i) {
                auto& e = entries[i];
                if (e.scheduled) continue;
                bool ready = true;
                for (auto* dep : e.requires_list)
                    if (dep && !find(dep)->scheduled) ready = false;
                if (ready) {
                    order[placed++] = i;
                    e.scheduled = true;
                }
            }
            if (before == placed) return StartResult::cycle;
        }
        return StartResult::ok;
    }
    // Propagate requests backwards over the validated topological order.
    StartResult launch(Entry* target) {
        detail = {};
        if (!planned) {
            auto result = plan();
            if (result != StartResult::ok) return result;
            planned = true;
        }
        for (std::size_t i = 0; i < count; ++i) {
            auto& e = entries[i];
            e.scheduled = target ? &e == target : e.enabled;
        }
        for (auto i = count; i > 0; --i) {
            auto& e = entries[order[i-1]];
            if (e.scheduled)
                for (auto* dep : e.requires_list)
                    if (dep) find(dep)->scheduled = true;
        }

        // Index fresh by launch order, not registration order. Walking it in
        // reverse stops dependants before their prerequisites and preserves
        // services that were already running when launch began.
        std::array<bool, Capacity> fresh{};
        for (std::size_t i = 0; i < count; ++i) {
            auto& e = entries[order[i]];
            if (!e.scheduled) continue;
            if (!e.running) {
                e.running = e.service->start();
                fresh[i] = e.running;
            }
            if (!e.running || !e.service->healthy()) {
                detail = e.name;
                for (auto j = i+1; j > 0; --j)
                    if (fresh[j-1]) halt(entries[order[j-1]]);
                return StartResult::failed;
            }
        }
        return StartResult::ok;
    }

public:
    Services() = default;
    Services(const Services&) = delete;
    Services& operator=(const Services&) = delete;

    bool add(std::string_view name, Service& service, std::array<Service*,3> deps = {},
             bool enabled = true) {
        if (count == Capacity || name.empty() || find(&service) || named(name)) return false;
        for (unsigned char c : name) if (c < 33 || c > 126) return false;
        for (std::size_t i = 0; i < count; ++i)
            if (entries[i].running) return false;
        planned = false;
        entries[count++] = {name, &service, deps, false, false, enabled};
        return true;
    }

    std::string_view error_service() const override { return detail; }

    StartResult start() override { return launch(nullptr); }

    StartResult start(std::string_view name) {
        detail = {};
        auto* e = named(name);
        return e ? launch(e) : StartResult::unknown;
    }

    StartResult set_enabled(std::string_view name, bool value) {
        detail = {};
        auto* e = named(name);
        if (!e) return StartResult::unknown;
        e->enabled = value;
        return StartResult::ok;
    }

    StartResult stop(std::string_view name) {
        detail = {};
        auto* e = named(name);
        if (!e) return StartResult::unknown;
        for (std::size_t i = 0; i < count; ++i) {
            if (!entries[i].running) continue;
            for (auto* dep : entries[i].requires_list)
                if (dep == e->service) {
                    detail = entries[i].name;
                    return StartResult::in_use;
                }
        }
        halt(*e);
        return StartResult::ok;
    }

    StartResult restart(std::string_view name) {
        const auto result = stop(name);
        return result == StartResult::ok ? start(name) : result;
    }

    void stop() override {
        detail = {};
        if (!planned) return;
        for (auto i = count; i > 0; --i) halt(entries[order[i-1]]);
    }

    template<class Visitor>
    bool status(Visitor visit, std::string_view name = {}) const {
        bool found = false;
        for (std::size_t i = 0; i < count; ++i) {
            const auto& e = entries[planned ? order[i] : i];
            if (!name.empty() && name != e.name) continue;
            found = true;
            visit(e.name, !e.running ? "stopped" : e.service->healthy() ? "healthy" : "fault",
                  e.enabled);
        }
        return found;
    }

    template<class Visitor>
    void inspect(Visitor visit) const {
        status([&](auto name, auto state, bool) { visit(name, state); });
    }
};
}
