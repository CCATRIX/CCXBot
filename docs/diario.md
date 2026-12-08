# Diario

Registro de lo que se hizo, cuándo, en qué entorno o placa y con qué resultado. Las entradas más recientes van arriba.

## 2026-12-08 · Release v0.2.1 (solo documentación)

- Pedido por el usuario para llevar al repo público la revisión de afirmaciones del mismo día: README y documentación corregidos.
- `PROJECT_VER` 0.2.0 → 0.2.1. El firmware no cambia de funcionalidad: solo cambia el número de versión.
- Procedimiento de `CLAUDE.md`, «Repos y releases»: commit único con `commit-tree`, rama `release/v0.2.1`, PR al `main` público, compilación desde un clon limpio y release con los paquetes.

## 2026-12-08 · Revisión de afirmaciones sin comprobar

- A petición del usuario se revisaron la documentación y el borrador del artículo, buscando afirmaciones no comprobadas:
  - **Comprobado y se mantiene:** las licencias de las referencias (deskbot Apache-2.0, esp32-s3-weather MIT, el repo y el BSP de Waveshare Apache-2.0, y robot-face y serverMonitor sin licencia); LVGL 8.4 en los ejemplos de Arduino; el comentario de Arduino_GFX «CO5300 does not support rotation»; y que Easy Connect necesita Android 10 o superior (documentación de Android).
  - **Matizado:**
    - la CI de Waveshare compila los ejemplos con ESP-IDF v5.5.5 y v6.0.2, pero no los «valida» en placa (ADR-001);
    - la causa del `DMA TX underflow` queda como hipótesis (ADR-006);
    - lo del `disableTSPinMeasure()` del AXP2101 se atribuye al comentario de Waveshare y queda sin comprobar, porque no hay batería (`hardware.md` y `CLAUDE.md`);
    - el reset de serverMonitor «no coincide» con el esquemático, en lugar de ser «incorrecto».
- **README y specs** (segunda pasada):
  - **comprobado:**
    - el estrato 1 de los servidores NTP del ROA, consultado de nuevo;
    - los contrastes de la SPEC-002, recalculados (4,09, 9,22 y 15,98);
    - la v5.5.4 del firmware de fábrica, según el README de Waveshare;
  - **matizado:**
    - «el negro de la AMOLED no gasta» pasa a «el negro es el píxel apagado» en los dos README;
    - «valida» pasa a «compila» y XPowersLib pasa a «sin versión publicada y mantenida» en la SPEC-001;
    - Easy Connect, con su fuente, en la SPEC-003;
    - en la SPEC-004, el firmware original pasa a ser «de autor desconocido y sin licencia conocida», y la franja verde queda sin causa aislada, con la cita de Arduino_GFX.

- **Revisión completa** (tercera pasada, a petición del usuario): `vision.md`, `referencias.md`, `hardware.md`, `metodologia-sdd.md`, `pendientes.md`, todas las ADR, todas las specs, `CLAUDE.md`, los README y este diario.
  - **Comprobado y se mantiene:**
    - con fuentes o en el código: la licencia y los números de deskbot, los de weather y robot-face, las 13 apps de Brookesia, el SHA-256 del esquemático, la versión 2.2 del datasheet, los consumos en reposo, los registros del QMI8658 y el AXP2101, y el comando 0x3A en el init del BSP;
    - las condiciones de MET Norway (`TermsOfService` y `HowTO`);
    - que Google retiró Cloud IoT Core el 2023-08-16;
    - que `airqualityforecast` solo cubre Noruega;
    - las placas hermanas de waveshareteam (la 1.43 es de 466×466);
    - todos los contrastes y RGB565 de la SPEC-002, recalculados.
  - **Corregido:**
    - el pronóstico llega a unos 9,5 días y no a 10;
    - weather iba a ~10 fps y no a 10–15;
    - la zona horaria de deskbot es UTC+9 (no consta que sea Corea);
    - serverMonitor lleva credenciales de ejemplo;
    - del firmware original: no hay rastro de SquareLine ni de un logo «Creative Chance» en el binario, y sus 3 sonidos son WAV (`robot-noises…mp3` es solo el nombre de origen en sus metadatos);
    - la variante -B es probable, no confirmada;
    - el consumo del negro de la AMOLED no se ha medido;
    - el tono naranja se eligió a ojo;
    - la protección AMOLED está en la spec, sin medir;
    - la batería está sin probar;
    - el coste de memoria de Bluetooth no se ha medido;
    - «no hemos encontrado» fuentes de avisos fuera de Europa;
    - las explicaciones sin aislar quedan como hipótesis: el `DMA TX underflow`, la RAM fija tras el giro (también en la entrada «SPEC-004 enmiendas 1 y 2» de este diario) y la primera lectura de VSYS a 0 mV;
    - datos desactualizados: el repo ya es público, son 5 referencias, el IMU y la PMU usan drivers propios, los tests en host están hechos y la SPEC-000 está aprobada.

