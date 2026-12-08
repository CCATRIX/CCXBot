# SPEC-007 · Pomodoro

Estado: **Aprobada** (2026-12-07, «impleméntalo según consideres, y ponlo en la pantalla que mejor consideres»: las decisiones toman la opción propuesta) e **implementada**. Verificada en la placa salvo lo que pide al usuario (AC-POM-03, AC-POM-04 en la placa, AC-POM-08 y AC-POM-09).
Implementación prevista: `components/pomodoro` (lógica pura: fases, tiempos, pausa, ciclo, contador del día y ajustes; con tests en host), `main/ui/ui_pomodoro.c` (pantalla), `main/ui/ui_face.c` (expresión `focused` y anillo de progreso), `main/sound.c` (tonos de fase) · Tests: `tests/host/`

## Contexto

- Es la **fase 3 («Local útil»)** de `docs/vision.md`: «trabajo, descanso corto y largo, y ciclos configurables. La cara acompaña cada fase y suena al cambiar». Funciona sin internet (principio de degradación elegante).
- **La técnica Pomodoro** (Francesco Cirillo), según su descripción habitual (Wikipedia y guías divulgativas, consultadas el 2026-12-08; la duración del descanso largo varía entre fuentes):
  - se trabaja en una sola tarea durante un bloque fijo (25 min), el «pomodoro»;
  - después hay un descanso corto (5 min);
  - cada 4 pomodoros, un descanso largo (15–30 min);
  - un pomodoro no se divide: si se abandona, no cuenta;
  - los descansos se respetan.
- **Se apoya en:**
  - SPEC-003: fila de pantallas, ajustes, notificaciones con prioridad, sonidos generados y hora;
  - SPEC-004: `face_set` (REQ-CAR-11), expresiones y protección AMOLED;
  - SPEC-005: apagado por inactividad y modo noche.

## Definiciones

- **Fase:** `idle` (parado), `work` (trabajo), `short_break` (descanso corto) o `long_break` (descanso largo).
- **Ciclo:** N pomodoros de trabajo (4 por defecto) con sus descansos cortos, terminados en un descanso largo.
- **Pomodoro completado:** una fase `work` que llega a 0. Uno parado antes de acabar no cuenta.

## Requisitos

### Temporizador

- **REQ-POM-01:** la lógica de fases es una **máquina de estados pura** con tests en host. Recibe el tiempo (ms) y las órdenes (empezar, pausar, reanudar, parar, saltar fase) y decide la fase, el tiempo restante y el número de pomodoro dentro del ciclo.
- **REQ-POM-02:** secuencia:
  - `work` → `short_break` → `work` … hasta completar N pomodoros;
  - tras el N-ésimo, `long_break`; al terminar el descanso largo, el ciclo vuelve a empezar desde el pomodoro 1.
- **REQ-POM-03:** transiciones:
  - al terminar `work`, el descanso **empieza solo**;
  - al terminar un descanso, el siguiente `work` **espera a que el usuario lo arranque** («Ready?»): así no corre un pomodoro sin nadie delante.
  - (Decisión abierta 2.)
- **REQ-POM-04:** **pausa:** se puede pausar y reanudar cualquier fase; el tiempo restante se conserva. Una pausa de `work` de más de **10 min** anula ese pomodoro: vuelve a `idle` sin contarlo, fiel a «un pomodoro no se divide».
- **REQ-POM-05:** **parar** vuelve a `idle` y no cuenta el pomodoro en curso. **Saltar** termina la fase actual como si hubiera acabado; un `work` saltado no cuenta como completado.
- **REQ-POM-06:** el tiempo se mide con el reloj monotónico del sistema, no con la hora de pared: un ajuste de NTP o el cambio de horario no alargan ni acortan una fase. Precisión: ±1 s por fase.

### Pantalla

