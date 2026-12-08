# Referencias

Viven en local, fuera de git (ADR-002): `repos-referencias/` y `Recursos/`. Son **solo de lectura** (REQ-CON-08). Se copia código de ellas a mano, citando el origen y respetando su licencia (al copiar de un repo MIT o Apache-2.0, se conserva su aviso de copyright en la cabecera del fichero).

## Documentos (`Recursos/`)

| Fichero | Qué es |
|---|---|
| `ESP32-S3-Touch-AMOLED-1.75.pdf` | Esquemático de la placa (3 páginas, con la serigrafía de las dos caras). Es idéntico a `Schematic/` del repo oficial (mismo SHA-256, comprobado el 2026-12-08) |
| `esp32-s3_datasheet_en.pdf` | Datasheet del ESP32-S3 (v2.2): memorias, radios, consumos |
| `esp32-s3_technical_reference_manual_en.pdf` | TRM del ESP32-S3: periféricos y registros |

## Repos (`repos-referencias/`)

| Carpeta | Remoto | Commit | Stack | Licencia |
|---|---|---|---|---|
| `ESP32-S3-Touch-AMOLED-1.75` | `github.com/waveshareteam/ESP32-S3-Touch-AMOLED-1.75` | `5481619` (2026-11-20) | ESP-IDF 5.5/6.0 + BSP + LVGL 9.4; Arduino 3.3 + LVGL 8.4 | Apache-2.0 |
| `esp32-s3-weather` | `github.com/TheMonkeyz/esp32-s3-weather` | `59a02a8` (2026-10-08, v1.15.0) | ESP-IDF 5.5.4 + LVGL 9.2 + espforge | MIT |
| `esp32-robot-face` | `github.com/atq-ren/esp32-robot-face` | `62fa8b7` (2026-09-04) | ESP-IDF ≥5.5, sin LVGL | **Sin licencia**: solo para aprender, no se copia código |
| `deskbot` | `github.com/summer-exe/deskbot` | `4073116` (2026-12-07, WIP) | Arduino 3.3 (C++), misma placa | Apache-2.0 (conservar `NOTICE` y señalar los cambios) |
| `serverMonitor` | `github.com/VolosR/serverMonitor` | `869786e` (2026-06-17) | Arduino + Arduino_GFX + TFT_eSPI | **Sin licencia**: solo para aprender |

### ESP32-S3-Touch-AMOLED-1.75 (oficial de Waveshare): fuente principal

- `HARDWARE_REFERENCE.md` y `Schematic/`: la verdad del hardware.
- BSP `waveshare__esp32_s3_touch_amoled_1_75` en `firmware/brookesia/components/`. Es la misma que `waveshare/esp32_s3_touch_amoled_1_75` del Component Registry, que se origina en `github.com/waveshareteam/Waveshare-ESP32-components` (`bsp/esp32_s3_touch_amoled_1_75`).
- Ejemplos ESP-IDF en `examples/esp-idf/`:
  - `01_AXP2101`: PMU con XPowersLib. Llama a `disableTSPinMeasure()`; su comentario dice que sin él la carga es anómala.
  - `02_lvgl_demo_v9`: base de `sdkconfig.defaults` y del `idf_component.yml`.
  - `03_esp-brookesia`: UI de tipo móvil.
  - `04_Immersive_block`: IMU con LVGL.
  - `05_Spec_Analyzer`: micrófonos con FFT (esp-dsp).
- `firmware/brookesia`: firmware de fábrica (13 apps, Xiaozhi/esp-sr).
- `docs/troubleshooting.md` y `CHANGELOG.md`: problemas conocidos.
- Su CI (`.github/workflows/examples.yml`) compila los ejemplos con ESP-IDF v5.5.5 y v6.0.2; no los prueba en placa.

### esp32-s3-weather: patrones de producto maduros

Lo que se puede adoptar (copiado y adaptado, **sin depender de espforge**):

- `main/lvgl_mem.c`: heap de LVGL en PSRAM (`LV_USE_CUSTOM_MALLOC`) con reinicio controlado si se agota.
- La regla de `display_lock()` para cualquier llamada a LVGL fuera de su task.
- `partitions.csv` con dos slots OTA y partición `coredump`. `sdkconfig.defaults` con un comentario por opción (encaja con REQ-CON-06).
- El backoff de red (30 s, 1, 2, 5 y 10 min; 10 min ante HTTP 429).
- `tests/host/`: tests en C con gcc y ASan/UBSan contra shims de ESP-IDF.
- `tools/harness/`: consola de pruebas por USB con toques simulados y medidas de memoria y rendimiento.
- `web/emu/`: emulador WASM del firmware con LVGL (idea para más adelante).
- Lecciones de `CLAUDE.md` (sección "Bugs hit", líneas 131–407 en el commit `59a02a8`) y `docs/ARCHITECTURE.md`:
  - TinyTTF sin kerning: según su `CLAUDE.md`, el kerning consumía el 71 % del tiempo de render;
  - la ISR de esp_lcd fijada a un core;
  - stacks ajustados midiendo.
- Aprovisionamiento Wi-Fi (AP con portal cautivo y QR, DPP Easy Connect) y OTA con rollback: diseño de referencia, porque el código está en espforge.

