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

namespace detail {
struct ServiceEntry {
    std::string_view name;
    Service* service;
    std::array<Service*, 3> requires_list;
    bool scheduled = false;
    bool running = false;
    bool enabled = true;
    bool fresh = false;
};

template<std::size_t Capacity>
struct ServiceStorage {
    std::array<ServiceEntry, Capacity> slots{};
    std::array<std::size_t, Capacity> sequence{};
};
}

class ServiceTable : public ServiceRegistry {
protected:
    ServiceTable(detail::ServiceEntry*, std::size_t*, std::size_t);
    ~ServiceTable() = default;
public:
    ServiceTable(const ServiceTable&) = delete;
    ServiceTable& operator=(const ServiceTable&) = delete;
    bool add(std::string_view, Service&, std::array<Service*, 3> deps = {}, bool enabled = true);
    std::string_view error_service() const override { return detail; }
    StartResult start() override;
    StartResult start(std::string_view);
    StartResult set_enabled(std::string_view, bool);
    StartResult stop(std::string_view);
    StartResult restart(std::string_view);
    void stop() override;

    template<class Visitor>
    bool status(Visitor visit, std::string_view name = {}) const {
        return enumerate(name, &visit, [](void* ctx, std::string_view id, const char* state, bool enabled) {
            (*static_cast<Visitor*>(ctx))(id, state, enabled);
        });
    }

    template<class Visitor>
    void inspect(Visitor visit) const {
        status([&](auto name, auto state, bool) { visit(name, state); });
    }

private:
    using Entry = detail::ServiceEntry;
    using Report = void (*)(void*, std::string_view, const char*, bool);
    bool enumerate(std::string_view, void*, Report) const;
    Entry* named(std::string_view);
    Entry* find(Service*);
    static void halt(Entry&);
    StartResult plan();
    StartResult launch(Entry*);

    Entry* entries;
    std::size_t* order;
    std::size_t capacity;
    std::size_t count = 0;
    bool planned = false;
    std::string_view detail{};
};

template<std::size_t Capacity>
class Services final : private detail::ServiceStorage<Capacity>, public ServiceTable {
    using Storage = detail::ServiceStorage<Capacity>;
public:
    Services() : ServiceTable(Storage::slots.data(), Storage::sequence.data(), Capacity) {}
};
}