- **REQ-POM-07:** una pantalla **Pomodoro** nueva en la fila, a la **derecha de la Cara**. La fila queda Estado | Cara (inicio) | Pomodoro | Reloj | Ahora | Días. (Decisión abierta 1.)
- **REQ-POM-08:** la pantalla muestra:
  - un **anillo de progreso** junto al borde del círculo, que se vacía según pasa la fase, con el color de la fase (`theme.h`: trabajo en naranja de acento; descansos en un color de la paleta de SPEC-002 que se fijará al implementar, con contraste comprobado);
  - el **tiempo restante** en grande (MM:SS);
  - la fase en texto («Focus», «Short break», «Long break», «Ready?»; interfaz en inglés);
  - el pomodoro actual del ciclo como puntos (●●○○);
  - los pomodoros **completados hoy**.
- **REQ-POM-09:** controles táctiles:
  - **toque** en el centro: empezar, pausar o reanudar;
  - **pulsación larga** (1 s): menú con «Skip» y «Stop»;
  - en pausa, el tiempo parpadea despacio.
  - El deslizamiento lateral sigue cambiando de pantalla, sin tocar el temporizador.
- **REQ-POM-10:** con un pomodoro en marcha, en las **demás pantallas** aparece un **anillo fino de progreso** en el borde. En la Cara va por fuera de los ojos, sin taparlos. Así se ve que corre sin ir a su pantalla.

### Cara y sonido

- **REQ-POM-11:** **expresión nueva `focused`**: ojos algo entornados, con un párpado plano y bajo, mirada al frente y pocos movimientos; los gestos (REQ-CAR-08b) se desactivan. Durante `work` la cara usa `focused` como expresión base, en lugar de `neutral`, `bored` o `sleepy`. El diseño se añade a la hoja de expresiones (`tools/facesheet.py`) para que el usuario lo apruebe antes de darlo por bueno.
- **REQ-POM-12:** en los cambios de fase:
  - **fin de `work`:** `happy` 3 s y un tono de «bien hecho»;
  - **fin de un descanso:** `surprised` 1 s y un tono de «volvemos»;
  - **fin del ciclo:** un tono algo más largo.
  - Los tonos se **generan en el firmware** (como REQ-CAR-14), son distintos de los de las notificaciones y respetan el volumen. Se puede silenciar el pomodoro sin silenciar las notificaciones.
- **REQ-POM-13:** al cambiar de fase, si la pantalla está apagada (SPEC-005), **se enciende** y muestra la pantalla Pomodoro unos segundos; después vuelve a lo que rija la presencia.

### Convivencia con la presencia y las notificaciones

- **REQ-POM-14:** durante `work` (en marcha, no en pausa), la pantalla **no se apaga por inactividad**: el usuario puede estar concentrado en silencio. En los descansos y en `idle` rige la SPEC-005. La franja nocturna no cambia: un pomodoro en marcha de noche se comporta como de día.
- **REQ-POM-15:** durante `work`:
  - las notificaciones de **información** se guardan en silencio (sin banner, tono ni reacción) y se muestran al empezar el descanso;
  - las de **aviso**, con banner pero sin tono;
  - las **urgentes**, como siempre.
  - (Decisión abierta 3.)
- **REQ-POM-16:** al completar un ciclo, se publica una notificación de información del origen `pomodoro` («Cycle complete: 4 pomodoros»), que queda en el centro de notificaciones.

### Ajustes, persistencia y consola

- **REQ-POM-17:** ajustes en NVS, espacio `pomodoro`:

  | Clave | Por defecto | Rango |
  |---|---|---|
  | `work_min` | 25 | 5–90 |
  | `short_min` | 5 | 1–30 |
  | `long_min` | 15 | 5–60 |
  | `cycle` | 4 | 2–8 |
  | `sound` | sí | sí / no |

  Un valor ausente o fuera de rango usa el valor por defecto con aviso en el log. Configurarlos desde la pantalla de Ajustes queda **pendiente** (no bloquea esta spec).
