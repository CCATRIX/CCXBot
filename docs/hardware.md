# Hardware: Waveshare ESP32-S3-Touch-AMOLED-1.75

Esta es la referencia propia de CCXBot. Está destilada de `repos-referencias/ESP32-S3-Touch-AMOLED-1.75/HARDWARE_REFERENCE.md` (commit `5481619`), del BSP oficial y del esquemático (`Recursos/ESP32-S3-Touch-AMOLED-1.75.pdf`). Si hay discrepancia, manda el esquemático de la revisión de la placa.

## Variantes

| SKU | Variante | Diferencia |
|---|---|---|
| 31261 | Estándar | — |
| 31262 | -B | Con carcasa |
| 31264 | -G | GNSS LC76G (I2C 0x50 / 0x54, UART opcional por GPIO17/18, reset por TCA9554 P7) |

> **Placa del usuario (2026-12-06):** con carcasa y sin GNSS, así que es probablemente la -B (31262). `esptool`: ESP32-S3 QFN56 rev v0.2, PSRAM de 8 MB integrada, flash de 16 MB (ID 0x20/0x4018), cristal de 40 MHz. El `esptool` 4.7.0 de la distribución no trae el *stub* del S3, así que hay que usar `--no-stub` o el `esptool` de ESP-IDF.

## Resumen

| Bloque | Chip | Notas |
|---|---|---|
| SoC | ESP32-S3R8 | 2× Xtensa LX7 a 240 MHz, 512 KB SRAM, **8 MB PSRAM octal** (ocupa GPIO33–37), Wi-Fi b/g/n 2,4 GHz y BLE 5 |
| Flash | externa | **16 MB**, modo QIO |
| Pantalla | CO5300 AMOLED 1,75" | 466×466, RGB565, QSPI. **No tiene backlight por GPIO**: el brillo se fija con el comando `0x51` |
| Táctil | CST9217 | I2C 0x5A, INT GPIO11, RST GPIO40 |
| PMU | AXP2101 | I2C 0x34. Gestiona la carga de la LiPo de una celda (MX1.25) y el botón PWR. IRQ por TCA9554 P5 |
| IMU | QMI8658 | I2C 0x6B. INT2 en GPIO21; INT1 por TCA9554 P6 |
| RTC | PCF85063 | I2C 0x51. INT por TCA9554 P3 |
| Expansor | TCA9554 | I2C 0x20 |
| Audio salida | ES8311 + NS4150B | I2C 0x18. Altavoz por MX1.25. Amplificador en GPIO46 (gestionado por el BSP) |
| Audio entrada | ES7210 | I2C 0x40. MIC1 y MIC2 son los micrófonos de la placa, MIC3 es la referencia para AEC, MIC4 no está conectado |
| microSD | SDMMC 1-bit | CMD 1, CLK 2, D0 3 (D3/CS 41 cableado pero sin usar). Sin detección de tarjeta |
| USB | USB-C nativo | D- GPIO19, D+ GPIO20 (USB Serial/JTAG para flashear y para la consola) |
| Botones | BOOT y PWR | BOOT = GPIO0 (nivel bajo = pulsado). PWR va por el AXP2101 y se lee en TCA9554 P4 (nivel alto = pulsado) |

## Mapa de GPIO

| GPIO | Uso | GPIO | Uso |
|---:|---|---:|---|
| 0 | BOOT (strap) | 21 | QMI8658 INT2 |
| 1 | SD CMD | 38 | LCD PCLK |
| 2 | SD CLK | 39 | LCD RST |
| 3 | SD D0 | 40 | TP RST |
| 4–7 | LCD QSPI D0–D3 | 41 | SD D3/CS (sin usar) |
| 8 | I2S DOUT → ES8311 | 42 | I2S MCLK |
| 9 | I2S BCLK | 43 | U0TXD (cabecera) |
| 10 | I2S DIN ← ES7210 | 44 | U0RXD (cabecera) |
| 11 | TP INT | 45 | I2S WS/LRCK |
| 12 | LCD CS | 46 | PA_CTRL (amplificador) |
| 13 | LCD TE (sin usar en el BSP) | 19/20 | USB D-/D+ |
| 14 | I2C SCL | 16, 17, 18 | **Libres** (cabecera H2; 17/18 pueden ir al GNSS en la -G) |
| 15 | I2C SDA | | |

**Cabecera H2:** 1 VBUS · 2 GND · 3 3V3 · 4 GPIO44/RX · 5 GPIO43/TX · 6 GPIO17 · 7 GPIO18 · 8 GPIO16. Lógica a 3,3 V; **ninguna entrada tolera 5 V**.

## Bus I2C (único, compartido)

SCL GPIO14 y SDA GPIO15, a 400 kHz en el BSP (con el GNSS de la -G conviene bajar a 100 kHz). **Se inicializa una sola vez** y su handle se reutiliza (en el BSP, `bsp_i2c_get_handle()`).

