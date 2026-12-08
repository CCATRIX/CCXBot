# SPEC-001 · Entorno de desarrollo y verificación de la placa

Estado: Verificada en placa (2026-12-06)
Implementación: `CMakeLists.txt`, `main/main.c`, `main/board_check.c`, `main/config.h`, `main/idf_component.yml`, `components/pmu/` · Configuración: `sdkconfig.defaults`, `partitions.csv`

## Contexto

- **Equipo:** Linux, solo con `/usr/bin/esptool`. **ESP-IDF no está instalado** y la placa no estaba conectada el 2026-12-06.
- **Hardware:** ver `docs/hardware.md`.
- **Stack decidido** (ADR-001): ESP-IDF 5.5.x, BSP oficial `waveshare/esp32_s3_touch_amoled_1_75` y LVGL 9.4.
- **Validación de la referencia oficial:** la CI del repo de Waveshare compila sus ejemplos con ESP-IDF **v5.5.5** y v6.0.2 (`.github/workflows/examples.yml`; compila, no prueba en placa). Según su README, el firmware de fábrica (Brookesia) se mantiene con la v5.5.4.
- **Lo que el BSP deja fuera:** la PMU (AXP2101) y el IMU. El ejemplo `01_AXP2101` usa una copia local de XPowersLib.

Antes de especificar ninguna funcionalidad del producto hace falta una base que compile, flashee y demuestre que cada periférico responde. Esta spec es esa base y la primera evidencia de verificación.

## Requisitos

### Entorno

- **REQ-BAS-01:** el entorno de desarrollo debe usar ESP-IDF **v5.5.5**, instalado en `~/esp/esp-idf` solo para el target `esp32s3`. La versión exacta queda anotada en `README.md`.
- **REQ-BAS-02:** el proyecto debe compilar con `idf.py build` desde la raíz del repo, con target `esp32s3` y sin avisos propios.
- **REQ-BAS-03:** las dependencias deben declararse en `main/idf_component.yml`:
  - `waveshare/esp32_s3_touch_amoled_1_75` en la serie 3.0.x;
  - `lvgl/lvgl` 9.4.\*;
  - ~~XPowersLib, para la PMU~~ (2026-12-06): sustituida por el driver mínimo propio `components/pmu`, porque en el Registry no hay una versión publicada y mantenida de XPowersLib, solo una subida de terceros sin versiones (ADR-003).
  
  El `dependencies.lock` resultante se versiona.

### Configuración

- **REQ-BAS-04:** `sdkconfig.defaults` debe fijar, con un comentario por opción:
  - flash QIO de 16 MB;
  - PSRAM octal a 80 MHz;
  - CPU a 240 MHz;
  - `FREERTOS_HZ=1000`;
  - tabla de particiones propia;
  - caché de instrucciones de 32 KB y de datos de 64 KB con líneas de 64 B;
  - `LV_OS_FREERTOS`;
  - consola por USB Serial/JTAG;
  - core dump a flash.
  
  La base es `02_lvgl_demo_v9`, sin sus demos de LVGL.
- **REQ-BAS-05:** `partitions.csv` debe reservar `nvs`, `otadata`, `phy_init`, dos slots de aplicación `ota_0` y `ota_1` de 4 MB cada uno, una partición `storage` para datos (FAT o LittleFS, tipo a decidir en su spec) y una partición `coredump` de 128 KB, todo dentro de los 16 MB. Así queda preparada la OTA futura sin tener que reparticionar (REQ-CON-10).

### Arranque y periféricos

- **REQ-BAS-06:** cuando la placa arranque, el firmware debe escribir en el log:
  - la versión de ESP-IDF;
  - la versión del firmware;
  - el tamaño de la flash;
  - la PSRAM detectada;
  - el heap interno y la PSRAM libres.
- **REQ-BAS-07:** cuando la placa arranque, el firmware debe escanear el bus I2C compartido (handle del BSP) y registrar cada dirección que responda. Si falta alguna de las esperadas (0x18, 0x20, 0x34, 0x40, 0x51, 0x5A, 0x6B), entonces debe registrar un aviso con el nombre del dispositivo que falta.
- **REQ-BAS-08:** cuando la placa arranque, el firmware debe inicializar la pantalla y el táctil con el BSP y mostrar en LVGL un texto centrado «nexo» con la versión del firmware.
- **REQ-BAS-09:** cuando el usuario toque la pantalla, el firmware debe registrar las coordenadas en el log y dar una respuesta visual: un punto o un contador de toques.
- **REQ-BAS-10:** cuando la placa arranque, el firmware debe inicializar el AXP2101 con `disableTSPinMeasure()` y registrar cada 10 s:
  - la presencia de VBUS;
  - si hay batería conectada;
  - la tensión de la batería en mV;
  - el porcentaje;
  - el estado de carga.
- **REQ-BAS-11:** cuando se pulse el botón BOOT (GPIO0), el firmware debe registrarlo en el log y cambiar el brillo de la pantalla en ciclo: 100, 50 y 10 %.

## Decisiones

- ADR-001: stack base (ESP-IDF + BSP oficial + LVGL 9.4).
- ADR-002: referencias fuera de git.
- ADR-003: driver mínimo propio del AXP2101 (enmienda la REQ-BAS-03).