## 2026-12-08 · Corrección sobre el `pin_config.h` de Arduino

- Revisado al preparar un artículo: el `pin_config.h` de los ejemplos de Arduino del repo oficial no tiene errores que afecten a los ejemplos. La definición `I2S_MCK_IO 16` no se usa, y los nombres cruzados de `DOPIN`/`DIPIN` se pasan también cruzados a `setPins` en `08_ES8311.ino`, así que el audio funciona.
- Corregidos `docs/hardware.md` (punto 9) y ADR-001: ya no se presenta como un motivo para descartar Arduino.

## 2026-12-08 · Repo público, release v0.2.0 y flujo de releases

- **Dos repos** (decisión del usuario): el repo con historial se renombró a `CCATRIX/CCXBot-dev` (privado), y `CCATRIX/CCXBot` se creó de nuevo con un único commit del estado actual. Así el historial no se publica: tenía datos que no debían publicarse (metadatos de fotos y referencias privadas). El autor de los commits pasa a ser el correo noreply de GitHub.
- **Auditoría antes de publicar:**
  - sin secretos, correos ni MAC, ni en el árbol ni en los binarios;
  - imágenes sin EXIF;
  - nada de `privado/`, fotos personales ni referencias;
  - licencias de terceros en orden.
- **Público** desde el 2026-12-08, con topics (`esp32-s3`, `esp-idf`, `lvgl`, `amoled`, `waveshare`, `desk-robot`, `firmware`, `pomodoro`, `weather`, `robot-face`).
- **Reglas de `main` en el público** (el usuario eligió «con pull requests»):
  - un ruleset sin excepciones: no se puede borrar, no admite push forzado e historial lineal;
  - otro que exige PR con una aprobación y conversaciones resueltas, que el administrador puede saltarse;
  - merge solo por squash o rebase, y la rama se borra al hacer el merge.
- **Release v0.2.0:** compilado desde un clon limpio del repo público (commit `351ac7d`). No hay rutas ni datos personales en los binarios. Incluye:
  - `ccxbot-v0.2.0-full.bin`, la imagen en `0x0` para la primera instalación;
  - `ccxbot-v0.2.0.zip`, las partes con `flash_args` para actualizar, instrucciones en español e inglés y las licencias de terceros;
  - `SHA256SUMS.txt`.

  La imagen completa rellena con `0xFF` la zona NVS, así que borra los ajustes; por partes se conservan. Se comprobó byte a byte.
- **Flujo a partir de ahora:** todo el desarrollo va a `CCXBot-dev`. El público solo se actualiza al publicar un release, con un único commit encima del anterior (procedimiento en `CLAUDE.md`, «Repos y releases»). En local, `main` sigue a `CCXBot-dev` (`origin`) y la rama `publico` sigue a `CCXBot` (`publico`).

## 2026-12-08 · SPEC-005 enmienda 2: de noche el sonido no despierta, y capturas para el README

- **Motivo:** de noche, la tele encendía la pantalla apagada cada pocos minutos (10 apagados y 10 encendidos). El usuario aprobó la opción 1: dentro de la franja nocturna, el sonido no enciende (REQ-PRE-04c).
- **Implementación:** `pres_sm_presence` ignora el sonido si el último tick fue de noche (`was_night`), y `ui_presence_event` no saca la cara de `sleepy` en ese caso. Test en host: 2564 comprobaciones, 0 fallos.
- **Placa:** franja de 11:54 a 12:06, `margin_db 4` y la pantalla apagada: 36 detecciones en 2,5 min y ningún encendido (AC-PRE-11). Ajustes restaurados.
- **Capturas (`tools/snap.py`):** salían corruptas (desplazadas y con colores falsos). El volcado dura ~8 s sin ceder la CPU, así que saltaba el watchdog de IDLE0 y su `Backtrace:` se colaba entre los datos. Ahora `cmd_snap` cede un tick cada 64 líneas, y `snap.py` solo acepta líneas de base64 de 76 caracteres y el número exacto de ellas: si no cuadra, falla para reintentar.
- **Documentación sin referencias externas** (orden del usuario): se quitan las menciones a otros proyectos locales, a la web y a la marca como origen de la paleta. La paleta de la SPEC-002 queda como paleta propia de CCXBot, con la referencia visual del firmware original. Los valores de los colores no cambian.
- **README en inglés** (`README.en.md`) y fotos reales de la placa (`docs/img/foto-cara.jpg`, `foto-trasera.jpg`). Se publican sin EXIF porque los originales del móvil llevan GPS; también se limpió `placa-trasera.jpg`.
- **README** reescrito con lo que hace el firmware hoy, con capturas de cada pantalla y un GIF de las expresiones en `docs/img/`. Se quita «no comercial» del README, `CLAUDE.md`, `docs/vision.md` y la ADR-004 (usuario: que no se venda ahora no quiere decir que no sea comercial).

