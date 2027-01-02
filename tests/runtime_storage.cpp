#include <linux/platform.hpp>

using namespace evening;
using namespace evening::vfs;

struct Logger final : Service {
    LinuxPlatform& platform;
    File log;
    bool closed = true;
    explicit Logger(LinuxPlatform& platform) : platform(platform) {}
    bool start() override {
        if (!platform.storage.fs || platform.storage.fs->cwd() != "/" || !closed) return false;
        log = platform.storage.fs->open("/data/log", Mode::append);
        return bool(log);
    }
    bool healthy() const override { return bool(log); }
    void stop() override { closed = log.close() == Error::ok; }
};

int main() {
    LinuxPlatform platform;
    Logger logger(platform);
    Services<1> services;
    Runtime runtime(services, &platform);
    if (!services.add("log", logger) || !runtime.boot()) return 1;
    if (logger.log.write("a").count != 1 || platform.storage.fs->cd("/data") != Error::ok) return 2;
    if (!runtime.request(SystemRequest::reboot) || !runtime.process() ||
        logger.log.size() != 1 || logger.log.write("b").count != 1) return 3;
    if (!runtime.shutdown() || platform.storage.fs || logger.log || !logger.closed) return 4;

    // A handle outside the registry must survive a rejected reboot. Closing
    // the handle and retrying shutdown releases the mount without data loss.
    if (services.set_enabled("log", false) != StartResult::ok || !runtime.boot()) return 5;
    auto held = platform.storage.fs->open("/data/log");
    if (!held || !runtime.request(SystemRequest::reboot) ||
        runtime.process().error != RuntimeError::cleanup || !platform.storage.fs ||
        runtime.state() != SystemState::fault || runtime.boot()) return 6;
    char bytes[2]{};
    if (held.read(bytes, 2).count != 2 || View(bytes, 2) != "ab") return 7;
    if (held.close() != Error::ok || !runtime.shutdown() || platform.storage.fs) return 8;
    return runtime.boot() && runtime.shutdown() ? 0 : 9;
}
