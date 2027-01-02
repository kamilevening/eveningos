#include <eveningos/services/registry.hpp>

namespace evening {
ServiceTable::ServiceTable(Entry* slots, std::size_t* sequence, std::size_t limit)
    : entries(slots), order(sequence), capacity(limit) {}

ServiceTable::Entry* ServiceTable::named(std::string_view name) {
    for (std::size_t i = 0; i < count; ++i)
        if (entries[i].name == name) return &entries[i];
    return nullptr;
}

void ServiceTable::halt(Entry& e) {
    if (e.running) e.service->stop();
    e.running = false;
}

ServiceTable::Entry* ServiceTable::find(Service* service) {
    for (std::size_t i = 0; i < count; ++i)
        if (entries[i].service == service) return &entries[i];
    return nullptr;
}

// Resolve the entire graph before invoking any callbacks.
StartResult ServiceTable::plan() {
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
StartResult ServiceTable::launch(Entry* target) {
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

    // Rollback must leave previously running services alone.
    for (std::size_t i = 0; i < count; ++i) {
        auto& e = entries[order[i]];
        e.fresh = false;
        if (!e.scheduled) continue;
        if (!e.running) {
            e.running = e.service->start();
            e.fresh = e.running;
        }
        if (!e.running || !e.service->healthy()) {
            detail = e.name;
            for (auto j = i+1; j > 0; --j)
                if (entries[order[j-1]].fresh) halt(entries[order[j-1]]);
            return StartResult::failed;
        }
    }
    return StartResult::ok;
}

bool ServiceTable::add(std::string_view name, Service& service,
                       std::array<Service*, 3> deps, bool enabled) {
    if (count == capacity || name.empty() || find(&service) || named(name)) return false;
    for (unsigned char c : name) if (c < 33 || c > 126) return false;
    for (std::size_t i = 0; i < count; ++i)
        if (entries[i].running) return false;
    planned = false;
    entries[count++] = {name, &service, deps, false, false, enabled};
    return true;
}

StartResult ServiceTable::start() { return launch(nullptr); }

StartResult ServiceTable::start(std::string_view name) {
    detail = {};
    auto* e = named(name);
    return e ? launch(e) : StartResult::unknown;
}

StartResult ServiceTable::set_enabled(std::string_view name, bool value) {
    detail = {};
    auto* e = named(name);
    if (!e) return StartResult::unknown;
    e->enabled = value;
    return StartResult::ok;
}

StartResult ServiceTable::stop(std::string_view name) {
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

StartResult ServiceTable::restart(std::string_view name) {
    const auto result = stop(name);
    return result == StartResult::ok ? start(name) : result;
}

void ServiceTable::stop() {
    detail = {};
    if (!planned) return;
    for (auto i = count; i > 0; --i) halt(entries[order[i-1]]);
}

bool ServiceTable::enumerate(std::string_view name, void* ctx, Report visit) const {
    bool found = false;
    for (std::size_t i = 0; i < count; ++i) {
        const auto& e = entries[planned ? order[i] : i];
        if (!name.empty() && name != e.name) continue;
        found = true;
        visit(ctx, e.name, !e.running ? "stopped" : e.service->healthy() ? "healthy" : "fault",
              e.enabled);
    }
    return found;
}
}
