/*
 * metalio_lcd.h - Text-mode display backend for Metalio Claw4 (ESP32-P4).
 *
 * Renders a vterm character-cell grid on the 720x720 NV3051F MIPI-DSI panel.
 * Cell layout matches vterm: { char ch; uint8_t attr; } with attr = (bg<<4)|fg.
 */
#pragma once

#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define METALIO_FONT_W 8
#define METALIO_FONT_H 16

typedef struct {
    char    ch;
    uint8_t attr;
} __attribute__((packed)) lcd_cell_t;

#define LCD_ATTR_FG(attr) ((attr) & 0x0F)
#define LCD_ATTR_BG(attr) (((attr) >> 4) & 0x0F)

/* Initialize MIPI panel, backlight, and the background render task. */
esp_err_t metalio_lcd_init(void);

void metalio_lcd_set_buffer(const lcd_cell_t *cells, int cols, int rows);
void metalio_lcd_set_cursor(int col, int row);
void metalio_lcd_set_palette(const uint16_t *palette16);
void metalio_lcd_mark_dirty(void);
void metalio_lcd_set_backlight(uint8_t percent);

#ifdef __cplusplus
}
#endif
