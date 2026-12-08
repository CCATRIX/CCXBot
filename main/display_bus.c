// CCXBot · envío a la pantalla en trozos pequeños (REQ-SIS-38)
//
// El BSP dibuja en búferes de PSRAM de 466×50 px y crea el bus SPI con un tamaño máximo de transferencia de una
// pantalla entera. Así, cada envío pide al driver SPI un búfer DMA interno de ~46 KB contiguos donde copiar el trozo.
// Con WiFi en marcha no quedaba un bloque así y la pantalla fallaba («Failed to allocate priv TX buffer», 2026-12-06).
// Limitando la transferencia a 10 filas, el driver de esp_lcd parte cada envío en trozos de ~9 KB, y con
// CONFIG_BSP_LCD_TRANS_QUEUE_DEPTH=3 hay como mucho tres en vuelo. El DMA directo desde PSRAM se probó y no sirve:
// la PSRAM no sostiene el bus a 40 MHz («DMA TX underflow»).
// El BSP 3.0.2 no permite cambiar ese tamaño, así que se intercepta su llamada con `-Wl,--wrap` (main/CMakeLists.txt)
// en vez de copiar el BSP. ADR-006.
#include "bsp/esp-bsp.h"
#include "config.h"
#include "driver/spi_master.h"
#include "esp_lcd_panel_ops.h"

#define CCX_LCD_CHUNK_BYTES (BSP_LCD_H_RES * 2 * 10)

esp_err_t __real_spi_bus_initialize(spi_host_device_t host, const spi_bus_config_t *cfg, spi_dma_chan_t dma);

esp_err_t __wrap_spi_bus_initialize(spi_host_device_t host, const spi_bus_config_t *cfg, spi_dma_chan_t dma)
{
    if (host != BSP_LCD_SPI_NUM || cfg->max_transfer_sz <= CCX_LCD_CHUNK_BYTES) {
        return __real_spi_bus_initialize(host, cfg, dma);
    }
    spi_bus_config_t c = *cfg;
    c.max_transfer_sz = CCX_LCD_CHUNK_BYTES;
    return __real_spi_bus_initialize(host, &c, dma);
}

// Orientación (REQ-CAR-19). La placa se usa girada 90° respecto a la orientación del BSP.
//
// El giro por hardware del CO5300 (MADCTL con MV, intercambio de filas y columnas) se probó el 2026-12-07: la imagen
// salía bien, pero quedaba una línea verde en un borde que no desaparecía ni cambiando el desfase ni borrando toda la
// memoria del panel. El chip no lleva bien el MV (Arduino_GFX ya avisa: «CO5300 does not support rotation»), y en
// su orientación de fábrica nunca aparece. Por eso el panel se deja como lo configura el BSP (hueco 6,0, sin
// espejos) y el giro se hace por software en el último paso: se intercepta esp_lcd_panel_draw_bitmap, se gira 90° el
// trozo que envía LVGL a un búfer de PSRAM y se envía ese. LVGL no se entera (la pantalla es cuadrada) y el
// adaptador tampoco (no gira en paneles de tipo OTHER). El rounder del BSP deja las coordenadas pares/impares,
// y el giro las conserva.
//
// El táctil se crea con esp_lcd_touch_new_i2c_cst9217: se intercepta para guardar su handle y ajustarlo al giro.
#include "display_orient.h"
#include "esp_heap_caps.h"
#include "esp_lcd_touch.h"
#include "esp_log.h"

#define SUB_PX (BSP_LCD_H_RES * 10)  // 9,3 KB: un envío SPI entero (ADR-006)

static esp_lcd_touch_handle_t s_touch;
static display_orient_t s_orient = {CCX_DISPLAY_ROTATION, -1, -1, -1};
static uint16_t *s_sub[2];  // dos búferes internos aptos para DMA: se gira en uno mientras se envía el otro
static int s_sub_idx;
static esp_lcd_panel_handle_t s_panel;  // el del BSP, para apagar la imagen (REQ-PRE-02)

esp_err_t __real_esp_lcd_panel_draw_bitmap(esp_lcd_panel_handle_t panel, int x_start, int y_start, int x_end,
                                           int y_end, const void *color_data);
esp_err_t __real_esp_lcd_touch_new_i2c_cst9217(const esp_lcd_panel_io_handle_t io, const esp_lcd_touch_config_t *cfg,
                                               esp_lcd_touch_handle_t *out);

