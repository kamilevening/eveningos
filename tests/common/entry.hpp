#pragma once

// CTest launches one process per test. Firmware links the same checks into
// one image and invokes their named entry points sequentially.
#ifdef EVENINGOS_COMMON
#define TEST_ENTRY(name) int check_##name
using TestArg = const char*;
#else
#define TEST_ENTRY(name) int main
using TestArg = char*;
#endif
