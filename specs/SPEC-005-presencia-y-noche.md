# SPEC-005 · Presencia, apagado por inactividad y modo noche

Estado: **Aprobada** (2026-12-07, «apruebo, impleméntala y haz las pruebas»: las cinco decisiones abiertas quedan con la opción propuesta); implementada y verificada en la placa (2026-12-07) salvo lo que pide al usuario (AC-PRE-03, AC-PRE-04).
Implementación: `components/presence` (lógica pura: nivel de sonido, ruido de fondo, medidor de despertar, máquina de estados, franja nocturna; con tests en host), `main/mic.c` (micrófonos ES7210 por el BSP), `main/ui/ui_presence.c` (apagado y encendido de la pantalla en la task de LVGL), `components/motion` (detector de «movida» en `shake.c`), `main/display_bus.c` (`display_panel_on`), `main/sound.c` (`sound_recent`) · Tests: `tests/host/`

## Contexto

- Cierra la **fase 2 («Personalidad»)** de `docs/vision.md`: el «ciclo del día» y la parte de la «protección AMOLED» que quedaba (apagado en reposo y por la noche).
- Hoy (SPEC-004, REQ-CAR-09 y REQ-CAR-16), sin interacción la cara pasa a `bored` a los 5 min y a `sleepy` a los 15 min con el brillo al 30 %, pero **la pantalla nunca se apaga** y **el sonido no la despierta**: los micrófonos no se usan. El usuario lo vio en la placa el 2026-12-07.
- Decisión del usuario (2026-12-07): apagado por inactividad **a cualquier hora** si no detecta sonido ni movimiento; se reactiva con una notificación, un sonido sostenido o movimiento. De madrugada, pantalla apagada salvo que detecte sonido.
- Hardware (`docs/hardware.md`):
  - micrófonos: ES7210, MIC1 y MIC2 de la placa (MIC3 es la referencia de AEC, MIC4 no está conectado);
  - el ES7210 y el altavoz (ES8311) **comparten I2S0**: `bsp_audio_init()` crea los dos canales a la vez, y `main/sound.c` ya abre el altavoz;
  - pantalla CO5300 sin backlight: el brillo es el comando `0x51` y el panel admite apagar la imagen (`esp_lcd_panel_disp_on_off`).
- **Referencia: `esp32-s3-weather` (MIT).** Tiene una función equivalente («presence dimming»). Se toman **solo lecciones**, sin copiar código:
  - medir el nivel cada 0,1 s y exigir sonido **sostenido**: el sonido llena un medidor y el silencio lo vacía a la mitad de velocidad, así una conversación con pausas despierta y un portazo no;
  - el toque que despierta una pantalla apagada se consume: no hace además un deslizamiento ni una pulsación;
  - cualquier llamada a `esp_lcd` desde fuera de LVGL tiene que esperar a que termine el envío en curso a la pantalla; allí falló el brillo desde la task de presencia;
  - números reales de esta placa con el QMI8658: quieta 0,001–0,005 g, golpe en la mesa ~0,07 g, cogerla 0,14–0,33 g (umbral 0,10 g);
  - para probar sin esperar, una orden que acorte los tiempos y que después se devuelvan a su valor.

## Definiciones

- **Interacción:** un toque en la pantalla, una pulsación de BOOT, un agitado (REQ-CAR-12) o una notificación nueva.
- **Presencia:** interacción, **sonido sostenido** (REQ-PRE-04) o **movimiento** de la placa (REQ-PRE-06).
- **Reposo:** tiempo sin presencia. Es el reloj que ya usa la cara para `bored` y `sleepy` (REQ-CAR-09), ampliado con el sonido y el movimiento.

## Requisitos

### Estados de la pantalla

