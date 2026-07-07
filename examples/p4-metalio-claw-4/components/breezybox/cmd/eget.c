/*
 * eget.c - Download ELF binaries from Gitee releases
 *
 * Usage: eget <user/repo>
 *
 * Downloads all .<arch>.elf files from the latest Gitee release to /root/bin/
 * The arch suffix is removed from the installed binary name.
 */

#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <sys/stat.h>
#include "esp_http_client.h"
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "cJSON.h"
#include "breezy_vfs.h"

#define MAX_RESPONSE_SIZE   (64 * 1024)
#define MAX_URL_LEN         512
#define BIN_DIR             "/root/bin"

#if defined(__riscv)
  #define BREEZY_ARCH "rv32"
#elif defined(__XTENSA__)
  #define BREEZY_ARCH "xtensa"
#else
  #error "eget: unknown breezy target arch"
#endif
#define ARCH_SUFFIX "." BREEZY_ARCH ".elf"

static const uint8_t ELF_MAGIC[4] = {0x7f, 'E', 'L', 'F'};

static int file_has_elf_magic(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) {
        return 0;
    }

    uint8_t magic[4];
    size_t n = fread(magic, 1, 4, f);
    fclose(f);

    return (n == 4 && memcmp(magic, ELF_MAGIC, 4) == 0);
}

static char *s_response_buf = NULL;
static int s_response_len = 0;
static int s_response_max = 0;

static esp_err_t http_event_handler(esp_http_client_event_t *evt)
{
    switch (evt->event_id) {
    case HTTP_EVENT_ON_DATA:
        if (s_response_buf && (s_response_len + evt->data_len < s_response_max)) {
            memcpy(s_response_buf + s_response_len, evt->data, evt->data_len);
            s_response_len += evt->data_len;
        }
        break;
    default:
        break;
    }
    return ESP_OK;
}

static char *fetch_json(const char *url, int *out_len)
{
    s_response_buf = heap_caps_malloc(MAX_RESPONSE_SIZE, MALLOC_CAP_SPIRAM);
    if (!s_response_buf) {
        printf("eget: out of memory\n");
        return NULL;
    }
    s_response_len = 0;
    s_response_max = MAX_RESPONSE_SIZE;

    esp_http_client_config_t config = {
        .url = url,
        .event_handler = http_event_handler,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .timeout_ms = 30000,
        .buffer_size = 4096,
    };

    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) {
        free(s_response_buf);
        s_response_buf = NULL;
        return NULL;
    }

    esp_http_client_set_header(client, "User-Agent", "ESP32-BreezyBox");

    esp_err_t err = esp_http_client_perform(client);
    int status = esp_http_client_get_status_code(client);
    esp_http_client_cleanup(client);

    if (err != ESP_OK || status != 200) {
        printf("eget: HTTP error %d (status %d)\n", err, status);
        free(s_response_buf);
        s_response_buf = NULL;
        return NULL;
    }

    s_response_buf[s_response_len] = '\0';

    char *result = s_response_buf;
    s_response_buf = NULL;
    *out_len = s_response_len;
    return result;
}

typedef struct {
    FILE *file;
    size_t total_written;
} download_ctx_t;

static esp_err_t download_event_handler(esp_http_client_event_t *evt)
{
    download_ctx_t *ctx = (download_ctx_t *)evt->user_data;

    switch (evt->event_id) {
    case HTTP_EVENT_ON_DATA: {
        /* Gitee release URLs 302 to a CDN; do not write redirect HTML bodies. */
        int status = esp_http_client_get_status_code(evt->client);
        if (status != 200 && status != 206) {
            break;
        }
        if (ctx->file && evt->data_len > 0) {
            size_t written = fwrite(evt->data, 1, evt->data_len, ctx->file);
            ctx->total_written += written;
        }
        break;
    }
    default:
        break;
    }
    return ESP_OK;
}

#define DOWNLOAD_MAX_RETRIES      5
#define DOWNLOAD_RETRY_DELAY_MS   2000

static esp_err_t http_do_once(const char *url, FILE *f, size_t resume_offset,
                              size_t *out_written, int *out_status)
{
    download_ctx_t ctx = { .file = f, .total_written = 0 };

    esp_http_client_config_t config = {
        .url = url,
        .event_handler = download_event_handler,
        .user_data = &ctx,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .timeout_ms = 30000,
        .max_redirection_count = 5,
        .buffer_size = 4096,
        .buffer_size_tx = 8192,
    };

    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) {
        return ESP_ERR_NO_MEM;
    }

    esp_http_client_set_header(client, "User-Agent", "ESP32-BreezyBox");
    esp_http_client_set_header(client, "Accept", "application/octet-stream,*/*");
    esp_http_client_set_header(client, "Referer", "https://gitee.com/");

    if (resume_offset > 0) {
        char range[32];
        snprintf(range, sizeof(range), "bytes=%u-", (unsigned)resume_offset);
        esp_http_client_set_header(client, "Range", range);
    }

    esp_err_t err = esp_http_client_perform(client);
    *out_status = esp_http_client_get_status_code(client);
    *out_written = ctx.total_written;
    esp_http_client_cleanup(client);
    return err;
}

