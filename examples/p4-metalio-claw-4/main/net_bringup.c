/*
 * net_bringup.c - ESP32-C5 coprocessor link via esp-hosted.
 *
 * SDIO pin map is in sdkconfig.defaults (Metalio Claw4 custom Slot 1 wiring).
 * esp_hosted_init() runs from a constructor at boot; netup waits for the link
 * and prepares esp_netif / the default event loop for breezybox wifi commands.
 */

#include "net_bringup.h"
#include "esp_log.h"

static const char *TAG = "net";

#if defined(CONFIG_IDF_TARGET_ESP32P4)

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_hosted.h"
#include "esp_hosted_event.h"

#define TRANSPORT_UP_BIT BIT0

static EventGroupHandle_t s_hosted_ev;

static void hosted_transport_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    (void)data;
    if (base == ESP_HOSTED_EVENT && id == ESP_HOSTED_EVENT_TRANSPORT_UP && s_hosted_ev) {
        xEventGroupSetBits(s_hosted_ev, TRANSPORT_UP_BIT);
    }
}

static esp_err_t wait_for_c5_transport(int timeout_ms)
{
    if (!s_hosted_ev) {
        s_hosted_ev = xEventGroupCreate();
        if (!s_hosted_ev) {
            return ESP_ERR_NO_MEM;
        }
        esp_event_handler_register(ESP_HOSTED_EVENT, ESP_HOSTED_EVENT_TRANSPORT_UP,
                                   hosted_transport_handler, NULL);
    }

    if (xEventGroupGetBits(s_hosted_ev) & TRANSPORT_UP_BIT) {
        return ESP_OK;
    }

    esp_hosted_connect_to_slave();

    EventBits_t bits = xEventGroupWaitBits(s_hosted_ev, TRANSPORT_UP_BIT,
                                           pdFALSE, pdTRUE, pdMS_TO_TICKS(timeout_ms));
    if (bits & TRANSPORT_UP_BIT) {
        return ESP_OK;
    }

    /* Fallback: RPC works once the SDIO path is alive even if we missed the event. */
    esp_hosted_coprocessor_fwver_t fwver;
    if (esp_hosted_get_coprocessor_fwversion(&fwver) == ESP_OK) {
        xEventGroupSetBits(s_hosted_ev, TRANSPORT_UP_BIT);
        return ESP_OK;
    }

    ESP_LOGE(TAG, "Timeout waiting for C5 transport");
    return ESP_ERR_TIMEOUT;
}

esp_err_t breezy_net_up(void)
{
    esp_err_t err = wait_for_c5_transport(30000);
    if (err != ESP_OK) {
        return err;
    }

    err = esp_netif_init();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "esp_netif_init: %s", esp_err_to_name(err));
        return err;
    }

    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "esp_event_loop_create_default: %s", esp_err_to_name(err));
        return err;
    }

    ESP_LOGI(TAG, "C5 link up. Use: wifi scan / wifi connect <ssid> [pass]");
    return ESP_OK;
}

#else

esp_err_t breezy_net_up(void)
{
    ESP_LOGE(TAG, "Radio bring-up only supported on ESP32-P4");
    return ESP_ERR_NOT_SUPPORTED;
}

#endif