## Criterios de aceptación

| ID | Criterio | Comprobación |
|---|---|---|
| AC-BAS-01 | `idf.py --version` devuelve v5.5.5 | Comando |
| AC-BAS-02 | `idf.py build` termina sin errores ni avisos en `main/` y `components/` | Build |
| AC-BAS-03 | `dependencies.lock` existe con el BSP 3.0.x y LVGL 9.4.x | Revisión del fichero |
| AC-BAS-04 | El log de arranque muestra flash de 16 MB y PSRAM de 8 MB | Log serie |
| AC-BAS-05 | El escaneo I2C muestra las 7 direcciones esperadas y ningún aviso | Log serie |
| AC-BAS-06 | Se ve «nexo» y la versión centrados en la pantalla, sin desplazamiento ni corrupción en los bordes | Observación en la placa, con foto opcional |
| AC-BAS-07 | Un toque produce un log con coordenadas coherentes (centro ≈ 233,233) y la respuesta visual | Log y observación |
| AC-BAS-08 | Con USB conectado, el log de la PMU muestra VBUS=1. Con batería, también la tensión, el porcentaje y el estado de carga | Log serie |
| AC-BAS-09 | BOOT cambia el brillo en el ciclo 100, 50 y 10 % | Observación |
| AC-BAS-10 | Tras 10 min encendida no hay reinicios ni avisos del watchdog, y el heap libre se mantiene estable (±5 %) | Log serie |

## Enmiendas

- 2026-12-06: al aprobarse la SPEC-003, la interfaz de demostración de esta spec queda sustituida. La evidencia de esta spec se conserva.
  - REQ-BAS-08 (texto «nexo»): sustituida por REQ-SIS-01 y REQ-SIS-09.
  - REQ-BAS-09 (punto al tocar): sustituida por la navegación de la SPEC-003.
  - REQ-BAS-10 (log de la PMU cada 10 s): sustituida por REQ-SIS-26 y REQ-SIS-27.
  - REQ-BAS-11 (ciclo de brillo con BOOT): sustituida por REQ-SIS-15.

## Pendientes

- ~~Confirmar la variante de la placa~~ (2026-12-06): probablemente -B (con carcasa y sin GNSS; deducido, no hay SKU a la vista). Ver `docs/pendientes.md`.
- AC-BAS-08 con batería: cuando se conecte una LiPo.
- El usuario tiene que pertenecer al grupo `dialout` para acceder a `/dev/ttyACM0`.

## Trazabilidad

AC-BAS-10 (estabilidad), 2026-12-06: 10 min (61 lecturas) sin reinicios ni watchdog. El heap interno pasa de 262 807 B a 254 739 B (−3,1 %, dentro del ±5 %) en un único escalón a los ~290 s y después se mantiene plano 35 lecturas seguidas. `min_internal` se mantiene constante (181 416 B). Es una reserva puntual, no una fuga. ✔


| REQ | Código / configuración | AC | Evidencia |
|---|---|---|---|
| REQ-BAS-01 | `README.md` | AC-BAS-01 | ✔ 2026-12-06: `idf.py --version` → v5.5.5 |
| REQ-BAS-02 | `CMakeLists.txt` | AC-BAS-02 | ✔ 2026-12-06: build correcto, 0 avisos |
| REQ-BAS-03 | `main/idf_component.yml`, `dependencies.lock` | AC-BAS-03 | ✔ 2026-12-06: BSP 3.0.2, LVGL 9.4.0 |
| REQ-BAS-04 | `sdkconfig.defaults` | AC-BAS-04 | ✔ 2026-12-06: flash de 16 MB en QIO a 80 MHz, PSRAM octal de 8 MB, CPU a 240 MHz |
| REQ-BAS-05 | `partitions.csv` | AC-BAS-04 | ✔ 2026-12-06: tabla con ota_0/ota_1 de 4 MB, storage y coredump leída por el bootloader |
| REQ-BAS-06 | `main/board_check.c` | AC-BAS-04, AC-BAS-10 | ✔ 2026-12-06: log `firmware nexo 0.1.0 (ESP-IDF v5.5.5)`, `flash 16 MB, PSRAM 8 MB` |
| REQ-BAS-07 | `main/board_check.c` | AC-BAS-05 | ✔ 2026-12-06: `7 devices, 0 expected missing` |
| REQ-BAS-08 | `main/main.c` | AC-BAS-06 | ✔ 2026-12-06: el usuario ve «nexo» y «v0.1.0» centrados y sin defectos |
| REQ-BAS-09 | `main/main.c` | AC-BAS-07 | ✔ 2026-12-06: 55 toques en el log con coordenadas por toda la pantalla; el usuario confirma el punto y el contador |
| REQ-BAS-10 | `components/pmu/`, `main/main.c` | AC-BAS-08 | ✔ 2026-12-06 (solo VBUS, sin batería): vbus=1 a 5087–5090 mV, vsys 3750 mV |
| REQ-BAS-11 | `main/main.c` | AC-BAS-09 | ✔ 2026-12-06: ciclo de brillo 50, 10, 100 % en el log, confirmado por el usuario |
