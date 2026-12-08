# CLAUDE.md · CCXBot

**CCXBot** (ADR-004; el repo se llamó `nexo` hasta el 2026-12-08). Proyecto **personal y experimental**, en un repo público. Firmware para la placa **Waveshare ESP32-S3-Touch-AMOLED-1.75**: ESP32-S3R8, pantalla AMOLED redonda de 466×466, táctil, PMU, IMU, RTC, audio y microSD. Se desarrolla con **SDD spec-anchored**. Repos: desarrollo en `github.com/CCATRIX/CCXBot-dev` (privado) y releases en `github.com/CCATRIX/CCXBot` (público); ver «Repos y releases». Responder y documentar en español.

## Estado

Etapa 1 (sin backend). Base verificada (SPEC-001), colores aprobados (SPEC-002), núcleo (SPEC-003), cara (SPEC-004), presencia y modo noche (SPEC-005), clima (SPEC-006), pomodoro (SPEC-007) y vuelta a la cara (SPEC-008) implementados en la placa. OTA (fase 5) aplazada por el usuario (2026-12-07): se actualiza por USB; se especificará si se quiere distribuir el firmware. Interfaz en inglés; documentación en español.

## Reglas (ver `specs/SPEC-000-constitucion.md`)

- Flujo: **entender → spec en `specs/` (REQ/AC en EARS) → aprobación del usuario → implementar citando `REQ` → verificar (build, tests en host, log de la placa) → anotar en `docs/diario.md`**. Metodología completa en `docs/metodologia-sdd.md`.
- **No hay código ni configuración de firmware sin una spec «Aprobada».** Los borradores de spec y `docs/` sí se pueden escribir.
- Hardware solo a través del BSP o de `components/`. No hay GPIO ni direcciones I2C escritos en el código de aplicación.
- LVGL solo con `bsp_display_lock()`/`bsp_display_unlock()` fuera de su task. El bus I2C es único y se usa el handle del BSP.
- Secretos en NVS o `.env`, nunca en git.
- Cada opción de `sdkconfig.defaults` lleva un comentario con su porqué y su `REQ`.
- `docs/pendientes.md` es el índice vivo: actualizarlo al crear o cerrar una spec.
- Commit y push solo cuando el usuario lo pida.

## Stack (ADR-001)

ESP-IDF **v5.5.5** (en `~/esp/esp-idf`), BSP `waveshare/esp32_s3_touch_amoled_1_75` 3.0.x y LVGL 9.4. Lo que el BSP no cubre: `components/pmu` (driver mínimo propio del AXP2101, ADR-003) y `waveshare/qmi8658` (IMU).

```bash
. ~/esp/esp-idf/export.sh
idf.py set-target esp32s3        # solo la primera vez
idf.py build
idf.py -p /dev/ttyACM0 flash monitor
make -C tests/host               # tests en host de la lógica pura
```

## Visión

`docs/vision.md` ordena el proyecto: módulos, arquitectura (local / servicios públicos europeos / backend privado en GCP) y fases. Cada bloque se convierte en una spec; la spec manda sobre la visión.

## Hardware

Pines, direcciones I2C y peculiaridades en **`docs/hardware.md`**. Leerlo antes de tocar cualquier periférico. Lo más crítico:

- **Pantalla:** flush con coordenadas par/impar, gap de columna 6 y brillo por comando `0x51` (no hay PWM).
- **Batería:** el AXP2101 necesita `disableTSPinMeasure()`: según Waveshare, sin él la carga es anómala (sin comprobar, no hay batería).
- **Audio:** GPIO46 (amplificador) es del BSP.

## Repos y releases

- **`CCATRIX/CCXBot-dev`** (privado, remoto `origin`, rama local `main`): aquí va **todo el desarrollo**, commit a commit, hasta el próximo release. Es el historial completo.
- **`CCATRIX/CCXBot`** (público, remoto `publico`, rama local `publico`): **solo recibe releases**. Cada release es **un único commit** con el estado del repo de desarrollo en ese momento, más su tag `vX.Y.Z` y el release de GitHub con el firmware compilado. Entre releases no se toca.
- Publicar un release, solo cuando el usuario lo pida:
  1. Subir `PROJECT_VER` en `CMakeLists.txt` y anotar el release en el diario, en `main`, y hacer push a `origin`.
  2. Crear el commit único con el mismo árbol encima de la rama `publico`: `git commit-tree main^{tree} -p publico -m "CCXBot vX.Y.Z"`. Nunca se hace merge ni push de `main` al repo público, porque su historial no debe publicarse.
  3. Subirlo a una rama `release/vX.Y.Z` del repo público y entrar a `main` con un pull request (las reglas de `main` lo exigen: sin borrado, sin push forzado, historial lineal y PR con aprobación; el administrador puede saltarse la aprobación).
  4. Compilar desde un clon limpio del repo público, empaquetar (imagen completa, zip por partes con `flash_args`, instrucciones, licencias de terceros y `SHA256SUMS.txt`) y crear el release `vX.Y.Z` con `gh release create`.
- El autor de los commits es el correo noreply de GitHub (`user.email` local de este repo), nunca el personal.

Todo lo que llega al repo público es público. Fuera de git: `privado/` (la copia de la flash, que puede tener credenciales en NVS), `Photos-1-001/` (fotos personales), `repos-referencias/` y `Recursos/`. Nunca se publican recursos de otros autores sin licencia (las imágenes y sonidos del firmware original).

## Referencias (solo lectura, fuera de git)

`repos-referencias/` (repo oficial de Waveshare, esp32-s3-weather, robot-face, deskbot, serverMonitor) y `Recursos/` (esquemático, datasheet, TRM). Qué aprovechar de cada uno, licencias y commits: `docs/referencias.md`. **No se copia código de robot-face ni de serverMonitor, porque no tienen licencia.**

## Estructura

- `specs/`: SPEC-000 (constitución), SPEC-NNN.
- `docs/`: metodología, hardware, referencias, `adr/`, diario y pendientes.
- `main/` y `components/`: firmware (cuando haya specs aprobadas).
- `tests/host/`: tests de lógica pura en el host (cuando haga falta).