## 2026-12-08 · Nombre CCXBot en todo el repo (ADR-004)

- Por orden del usuario, los comentarios y documentos que decían `nexo` dicen ahora CCXBot. Son las cabeceras del componente PMU, `idf_component.yml`, `partitions.csv` y `theme.h`, y en los documentos `CLAUDE.md`, `README.md`, `hardware.md`, `metodologia-sdd.md`, la ADR-002, la SPEC-000 y la SPEC-002. El firmware ya se llamaba así desde la SPEC-003 (REQ-SIS-01).
- El usuario renombró el repo en GitHub a `CCATRIX/CCXBot`. Se cambió el remoto local (`git@github.com:CCATRIX/CCXBot.git`). La URL también cambió en el User-Agent del clima (REQ-CLI-03, texto de la SPEC-006), en el README y en `CLAUDE.md`.
- La URL nueva es 2 caracteres más larga y el compilador avisó de truncado (`-Werror=format-truncation`). El búfer del User-Agent pasa de 64 a 80 B. Build correcto y tests en host correctos (2562 comprobaciones, 0 fallos).
- `nexo` queda solo en lo histórico (este diario, la evidencia de la SPEC-001, la ADR-004) y en el nombre de la carpeta local.

## 2026-12-07 · SPEC-005 enmienda 1: el sonido despierta pero no mantiene encendida

- **Problema** (lo vio el usuario): con la tele puesta, la pantalla no se apagaba nunca. En 25 min hubo 219 detecciones de sonido sostenido, entre −60 y −27 dBFS, con el fondo en −70. Por nivel, la tele y la voz no se distinguen.
- **Aprobada la opción 2** («sí, haz la opción 2 e impleméntala»): con la pantalla encendida el sonido no cuenta como presencia; con la pantalla apagada sigue encendiéndola.
- **Implementación:**
  - `pres_sm_presence` ignora `PRES_CAUSE_SOUND` con la pantalla encendida;
  - `ui_presence_event` ya no saca a la cara de `sleepy` por sonido con la pantalla encendida.
- **Verificación:**
  - tests en host: 2562 comprobaciones, 0 fallos;
  - en la placa, con `presence test 20 40`: `sleepy` a los 20 s y apagado a los 40 s;
  - con la tele puesta (hasta −40 dBFS) se apagó a los 40 s, dos veces, y en 2,5 min apagada la tele no la encendió.
- Commit `d742464` subido antes de este cambio (RAM de notificaciones, OTA aplazada, vistos buenos).

## 2026-12-07 · Segunda placa y RAM de las notificaciones

- **Prueba real del pomodoro** (25 min, primera placa): a las 21:50:11 `work done -> short_break (1/4, today 4)`. El log se cortó 20 s después, al desconectarse la placa; el fin del descanso no se capturó.
- **Riesgo de RAM, corregido** (REQ-SIS-38):
  - la causa era `static notify_item_t buf[NOTIFY_MAX]` en `notify.c`: 35,6 KB de RAM interna ocupados para siempre, solo para copiar las notificaciones al guardarlas;
  - ahora se reserva una vez en PSRAM, y `notify.c` pasa de 36,4 KB a 0,8 KB de RAM interna (`idf.py size-files`);
  - medido en la primera placa durante 6 min tras flashear, con WiFi y las descargas TLS del pronóstico y de los avisos:
    - en reposo, 106,7 KB libres (antes 70,6 KB);
    - mínimo de 67,2 KB (antes 30,5 KB, y una vez 28,6 KB);
    - sin errores ni reinicios.
- **Segunda placa** (mismo modelo, ESP32-S3 rev v0.2, PSRAM de 8 MB, flash de 16 MB):
  - copia de su flash original en `privado/backups/flash-inicial-placa2-2026-12-07.bin` (SHA-256 `dd49614ca06e14638846558641cb1d263bfd9f06c28c3895e0e7f392a7cd3dcc`);
  - borrado completo y flasheo del firmware actual, que ya incluye el arreglo de RAM;
  - arranque correcto con las 7 direcciones I2C;
  - sin WiFi guardado: abre la red de configuración `CCXBot-XXXX`;
  - ubicación y zona de avisos copiadas de la primera placa por consola.

## 2026-12-07 · Más color en el tiempo (SPEC-002 enm. 1 y SPEC-006 enm. 2)

- El usuario vio Ahora, de noche y despejado, toda en gris y blanco. No era un fallo: solo el sol y el rayo llevaban color.
- Aprobado por el usuario («sí, haz las tres e impleméntalo»):
  - la luna pasa a naranja-300;
  - la lluvia pasa a cielo #5AB4F0 y la nieve a hielo #BFE6FF, dos tonos propios nuevos (AA: 9,22 y 15,98 sobre negro);
  - la temperatura grande se colorea por franja: ≤ 9 °C cielo, 10–24 °C blanco, ≥ 25 °C naranja.