// El trozo de LVGL (w×h, en PSRAM) se gira por franjas de k columnas lógicas, que en el panel son k filas físicas de
// h píxeles. Cada franja se escribe en un búfer interno apto para DMA y se envía tal cual: el driver SPI no copia
// nada. El driver de esp_lcd espera a que termine el envío anterior antes de mandar el siguiente comando de ventana,
// así que, alternando dos búferes, nunca se reescribe uno que se esté enviando.
// Medido el 2026-12-07: girar sobre PSRAM costaba 1,7 ms por trozo de 466×50 y el deslizamiento bajaba a 18 fps.
esp_err_t __wrap_esp_lcd_panel_draw_bitmap(esp_lcd_panel_handle_t panel, int x0, int y0, int x1, int y1,
                                           const void *color_data)
{
    s_panel = panel;
    int r = s_orient.rotation;
    int w = x1 - x0, h = y1 - y0;
    int k = (SUB_PX / h) & ~1;  // columnas por franja, par (el panel quiere coordenadas pares)
    if ((r != 90 && r != 270) || k < 2) {
        return __real_esp_lcd_panel_draw_bitmap(panel, x0, y0, x1, y1, color_data);
    }
    if (!s_sub[0]) {
        for (int i = 0; i < 2; i++) {
            s_sub[i] = heap_caps_malloc(SUB_PX * sizeof(uint16_t), MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
        }
        if (!s_sub[0] || !s_sub[1]) {
            ESP_LOGE("display", "no internal DMA memory for rotation");
            return __real_esp_lcd_panel_draw_bitmap(panel, x0, y0, x1, y1, color_data);
        }
    }
    const uint16_t *src = color_data;
    const int N = BSP_LCD_H_RES;  // pantalla cuadrada
    esp_err_t err = ESP_OK;
    for (int a = 0; a < w && err == ESP_OK; a += k) {
        int n = w - a < k ? w - a : k;
        uint16_t *dst = s_sub[s_sub_idx];
        s_sub_idx ^= 1;
        if (r == 90) {
            // (x, y) → (N-1-y, x): fila física x0+a+i, columna física N-1-y
            for (int ly = 0; ly < h; ly++) {
                const uint16_t *row = src + ly * w + a;
                uint16_t *col = dst + (h - 1 - ly);
                for (int i = 0; i < n; i++) {
                    col[i * h] = row[i];
                }
            }
            err = __real_esp_lcd_panel_draw_bitmap(panel, N - y1, x0 + a, N - y0, x0 + a + n, dst);
        } else {
            // (x, y) → (y, N-1-x): fila física N-1-(x0+a+i), columna física y
            for (int ly = 0; ly < h; ly++) {
                const uint16_t *row = src + ly * w + a;
                uint16_t *col = dst + ly;
                for (int i = 0; i < n; i++) {
                    col[(n - 1 - i) * h] = row[i];
                }
            }
            err = __real_esp_lcd_panel_draw_bitmap(panel, y0, N - (x0 + a + n), y1, N - (x0 + a), dst);
        }
    }
    return err;
}

// Táctil: el driver refleja las coordenadas en bruto y después intercambia los ejes. En la orientación del BSP van
// reflejadas las dos; cada 90° más se intercambian los ejes y se refleja uno solo (a 90°, el eje Y en bruto, que
// pasa a ser la horizontal de la pantalla; con X los deslizamientos iban al revés, usuario 2026-12-07).
static void apply_touch(void)
{
    if (!s_touch) {
        return;
    }
    int r = s_orient.rotation;
    bool swap = r == 90 || r == 270;
    bool mx = r == 0 || r == 270, my = r == 0 || r == 90;
    if (s_orient.touch_swap >= 0) swap = s_orient.touch_swap;
    if (s_orient.touch_mx >= 0) mx = s_orient.touch_mx;
    if (s_orient.touch_my >= 0) my = s_orient.touch_my;
    esp_lcd_touch_set_swap_xy(s_touch, swap);
    esp_lcd_touch_set_mirror_x(s_touch, mx);
    esp_lcd_touch_set_mirror_y(s_touch, my);
}

esp_err_t __wrap_esp_lcd_touch_new_i2c_cst9217(const esp_lcd_panel_io_handle_t io, const esp_lcd_touch_config_t *cfg,
                                               esp_lcd_touch_handle_t *out)
{
    esp_err_t err = __real_esp_lcd_touch_new_i2c_cst9217(io, cfg, out);
    if (err == ESP_OK) {
        s_touch = *out;
        apply_touch();
    }
    return err;
}

display_orient_t display_orient_get(void)
{
    return s_orient;
}

esp_err_t display_orient_set(const display_orient_t *o)
{
    if (o->rotation % 90 || o->rotation < 0 || o->rotation > 270) {
        return ESP_ERR_INVALID_ARG;
    }
    s_orient = *o;
    apply_touch();
    ESP_LOGI("display", "orientation %d, touch %d/%d/%d", o->rotation, o->touch_swap, o->touch_mx, o->touch_my);
    return ESP_OK;
}

// REQ-PRE-02: imagen del panel encendida o apagada. Llamar en la tarea de LVGL (o con su lock), entre dos
// refrescos: el comando espera a que terminen los envíos en cola.
esp_err_t display_panel_on(bool on)
{
    return s_panel ? esp_lcd_panel_disp_on_off(s_panel, on) : ESP_ERR_INVALID_STATE;
}