- **REQ-PRE-01:** la pantalla tiene tres estados: **activa** (brillo del usuario), **en reposo** (`sleepy`, brillo al 30 %, REQ-CAR-16) y **apagada**.
  - Con **25 min de reposo** (15 hasta `sleepy` más **10 en `sleepy`**), la pantalla se **apaga**.
  - Los tiempos de `bored` y `sleepy` siguen siendo los de REQ-CAR-09; el de apagado (10 min tras `sleepy`) es un ajuste (REQ-PRE-10).
- **REQ-PRE-02:** **apagar** la pantalla significa:
  - brillo a 0 y la imagen del panel apagada;
  - la cara y cualquier animación dejan de dibujarse (no se envían trozos a la pantalla);
  - todo lo demás sigue en marcha: WiFi, hora, notificaciones, clima, IMU y micrófonos. No hay light-sleep ni deep-sleep en esta spec.
  - Las llamadas al panel se hacen **en la task de LVGL** (o con su lock y sin envío en curso), nunca a mitad de un envío.
- **REQ-PRE-03:** al **despertar** (por cualquier presencia), la pantalla se enciende con el brillo del usuario en la pantalla de la cara, que pasa por `surprised` a `neutral` como al despertarla de `sleepy` (REQ-CAR-09), y el reposo vuelve a 0.
  - El **toque o la pulsación de BOOT que despiertan** se consumen: no deslizan, no abren nada ni cambian de pantalla.
  - Una notificación que despierta se muestra con su banner y su reacción (REQ-CAR-10) tras encender.
  - Desde `sleepy` (aún encendida), el sonido sostenido y el movimiento también la devuelven a `neutral`.

### Sonido

- **REQ-PRE-04:** el firmware lee los micrófonos (MIC1 y MIC2) del ES7210 a 16 kHz y calcula, en **ventanas de 100 ms**, el nivel en dBFS (RMS). Con ese nivel:
  - **ruido de fondo:** se aprende solo, como un percentil bajo (el 20 %) de los niveles de los últimos 5 min, sin calibrar a mano. Al arrancar parte del último valor guardado o, si no hay, de −60 dBFS;
  - **«fuerte»:** una ventana es fuerte si supera el fondo en **10 dB** (sensibilidad, ajuste de REQ-PRE-10) y un mínimo absoluto, para que un fondo muy bajo no haga que cualquier roce despierte;
  - **sonido sostenido:** cada ventana fuerte suma 100 ms a un medidor y cada ventana en silencio resta 50 ms (mitad de velocidad). Cuando el medidor llega a **1,5 s**, hay sonido sostenido. Un golpe suelto o un portazo no llegan.
  - Todo esto es **lógica pura con tests en host** (nivel de una ventana, fondo, medidor).
- **REQ-PRE-05:** **privacidad:** el audio solo se usa para calcular el nivel. Las muestras no se guardan, no se registran en el log ni salen de la placa; solo existen en el búfer de la ventana en curso. En el log y en la consola solo aparecen niveles en dB.
- **REQ-PRE-05b:** los sonidos de la propia placa (tonos de notificación y mareo) **no cuentan**: mientras suena el altavoz y 300 ms después, las ventanas se ignoran para el medidor y para el fondo.

### Movimiento

- **REQ-PRE-06:** además del agitado (REQ-CAR-12), `components/motion` declara **«movida»** cuando la variación de la aceleración supera **0,10 g** (ajuste) respecto a la placa quieta. Un golpe en la mesa (~0,07 g) no cuenta. Es lógica pura con tests en host. La «movida» es presencia y despierta la pantalla. Si el IMU no responde, la presencia funciona solo con sonido, toque y notificaciones (como REQ-CAR-13).

### Notificaciones

- **REQ-PRE-07:** una notificación nueva (o que sube de prioridad, REQ-SIS-30) despierta la pantalla, **de día con cualquier prioridad**. De noche, ver REQ-PRE-08.

### Noche

