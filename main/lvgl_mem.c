// CCXBot · heap de LVGL en PSRAM (REQ-SIS-38)
//
// Con el malloc de la biblioteca de C, los miles de bloques pequeños de LVGL (objetos, estilos, textos) caen en RAM
// interna (todo lo que mide menos de CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL), que hace falta para WiFi, DMA y pilas.
// Mismo enfoque que esp32-s3-weather (MIT, main/lvgl_mem.c; docs/referencias.md), reescrito para CCXBot.
// Requiere CONFIG_LV_USE_CUSTOM_MALLOC=y.
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_system.h"
#include "lvgl.h"

#define LV_CAPS (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)

static const char *TAG = "lvgl_mem";

// Sin PSRAM no hay recuperación razonable: LVGL se quedaría bloqueado con el lock de pantalla tomado. Mejor reiniciar.
static void *out_of_memory(size_t size)
{
    ESP_LOGE(TAG, "LVGL out of memory (%u bytes): restarting", (unsigned)size);
    esp_system_abort("LVGL out of memory");
    return NULL;
}

void lv_mem_init(void) {}
void lv_mem_deinit(void) {}
lv_mem_pool_t lv_mem_add_pool(void *mem, size_t bytes) { (void)mem; (void)bytes; return NULL; }
void lv_mem_remove_pool(lv_mem_pool_t pool) { (void)pool; }

void *lv_malloc_core(size_t size)
{
    void *p = heap_caps_malloc(size, LV_CAPS);
    return p ? p : out_of_memory(size);
}

void *lv_realloc_core(void *p, size_t new_size)
{
    void *q = heap_caps_realloc(p, new_size, LV_CAPS);
    return (q || new_size == 0) ? q : out_of_memory(new_size);
}

void lv_free_core(void *p) { heap_caps_free(p); }

void lv_mem_monitor_core(lv_mem_monitor_t *mon)
{
    multi_heap_info_t i;
    heap_caps_get_info(&i, LV_CAPS);
    mon->total_size = i.total_free_bytes + i.total_allocated_bytes;
    mon->free_size = i.total_free_bytes;
    mon->free_biggest_size = i.largest_free_block;
    mon->used_cnt = i.allocated_blocks;
    mon->free_cnt = i.free_blocks;
    mon->used_pct = mon->total_size ? 100 - (uint8_t)(100ULL * i.total_free_bytes / mon->total_size) : 0;
    mon->frag_pct = 0;
}

lv_result_t lv_mem_test_core(void) { return LV_RESULT_OK; }
