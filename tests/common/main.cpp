#include "suite.hpp"
#ifdef EVENINGOS_FREERTOS
#include "FreeRTOS.h"
#include "task.h"
static int result = 1;
static void task(void*) {
    result = run_common_checks();
    vTaskEndScheduler();
    for (;;) {}
}
int main() {
    if (xTaskCreate(task, "checks", 16384, nullptr, 2, nullptr) != pdPASS) return 1;
    vTaskStartScheduler();
    return result;
}
#else
int main() { return run_common_checks(); }
#endif