- **REQ-PRE-08:** la **franja nocturna** es, por defecto, de **00:00 a 07:00** en hora local (ajuste de REQ-PRE-10; la franja puede cruzar la medianoche). Dentro de ella:
  - al entrar en la franja, si no hay presencia en los últimos **2 min**, la pantalla se apaga; si la hay, se apaga tras 2 min sin presencia;
  - el reposo hasta apagar es de **2 min** en lugar de 25, sin pasar por `bored`;
  - despiertan el toque, BOOT, el sonido sostenido y el movimiento;
  - solo despiertan las notificaciones **de aviso y urgentes**; las de información esperan, sin banner ni tono, y se ven al despertar (siguen en el centro y cuentan como no leídas);
  - los tonos de notificación solo suenan con las **urgentes**.
- **REQ-PRE-09:** al **terminar la franja** (07:00), la pantalla se enciende en la cara (`neutral`, como al empezar la jornada) aunque no haya presencia, y vuelve a regir REQ-PRE-01. Sin hora válida (sin NTP ni RTC) no hay franja nocturna: solo el apagado por inactividad.

### Ajustes, consola y diagnóstico

- **REQ-PRE-10:** ajustes en NVS, espacio `presence` (propio del componente, claves tipadas):

  | Clave | Por defecto | Rango |
  |---|---|---|
  | `enabled` | sí | sí / no (no: la pantalla nunca se apaga por sí sola, como hoy) |
  | `off_min` | 10 (min en `sleepy` hasta apagar) | 1–120 |
  | `night` | sí | sí / no |
  | `night_from` / `night_to` | 00:00 / 07:00 | HH:MM |
  | `margin_db` | 10 | 4–30 |
  | `wake_ms` | 1500 | 500–5000 |
  | `motion_mg` | 100 | 30–500 |
  | `floor` | (aprendido) | se guarda cada 30 min |

  Un valor ausente o fuera de rango usa el valor por defecto y deja un aviso en el log (como REQ-SIS-06). Configurarlos desde la pantalla de ajustes o el portal queda **pendiente** (no bloquea esta spec).
- **REQ-PRE-11:** órdenes de consola:
  - `presence`: estado (activa, en reposo, apagada), reposo acumulado, nivel actual, fondo, umbral, medidor de despertar, último pico de movimiento y si está en la franja nocturna;
  - `presence set <clave> <valor>`: cambia un ajuste de REQ-PRE-10 y lo guarda;
  - `presence test <s_sleepy> <s_off>`: acorta los tiempos **solo en RAM** hasta reiniciar o `presence test off`, para probar sin esperar 25 min;
  - `presence meter on|off`: imprime nivel, fondo y medidor cada segundo (para afinar);
  - `screen off|on`: fuerza el estado (para pruebas).
- **REQ-PRE-12:** la línea de diagnóstico periódica añade el estado de la pantalla, el fondo en dB y el número de veces que se ha apagado y despertado, con su causa (toque, sonido, movimiento, notificación, fin de la noche).
- **REQ-PRE-13:** memoria y CPU:
  - el canal I2S de entrada y su búfer de ventana usan como mucho **8 KB de RAM interna** en total, contando la pila de la task de micrófonos; lo demás, en PSRAM;
  - la RAM interna sigue cumpliendo REQ-SIS-38 (≥ 30 KB de mínimo), medida en la placa con el clima activo;
  - leer los micrófonos no debe bajar la cara de 30 fps (REQ-CAR-17);
  - el altavoz y los micrófonos comparten I2S0: solo `main/sound.c` y `main/mic.c` lo tocan, y nunca se reabre el códec mientras suena algo.

## Criterios de aceptación

