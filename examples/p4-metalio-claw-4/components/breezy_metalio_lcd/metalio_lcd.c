/*
 * metalio_lcd.c - NV3051F MIPI-DSI text renderer for Metalio Claw4.
 *
 * Panel init ported from MetalioClaw4 main/boards/metalio-claw-4/metalio-claw-4.cc
 * (InitializeNV3051FLCD). Uses RGB565 framebuffers for simpler vterm rendering.
 */

#include "metalio_lcd.h"
#include "metalio_board_config.h"
#include "esp_lcd_nv3051f.h"

#include <string.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_lcd_panel_ops.h"
#include "esp_ldo_regulator.h"
#include "esp_cache.h"
#include "driver/ledc.h"

static const char *TAG = "metalio_lcd";

#define BLINK_MS    500
#define REFRESH_MS  33

extern const uint8_t terminus16_glyph_bitmap[];

static uint8_t s_font[256][METALIO_FONT_H];

static esp_lcd_panel_handle_t s_panel = NULL;
static void *s_dpi_fb = NULL;
static int s_w = METALIO_DISPLAY_WIDTH;
static int s_h = METALIO_DISPLAY_HEIGHT;
static int s_bpp = 2;

static const lcd_cell_t *s_cells = NULL;
static int s_cols = 0, s_rows = 0;
static volatile int s_cur_col = -1, s_cur_row = -1;
static volatile bool s_dirty = true;
static bool s_last_blink = false;

static const uint16_t s_cga565[16] = {
    0x0000, 0x0015, 0x0540, 0x0555, 0xA800, 0xA815, 0xA520, 0xAD55,
    0x52AA, 0x52BF, 0x57EA, 0x57FF, 0xFAAA, 0xFABF, 0xFFE0, 0xFFFF,
};
static uint16_t s_pal565[16];

static esp_err_t enable_dsi_phy_power(void)
{
#if METALIO_MIPI_DSI_PHY_PWR_LDO_CHAN > 0
    static esp_ldo_channel_handle_t phy_pwr = NULL;
    esp_ldo_channel_config_t ldo_cfg = {
        .chan_id = METALIO_MIPI_DSI_PHY_PWR_LDO_CHAN,
        .voltage_mv = METALIO_MIPI_DSI_PHY_PWR_LDO_VOLTAGE_MV,
    };
    ESP_RETURN_ON_ERROR(esp_ldo_acquire_channel(&ldo_cfg, &phy_pwr), TAG, "DSI PHY LDO");
    ESP_LOGI(TAG, "MIPI DSI PHY powered on (LDO %d, %dmV)",
             METALIO_MIPI_DSI_PHY_PWR_LDO_CHAN, METALIO_MIPI_DSI_PHY_PWR_LDO_VOLTAGE_MV);
#endif
    return ESP_OK;
}

static esp_err_t init_backlight(void)
{
    const ledc_timer_config_t timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LEDC_TIMER_10_BIT,
        .timer_num = LEDC_TIMER_0,
        .freq_hz = 25000,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_RETURN_ON_ERROR(ledc_timer_config(&timer), TAG, "backlight timer");

    const ledc_channel_config_t channel = {
        .gpio_num = METALIO_LCD_BKLIGHT_GPIO,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_0,
        .intr_type = LEDC_INTR_DISABLE,
        .timer_sel = LEDC_TIMER_0,
        .duty = 0,
        .flags = { .output_invert = METALIO_LCD_BKLIGHT_INVERT },
    };
    ESP_RETURN_ON_ERROR(ledc_channel_config(&channel), TAG, "backlight channel");
    return ESP_OK;
}

void metalio_lcd_set_backlight(uint8_t percent)
{
    if (percent > 100) percent = 100;
    uint32_t duty = (1023U * percent) / 100U;
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

static esp_err_t init_panel(void)
{
    ESP_RETURN_ON_ERROR(enable_dsi_phy_power(), TAG, "DSI PHY");

    esp_lcd_dsi_bus_handle_t dsi_bus = NULL;
    esp_lcd_dsi_bus_config_t bus_cfg = {
        .bus_id = 0,
        .num_data_lanes = METALIO_MIPI_DSI_LANE_NUM,
        .phy_clk_src = MIPI_DSI_PHY_CLK_SRC_DEFAULT,
        .lane_bit_rate_mbps = METALIO_MIPI_DSI_LANE_MBPS,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_dsi_bus(&bus_cfg, &dsi_bus), TAG, "DSI bus");

    esp_lcd_panel_io_handle_t panel_io = NULL;
    esp_lcd_dbi_io_config_t dbi_cfg = NV3051F_PANEL_IO_DBI_CONFIG();
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_dbi(dsi_bus, &dbi_cfg, &panel_io), TAG, "DBI IO");

    esp_lcd_dpi_panel_config_t dpi_cfg = {
        .dpi_clk_src = MIPI_DSI_DPI_CLK_SRC_DEFAULT,
        .dpi_clock_freq_mhz = METALIO_MIPI_DSI_DPI_CLK_MHZ,
        .virtual_channel = 0,
        .pixel_format = LCD_COLOR_PIXEL_FORMAT_RGB565,
        .num_fbs = 2,
        .video_timing = {
            .h_size = METALIO_DISPLAY_WIDTH,
            .v_size = METALIO_DISPLAY_HEIGHT,
            .hsync_back_porch = 44,
            .hsync_pulse_width = 2,
            .hsync_front_porch = 46,
            .vsync_back_porch = 14,
            .vsync_pulse_width = 2,
            .vsync_front_porch = 16,
        },
        .in_color_format = LCD_COLOR_FMT_RGB565,
        .out_color_format = LCD_COLOR_FMT_RGB565,
    };
    dpi_cfg.flags.use_dma2d = true;

    nv3051f_vendor_config_t vendor_cfg = {
        .mipi_config = {
            .dsi_bus = dsi_bus,
            .dpi_config = &dpi_cfg,
        },
    };

    const esp_lcd_panel_dev_config_t dev_cfg = {
        .reset_gpio_num = METALIO_LCD_RST_GPIO,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
        .vendor_config = &vendor_cfg,
    };

    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_nv3051f(panel_io, &dev_cfg, &s_panel), TAG, "NV3051F");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_reset(s_panel), TAG, "panel reset");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_init(s_panel), TAG, "panel init");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_disp_on_off(s_panel, true), TAG, "disp on");

    if (esp_lcd_dpi_panel_get_frame_buffer(s_panel, 1, &s_dpi_fb) != ESP_OK || !s_dpi_fb) {
        ESP_LOGE(TAG, "Failed to get DPI framebuffer");
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "NV3051F %dx%d RGB565 ready", s_w, s_h);
    return ESP_OK;
}