- **REQ-POM-18:** el **contador de pomodoros completados hoy** se guarda en NVS con su fecha local y se pone a 0 al cambiar de día (con hora válida). Sobrevive a un reinicio. Un temporizador en marcha **no** se recupera tras un reinicio: vuelve a `idle`. (Decisión abierta 4.)
- **REQ-POM-19:** órdenes de consola:
  - `pomodoro`: fase, tiempo restante, pomodoro del ciclo y contador del día;
  - `pomodoro start|pause|resume|stop|skip`;
  - `pomodoro set <clave> <valor>`;
  - `pomodoro test <work_s> <short_s> <long_s>`: tiempos en segundos solo en RAM, para probar un ciclo entero en un par de minutos;
  - `pomodoro test off`.
- **REQ-POM-20:** memoria: sin RAM interna nueva más allá de los objetos de LVGL de la pantalla; se sigue cumpliendo REQ-SIS-38. La cara mantiene ≥ 30 fps con el anillo fino visible.

## Criterios de aceptación

| AC | Criterio | Verificación |
|---|---|---|
| AC-POM-01 | Tests en host: secuencia de un ciclo completo, descanso largo tras N, arranque automático del descanso y espera del trabajo, pausa y reanudación, anulación por pausa larga, parar y saltar (sin contar), contador del día con cambio de fecha, ajustes fuera de rango, reloj monotónico (un salto de la hora de pared no cambia nada) | `make -C tests/host` |
| AC-POM-02 | Con `pomodoro test 20 10 15` y ciclo 2: un ciclo entero en la placa con las transiciones, los sonidos y las expresiones de REQ-POM-12 | Log con marcas de tiempo y observación |
| AC-POM-03 | La pantalla Pomodoro se ve completa en el círculo: anillo, tiempo, fase, puntos del ciclo y contador | `snap` y observación del usuario |
| AC-POM-04 | Con un pomodoro en marcha, el anillo fino aparece en Cara, Reloj, Ahora y Días; la cara sigue ≥ 30 fps | `snap`, `face bench` |
| AC-POM-05 | Durante `work`, la pantalla no se apaga por inactividad (con `presence test`); en el descanso, sí | Log |
| AC-POM-06 | Durante `work`, una notificación de información no muestra banner ni suena y aparece al empezar el descanso; una urgente interrumpe | Log y observación |
| AC-POM-07 | Tras reiniciar, el contador del día se conserva y el temporizador vuelve a `idle` | Log |
| AC-POM-08 | La expresión `focused` aprobada por el usuario en la hoja de expresiones | Hoja y observación |
| AC-POM-09 | 30 min con un pomodoro en marcha: sin reinicios, RAM interna mínima ≥ 30 KB | Diagnóstico y `mem` |

## Decisiones (aprobadas con la opción propuesta)

1. **Lugar en la fila:** a la derecha de la Cara, a un deslizamiento del inicio. La fila queda Estado | Cara | Pomodoro | Reloj | Ahora | Días, y la orden `tile` pasa a 0..5.
2. **Arranque de fases:** el descanso empieza solo y el trabajo espera un toque.
3. **Notificaciones durante el trabajo:**
   - información, guardada en silencio; al acabar el trabajo se enseña la última;
   - aviso, con banner y sin tono;
   - urgente, como siempre.
4. **Reinicio:** el temporizador vuelve a parado y el contador del día se conserva.
5. **Tiempos por defecto:** 25/5/15 minutos y ciclo de 4.

## Notas de implementación

- **Lógica:** en `components/pomodoro/pomodoro_logic.c`. Si el tick llega tarde, la fase siguiente empieza donde acabó la anterior: no se pierde ni se gana tiempo. Es a prueba del desbordamiento del contador de ms.
- **Ciclo:** «fin del ciclo» es el último trabajo completado, el que abre el descanso largo. Ahí suena el tono largo y se publica la notificación. Parar no reinicia el ciclo: el siguiente trabajo es el mismo número.
- **Pantalla:**
  - anillo de 14 px que se vacía en sentido antihorario desde arriba, naranja en el trabajo y verde (`CCX_OK`) en los descansos;
  - tiempo en la fuente del reloj, fase en texto (naranja en el trabajo), puntos del ciclo, ayuda («Tap to start», «Tap to resume», «Hold for skip / stop») y «Today: N»;
  - en pausa, «Paused» y el tiempo parpadea;
  - la pulsación larga abre «Skip phase» y «Stop»; un toque fuera los cierra.
