/*
 * my_console_io.h - VFS console bridging stdio <-> vterm + Metalio LCD,
 * with an optional parallel USB-Serial-JTAG console.
 */
#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    CONSOLE_OUT_LCD,
    CONSOLE_OUT_USB,
    CONSOLE_OUT_BOTH,
} console_output_mode_t;

esp_err_t my_console_init(void);

void                  my_console_set_output_mode(console_output_mode_t mode);
console_output_mode_t my_console_get_output_mode(void);
int                   my_console_usb_connected(void);
void                  my_console_usb_reconnect(void);

void                  my_display_refresh_palette(void);

#ifdef __cplusplus
}
#endif