Lo que no conviene adoptar: `ui.c` y `slide.c` monolíticos, los scripts solo para Windows y la zona horaria fija.

### esp32-robot-face: render sin LVGL

- `main/display.c`: CO5300 con render en bandas de 16 líneas en SRAM, doble buffer y DMA, redibujando solo las bandas que cambian (35–450 fps según su README; no lo hemos medido).
- `main/touch.c`: CST9217 con el arreglo del reloj I2C (la macro lo deja a 0 Hz, el driver lo rechaza, y lo fija a 400 kHz).
- El patrón de `config.h` como único sitio de parámetros.
- Motor de caras animadas (`bloub_*`), derivado de `jeremy-prt/bloub`.

### deskbot: robot de escritorio con voz en la misma placa (revisado el 2026-12-07)

Licencia que permite reutilizar, con atribución; al ser Arduino/C++, se reescribiría en ESP-IDF/C. Proyecto a medio hacer (marcado WIP), sin tests unitarios y con la zona horaria fijada a UTC+9 (`configTime(9 * 3600, …)` en `voice.h`).

- **Detector local de voz** (`voice_buddy/audio.h`): fondo adaptativo (sube despacio, baja deprisa) y umbral de 8× el fondo (~+18 dB) con 300 ms sostenidos. Referencia para afinar `margin_db` de la SPEC-005 (usamos +10 dB).
- **Ojos que se deslizan con la inclinación** (`face.h`, `struct Tilt`): acelerómetro para la inclinación y giroscopio para detectar movimiento, muelle amortiguado, zona muerta y nueva línea base al quedarse quieta. Candidato a enmienda de la SPEC-004 (requiere activar el giroscopio).
- **Cancelación de eco** con MIC3 del ES7210 como referencia del altavoz (TDM de 4 ranuras) y AEC de esp-sr. Necesario si hay voz.
- **Conversación por voz en tiempo real** (`voice.h`): conexión solo al detectar voz en local, cierre a los 15 s de silencio, 1,5 s de audio previo e interrupción. Usa Grok Voice; para el CCXBot se pensaría con Claude o con los modelos de Google (idea del usuario, 2026-12-07), en la etapa 2.
- **Canal de estado por ntfy** (`ntfy.h`): suscripción HTTPS a un tema. El usuario comprobó que el plan básico de ntfy.sh cuesta 5 USD/mes; ntfy es de código abierto y se puede alojar en el backend propio.
- **Hardware y CAD**: servos con PCA9685, batería de 3000 mAh, carga Qi, NFC, cuerpo y cabezas imprimibles.
- **No se usa:** las 12 poses de ojos (diseño de su autor; la cara del CCXBot es propia, SPEC-004) ni su relleno de polígonos sin LVGL.

### serverMonitor: casi nada reutilizable

- Es un sketch Arduino de demostración, con el SSID y la contraseña como constantes en el código (con valores de ejemplo), HTTP plano y un **RST de pantalla (GPIO2) que no coincide con el esquemático de esta placa** (el reset es el 39).
- Solo sirve como idea de UI con indicadores en arco.

## Firmware original de la placa (copia en `privado/backups/`)

- Sketch de Arduino/PlatformIO de autor desconocido. Lo comprobado en la copia de la flash (2026-12-08): LVGL 8 (rutas `.pio/libdeps/…/lvgl/src/core/lv_disp.c`), 3 sonidos WAV (cabeceras `WAVEfmt`) y ESP-NOW; «Creative Chance» solo aparece en los metadatos XMP de los sonidos. No se encontró rastro de SquareLine en el binario. Expresiones de ojos e IMU, vistos en la placa.
- **Sin licencia conocida:** sus imágenes y sonidos no se copian ni se publican. Las expresiones de CCXBot lo usan solo como referencia visual (fotos locales en `Photos-1-001/`, fuera de git) y se dibujan de nuevo.

## Terceros incluidos en el firmware (SPEC-003)

| Material | Origen | Licencia | Dónde |
|---|---|---|---|
| IBM Plex Sans Regular | github.com/IBM/plex (`packages/plex-sans`) | SIL OFL 1.1 | `main/fonts/` (convertida con `tools/fontgen.py`) |
| Space Grotesk Medium | github.com/floriankarsten/space-grotesk | SIL OFL 1.1 | `main/fonts/` |
| Tabla IANA → POSIX | github.com/nayarsystems/posix_tz_db, commit `93447c0` | MIT | `components/clock/tz_db.c` (generada con `tools/tzgen.py`) |
| Servidor DNS del portal cautivo | ESP-IDF v5.5.5, `examples/protocols/http_server/captive_portal` | Unlicense o CC0-1.0 | `components/dns_server/` |

## Organización waveshareteam (GitHub)

- `Waveshare-ESP32-components`: componentes del Registry (BSP, `esp_lcd_co5300`, `cst9217`, `qmi8658`…).
- `ESP32-S3-Touch-AMOLED-1.75C`: la variante "C". Hay que comprobar con el esquemático que no es la nuestra.
- Placas hermanas que sirven de referencia de drivers: AMOLED 1.43 (también 466×466), 1.8, 2.06, 1.32, 2.16 y ESP32-P4-Knob-Touch-AMOLED-1.75.
- `arduino-esp32-boards`: solo si algún día se usa Arduino.
