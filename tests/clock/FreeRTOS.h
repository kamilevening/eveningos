#pragma once
#include <cstdint>
#include <limits>

// Only the clock test targets see these headers. The scheduler probe uses
// the actual kernel, with its independent configuration.
using TickType_t = TEST_TICK_TYPE;
constexpr std::uint32_t configTICK_RATE_HZ = TEST_TICK_HZ;
constexpr auto portMAX_DELAY = std::numeric_limits<TickType_t>::max();