| AC | Criterio | Verificación |
|---|---|---|
| AC-PRE-01 | Tests en host: nivel en dBFS de una ventana, fondo por percentil, medidor (ráfaga corta no despierta, conversación con pausas sí, 1,5 s sostenido sí), detector de «movida» (0,07 g no, 0,14 g sí), franja nocturna (cruce de medianoche, sin hora válida) y máquina de estados | `make -C tests/host` |
| AC-PRE-02 | Con `presence test 20 40` y la habitación en silencio y la placa quieta, la cara pasa a `sleepy` y luego la pantalla se apaga; un toque la enciende y ese toque no desliza | Log con marcas de tiempo y observación |
| AC-PRE-03 | Con la pantalla apagada, hablar unos segundos cerca de la placa la enciende; una palmada o un golpe sueltos no | Log (`presence meter on`) y observación del usuario |
| AC-PRE-04 | Con la pantalla apagada, cogerla la enciende; un golpe suave en la mesa no | Log (pico de movimiento) y observación |
| AC-PRE-05 | Con la pantalla apagada, una notificación desde la consola la enciende y muestra su banner; los tonos propios no despiertan ni alteran el fondo | Log y observación |
| AC-PRE-06 | Con la franja nocturna puesta unos minutos alrededor de la hora actual (`presence set night_from/night_to`): se apaga a los 2 min sin presencia, una notificación de información no la enciende ni suena, una urgente sí; al terminar la franja se enciende sola | Log con marcas de tiempo |
| AC-PRE-07 | Con la pantalla apagada no se envía nada al panel (contador de trozos parado) | Diagnóstico |
| AC-PRE-08 | 30 min con micrófonos y clima activos: sin reinicios, RAM interna mínima ≥ 30 KB; la cara sigue a ≥ 30 fps con los micrófonos leyendo | Diagnóstico, `mem` y `face bench` |
| AC-PRE-09 | Ninguna muestra de audio en el log, en NVS ni en la red; solo niveles en dB | Revisión del código y `grep` |

## Decisiones (resueltas con la aprobación del 2026-12-07: la opción propuesta en cada una)

1. **Tiempos:** apagar tras 10 min en `sleepy` (25 min de reposo en total) y 2 min de reposo de noche. ¿Te valen?
2. **Despertar por sonido:** 1,5 s de sonido sostenido y 10 dB sobre el fondo. Se afinará en la placa con `presence meter`.
3. **Noche:** de 00:00 a 07:00; de noche solo despiertan las notificaciones de aviso y urgentes, y solo suenan las urgentes. ¿O prefieres que cualquier notificación la despierte también de noche?
4. **Fin de la noche:** a las 07:00 se enciende sola aunque no haya nadie (y volverá a apagarse a los 25 min si no hay presencia). Alternativa: que siga apagada hasta detectar presencia.
5. **Al despertar** vuelve siempre a la cara, aunque estuvieras en otra pantalla (Reloj, Ahora…). Alternativa: volver a la pantalla en la que estaba.

## Notas de implementación (2026-12-07)

- **Micrófonos en mono:** el ES7210 se abre con el mismo formato que el altavoz (16 kHz, 16 bits, una ranura), para que `esp_codec_dev` no tenga que reconfigurar el canal compartido del altavoz. Llega la ranura izquierda; basta para el nivel. Ganancia de entrada: 30 dB.
- **Pila de la tarea de micrófonos en PSRAM** (REQ-PRE-13): con la pila en RAM interna, el mínimo bajó a 28,6 KB en la descarga TLS de los avisos (por debajo de REQ-SIS-38). La tarea no toca la flash, así que la pila va en PSRAM: el coste interno queda en ~0,7 KB y el mínimo vuelve a ~32 KB.
- **Fondo inicial durante 5 s** (no 30): al arrancar en una sala más ruidosa que el valor por defecto (−60 dBFS frente a −50/−55 medidos), en los primeros 25 s hubo 4 falsas detecciones de sonido sostenido.
- **Apagado:** brillo 0, `esp_lcd_panel_disp_on_off(false)` y `lv_display_enable_invalidation(false)`. El toque que despierta lo recoge una capa transparente en `lv_layer_top()`, que se quita al soltar el dedo. El BOOT que despierta tampoco hace nada más.
- **Fallo corregido (2026-12-07, lo vio el usuario):** al despertarla con un toque o moviéndola, se apagaba en el mismo milisegundo. La presencia apuntada por un evento podía ser 1 ms posterior al `now` del ciclo, y la resta sin signo daba un reposo enorme. Ahora `pres_sm_tick` trata un reposo negativo como 0 y `ui_presence_tick` vuelve a leer la hora tras los eventos. Hay test en host. Verificado en la placa: toque, movimiento y BOOT encienden y la pantalla se queda encendida. Mis pruebas anteriores encendían desde la consola, por otro camino, y no lo detectaron.
- **Mínimo absoluto de «fuerte»:** −62 dBFS (`PRES_ABS_MIN_DB`).