- `wx_temp_band` en la lógica del clima, con tests en host: 2557 comprobaciones, 0 fallos. Build sin avisos.
- Verificado en la placa con `snap`: Ahora con la luna naranja claro y «8» en cielo; Días sin cambios.
- La primera descarga de avisos tras flashear dio error y el reintento siguiente fue bien.
- Aún no se han visto lluvia ni nieve con datos reales.

## 2026-12-07 · SPEC-006 enmienda 1 (temperatura y humedad en el Reloj) y borrador de la SPEC-007

- **Enmienda 1 de la SPEC-006**, pedida por el usuario: el Reloj muestra bajo la fecha la temperatura y la humedad («12°C   Hum 59%»), del mismo pronóstico que Ahora; en ámbar si el dato es antiguo y oculta si no hay dato. Verificado con `snap`: coincide con Ahora.
- **SPEC-007 Pomodoro**, aprobada («impleméntalo según consideres») e implementada:
  - `components/pomodoro` (lógica pura y NVS) y la pantalla nueva a la derecha de la cara;
  - anillo de progreso y anillo fino en las demás pantallas;
  - expresión `focused`, tonos propios y encaje con la presencia y las notificaciones;
  - órdenes `pomodoro …`.
- **Pruebas del pomodoro:**
  - tests en host: 2540 comprobaciones, 0 fallos;
  - en la placa, un ciclo corto completo con pausa;
  - sin apagado durante el trabajo; información guardada hasta el descanso;
  - contador del día conservado tras reiniciar;
  - 35 fps; RAM interna mínima de 31,0 KB con una descarga TLS.
- **RAM:** un arranque bajó a 28,6 KB porque coincidió el guardado de una notificación con la descarga de avisos. Ya pasaba antes del pomodoro; está en pendientes.
- **SPEC-008 (volver a la cara)**, pedida por el usuario y aprobada al pedir su implementación:
  - tras 60 s sin tocar, cualquier pantalla vuelve a la cara; luego se apaga según la SPEC-005;
  - excepciones: configuración de red y Pomodoro con uno en curso;
  - ajuste `presence set home_s`.
  - Verificado en la placa desde Reloj, Ahora, Días y Estado, y con la excepción del pomodoro. Tests en host: 2551 comprobaciones, 0 fallos.
  - La primera tanda tras flashear no volvió y no se ha podido repetir; se añadió el diagnóstico a `presence`.

## 2026-12-07 · SPEC-004 enmienda 3 (ojos que siguen la inclinación) y fallo de la SPEC-005

- **Fallo de la SPEC-005**, visto por el usuario: la pantalla, apagada, se encendía al tocarla y se apagaba al instante. El log mostraba «screen on (touch)» y «screen off (idle)» en el mismo milisegundo. Causa: una presencia apuntada 1 ms después del `now` del ciclo daba, con la resta sin signo, un reposo enorme. Corregido con un test en host y verificado en la placa con el usuario.
- **Enmienda 3 de la SPEC-004**, aprobada:
  - los ojos se deslizan hacia el lado que baja (6 px/°, zona muerta de 1,5°, máximo de 60 px, muelle casi crítico) y se recentran si la placa se queda quieta 3 s;
  - solo acelerómetro;
  - idea de `deskbot` (Apache-2.0), implementación propia en `components/face/face_tilt.c`;
  - órdenes `face tilt`, `face tilt on|off` y `face tilt map`.
- **Pruebas:**
  - tests en host: 2438 comprobaciones, 0 fallos;
  - en la placa, el usuario levantó el borde derecho y los ojos fueron a la izquierda; levantó el de arriba y fueron hacia abajo (−32° → −60 px, +37° → +59 px);
  - `face bench` a 35 fps; RAM interna mínima de 39,6 KB.
- **Revisado `deskbot`** (`repos-referencias/`, Apache-2.0): anotado en `docs/referencias.md`; ideas en `docs/pendientes.md`.

## 2026-12-07 · SPEC-005 presencia y modo noche: implementada y verificada en la placa

- **Origen:** el usuario vio que la placa no se apagaba por inactividad ni se despertaba con el ruido; era la SPEC-005, aún sin escribir. Escribí el borrador con los valores propuestos y el usuario lo aprobó («apruebo, impleméntala y haz las pruebas»).
- **Implementación:**
  - `components/presence`: lógica pura (nivel en dBFS, fondo como percentil 20 de los últimos 5 min, medidor de sonido sostenido, franja nocturna, notificaciones de noche, estado de la pantalla y ajustes) y ajustes en NVS (`presence`);
  - `main/mic.c`: lectura del ES7210 cada 100 ms; `main/ui/ui_presence.c`: apagar y encender en la tarea de LVGL;
  - «movida» en `components/motion`; `sound_recent` para no oír los tonos propios;
  - órdenes `presence` y `screen`; estado de la pantalla en la línea `diag`.
