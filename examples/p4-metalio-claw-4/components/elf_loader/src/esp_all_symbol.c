/*
 * Customer ELF symbol table for Metalio Claw4 BreezyBox.
 *
 * Curated exports for Gitee reference apps (vi, wget, termbench, plasma,
 * gzip, gunzip). The loader's built-in libc table covers printf/strlen/etc.;
 * this file adds firmware-only and zlib/vterm/math symbols.
 *
 * Use extern declarations only — do not include breezybox/vterm headers here
 * (elf_loader must not depend on breezybox; symbols resolve at final link).
 */

#include <stddef.h>

#include "private/elf_symbol.h"

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wbuiltin-declaration-mismatch"

/* BreezyBox / vterm / display glue */
extern int breezy_http_download;
extern int vterm_get_size;
extern int vterm_set_palette;
extern int vterm_get_palette;
extern int my_display_refresh_palette;

/* FreeRTOS / timing */
extern int esp_timer_get_time;
extern int vTaskDelay;
extern int vTaskDelayUntil;
extern int xTaskGetTickCount;

/* Math / libc extras */
extern int sinf;
extern int cosf;
extern int sqrtf;
extern int rand;
extern int srand;
extern int time;

extern int strncmp;
extern int strcmp;
extern int strcpy;
extern int strncpy;
extern int stpcpy;
extern int memmove;
extern int snprintf;
extern int vsnprintf;
extern int atoi;

extern int fopen;
extern int fclose;
extern int fgets;
extern int fflush;
extern int fread;
extern int feof;
extern int ferror;
extern int fwrite;

extern int open;
extern int close;
extern int read;
extern int write;
extern int fcntl;

/* zlib (gzip / gunzip) */
extern int deflateInit2_;
extern int deflate;
extern int deflateEnd;
extern int crc32;
extern int gzopen;
extern int gzread;
extern int gzwrite;
extern int gzclose;
extern int gzerror;

/* libgcc */
extern int __floatundidf;
extern int __muldf3;
extern int __udivdi3;
extern int __umoddi3;

#pragma GCC diagnostic pop

const struct esp_elfsym g_customer_elfsyms[] = {
    ESP_ELFSYM_EXPORT(breezy_http_download),
    ESP_ELFSYM_EXPORT(vterm_get_size),
    ESP_ELFSYM_EXPORT(vterm_set_palette),
    ESP_ELFSYM_EXPORT(vterm_get_palette),
    ESP_ELFSYM_EXPORT(my_display_refresh_palette),
    ESP_ELFSYM_EXPORT(esp_timer_get_time),
    ESP_ELFSYM_EXPORT(vTaskDelay),
    ESP_ELFSYM_EXPORT(vTaskDelayUntil),
    ESP_ELFSYM_EXPORT(xTaskGetTickCount),

    ESP_ELFSYM_EXPORT(sinf),
    ESP_ELFSYM_EXPORT(cosf),
    ESP_ELFSYM_EXPORT(sqrtf),
    ESP_ELFSYM_EXPORT(rand),
    ESP_ELFSYM_EXPORT(srand),
    ESP_ELFSYM_EXPORT(time),

    ESP_ELFSYM_EXPORT(strncmp),
    ESP_ELFSYM_EXPORT(strcmp),
    ESP_ELFSYM_EXPORT(strcpy),
    ESP_ELFSYM_EXPORT(strncpy),
    ESP_ELFSYM_EXPORT(stpcpy),
    ESP_ELFSYM_EXPORT(memmove),
    ESP_ELFSYM_EXPORT(snprintf),
    ESP_ELFSYM_EXPORT(vsnprintf),
    ESP_ELFSYM_EXPORT(atoi),

    ESP_ELFSYM_EXPORT(fopen),
    ESP_ELFSYM_EXPORT(fclose),
    ESP_ELFSYM_EXPORT(fgets),
    ESP_ELFSYM_EXPORT(fflush),
    ESP_ELFSYM_EXPORT(fread),
    ESP_ELFSYM_EXPORT(feof),
    ESP_ELFSYM_EXPORT(ferror),
    ESP_ELFSYM_EXPORT(fwrite),

    ESP_ELFSYM_EXPORT(open),
    ESP_ELFSYM_EXPORT(close),
    ESP_ELFSYM_EXPORT(read),
    ESP_ELFSYM_EXPORT(write),
    ESP_ELFSYM_EXPORT(fcntl),

    ESP_ELFSYM_EXPORT(deflateInit2_),
    ESP_ELFSYM_EXPORT(deflate),
    ESP_ELFSYM_EXPORT(deflateEnd),
    ESP_ELFSYM_EXPORT(crc32),
    ESP_ELFSYM_EXPORT(gzopen),
    ESP_ELFSYM_EXPORT(gzread),
    ESP_ELFSYM_EXPORT(gzwrite),
    ESP_ELFSYM_EXPORT(gzclose),
    ESP_ELFSYM_EXPORT(gzerror),

    ESP_ELFSYM_EXPORT(__floatundidf),
    ESP_ELFSYM_EXPORT(__muldf3),
    ESP_ELFSYM_EXPORT(__udivdi3),
    ESP_ELFSYM_EXPORT(__umoddi3),

    ESP_ELFSYM_END
};
