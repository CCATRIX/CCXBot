# Pendientes

Índice vivo. Se actualiza al crear o cerrar una spec.

## Specs

| Spec | Estado | Siguiente paso |
|---|---|---|
| SPEC-000 Constitución | Aprobada (2026-12-06) | — |
| SPEC-002 Identidad visual (colores y contraste) | Aprobada (2026-12-06) | Implementada en `main/theme.h`. Enmienda 1 (tonos cielo y hielo para el tiempo, 2026-12-07): visto bueno del usuario |
| SPEC-001 Entorno y placa | Verificada en placa (2026-12-06) | AC-BAS-08 con batería, cuando se conecte una LiPo |
| SPEC-003 Núcleo del sistema (ajustes, navegación, WiFi, hora, notificaciones) | Aprobada; implementada y verificada en parte en la placa (2026-12-07) | Pendiente: router apagado (AC-SIS-10) y repetir con el portal cargado en el móvil la medida del mínimo en configuración (≥ 15 KB; hubo un pico de ~9 KB) |
| SPEC-004 Cara y expresiones | Implementada y verificada en la placa, con las enmiendas 1 (ojos vivos) y 2 (pantalla girada 90°) (2026-12-07): hoja aprobada, orientación (AC-CAR-12), 37 fps (AC-CAR-07) y 30 min de memoria (AC-CAR-08) | Revisión visual de las expresiones por el usuario (AC-CAR-02..06) |
| SPEC-005 Presencia, apagado por inactividad y modo noche | Aprobada e implementada (2026-12-07); verificada en la placa: apagado, despertar por notificación, toque y consola, franja nocturna, memoria | Enmienda 1 (el sonido no mantiene encendida, por la tele) implementada y probada con la tele (AC-PRE-10). Enmienda 2 (de noche el sonido no despierta) implementada y verificada en la placa (AC-PRE-11, 2026-12-08). Usuario: despertar hablando (AC-PRE-03) y cogiéndola (AC-PRE-04), y afinar la sensibilidad con `presence meter on`. Pendiente: ajustes desde la pantalla o el portal |
| SPEC-006 Clima: pronóstico (MET Norway) y avisos (Meteoalarm) | Aprobada por orden del usuario e implementada (2026-12-07); verificada en la placa salvo lo que pide su mirada | Revisión del usuario: decisiones de la spec (zona de avisos a mano, país por zona horaria, severidad → prioridad), pantallas Ahora y Días en la placa (AC-CLI-06) e iconos de lluvia, nieve y tormenta (aún no vistos con datos reales). Enmienda 2 (más color: luna naranja claro, lluvia cielo, nieve hielo, temperatura por franja): visto bueno del usuario (2026-12-07). Pendiente: configurar la ubicación desde el portal o la pantalla |

## Preguntas abiertas

- [x] Variante: **sin GNSS** (ni antena ni LC76G en la etiqueta) y con carcasa, así que es probablemente la **-B (31262)**. Leído con `esptool` el 2026-12-06: ESP32-S3 (QFN56) rev v0.2, PSRAM de 8 MB integrada, flash de 16 MB (fabricante 0x20, dispositivo 0x4018). El escaneo I2C esperado son las 7 direcciones sin 0x50/0x54.
- [x] Batería: **no conectada** (el conector BAT está libre; el SPK tiene altavoz, confirmado por el usuario el 2026-12-06). AC-BAS-08 se verifica solo con VBUS hasta que se conecte una LiPo.
- [x] Copia de la flash original (no es la de fábrica): `privado/backups/flash-inicial-2026-12-06.bin` (ver diario).
- [x] En el Registry no hay una versión publicada y mantenida de XPowersLib (solo una subida de terceros sin versiones), así que se usa un driver mínimo propio (ADR-003, aprobada por el usuario el 2026-12-06).
- [x] **Funcionalidades del producto:** ordenadas en `docs/vision.md` (2026-12-06). Cada una tendrá su spec y su área de IDs.

## Plan

Ver `docs/vision.md`: etapa 1 (fases 0–5, sin backend) y después etapa 2 (backend en GCP). Hechas la fase 1 (SPEC-003), la fase 2 (SPEC-004 y SPEC-005) y la fase 4 (SPEC-006, clima, adelantada por el usuario). Hecha también la SPEC-005, que cierra la fase 2, y la fase 3 (SPEC-007, pomodoro). **OTA (fase 5) aplazada** por decisión del usuario (2026-12-07): de momento se actualiza por USB, y la spec se escribirá solo si se quiere distribuir el firmware o actualizar sin cable. Las particiones A/B ya están listas, así que aplazarla no cuesta nada.