## Enmienda 1 · El sonido despierta pero no mantiene encendida (usuario, 2026-12-07)

Estado: **aprobada** («sí, haz la opción 2 e impleméntala»).

- **Motivo:** con la tele puesta, la pantalla no se apagaba nunca. En los 25 min de un pomodoro hubo 219 detecciones de sonido sostenido, entre −60 y −27 dBFS, con el fondo en unos −70. En nuestras medidas, los niveles de la tele y de la voz se solapan, así que subir el margen solo lo arreglaba en parte.
- **REQ-PRE-04b:** el sonido sostenido solo cuenta como presencia con la **pantalla apagada**: la enciende, como hasta ahora (REQ-PRE-03).
  - Con la pantalla encendida, incluido el reposo `sleepy` a brillo bajo, el sonido no reinicia la cuenta de inactividad ni saca a la cara de `sleepy`. Para eso están el toque, el movimiento, el botón y las notificaciones.
  - El fondo y el medidor siguen funcionando igual, y `presence` sigue contando las detecciones.
- **AC-PRE-10:**
  - Test en host: con la pantalla encendida, un sonido no cambia el último momento de presencia y la pantalla se apaga a su hora; con la pantalla apagada, la enciende.
  - En la placa, con la tele puesta, la pantalla se apaga tras el reposo configurado.

## Enmienda 2 · De noche, el sonido no despierta (usuario, 2026-12-08)

Estado: **aprobada** («sí, haz la opción 1 y flashea la placa»).

- **Motivo:** tras la enmienda 1, de noche la tele seguía encendiendo la pantalla apagada. Se apagaba a los 2 min y volvía a encenderse: 10 apagados y 10 encendidos en una noche. Las detecciones iban de −61 a −38 dBFS, con el fondo en −71 y el umbral en −61. De noche nadie habla a la placa, y una pantalla que se enciende sola en una habitación a oscuras es justo lo que la franja quiere evitar.
- **REQ-PRE-04c:** dentro de la franja nocturna (REQ-PRE-08), el sonido sostenido no enciende la pantalla. Siguen encendiéndola el toque, el botón, el movimiento y las notificaciones que lo permiten de noche (REQ-PRE-07).
  - Fuera de la franja, o sin franja (desactivada o sin hora válida, REQ-PRE-09), el sonido la enciende como en la enmienda 1.
  - El fondo y el medidor siguen igual, y `presence` sigue contando las detecciones.
- **AC-PRE-11:**
  - Test en host: con la pantalla apagada de noche, el sonido no la enciende y la deja en `PRES_NO_CHANGE`; de día, apagada, sí la enciende.
  - En la placa, en la franja nocturna y con sonido sostenido, la pantalla apagada sigue apagada (log `mic: sustained sound` sin «screen on (sound)»).

## Fuera de alcance

- Light-sleep o deep-sleep del ESP32-S3 (ahorro de batería real): requiere otra spec.
- Detección de voz o palabras, reconocimiento de sonidos: solo nivel.
- Configurar estos ajustes desde la pantalla o el portal.
- Jornada laboral más allá de la franja nocturna (por ejemplo, pomodoro según horario): fase 3.

## Trazabilidad

