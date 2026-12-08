// CCXBot · sonidos generados por el firmware: tonos con envolvente, sin ficheros de audio (REQ-SIS-11, REQ-SIS-33).
// Idea tomada de esp32-s3-weather (sonidos sintetizados en vez de WAV); implementación propia.
#include "sound.h"

#include <math.h>
#include "bsp/esp-bsp.h"
#include "esp_codec_dev.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#define SAMPLE_RATE  16000
#define CHUNK        256
#define FADE_MS      6        // envolvente para evitar chasquidos
#define AMPLITUDE    0.55f

typedef struct {
    uint16_t freq;  // Hz; 0 = silencio
    uint16_t ms;
    uint16_t to;    // Hz al final (glissando); 0 = nota fija
    uint8_t wobble; // vibrato en Hz (0 = sin vibrato)
} note_t;

static const char *TAG = "sound";
static esp_codec_dev_handle_t s_spk;
static QueueHandle_t s_queue;
static volatile int s_volume;
static volatile bool s_playing;
static volatile int64_t s_end_us;  // fin del último sonido (REQ-PRE-05b)

#define N(f, ms) {(f), (ms), 0, 0}  // nota fija

// Melodías cortas y distintas por prioridad (REQ-SIS-33). Notas: A5 880, B5 988, C#6 1109, E6 1319, A6 1760.
static const note_t SND_TEST[] = {N(988, 110), N(0, 40), N(1319, 160), N(0, 0)};
static const note_t SND_INFO[] = {N(1319, 90), N(0, 0)};
static const note_t SND_WARNING[] = {N(988, 120), N(0, 70), N(988, 120), N(0, 0)};
static const note_t SND_URGENT[] = {N(880, 110), N(0, 50), N(1109, 110), N(0, 50), N(1760, 220), N(0, 0)};
// Mareo (REQ-CAR-14): glissando que sube y baja con vibrato, como un «uuuiiiuuu» que da vueltas. Propio.
static const note_t SND_DIZZY[] = {{520, 260, 980, 9}, {980, 260, 430, 9}, {430, 300, 760, 7}, {760, 420, 300, 5}, N(0, 0)};

// Pomodoro (REQ-POM-12): arpegios propios, más cálidos que las notificaciones. C6 1047, E6 1319, G6 1568, C7 2093.
static const note_t SND_POM_DONE[] = {N(1047, 110), N(1319, 110), N(1568, 220), N(0, 0)};
static const note_t SND_POM_BACK[] = {N(1568, 90), N(0, 40), N(1047, 90), N(0, 40), N(1319, 160), N(0, 0)};
static const note_t SND_POM_CYCLE[] = {N(1047, 120), N(1319, 120), N(1568, 120), N(2093, 200), N(0, 60),
                                       N(1568, 110), N(2093, 320), N(0, 0)};

static void play_notes(const note_t *notes)
{
    static int16_t buf[CHUNK];
    for (const note_t *n = notes; n->ms; n++) {
        int total = SAMPLE_RATE * n->ms / 1000;
        int fade = SAMPLE_RATE * FADE_MS / 1000;
        float phase = 0, vib = 0;
        for (int done = 0; done < total;) {
            int k = total - done < CHUNK ? total - done : CHUNK;
            for (int i = 0; i < k; i++, done++) {
                float env = 1.0f;
                if (done < fade) {
                    env = (float)done / fade;
                } else if (total - done < fade) {
                    env = (float)(total - done) / fade;
                }
                buf[i] = n->freq ? (int16_t)(sinf(phase) * env * AMPLITUDE * 32767) : 0;
                float f = n->freq;
                if (n->to) {
                    f += ((float)n->to - n->freq) * done / total;
                }
                if (n->wobble) {
                    vib += 2.0f * (float)M_PI * n->wobble / SAMPLE_RATE;
                    f *= 1.0f + 0.06f * sinf(vib);
                }
                phase += 2.0f * (float)M_PI * f / SAMPLE_RATE;
                if (phase > 2.0f * (float)M_PI) {
                    phase -= 2.0f * (float)M_PI;
                }
            }
            esp_codec_dev_write(s_spk, buf, k * sizeof(int16_t));
        }
    }
}

static void sound_task(void *arg)
{
    sound_id_t id;
    for (;;) {
        if (xQueueReceive(s_queue, &id, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        if (s_volume <= 0) {
            continue;  // AC-SIS-07: con volumen 0 no suena
        }
        const note_t *notes = id == SOUND_INFO ? SND_INFO : id == SOUND_WARNING ? SND_WARNING
                              : id == SOUND_URGENT ? SND_URGENT : id == SOUND_DIZZY ? SND_DIZZY
                              : id == SOUND_POM_DONE ? SND_POM_DONE : id == SOUND_POM_BACK ? SND_POM_BACK
                              : id == SOUND_POM_CYCLE ? SND_POM_CYCLE : SND_TEST;
        s_playing = true;
        play_notes(notes);
        s_end_us = esp_timer_get_time();
        s_playing = false;
    }
}

esp_err_t sound_init(int volume)
{
    s_spk = bsp_audio_codec_speaker_init();
    if (!s_spk) {
        ESP_LOGE(TAG, "speaker init failed");
        return ESP_FAIL;
    }
    esp_codec_dev_sample_info_t fs = {
        .bits_per_sample = 16,
        .channel = 1,
        .sample_rate = SAMPLE_RATE,
    };
    if (esp_codec_dev_open(s_spk, &fs) != ESP_CODEC_DEV_OK) {
        ESP_LOGE(TAG, "speaker open failed");
        return ESP_FAIL;
    }
    sound_set_volume(volume);
    s_queue = xQueueCreate(4, sizeof(sound_id_t));
    xTaskCreate(sound_task, "sound", 4096, NULL, 4, NULL);
    return ESP_OK;
}

void sound_set_volume(int volume)
{
    s_volume = volume;
    if (s_spk) {
        esp_codec_dev_set_out_vol(s_spk, volume);
    }
}

void sound_play(sound_id_t id)
{
    if (s_queue) {
        xQueueSend(s_queue, &id, 0);
    }
}

bool sound_recent(uint32_t tail_ms)
{
    return s_playing || (s_end_us && esp_timer_get_time() - s_end_us < (int64_t)tail_ms * 1000);
}
