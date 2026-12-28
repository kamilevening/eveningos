#pragma once
#include <cstdint>

namespace evening::osal {
// Single owner, task context. Reset on startup, before any time queries.
void reset_epoch();
std::uint64_t uptime_ms();
// Scheduler delay, rounded up to whole ticks. Zero is a no-op.
void sleep_ms(std::uint32_t ms);
}