- **Anillo fino (REQ-POM-10):** un `lv_arc` de 5 px en `lv_layer_top()`, sin pista y sin toque, que solo se actualiza cuando cambia una milésima. No sale en `snap`, que captura solo la pantalla activa.
- **Expresión `focused`:**
  - párpado al 26 % e inclinado 12° hacia dentro, con reflejo y ojos algo más juntos;
  - mientras está concentrada, la mirada aleatoria se reduce al 25 % y no hay gestos;
  - las reacciones (feliz, sorprendida, mareo) se ven por encima.
  - `tools/facesheet.py` dibuja los párpados de los dos ojos inclinados hacia el mismo lado, también en `sad`; en la placa salen bien reflejados. El fallo es de la hoja, no del firmware, y queda pendiente.
- **Presencia:**
  - durante el trabajo en marcha, `ui_presence_tick` renueva la última presencia;
  - el cambio de fase usa la causa nueva `pomodoro`;
  - si la pantalla estaba apagada, muestra la pantalla Pomodoro 8 s y vuelve a la cara si no se ha tocado.
- **Sonidos:** arpegios propios en Do mayor (`SOUND_POM_DONE`, `SOUND_POM_BACK`, `SOUND_POM_CYCLE`). Con `sound off` no suenan y las notificaciones siguen sonando.

## Fuera de alcance

- Lista de tareas o etiquetas por pomodoro (qué tarea se hizo): se puede añadir con el backend (etapa 2).
- Estadísticas históricas más allá del contador de hoy.
- Ajustes desde la pantalla (pendiente común con SPEC-005 y SPEC-006).
- Control por voz.

## Trazabilidad

| REQ | Implementación | AC | Evidencia |
|---|---|---|---|
| REQ-POM-01..06 | `components/pomodoro/pomodoro_logic.c` | AC-POM-01, AC-POM-02 | 2026-12-07: tests en host (ciclo, pausa, anulación, parar y saltar, tick tardío, desbordamiento, día, ajustes); en la placa, con `pomodoro test 20 10 15 2`: trabajo → descanso corto → espera → trabajo con pausa y reanudación → fin del ciclo → descanso largo → espera |
| REQ-POM-07..10 | `main/ui/ui_pomodoro.c`, `main/ui/ui.c` | AC-POM-03, AC-POM-04 | 2026-12-07: `snap` de la pantalla con el trabajo en marcha; `face bench` a 35 fps con un pomodoro en marcha. El usuario confirma en la placa que el pomodoro funciona y que el anillo fino aparece en todas las pantallas |
| REQ-POM-11..13 | `components/face/face_geom.c`, `components/face/face_brain.c`, `main/sound.c`, `main/ui/ui_pomodoro.c` | AC-POM-02, AC-POM-08 | 2026-12-07: tests de la cara concentrada; `snap` de `focused` en la placa. Pendiente: visto bueno del usuario a la expresión y a los tonos |
| REQ-POM-14..16 | `main/ui/ui_presence.c`, `main/ui/ui.c`, `main/ui/ui_pomodoro.c` | AC-POM-05, AC-POM-06 | 2026-12-07: con `presence test 8 12`, sin apagado durante 25 s de trabajo y apagado en el descanso largo; información guardada y enseñada al acabar el trabajo; notificación «Cycle complete» publicada |
| REQ-POM-17..20 | `components/pomodoro/pomodoro.c`, `main/console.c` | AC-POM-07, AC-POM-09 | 2026-12-07: el contador del día se guarda en NVS con cada pomodoro completado (`Today: 3` tras reiniciar). RAM interna mínima de 31,0 KB con un pomodoro en marcha y una descarga TLS. Un arranque bajó a 28,6 KB: la descarga de avisos coincidió con el guardado de una notificación en la flash (riesgo previo, en pendientes). Falta la prueba de 30 min |