| REQ | Implementación | AC | Evidencia |
|---|---|---|---|
| REQ-PRE-01..03 | `components/presence` (`pres_sm_*`), `main/ui/ui_presence.c`, `main/ui/ui.c`, `main/ui/ui_face.c`, `main/display_bus.c` | AC-PRE-01, AC-PRE-02, AC-PRE-07 | Tests en host. Placa (2026-12-07): con `presence test 10 20`, `sleepy` a los 10 s y «screen off (idle)» a los 20 s; apagada, `renders` quieto en 1022 durante 20 s (AC-PRE-07). Toque y movimiento despiertan y la pantalla se queda encendida (usuario, tras corregir el fallo del reposo negativo) |
| REQ-PRE-04..05b | `components/presence` (nivel, fondo, medidor), `main/mic.c`, `main/sound.c` (`sound_recent`) | AC-PRE-01, AC-PRE-03, AC-PRE-05, AC-PRE-09 | Tests en host (palmada no, conversación con pausas sí, umbral). Placa: fondo de la sala entre −70 y −53 dBFS, detecciones con voz y ruido real. AC-PRE-03 pendiente de que el usuario hable o dé una palmada. AC-PRE-09: el audio solo se usa en `mic_task` para calcular el nivel |
| REQ-PRE-06 | `components/motion` (`shake.c`, `motion.c`) | AC-PRE-01, AC-PRE-04 | Tests en host (0,07 g no, 0,14 g sí, como mucho una por segundo). Placa: quieta, pico de 0,002–0,016 g. AC-PRE-04 pendiente: hay que cogerla |
| REQ-PRE-07..09 | `main/ui/ui.c` (notificaciones), `main/ui/ui_presence.c`, `components/presence` | AC-PRE-05, AC-PRE-06 | Placa (2026-12-07): apagada, una notificación la enciende («screen on (notification)»). Con la noche de 13:50 a 13:56: «screen off (night)» tras 2 min, la de información se queda en silencio («kept quiet»), la de aviso enciende. Con la noche de 13:57 a 14:01 y la pantalla apagada: «screen on (night end)» |
| REQ-PRE-10..12 | `components/presence/presence.c` (NVS `presence`), `main/console.c`, `main/main.c` | AC-PRE-02..06 | `presence`, `presence set`, `presence test`, `presence meter`, `screen` y la línea `diag` usados en las pruebas |
| REQ-PRE-13 | `main/mic.c` (pila y búferes en PSRAM) | AC-PRE-08 | Placa (2026-12-07): coste interno de ~0,7 KB; 30 min con micrófonos, clima y cara activos, sin reinicios; RAM interna en reposo ~71 KB, mínimo 30,9 KB (≥ 30); `face bench` a 35 fps con los micrófonos leyendo |
| REQ-PRE-04c (enm. 2) | `components/presence/presence_logic.c` (`was_night`), `main/ui/ui_presence.c` | AC-PRE-11 | 2026-12-08: test en host en verde (2564 comprobaciones). En la placa, con la franja de 11:54 a 12:06, `margin_db 4` para provocar detecciones y la pantalla apagada por consola: 36 «sustained sound» (−53 a −45 dBFS) en 2,5 min y ningún «screen on (sound)»; la pantalla siguió apagada. Ajustes restaurados (00:00–07:00, `margin_db 10`) |
| REQ-PRE-04b (enm. 1) | `components/presence/presence_logic.c`, `main/ui/ui_presence.c` | AC-PRE-10 | 2026-12-07: test en host en verde (2562 comprobaciones). En la placa, con `presence test 20 40`: `sleepy` a los 20 s y apagado a los 40 s, primero con la sala en silencio. Con la tele puesta (nivel de hasta −40 dBFS): se apagó a los 40 s sin tocarla, dos veces, y en 2,5 min apagada la tele no la volvió a encender. Riesgo: una tele alta y continua sí puede encenderla (es sonido sostenido); si pasa, subir `margin_db` |