## Próximas specs

- [x] SPEC-007 Pomodoro (fase 3): aprobada e implementada (2026-12-07). El usuario confirma el funcionamiento y el anillo fino. Falta ver el fin de un pomodoro real de 25 min (cara, tonos, descanso) y la prueba de 30 min.
- [x] SPEC-008 Volver a la cara tras 60 s sin tocar: aprobada e implementada (2026-12-07). Falta que el usuario lo compruebe desde Ajustes y el centro de notificaciones.
- [x] Riesgo de RAM (mínimo de 28,6 KB al guardar una notificación durante una descarga TLS): corregido el 2026-12-07 moviendo a PSRAM el búfer de guardado de `notify.c` (35,6 KB de RAM interna). Medido en la placa: reposo 106,7 KB y mínimo de 67,2 KB con las descargas TLS (antes 70,6 y 30,5 KB).
- [ ] `tools/facesheet.py` dibuja los párpados inclinados de los dos ojos hacia el mismo lado (`sad`, `focused`); en la placa salen bien reflejados.

- [x] SPEC-005 Presencia, apagado por inactividad y modo noche: **aprobada e implementada (2026-12-07)**, `specs/SPEC-005-presencia-y-noche.md`.
- [x] Cara y expresiones: **SPEC-004 aprobada (2026-12-07)**. No se copian las imágenes ni los sonidos del firmware original; las expresiones se rediseñan y el sonido de mareo se genera en el firmware.
- [x] Licencia: MIT (2026-12-06). Repo público desde el 2026-12-08 (`CCATRIX/CCXBot`, solo releases).

## Nombre (ADR-004: CCXBot)

- [x] Repo renombrado en GitHub a `CCATRIX/CCXBot` por el usuario (2026-12-08); remoto local, User-Agent del clima, README y CLAUDE.md actualizados.
- [ ] Renombrar la carpeta local `nexo` → `ccxbot`.
- [x] Dos repos (2026-12-08): el desarrollo va a `CCATRIX/CCXBot-dev` (privado, historial completo) y `CCATRIX/CCXBot` (público desde el 2026-12-08) solo recibe releases, un único commit por release (procedimiento en `CLAUDE.md`, «Repos y releases»).
- [ ] Release **v0.2.1** (2026-12-08, solo documentación: revisión de afirmaciones): PR y release en preparación.
- [x] Release **v0.2.0** publicado en `CCATRIX/CCXBot` (2026-12-08): imagen completa, zip por partes, licencias y sumas SHA-256. Reglas de la rama `main` del público y topics puestos.
- [x] Firmware: `project(ccxbot)` y texto «CCXBot» en pantalla (REQ-SIS-01). Comentarios y documentos renombrados a CCXBot el 2026-12-08; `nexo` queda solo en lo histórico (la carpeta local sigue siendo `nexo`).
- [ ] Palabra de activación por voz (apodo corto), en la spec del asistente.

## Ideas para más adelante (sin spec todavía)

- `tools/trazabilidad.py`: cruzar los REQ de las specs con las citas en el código y la configuración (deriva).
- Harness automático por consola serie para verificar los AC en la placa (inspirado en `esp32-s3-weather/tools/harness`). Hoy hay consola de pruebas (`main/console.c`), pero no un harness que la recorra solo.
- [x] Tests en host para la lógica pura (`tests/host/`): hechos desde la SPEC-003.
- Aprovisionamiento Wi-Fi y OTA con rollback (diseño de referencia en weather).
- **Conversación por voz** con Claude o con los modelos de Google (idea del usuario, 2026-12-07; ahora no se hará). Referencia: `deskbot` (detección local de voz, conexión solo cuando se habla, cancelación de eco con MIC3). Requiere decidir sobre privacidad, porque el audio saldría de la placa (hoy REQ-PRE-05 lo prohíbe), y sobre el coste.
- **Notificaciones desde fuera** (móvil o scripts): ntfy.sh cuesta 5 USD/mes en su plan básico (usuario, 2026-12-07); alternativa: ntfy propio en el backend de la etapa 2.
- [x] **Ojos que siguen la inclinación**: enmienda 3 de la SPEC-004, aprobada e implementada (2026-12-07).
- **Distinguir voz de música** para la presencia (pregunta del usuario, 2026-12-07): ESP-SR VAD o rasgos propios (modulación de ~4 Hz, pausas, flujo espectral). Medir antes qué sonidos provocan las detecciones. Sería una enmienda de la SPEC-005.