- **Tests en host:** 2411 comprobaciones, 0 fallos.
- **Placa:**
  - apagado a los 20 s con `presence test 10 20`, sin dibujar nada mientras está apagada;
  - despertar por notificación y por consola;
  - noche: se apaga a los 2 min, la de información no suena ni la enciende, la de aviso sí;
  - fin de la noche con la pantalla apagada: se enciende sola;
  - 35 fps en `face bench` con micrófonos;
  - 30 min sin reinicios, mínimo interno de 30,9 KB.
- **Problemas encontrados y corregidos:**
  - con la pila del micrófono en RAM interna, el mínimo bajó a 28,6 KB en la descarga TLS de los avisos: la pila pasó a PSRAM;
  - al arrancar, el fondo por defecto (−60 dBFS) era más bajo que el ruido real de la sala y hubo falsas detecciones: el medidor no cuenta hasta tener 5 s de fondo propio.
- **Pendiente del usuario:**
  - despertarla hablando y cogiéndola (AC-PRE-03, AC-PRE-04);
  - comprobar que el toque que la despierta no desliza;
  - afinar `margin_db` si se despierta demasiado.

## 2026-12-07 · SPEC-006 clima: implementada y verificada en la placa

- **Orden del usuario:** «implementar el estado del tiempo con API libre como habíamos quedado». Spec escrita y marcada como aprobada por esa orden; las decisiones abiertas quedan para su revisión.
- **Servicios comprobados:** MET Norway `compact` (~40 KB, `Expires` ~30 min) y Meteoalarm, con los 38 feeds por país probados (de 1 KB a 2,7 MB en Alemania). El feed no trae polígonos: la zona de avisos se configura a mano (código `EMMA_ID` o parte del nombre).
- **Implementación:**
  - lógica pura (`weather_logic.c`, `alerts_logic.c`) con 122 comprobaciones en host sobre respuestas reales guardadas en `tests/host/fixtures/` (CC BY 4.0);
  - avisos analizados por partes según llegan, en un búfer de 24 KB en PSRAM;
  - cliente HTTPS con el paquete de certificados, User-Agent con la URL del repo y una sola descarga a la vez;
  - caché en `/storage/weather.bin`;
  - pantallas Ahora y Días a la derecha del reloj, con iconos dibujados con formas de LVGL;
  - consola: `weather`, `location`, `alerts`, `tile` y `snap` (+ `tools/snap.py` para capturas en PNG).
- **Fallos encontrados en la placa y corregidos:**
  - el mismo aviso salía dos veces (dos emisiones en vigor con distinto identificador CAP): queda la más reciente;
  - con la caché vigente, el estado se quedaba en «waiting»;
  - `snap` desbordaba la pila de la consola: la captura se hace ahora en la tarea de LVGL.
- **Memoria:** con TLS en PSRAM, el handshake aún toma ~33 KB internos durante un instante. Se bajó la pila de la tarea de 8 a 6 KB (usa ~4,3 KB). En 32 min: reposo en 72,7 KB (antes 82) y mínimo de 32,6 KB (≥ 30), sin reinicios.
- **Tests en host:** 2313 comprobaciones, 0 fallos.

## 2026-12-07 · SPEC-004: prueba de memoria de 30 min (AC-CAR-08)

- 31 min con la cara animada, WiFi conectado y `mem` cada 30 s, con el firmware del giro por software.
- Sin reinicios ni errores. RAM interna fija en 82,0 KB (bloque mayor de 40 KB) y mínimo de 49,8 KB, que no baja tras los primeros minutos. PSRAM libre: 6,46 MB.
- AC-CAR-08 cumplido (≥ 80 KB en reposo, ≥ 30 KB de mínimo). El usuario aprobó la hoja de expresiones nueva y aceptó el deslizamiento a ≥ 15 fps (opción a).

## 2026-12-07 · SPEC-004, enmiendas 1 y 2: ojos más vivos y pantalla girada

- **Petición del usuario tras ver la cara:** ojos más grandes y que no se muevan en espejo, sino que cada figura naranja se mueva, de la forma más natural y graciosa posible.
- **Respuesta:**
  - ojos de 104×148 px;
  - `face_anim.c`, en lógica pura, con un muelle con rebote por ojo, retardo de 45 ms entre ojos, perspectiva, párpado que acompaña al mirar abajo, estirado con la velocidad, respiración y micromovimientos;
  - gestos: guiño, curioso, saltito y mirar alrededor;
  - transiciones con rebote.