| 7 bits | Dispositivo |
|---:|---|
| 0x18 | ES8311 |
| 0x20 | TCA9554 |
| 0x34 | AXP2101 |
| 0x40 | ES7210 |
| 0x51 | PCF85063 |
| 0x5A | CST9217 |
| 0x6B | QMI8658 |
| 0x50 / 0x54 | LC76G (solo -G) |

Algunas cabeceras de `esp_codec_dev` usan direcciones de 8 bits: 0x30 para el ES8311 y 0x80 para el ES7210. No hay que pasarlas a APIs que esperan 7 bits.

## TCA9554

| Pin | Señal | Dirección |
|---|---|---|
| P0–P2 | Libres (puntos de prueba) | — |
| P3 | RTC_INT | Entrada |
| P4 | SYS_OUT (botón PWR) | Entrada |
| P5 | AXP_IRQ | Entrada |
| P6 | QMI_INT1 | Entrada |
| P7 | GPS_RST (-G) | Salida |

## I2S

MCLK 42 · BCLK 9 · WS 45 · DOUT 8 · DIN 10. El perfil de voz del BSP es de 24 kHz y 16 bits, con TX en I2S estándar y RX en TDM de 4 slots (MCLK ×256). **El orden de los slots en RX es MIC1, MIC3 (referencia), MIC2, MIC4**: hay que usar las máscaras del BSP y no suponer el orden físico.

## Peculiaridades conocidas (no repetir errores)

1. **Coordenadas pares en el CO5300:** cada flush debe empezar en coordenada par y terminar en impar, según las referencias. El BSP lo resuelve con un callback *rounder* (`rounder_event_cb`); si el driver es propio, hay que replicarlo.
2. **Gap de columna 6:** el BSP llama a `esp_lcd_panel_set_gap(panel, 0x06, 0)`. Según las referencias, sin él la imagen sale desplazada; no lo hemos probado sin él en la orientación de fábrica.
3. **Brillo:** `bsp_display_brightness_set(0..100)` (comando `0x51`). No hay PWM.
4. **AXP2101 sin termistor:** hay que llamar a `disableTSPinMeasure()`. Según el comentario de Waveshare en `examples/esp-idf/01_AXP2101/main/port_axp2101.cpp`, si no, la carga es anómala («abnormal charging»). No lo hemos comprobado: aún no hay batería.
5. **El BSP no cubre el IMU, los botones ni la PMU:** `BSP_CAPS_IMU=0` y `BSP_CAPS_BUTTONS=0` (comprobado en su cabecera). El IMU y la PMU van con drivers mínimos propios (ADR-007 y ADR-003).
6. **GPIO46 (amplificador):** no tocarlo a mano, porque lo gestiona el ciclo de vida de los códecs del BSP. Solo un dueño del audio a la vez.
7. **LVGL no es thread-safe:** toda llamada fuera de su task va con el lock (`bsp_display_lock()`/`bsp_display_unlock()`).
8. **Reloj I2C a 0 Hz:** algunas macros de `esp_lcd_touch` dejan `scl_speed_hz=0` con `i2c_master`. robot-face lo parchea a mano. Hay que comprobarlo si se crea el táctil fuera del BSP.
9. **Cuidado con el `pin_config.h` de Arduino del repo oficial:** tiene dos bloques de pines I2S. El primero define `I2S_MCK_IO 16`, pero MCLK es el 42; ningún ejemplo usa esa definición. En el segundo, `DOPIN` y `DIPIN` tienen los nombres cruzados (`DOPIN 10`, `DIPIN 8`), y `08_ES8311.ino` los pasa también cruzados a `setPins`, así que el ejemplo funciona. Son nombres confusos y una definición sin usar, no fallos de los ejemplos. La fuente de los pines es el BSP y el esquemático.
10. **`01_AXP2101/sdkconfig.defaults` mal escrito:** sus `CONFIG_PMU_I2C_SCL 7` y `CONFIG_PMU_I2C_SDA 8` no llevan `=`, así que no se aplican y quedan los valores por defecto de su `Kconfig` (14 y 15), que son los correctos.
11. **"Detected size(16384k) smaller…":** según `docs/troubleshooting.md` del repo oficial, la imagen se compiló para una flash mayor que la de 16 MB. Hay que revisar `CONFIG_ESPTOOLPY_FLASHSIZE`.
12. **`bsp_display_lock(0)` no espera:** en `esp_lvgl_adapter`, 0 = sin espera; solo un negativo espera siempre. Se usa `CCX_DISPLAY_LOCK_WAIT_FOREVER` y se comprueba el retorno. Sin eso, la interfaz choca con la tarea de LVGL y salta el watchdog (incidente del 2026-12-06).
13. **serverMonitor usa RST = GPIO2** para la pantalla. No coincide con esta placa: según el esquemático, el GPIO2 es SD CLK y el reset de la pantalla es el 39.

## Consumo (datasheet ESP32-S3 v2.2, tabla de modos de bajo consumo)

- Light-sleep: unos 240 µA, más unos 140 µA de la PSRAM octal.
- Deep-sleep: 7–8 µA (18 µA con el ULP activo).
- Apagado: 1 µA.

Estas cifras son del SoC solo; el consumo de la placa (pantalla, PMU, códecs) está pendiente de medir.