void metalio_lcd_set_palette(const uint16_t *palette16)
{
    memcpy(s_pal565, palette16 ? palette16 : s_cga565, sizeof(s_pal565));
    s_dirty = true;
}

void metalio_lcd_set_buffer(const lcd_cell_t *cells, int cols, int rows)
{
    s_cells = cells;
    s_cols = cols;
    s_rows = rows;
    s_dirty = true;
}

void metalio_lcd_set_cursor(int col, int row)
{
    s_cur_col = col;
    s_cur_row = row;
    s_dirty = true;
}

void metalio_lcd_mark_dirty(void) { s_dirty = true; }

static void render_frame(bool blink_on)
{
    if (!s_cells || !s_dpi_fb) return;

    uint16_t *dst = (uint16_t *)s_dpi_fb;
    const int cols = s_cols, rows = s_rows;

    for (int ty = 0; ty < rows; ty++) {
        int y0 = ty * METALIO_FONT_H;
        if (y0 >= s_h) break;

        for (int gy = 0; gy < METALIO_FONT_H; gy++) {
            int y = y0 + gy;
            if (y >= s_h) break;
            uint16_t *drow = &dst[(size_t)y * s_w];

            for (int tx = 0; tx < cols; tx++) {
                int x0 = tx * METALIO_FONT_W;
                if (x0 >= s_w) break;

                lcd_cell_t cell = s_cells[ty * cols + tx];
                uint8_t ch = (uint8_t)cell.ch;
                uint8_t fg = LCD_ATTR_FG(cell.attr);
                uint8_t bg = LCD_ATTR_BG(cell.attr);
                uint8_t glyph = s_font[ch][gy];

                bool cursor_line = (s_cur_col == tx && s_cur_row == ty &&
                                    gy >= METALIO_FONT_H - 2 && blink_on);

                for (int bit = 0; bit < METALIO_FONT_W; bit++) {
                    int x = x0 + bit;
                    if (x >= s_w) break;
                    bool on = cursor_line || (glyph & (0x80 >> bit));
                    drow[x] = s_pal565[on ? fg : bg];
                }
            }
        }
    }

    size_t fb_size = (size_t)s_w * s_h * s_bpp;
    esp_cache_msync(s_dpi_fb, fb_size, ESP_CACHE_MSYNC_FLAG_DIR_C2M);
    esp_lcd_panel_draw_bitmap(s_panel, 0, 0, s_w, s_h, s_dpi_fb);
}

static void render_task(void *arg)
{
    (void)arg;
    for (;;) {
        uint32_t now = xTaskGetTickCount();
        bool blink = ((now / pdMS_TO_TICKS(BLINK_MS)) & 1) != 0;

        if (s_dirty || blink != s_last_blink) {
            s_dirty = false;
            s_last_blink = blink;
            render_frame(blink);
        }
        vTaskDelay(pdMS_TO_TICKS(REFRESH_MS));
    }
}

esp_err_t metalio_lcd_init(void)
{
    ESP_RETURN_ON_ERROR(init_backlight(), TAG, "backlight");
    ESP_RETURN_ON_ERROR(init_panel(), TAG, "panel");

    memset(s_font, 0, sizeof(s_font));
    for (int i = 0x20; i < 0x100; i++) {
        memcpy(s_font[i], &terminus16_glyph_bitmap[(i - 0x20) * METALIO_FONT_H], METALIO_FONT_H);
    }
    memcpy(s_pal565, s_cga565, sizeof(s_pal565));

    metalio_lcd_set_backlight(100);

    /* Boot splash: blue screen so we know the panel is alive before vterm attaches. */
    if (s_dpi_fb) {
        uint16_t *fb = (uint16_t *)s_dpi_fb;
        for (int i = 0; i < s_w * s_h; i++) fb[i] = 0x001F;
        size_t fb_size = (size_t)s_w * s_h * s_bpp;
        esp_cache_msync(s_dpi_fb, fb_size, ESP_CACHE_MSYNC_FLAG_DIR_C2M);
        esp_lcd_panel_draw_bitmap(s_panel, 0, 0, s_w, s_h, s_dpi_fb);
    }

    if (xTaskCreate(render_task, "lcd_render", 4096, NULL, 4, NULL) != pdPASS) {
        ESP_LOGE(TAG, "render task create failed");
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "Text grid up to %dx%d cells", s_w / METALIO_FONT_W, s_h / METALIO_FONT_H);
    return ESP_OK;
}