- **Fallo encontrado por los tests:** con sorprendido mirando del todo a un lado, el ojo se salía 4 px de la pantalla. Ahora se acerca al centro lo justo.
- **Orientación (el usuario la usará con el USB abajo):**
  - 180° por hardware: boca abajo y con una línea verde.
  - 90° por hardware (MADCTL `MV|MX`): bien orientada, pero con una línea verde abajo que no se iba ni cambiando el desfase ni borrando toda la memoria del panel. Con MV, el CO5300 no va bien.
  - Solución: el panel queda como en fábrica y el giro se hace **por software** al enviar cada trozo, interceptando `esp_lcd_panel_draw_bitmap`. El usuario confirmó que ya se ve bien.
  - El táctil iba al revés porque se reflejaba el eje equivocado; corregido y confirmado.
  - Coste del giro: deslizamiento a 14–18 fps (antes 25–28).
  - Ganancia: la RAM interna queda fija en 82 KB con un mínimo de 50 KB, porque se envía desde búferes propios aptos para DMA y el driver SPI ya no reserva temporales.
  - Girar sobre PSRAM costaba 1,7 ms por trozo; sobre memoria interna, 0,39 ms.
- **Medidas:**
  - `face bench`: 37 fps;
  - RAM interna: con el giro final, fija en 82 KB, con un mínimo de 50 KB.
- **Tests en host:** 2195 comprobaciones, 0 fallos.

## 2026-12-07 · SPEC-004 implementada

- **`components/face/face_brain.c`:** comportamiento en lógica pura (reposo, parpadeo, mirada, aburrido y dormido, reacciones, `face_set`, desplazamiento AMOLED y atenuado), con tests en host.
- **`main/ui/ui_face.c`:**
  - ojos como objetos de LVGL (óvalo con recorte de esquinas, reflejo, párpado girado y corte en media luna);
  - espiral generada en PSRAM al arrancar;
  - animación a 40 Hz que solo redibuja los ojos.
- **Navegación:** Estado | **Cara** (inicio) | Reloj. Los gestos de Inicio pasan también a la cara.
- **`components/motion`:** QMI8658 con driver propio (ADR-007, la licencia de `waveshare/qmi8658` es «Custom») y detector de agitado con tests (agitado sí, golpe no). Se añadió un calentamiento de 0,5 s, porque las primeras lecturas daban un falso agitado al arrancar.
- **Sonido de mareo:** glissando con vibrato generado en el firmware.
- **Consola:** `face <expresión> [s]`, `face auto`, `face idle`, `face shake on|off` y `face bench`.
- **Medidas:** `face bench` da 37 fps (≥ 30). RAM interna: 100 KB con la cara quieta y 78 KB mientras dibuja (trozos de pantalla en vuelo); mínimo de 45 KB.
- **Tests en host:** 2177 comprobaciones, 0 fallos.

## 2026-12-07 · SPEC-004 aprobada y hoja de expresiones

- El usuario aprueba la SPEC-004 con las recomendaciones: cara sin hora y toque silencioso.
- `components/face` (geometría en datos y su interpolación), `tools/facedump.c` y `tools/facesheet.py`: la hoja se genera desde la misma tabla que usará el firmware. Tests en host: 132 comprobaciones, 0 fallos.
- **Propuestas del usuario incorporadas:**
  - el reflejo blanco hace de pupila y se mueve hacia donde mira;
  - el parpadeo cierra la figura desde arriba y abajo hacia el centro, y además protege la AMOLED;
  - apagado por inactividad sin sonido ni movimiento, que va a la SPEC-005.
- **Hoja aprobada** (`docs/img/spec-004-expresiones.png`, AC-CAR-01).
- **Enmienda de REQ-SIS-38:** ≥ 15 KB de mínimo con la configuración de red abierta. La consola gana la orden `setup on|off`. Retrasar el escaneo y quitar la animación del QR no bajaron el pico, así que se deshicieron.

## 2026-12-07 · Prueba de memoria de 30 min y borrador de la SPEC-004

- **33 min con WiFi conectado:** RAM interna libre estable en ~95 KB, sin fugas y sin reinicios.
- **Pico de memoria:** a los ~4,7 min se abrió la configuración de red (AP, portal y escaneo), y el mínimo bajó de ~36 KB a **~9 KB**. Cumple en uso normal, pero no en el modo de configuración: queda pendiente reducir su coste.
- **SPEC-004** (cara y expresiones) redactada en borrador; se añade el área `CAR`.

## 2026-12-07 · Pendientes de la SPEC-003

- **Consola:** nuevas órdenes `swipe [n]` (desliza Inicio ↔ Estado con animación y registra los fps) y `mem` (memoria interna libre, mínimo y bloque mayor, y PSRAM).
- **AC-SIS-08:** 25–27 fps con la orden `swipe`. Cumple.
- **AC-SIS-06:** el brillo (58) y el volumen (47) cambiados por el usuario se mantienen tras reiniciar. Cumple.
- **Memoria:**
  - el deslizamiento baja el mínimo a ~36 KB; se midió la relación entre el tamaño de los trozos de pantalla y los fps (ADR-006);
  - `CONFIG_HEAP_TASK_TRACKING` bloquea el arranque: se probó y se retiró;
  - el usuario aprobó enmendar REQ-SIS-38: ≥ 80 KB en reposo, ≥ 30 KB de mínimo y TLS en PSRAM en la fase 4.
