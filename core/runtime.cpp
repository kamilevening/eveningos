#include <eveningos/runtime.hpp>
#include <eveningos/osal.hpp>

namespace evening {
RuntimeResult Runtime::boot() {
    if (needs_release || !control.begin_boot()) return {RuntimeError::invalid_state};
    osal::reset_epoch();
    RuntimeResult result;
    needs_release = hooks != nullptr;
    if (hooks && !hooks->prepare()) {
        result.error = RuntimeError::prepare;
    } else if (services) {
        const auto cause = services->start();
        // The registry already rolled back the services it started.
        if (cause != StartResult::ok)
            result = {RuntimeError::services, cause, services->error_service()};
    }
    if (result && hooks) hooks->started();
    control.finish_boot(bool(result));
    if (!result) return release(result, false);
    return result;
}

RuntimeResult Runtime::release(RuntimeResult result, bool reboot) {
    if (needs_release) {
        if (hooks->release()) needs_release = false;
        else result.error = RuntimeError::cleanup;
    }
    if (result && reboot && hooks) hooks->reboot();
    control.finish_stop(bool(result));
    return result;
}

RuntimeResult Runtime::stop(bool reboot) {
    const bool running = state() == SystemState::running;
    if (!control.begin_stop()) return {RuntimeError::invalid_state};
    // Retrying cleanup after a fault must not stop services a second time.
    if (running && services) services->stop();
    return release({}, reboot);
}

RuntimeResult Runtime::shutdown() {
    if (state() == SystemState::stopped) return {};
    return stop(false);
}

RuntimeResult Runtime::process() {
    if (state() != SystemState::running) return {RuntimeError::invalid_state};
    if (control.pending == SystemRequest::none) return {};
    const bool reboot = control.pending == SystemRequest::reboot;
    const auto result = stop(reboot);
    if (!result || !reboot) return result;
    return boot();
}
}
