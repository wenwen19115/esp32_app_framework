/*
 * BreezyBox demo for Metalio Claw4 (ESP32-P4 + ESP32-C5).
 *
 * MVP: 720x720 NV3051F display + USB console shell.
 * WiFi via C5 is configured in sdkconfig; call `netup` then `wifi connect`.
 * Keyboard, touch, audio, 4G, etc. are not initialized in this example.
 */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/usb_serial_jtag.h"
#include "driver/usb_serial_jtag_vfs.h"
#include "esp_log.h"
#include "esp_console.h"
#include "nvs_flash.h"

#include "breezybox.h"
#include "vterm.h"
#include "my_console_io.h"
#include "net_bringup.h"

static const char *TAG = "main";

static int cmd_vt(int argc, char **argv)
{
    if (argc < 2) {
        printf("Active: VT%d (of %d)\n", vterm_get_active(), VTERM_COUNT);
        return 0;
    }
    int n = atoi(argv[1]);
    if (n >= 0 && n < VTERM_COUNT) {
        vterm_switch(n);
        printf("Switched to VT%d\n", n);
    } else {
        printf("VT must be 0..%d\n", VTERM_COUNT - 1);
    }
    return 0;
}

static int cmd_colortest(int argc, char **argv)
{
    (void)argc; (void)argv;
    printf("\033[31mRed\033[0m \033[32mGreen\033[0m \033[33mYellow\033[0m "
           "\033[34mBlue\033[0m \033[1;35mBright Magenta\033[0m\n");
    printf("\033[41;37mWhite on Red\033[0m\n");
    return 0;
}

static int cmd_setcon(int argc, char **argv)
{
    if (argc < 2) {
        console_output_mode_t m = my_console_get_output_mode();
        const char *s = (m == CONSOLE_OUT_LCD) ? "lcd" : (m == CONSOLE_OUT_USB) ? "usb" : "both";
        printf("Console output: %s\n", s);
        printf("USB: %s\n", my_console_usb_connected() ? "connected" : "disconnected");
        printf("Usage: setcon <lcd|usb|both|usbreset>\n");
        return 0;
    }
    const char *a = argv[1];
    if (strcmp(a, "usbreset") == 0) { my_console_usb_reconnect(); printf("USB detection reset\n"); return 0; }
    if (strcmp(a, "lcd") == 0)       my_console_set_output_mode(CONSOLE_OUT_LCD);
    else if (strcmp(a, "usb") == 0)  my_console_set_output_mode(CONSOLE_OUT_USB);
    else if (strcmp(a, "both") == 0) my_console_set_output_mode(CONSOLE_OUT_BOTH);
    else { printf("Invalid mode: %s\n", a); return 1; }
    printf("Console output: %s\n", a);
    return 0;
}

static int cmd_netup(int argc, char **argv)
{
    (void)argc; (void)argv;
    printf("Bringing up WiFi radio (C5 over esp-hosted)...\n");
    esp_err_t err = breezy_net_up();
    if (err == ESP_OK) printf("C5 link up. Use: wifi scan / wifi connect <ssid> [pass]\n");
    else               printf("Radio bring-up failed: %s\n", esp_err_to_name(err));
    return err == ESP_OK ? 0 : 1;
}

static void register_commands(void)
{
    static const esp_console_cmd_t cmds[] = {
        { .command = "vt",        .help = "Switch/show virtual terminal", .hint = "[n]",                     .func = &cmd_vt },
        { .command = "colortest", .help = "ANSI color test",              .hint = NULL,                      .func = &cmd_colortest },
        { .command = "setcon",    .help = "Set console output",           .hint = "<lcd|usb|both|usbreset>", .func = &cmd_setcon },
        { .command = "netup",     .help = "Bring up the C5 WiFi radio",   .hint = NULL,                      .func = &cmd_netup },
    };
    for (size_t i = 0; i < sizeof(cmds) / sizeof(cmds[0]); i++) {
        esp_console_cmd_register(&cmds[i]);
    }
}

void app_main(void)
{
    usb_serial_jtag_driver_config_t usb_config = {
        .tx_buffer_size = 256,
        .rx_buffer_size = 256,
    };
    ESP_ERROR_CHECK(usb_serial_jtag_driver_install(&usb_config));
    usb_serial_jtag_vfs_use_driver();

    printf("\n--- BreezyBox / Metalio Claw4 (ESP32-P4) ---\n");

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ESP_ERROR_CHECK(nvs_flash_init());
    }

    if (my_console_init() != ESP_OK) {
        ESP_LOGE(TAG, "Console init failed!");
        return;
    }

    ESP_ERROR_CHECK(breezybox_start_stdio(8192, 5));
    register_commands();

    extern void breezy_p4_export_symbols(void);
    breezy_p4_export_symbols();

    ESP_LOGI(TAG, "Shell started (screen + USB). Run colortest to verify display.");

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
