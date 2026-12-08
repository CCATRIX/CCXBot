# ADR-006 · Memoria interna: pantalla en trozos, LVGL en PSRAM y WiFi más ligero

Estado: Aceptada (2026-12-07), dentro de la SPEC-003 aprobada por el usuario (REQ-SIS-38)

## Contexto

En el primer arranque en la placa de la SPEC-003 (2026-12-06), la RAM interna quedaba en unos **4 KB** con el modo de configuración abierto, y la pantalla fallaba con `Failed to allocate priv TX buffer` / `Draw bitmap failed: ESP_ERR_NO_MEM`.

Medida por etapas del arranque (RAM interna libre):

| Etapa | Coste |
|---|---|
| Pantalla (BSP y adaptador de LVGL) | ~42 KB |
| Audio | ~27 KB |
| `esp_wifi_init` con 16+16 búferes estáticos | ~65 KB |
| Modo AP, DNS y portal HTTP | ~29 KB |
| Consola | ~16 KB |

Además, el BSP 3.0.2 dibuja en búferes de **PSRAM** de 466×50 px y crea el bus SPI con un tamaño máximo de transferencia de una pantalla entera. Así, el driver SPI pide en cada envío un búfer DMA interno de **~46 KB contiguos** donde copiar el trozo. Con WiFi en marcha no quedaba un bloque así.

## Opciones

1. **DMA directo desde PSRAM** (`psram_dma_direct` de `esp_lcd`). Se probó: `DMA TX underflow`. Hipótesis, sin medir: la PSRAM no sostiene el bus QSPI a 40 MHz mientras LVGL dibuja. Descartada.
2. **Copiar el BSP a `components/` y modificarlo.** Habría que mantener una bifurcación del BSP. Descartada mientras haya alternativa.
3. **Interceptar con `-Wl,--wrap=spi_bus_initialize`** solo para el bus de la pantalla y limitar la transferencia a 10 filas (~9 KB). El driver de `esp_lcd` ya sabe partir los envíos en trozos. `CONFIG_BSP_LCD_TRANS_QUEUE_DEPTH=3` limita los trozos en vuelo. **Elegida.**

## Decisión

- `main/display_bus.c`: limita `max_transfer_sz` del bus de la pantalla a 466×2×10 bytes. `CONFIG_BSP_LCD_TRANS_QUEUE_DEPTH=3`.
- `main/lvgl_mem.c`: heap de LVGL en PSRAM (`CONFIG_LV_USE_CUSTOM_MALLOC`), con el mismo enfoque que esp32-s3-weather (MIT), reescrito.
- WiFi con 8 búferes estáticos de RX y 8 de TX, 16 dinámicos de RX, y sin las optimizaciones en IRAM (en el S3, IRAM y DRAM comparten memoria; se recuperan ~18 KB de heap).
- Consola con pila de 3 KB e historial de 8 órdenes.
- Pila de la tarea de eventos del sistema a 3,5 KB: se desbordaba al terminar el escaneo del portal.

## Consecuencias

- Sin errores de pantalla.
- RAM interna libre medida (2026-12-07):
  - en uso normal con WiFi conectado: 90–100 KB;
  - con el portal abierto: ~63 KB.
- **El mínimo histórico (`min_internal`) baja a ~36 KB** durante el deslizamiento entre pantallas. En el arranque, a ~58 KB. Medida con la orden de consola `swipe` (2026-12-07):

  | Trozo | En vuelo | fps | Mínimo |
  |---|---|---|---|
  | 10 filas | 3 | 25–27 | ~36 KB |
  | 5 filas | 3 | 23–24 | ~49 KB |
  | 5 filas | 2 | 21–22 | ~57 KB |

  Se mantiene la configuración de 10 filas y 3 en vuelo. Los trozos solo explican una parte de la bajada: otra parte de la RAM interna se reserva durante el dibujo y no se ha identificado, porque `CONFIG_HEAP_TASK_TRACKING` bloqueaba el arranque. Con el usuario se enmendó REQ-SIS-38: ≥ 80 KB en reposo y ≥ 30 KB de mínimo, con TLS en PSRAM a partir de la fase 4.
- El `--wrap` depende del nombre `spi_bus_initialize` y de que el BSP cree el bus de la pantalla en `SPI2_HOST`. Si una versión futura del BSP permite configurar el tamaño de transferencia o la altura del búfer, `display_bus.c` sobra.
