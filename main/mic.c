// CCXBot · micrófonos: nivel cada 100 ms, ruido de fondo y sonido sostenido (REQ-PRE-04, REQ-PRE-05, REQ-PRE-05b)
//
// El ES7210 y el ES8311 comparten I2S0 (docs/hardware.md): se abren con el mismo formato (16 kHz, 16 bits, mono),
// así esp_codec_dev no tiene que reconfigurar el canal del altavoz. En mono llega la ranura izquierda (MIC1), que
// basta para medir el nivel.
#include "mic.h"

#include <stdatomic.h>
#include <stdio.h>
#include "bsp/esp-bsp.h"
#include "esp_codec_dev.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/idf_additions.h"
#include "presence_logic.h"
#include "sound.h"

#define SAMPLE_RATE 16000
#define WINDOW_SAMPLES (SAMPLE_RATE * PRES_WINDOW_MS / 1000)
#define MIC_GAIN_DB 30.0f
#define STACK_BYTES 3072   // en PSRAM, como el búfer de la ventana y el fondo (REQ-PRE-13): la tarea no toca la
                           // flash, así que no necesita RAM interna (medido: con la pila interna, el mínimo bajaba
                           // a 28,6 KB en la descarga TLS de los avisos)

static const char *TAG = "mic";
static esp_codec_dev_handle_t s_mic;
static int16_t *s_buf;           // PSRAM: solo la ventana en curso (REQ-PRE-05)
static pres_floor_t *s_floor;    // PSRAM
static pres_meter_t s_meter;
static atomic_int s_margin, s_wake;
static atomic_bool s_sustained, s_meter_on;
static volatile float s_level, s_floor_db;
static volatile unsigned s_detections;
static bool s_ok;

static void mic_task(void *arg)
{
    int n = 0;
    for (;;) {
        if (esp_codec_dev_read(s_mic, s_buf, WINDOW_SAMPLES * sizeof(int16_t)) != ESP_CODEC_DEV_OK) {
            vTaskDelay(pdMS_TO_TICKS(PRES_WINDOW_MS));
            continue;
        }
        float db = pres_level_dbfs(s_buf, WINDOW_SAMPLES);
        s_level = db;
        // REQ-PRE-05b: los sonidos de la propia placa no cuentan ni para el medidor ni para el fondo
        if (sound_recent(PRES_SPEAKER_TAIL_MS)) {
            continue;
        }
        pres_floor_add(s_floor, db);
        float fl = pres_floor_get(s_floor);
        s_floor_db = fl;
        bool loud = pres_floor_ready(s_floor) && pres_is_loud(db, fl, (float)atomic_load(&s_margin));
        if (pres_meter_step(&s_meter, loud, atomic_load(&s_wake))) {
            s_detections++;
            ESP_LOGI(TAG, "sustained sound (level %.1f dB, floor %.1f dB)", (double)db, (double)fl);
            atomic_store(&s_sustained, true);
        }
        if (atomic_load(&s_meter_on) && ++n % (1000 / PRES_WINDOW_MS) == 0) {
            printf("mic: level %6.1f dB  floor %6.1f dB  trigger %6.1f dB  meter %4d/%d ms%s\n", (double)db,
                   (double)fl, (double)(fl + atomic_load(&s_margin)), s_meter.ms, atomic_load(&s_wake),
                   loud ? "  LOUD" : "");
        }
    }
}

esp_err_t mic_start(float floor_db, int margin_db, int wake_ms)
{
    atomic_store(&s_margin, margin_db);
    atomic_store(&s_wake, wake_ms);
    s_floor_db = floor_db;
    s_buf = heap_caps_malloc(WINDOW_SAMPLES * sizeof(int16_t), MALLOC_CAP_SPIRAM);
    s_floor = heap_caps_malloc(sizeof(pres_floor_t), MALLOC_CAP_SPIRAM);
    if (!s_buf || !s_floor) {
        ESP_LOGE(TAG, "no memory");
        return ESP_ERR_NO_MEM;
    }
    pres_floor_init(s_floor, floor_db);
    s_mic = bsp_audio_codec_microphone_init();
    if (!s_mic) {
        ESP_LOGE(TAG, "microphone init failed: presence works without sound");
        return ESP_FAIL;
    }
    esp_codec_dev_sample_info_t fs = {
        .bits_per_sample = 16,
        .channel = 1,
        .sample_rate = SAMPLE_RATE,
    };
    if (esp_codec_dev_open(s_mic, &fs) != ESP_CODEC_DEV_OK) {
        ESP_LOGE(TAG, "microphone open failed: presence works without sound");
        return ESP_FAIL;
    }
    esp_codec_dev_set_in_gain(s_mic, MIC_GAIN_DB);
    if (xTaskCreateWithCaps(mic_task, "mic", STACK_BYTES, NULL, 3, NULL, MALLOC_CAP_SPIRAM) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    s_ok = true;
    ESP_LOGI(TAG, "microphones ready (16 kHz, level every %d ms, floor %.1f dB)", PRES_WINDOW_MS, (double)floor_db);
    return ESP_OK;
}

void mic_set_params(int margin_db, int wake_ms)
{
    atomic_store(&s_margin, margin_db);
    atomic_store(&s_wake, wake_ms);
}

bool mic_pop_sustained(void)
{
    return atomic_exchange(&s_sustained, false);
}

void mic_stats(mic_stats_t *o)
{
    o->ok = s_ok;
    o->level_db = s_level;
    o->floor_db = s_floor_db;
    o->margin_db = atomic_load(&s_margin);
    o->meter_ms = s_meter.ms;
    o->wake_ms = atomic_load(&s_wake);
    o->detections = s_detections;
}

void mic_meter(bool on)
{
    atomic_store(&s_meter_on, on);
}