- **Pendiente:** apagar el router (AC-SIS-10) y la prueba de 30 min (AC-SIS-16).

## 2026-12-07 · SPEC-003 en la placa

- **Primer arranque:** RAM interna a ~4 KB y la pantalla sin poder enviar («Failed to allocate priv TX buffer»). Medida por etapas y corregida (ADR-006):
  - envío a la pantalla en trozos de 10 filas (`--wrap` de `spi_bus_initialize`);
  - heap de LVGL en PSRAM;
  - menos búferes de WiFi y sin optimizaciones en IRAM;
  - consola más ligera.

  El DMA directo desde PSRAM se probó y falló («DMA TX underflow»).
- **Desbordamiento de pila en `sys_evt`** al terminar el primer escaneo del portal: la tabla temporal pasa a estática y la pila sube a 3,5 KB.
- **Las notificaciones no se guardaban:** la FAT no tiene nombres largos y `notify.bin.tmp` no es 8.3. Ahora el temporal es `notify.tmp`; comprobado que sobreviven al reinicio.
- **Verificado con el usuario:**
  - QR, portal, guardado y conexión. El primer intento falló con el motivo 15 (contraseña), con los reintentos de REQ-SIS-18 correctos.
  - Hora por NTP y, tras reiniciar, desde el RTC; hora correcta.
  - Banner urgente con su tono.
  - «Clear all», BOOT a Inicio y táctil.
- **Memoria:** 90–100 KB internos libres con WiFi y ~63 KB con el portal abierto. El mínimo histórico, ~35 KB, no cumple todavía AC-SIS-16.
- **Pendiente:**
  - fps del deslizamiento: no salió ninguna línea `swipe`; falta comprobar la medida;
  - pico de memoria;
  - router apagado;
  - persistencia de brillo y volumen.

## 2026-12-06 · SPEC-003 implementada (sin flashear)

- Módulos:
  - `components/settings`, `net` (+ `dns_server`), `clock` (tabla de 461 zonas IANA), `rtc` (ADR-005) y `notify`;
  - en `main/`: `ui/` (Inicio, Estado, Ajustes, configuración de red con QR, centro y detalle de notificaciones, banner), `sound.c`, `power.c`, `console.c`, `theme.h` y `strings.h`.
- **Fuentes:** `lv_font_conv` (npm) no se pudo usar, porque se denegó instalar el paquete. Se escribió `tools/fontgen.py`: FreeType a través de Pillow, al formato `lv_font_fmt_txt` de LVGL 9, 4 bpp y sin kerning. Se comprobó decodificando los .c generados a imagen («12:34», «ñáé», «¿¡»). Unos 97 KB de mapas de bits en las 4 fuentes.
- **Build (ESP-IDF v5.5.5):** `ccxbot.bin` de 0x181480 B (62 % libre en la partición). Sin avisos en el código propio. `CONFIG_BT_ENABLED` desactivado. Ningún `lv_color_hex(0x` fuera de `main/theme.h`.
- **Tests en host** (`make -C tests/host`, con ASan y UBSan): 86 comprobaciones, 0 fallos (ajustes, red, centro de notificaciones y batería).
- Pendiente: flashear, con orden del usuario, y verificar en la placa los AC de la SPEC-003.

## 2026-12-06 · Visión, fuentes de datos y SPEC-003 aprobada

- `docs/vision.md`: arquitectura en tres sitios (dispositivo, servicios públicos y backend en GCP) y plan en dos etapas: la etapa 1, sin backend; la etapa 2, con backend.
- Servicios comprobados con peticiones reales:
  - MET Norway: pronóstico mundial sin clave, ~40 KB;
  - Meteoalarm: avisos de Europa, Atom de ~80 KB para España;
  - ROA y `pool.ntp.org`: hora;
  - CAMS: no apto para el dispositivo;
  - AEMET: solo España y clave que caduca a los 3 meses, así que pasa al backend en la etapa 2.
- Decisiones del usuario:
  - fuentes internacionales sin clave;
  - una ubicación;
  - sin Bluetooth ni asistente de voz;
  - interfaz en inglés;
  - centro de notificaciones acumulativo;
  - tipografía Space Grotesk + IBM Plex Sans.
- SPEC-003 (núcleo del sistema) aprobada. Enmiendas anotadas en la SPEC-001.

## 2026-12-06 · SPEC-001 verificada en placa

- Flasheado por orden del usuario («flashéalo y probamos»). La app de emociones original queda sustituida; su copia está en `privado/backups/`.
- **Primer arranque fallido (corregido):** `bsp_display_lock(0)` no espera en `esp_lvgl_adapter` (0 = sin espera; solo un negativo espera siempre). `ui_create()` corría sin el lock en paralelo con la tarea de LVGL y saltaba el watchdog en `lv_inv_area`. Arreglo: `NEXO_DISPLAY_LOCK_WAIT_FOREVER` en `main/config.h`, y la interfaz no se crea si no se obtiene el lock.
- Segundo arranque correcto. Resultados:
  - escaneo I2C 7/7;
  - PMU: VBUS 5,09 V, VSYS 3,75 V, sin batería;
  - heap libre tras crear la interfaz: interno 262 KB, PSRAM 7,6 MB.