static int download_file(const char *url, const char *dest_path)
{
    printf("  Downloading to %s...\n", dest_path);

    size_t total_written = 0;
    int final_status = 0;

    for (int attempt = 1; attempt <= DOWNLOAD_MAX_RETRIES; attempt++) {
        FILE *f = fopen(dest_path, total_written ? "a" : "wb");
        if (!f) {
            printf("eget: cannot create file\n");
            return -1;
        }

        size_t this_written = 0;
        int status = 0;
        esp_err_t err = http_do_once(url, f, total_written, &this_written, &status);
        fclose(f);

        total_written += this_written;
        final_status = status;

        if (err == ESP_OK && (status == 200 || status == 206) && this_written > 0) {
            if (status == 200) {
                total_written = this_written;
            }
            if (!file_has_elf_magic(dest_path)) {
                FILE *dbg = fopen(dest_path, "rb");
                if (dbg) {
                    char head[48];
                    size_t n = fread(head, 1, sizeof(head) - 1, dbg);
                    fclose(dbg);
                    head[n] = '\0';
                    printf("  Rejected: not a valid ELF (got %u bytes, head: ", (unsigned)total_written);
                    for (size_t i = 0; i < n && i < 16; i++) {
                        printf("%02x", (unsigned char)head[i]);
                    }
                    printf(")\n");
                } else {
                    printf("  Rejected: not a valid ELF (wrong file or HTML error page)\n");
                }
                unlink(dest_path);
                return -1;
            }
            printf("  Success (%u bytes, ELF ok)\n", (unsigned)total_written);
            return 0;
        }

        printf("\n  Attempt %d/%d failed (%s, status=%d, got %u bytes)\n",
               attempt, DOWNLOAD_MAX_RETRIES,
               esp_err_to_name(err), status, (unsigned)this_written);

        if (attempt == DOWNLOAD_MAX_RETRIES) {
            break;
        }
        printf("  Retrying in %d s (resume from %u bytes)...\n",
               DOWNLOAD_RETRY_DELAY_MS / 1000, (unsigned)total_written);

        vTaskDelay(pdMS_TO_TICKS(DOWNLOAD_RETRY_DELAY_MS));
    }

    printf("\neget: download failed after %d attempts (last status=%d)\n",
           DOWNLOAD_MAX_RETRIES, final_status);
    unlink(dest_path);
    return -1;
}

static void strip_arch_suffix(const char *name, char *out, size_t out_size)
{
    strncpy(out, name, out_size - 1);
    out[out_size - 1] = '\0';

    size_t len = strlen(out);
    size_t sfx = strlen(ARCH_SUFFIX);
    if (len > sfx) {
        out[len - sfx] = '\0';
    }
}

int cmd_eget(int argc, char **argv)
{
    if (argc < 2) {
        printf("Usage: eget <user/repo>\n");
        printf("  Downloads .elf files from latest Gitee release to %s/\n", BIN_DIR);
        return 1;
    }

    const char *repo = argv[1];

    if (strchr(repo, '/') == NULL || repo[0] == '/' || repo[strlen(repo) - 1] == '/') {
        printf("eget: invalid repo format, use 'user/repo'\n");
        return 1;
    }

    mkdir(BIN_DIR, 0755);

    char url[MAX_URL_LEN];
    snprintf(url, sizeof(url), "https://gitee.com/api/v5/repos/%s/releases/latest", repo);

    printf("Fetching %s from Gitee...\n", repo);

    int len;
    char *json = fetch_json(url, &len);
    if (!json) {
        printf("eget: failed to fetch release info\n");
        return 1;
    }

    cJSON *root = cJSON_Parse(json);
    free(json);

    if (!root) {
        printf("eget: failed to parse response\n");
        return 1;
    }

    cJSON *message = cJSON_GetObjectItem(root, "message");
    if (message && cJSON_IsString(message)) {
        printf("eget: %s\n", message->valuestring);
        cJSON_Delete(root);
        return 1;
    }

    cJSON *tag = cJSON_GetObjectItem(root, "tag_name");
    if (tag && cJSON_IsString(tag)) {
        printf("Latest release: %s\n", tag->valuestring);
    }

    cJSON *assets = cJSON_GetObjectItem(root, "assets");
    if (!assets || !cJSON_IsArray(assets)) {
        printf("eget: no assets in release\n");
        cJSON_Delete(root);
        return 1;
    }

    int downloaded = 0;
    int count = cJSON_GetArraySize(assets);

    for (int i = 0; i < count; i++) {
        cJSON *asset = cJSON_GetArrayItem(assets, i);
        cJSON *name = cJSON_GetObjectItem(asset, "name");
        cJSON *download_url = cJSON_GetObjectItem(asset, "browser_download_url");

        if (!name || !cJSON_IsString(name) || !download_url || !cJSON_IsString(download_url)) {
            continue;
        }

        const char *asset_name = name->valuestring;
        size_t name_len = strlen(asset_name);
        size_t sfx_len = strlen(ARCH_SUFFIX);

        if (name_len <= sfx_len ||
            strcasecmp(asset_name + name_len - sfx_len, ARCH_SUFFIX) != 0) {
            continue;
        }

        printf("Found: %s\n", asset_name);

        char bin_name[64];
        strip_arch_suffix(asset_name, bin_name, sizeof(bin_name));

        char dest_path[128];
        snprintf(dest_path, sizeof(dest_path), "%s/%s", BIN_DIR, bin_name);

        if (download_file(download_url->valuestring, dest_path) == 0) {
            downloaded++;
        }
    }

    cJSON_Delete(root);

    if (downloaded == 0) {
        printf("eget: no valid %s binaries found in release\n", ARCH_SUFFIX);
        printf("  Upload BreezyBox .rv32.elf built with apps/buildelf_rv32.sh (not .bin/.zip)\n");
        return 1;
    }

    printf("Done. Installed %d binary(s) to %s/\n", downloaded, BIN_DIR);
    return 0;
}
