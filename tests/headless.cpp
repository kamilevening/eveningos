#include "common/entry.hpp"
#include <eveningos/runtime.hpp>
#include <eveningos/osal.hpp>
#ifdef EVENINGOS_FREERTOS
#include "FreeRTOS.h"
#include "task.h"
#endif
#ifdef EVENINGOS_RAMFS
#include <eveningos/ram/volume.hpp>
#include <optional>
#endif

namespace {
using namespace evening;
#ifdef EVENINGOS_RAMFS
struct Storage final : RuntimeHooks {
    vfs::RamVolume<1, 16> data;
    std::optional<vfs::Vfs> fs;
    bool ready = false;

    bool prepare() override {
        return fs.emplace().mount("data", data) == vfs::Error::ok && ready;
    }
    bool release() override {
        if (fs->has_open_files()) return false;
        fs.reset();
        return true;
    }
};
#endif

struct Worker final : Service {
    unsigned starts = 0, stops = 0;
    bool ready = false;
#ifdef EVENINGOS_RAMFS
    Storage storage;
    vfs::File log;
#endif
    bool start() override {
#ifdef EVENINGOS_RAMFS
        log = storage.fs->open("/data/log", vfs::Mode::append);
        if (!log) return false;
#endif
        ++starts;
        return true;
    }
    bool healthy() const override { return ready && starts == stops + 1; }
    void stop() override {
#ifdef EVENINGOS_RAMFS
        if (log.close() != vfs::Error::ok) return;
#endif
        ++stops;
    }
};

// Identical application code in main() and in an existing FreeRTOS task.
static int exercise() {
    Worker worker;
    Services<1> services;
    if (!services.add("worker", worker)) return 1;
#ifdef EVENINGOS_RAMFS
    Runtime runtime(services, &worker.storage);
    if (runtime.boot().error != RuntimeError::prepare || worker.storage.fs || worker.starts) return 2;
    worker.storage.ready = true;
#else
    Runtime runtime(services);
#endif
    const auto failed = runtime.boot();
    if (failed.error != RuntimeError::services || failed.service != "worker" ||
        worker.stops != 1 || runtime.state() != SystemState::fault) return 3;
    worker.ready = true;
    if (!runtime.boot() || !worker.healthy()) return 4;
    osal::sleep_ms(12);
    if (!osal::uptime_ms() || !runtime.request(SystemRequest::reboot)) return 5;
#ifdef EVENINGOS_RAMFS
    if (worker.log.write("a").count != 1) return 6;
#endif
    if (!runtime.process() || worker.starts != 3 || !worker.healthy()) return 7;
#ifdef EVENINGOS_RAMFS
    if (worker.log.size() != 1) return 8;
#endif
    if (!runtime.request(SystemRequest::shutdown) || !runtime.process()) return 9;
    return runtime.state() == SystemState::stopped && worker.stops == 3 ? 0 : 10;
}

}

#ifdef EVENINGOS_FREERTOS
static int result = 1;
static void task(void*) {
    result = exercise();
    vTaskEndScheduler();
    for (;;) {}
}

int main() {
    if (xTaskCreate(task, "headless", 8192, nullptr, 2, nullptr) != pdPASS) return 11;
    vTaskStartScheduler();
    return result;
}
#else
TEST_ENTRY(headless)() { return exercise(); }
#endif