- El usuario confirma la pantalla (texto centrado y limpio), el táctil (punto y contador) y el ciclo de brillo con BOOT.
- Prueba de 10 min: sin reinicios ni watchdog, heap estable (un escalón de −7 KB a los ~290 s y después plano), 55 toques y 6 pulsaciones de BOOT.
- Observaciones:
  - La primera lectura de VSYS da 0 mV, porque el ADC acaba de activarse; a partir de la segunda es correcta.
  - El BSP avisa de las resistencias pull-up del I2C (aviso genérico de `i2c.master`; el bus funciona).
  - El CO5300 avisa de que se sobrescribe el comando 0x3A; es esperado, porque lo fija la secuencia de init del BSP.
- **SPEC-001 → Verificada en placa.**

## 2026-12-06 · SPEC-001: entorno y build (sin flashear)

- ESP-IDF v5.5.5 instalado en `~/esp/esp-idf` (`install.sh esp32s3`). cmake 3.30.2 y ninja 1.12.1 con `idf_tools.py install cmake ninja`, porque en Linux no los instala el script. → AC-BAS-01 ✔
- `idf.py set-target esp32s3` + `idf.py build`: correcto, 0 avisos. `nexo.bin` ocupa 0xB8190 B (82 % libre en el slot de 4 MB). → AC-BAS-02 ✔
- `dependencies.lock`: BSP 3.0.2, LVGL 9.4.0, esp_lvgl_adapter 0.8.0, esp_lcd_co5300 2.2.0. → AC-BAS-03 ✔
- **No se ha flasheado.** La placa sigue con su firmware original. Se espera la orden expresa del usuario.

## 2026-12-06 · Copia de la flash original

- El firmware instalado **no es el de fábrica**:
  - Es un sketch de **Arduino** compilado con **PlatformIO** (`esp32-s3-devkitc-1`, core basado en ESP-IDF v4.4.7, fechado el 2024-03-05).
  - Usa LVGL 8, Arduino_GFX (QSPI), SensorLib (CST92xx, QMI8658), XPowersLib (AXP2101) y audio ES8311.
  - Es una app de "emociones" de robot ("Manual Emotion Mode", sonido `robot-noises…mp3`, ESP-NOW).
- Particiones (tabla `default_16MB` de Arduino): nvs 20K @0x9000, otadata @0xE000, app0 6400K @0x10000 (activa), app1 6400K @0x650000 (vacía), spiffs 3456K @0xC90000 (vacía), coredump 64K @0xFF0000.
- Copia completa de 16 MB con `esptool` v5.7.0 (`read-flash 0 ALL`), en `privado/backups/flash-inicial-2026-12-06.bin`. Está fuera de git porque la NVS puede guardar credenciales. SHA-256: `8c0524254026a726d4714cb167130fc11789657d44577af2152f660165fbd42e`.
- Restaurar: `esptool --port /dev/ttyACM0 write-flash 0 privado/backups/flash-inicial-2026-12-06.bin`.
- El usuario confirma que el conector SPK tiene altavoz y que el BAT está libre (sin batería por ahora).

## 2026-12-06 · Identificación de la placa

- La placa aparece en `/dev/ttyACM0` (`303a:1001` USB Serial/JTAG) después de cambiar el cable USB-C: el anterior solo cargaba.
- `esptool --no-stub flash_id` (solo lectura): ESP32-S3 (QFN56) rev v0.2, WiFi + BLE, PSRAM de 8 MB integrada, flash de 16 MB (0x20/0x4018), cristal de 40 MHz. Coincide con `docs/hardware.md`.
- Foto de la parte trasera: carcasa y sin GNSS, así que es probablemente la variante -B. Hay un cable rojo y negro en el conector de la izquierda (SPK) y el conector BAT está vacío.

## 2026-12-06 · Arranque del proyecto

- Analizados los recursos: esquemático de la placa, datasheet y TRM del ESP32-S3, y 4 repos de referencia (ver `docs/referencias.md`).
- Decisiones del usuario:
  - stack ESP-IDF + BSP oficial + LVGL 9.4 (ADR-001);
  - referencias fuera de git (ADR-002);
  - la primera spec instala la toolchain y verifica la placa.
- Creados el esqueleto SDD (`docs/metodologia-sdd.md`, `docs/hardware.md`), la SPEC-000 (constitución) y la SPEC-001 (entorno y placa), ambas en **Borrador**.
- Entorno: Linux, sin ESP-IDF (solo `esptool`). Placa no conectada.
- Sin código de firmware todavía (REQ-CON-01).
