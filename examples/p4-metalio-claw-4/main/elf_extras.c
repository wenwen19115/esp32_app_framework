/*
 * elf_extras.c - Project-level symbols exported to loadable ELF apps.
 *
 * breezybox already force-exports libc/zlib/vterm glue (breezy_exports.c).
 * This file anchors P4-demo symbols that reference apps need but the firmware
 * would not otherwise retain under --gc-sections:
 *
 *   - vTaskDelayUntil   FreeRTOS macro-only in headers; apps need a real symbol.
 *   - my_display_refresh_palette  anchored from my_console_io.c for ELF apps.
 *   - __floatundidf     libgcc helper (termbench).
 *
 * After changing exports, rebuild and regenerate the ELF customer symbol table
 * (see Readme "ELF apps on P4").
 */

#include <stdint.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "my_console_io.h"

#ifdef vTaskDelayUntil
#undef vTaskDelayUntil
#endif

void vTaskDelayUntil(TickType_t *pxPreviousWakeTime, TickType_t xTimeIncrement)
{
    TickType_t now  = xTaskGetTickCount();
    TickType_t wake = *pxPreviousWakeTime + xTimeIncrement;
    TickType_t delay = wake - now;
    if ((int32_t)delay > 0) {
        vTaskDelay(delay);
    }
    *pxPreviousWakeTime = wake;
}

extern double __floatundidf(unsigned long long);

static volatile const void *s_export_sink;

void breezy_p4_export_symbols(void)
{
    s_export_sink = (const void *)vTaskDelayUntil;
    s_export_sink = (const void *)xTaskGetTickCount;
    s_export_sink = (const void *)my_display_refresh_palette;
    s_export_sink = (const void *)__floatundidf;
}
