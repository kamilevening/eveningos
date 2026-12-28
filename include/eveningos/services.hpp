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

enum class StartResult { ok, missing, cycle, failed };

template<std::size_t Capacity>
class Services {
    struct Entry {
        std::string_view name;
        Service* service;
        std::array<Service*, 3> requires_list;
        bool scheduled;
    };
    std::array<Entry, Capacity> entries{};
    std::array<std::size_t, Capacity> order{};
    std::size_t count = 0;
    std::size_t active = 0;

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
public:
    Services() = default;
    Services(const Services&) = delete;
    Services& operator=(const Services&) = delete;

    bool add(std::string_view name, Service& service, std::array<Service*,3> deps = {}) {
        if (active || count == Capacity || name.empty() || find(&service)) return false;
        for (std::size_t i = 0; i < count; ++i)
            if (entries[i].name == name) return false;
        entries[count++] = {name, &service, deps, false};
        return true;
    }

    StartResult start() {
        if (active) return StartResult::ok;
        auto result = plan();
        if (result != StartResult::ok) return result;
        while (active < count) {
            auto* service = entries[order[active]].service;
            if (!service->start()) {
                stop(); // A failed start must clean up its own partial work.
                return StartResult::failed;
            }
            ++active;
            if (!service->healthy()) {
                stop();
                return StartResult::failed;
            }
        }
        return StartResult::ok;
    }

    void stop() {
        while (active) entries[order[--active]].service->stop();
    }

    template<class Visitor>
    void inspect(Visitor visit) const {
        for (std::size_t i = 0; i < count; ++i) {
            const auto& e = entries[active ? order[i] : i];
            visit(e.name, !active ? "stopped" : e.service->healthy() ? "healthy" : "fault");
        }
    }
};
}
