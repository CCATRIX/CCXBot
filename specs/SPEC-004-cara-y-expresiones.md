# SPEC-004 · Cara y expresiones

Estado: Aprobada (2026-12-07); implementada y verificada en la placa salvo la revisión visual de las expresiones por el usuario (AC-CAR-02..06)
Implementación: `components/face` (`face_geom.c`, `face_brain.c` y `face_anim.c`, lógica pura), `main/ui/ui_face.c` (dibujo con LVGL), `components/motion` (IMU QMI8658 con driver propio, ADR-007, y `shake.c`), `main/sound.c` (sonido de mareo) · Herramientas: `tools/facesheet.py` (hoja de expresiones en PNG para revisarla antes de implementar) · Tests: `tests/host/`

## Contexto

- Es el primer bloque de la **fase 2 («Personalidad»)** de `docs/vision.md`: la cara pasa a ser la pantalla inicial. El ciclo del día y el modo noche por sonido (micrófonos) van en una spec aparte (SPEC-005), que se apoyará en esta.
- **Referencia visual:** el firmware original de la placa (fotos locales en `Photos-1-001/`, fuera de git). La placa va dentro de un cuerpo de astronauta, con la pantalla como visor. Muestra dos ojos naranjas sobre negro:
  - neutral: dos óvalos rellenos;
  - parpadeo y dormido: dos líneas horizontales;
  - aburrido: párpado superior a media altura;
  - sorprendido: ojos redondos con reflejos blancos;
  - triste: párpados caídos hacia fuera;
  - feliz: arcos «^ ^»;
  - mareado: espirales que giran, con sonido al agitar la placa.
- **Decisiones del usuario** que aplican:
  - Se usan las expresiones del firmware original **rediseñadas con variaciones propias**: no son copia y no se reutilizan sus imágenes ni sus sonidos (autor desconocido y sin licencia conocida: solo tenemos el binario; 2026-12-06).
  - El sonido es nuevo y lo genera el propio firmware.
  - Fondo negro y naranja principal (SPEC-002): ojos #F28C28 (REQ-VIS-03) y reflejos blancos.
- **Lo que deja la SPEC-003:**
  - navegación con `lv_tileview` y BOOT para volver;
  - centro de notificaciones con cola de alertas por prioridad;
  - `sound_play()`;
  - consola de pruebas;
  - medida de fps con la orden `swipe`.

  Presupuesto de memoria de REQ-SIS-38: ≥ 80 KB internos en reposo y ≥ 30 KB de mínimo.
- **Rendimiento medido:** un redibujado de pantalla completa cuesta unos 40 ms (deducido de los 25–27 fps medidos al deslizar). La cara debe animarse **redibujando solo la zona de los ojos**, nunca la pantalla entera.
- **IMU:** QMI8658 en el bus I2C (0x6B). El BSP no lo cubre (`BSP_CAPS_IMU=0`). ADR-001 prevé el componente `waveshare/qmi8658`; antes de añadirlo se comprueba su licencia, y si no es compatible se escribe un driver mínimo propio, como con la PMU y el RTC (ADR-007 en ese caso).

## Requisitos

### Diseño de las expresiones

- **REQ-CAR-01:** antes de escribir el código de dibujo, una herramienta en el host (`tools/facesheet.py`) debe generar una **hoja con todas las expresiones** a tamaño real (466×466, fondo negro, círculo de la pantalla marcado), a partir de la misma geometría que usará el firmware. **El usuario la aprueba antes de implementar el dibujo** (lección de la maqueta rechazada del 2026-12-06).
- **REQ-CAR-02:** las expresiones deben ser:

  | Expresión | Rasgos |
  |---|---|
  | `neutral` | Dos ojos ovalados rellenos (rectángulo redondeado alto) |
  | `blink` | Parpadeo: los ojos se cierran hasta ser una línea y se abren (≈150 ms) |
  | `sleepy` | Ojos cerrados (línea), para reposo largo y para el futuro modo noche |
  | `bored` | Párpado superior plano a media altura |
  | `surprised` | Ojos redondos más grandes, con un reflejo blanco |
  | `sad` | Párpado superior inclinado hacia fuera; ojos algo más bajos |
  | `happy` | Arcos hacia arriba («^ ^»), sin relleno inferior |
  | `dizzy` | Espirales que giran en sentidos opuestos en cada ojo |

  Variaciones propias frente al original: proporciones y separación distintas, reflejo blanco (REQ-VIS-03) también en `neutral` y `happy`, y transiciones interpoladas en lugar de cambios de imagen.
- **REQ-CAR-03:** la geometría de cada expresión se describe con datos (tamaño, posición, radio, ángulo y altura de párpado de cada ojo) en un módulo de lógica pura (`components/face`). Un cambio de expresión **interpola** esos datos durante 150–300 ms, según la expresión, en lugar de saltar. La espiral de `dizzy` es la única forma que no se interpola: entra con un fundido.
- **REQ-CAR-04:** los ojos son del naranja principal y los reflejos blancos, sobre negro (REQ-VIS-02 y REQ-VIS-03). Ningún color literal fuera de `main/theme.h` (AC-VIS-01).

### Pantalla de inicio

- **REQ-CAR-05:** la cara debe ser la **pantalla de inicio**. Fila del `lv_tileview`:

  | Posición | Pantalla |
  |---|---|
  | 0 | Estado |
  | 1 | **Cara** (inicio) |
  | 2 | Reloj (la pantalla de inicio actual de la SPEC-003, con hora, fecha, iconos y contador) |

  Los gestos de la SPEC-003 pasan a la cara:
  - pulsación larga: Ajustes;
  - deslizar desde arriba: centro de notificaciones;
  - BOOT: vuelve a la cara.
- **REQ-CAR-06:** mientras haya notificaciones sin leer, la cara muestra un **punto** pequeño arriba, con el color de la prioridad más alta sin leer (CCX_PRIO_COLOR). No muestra texto.

### Comportamiento

- **REQ-CAR-07:** el comportamiento lo decide una **máquina de estados pura** (`components/face`, sin LVGL ni FreeRTOS). Recibe el tiempo y los eventos (toque, agitado, notificación por prioridad, batería baja, interacción) y devuelve la expresión y la mirada. La interfaz solo dibuja lo que esa máquina decide.
- **REQ-CAR-08:** en reposo:
  - la cara está en `neutral`;
  - **parpadea** a intervalos aleatorios de 2 a 6 s, a veces con doble parpadeo. El parpadeo es un movimiento rápido (unos 75 ms para cerrar y otros tantos para abrir) en el que la figura naranja se cierra a la vez **desde el borde superior y el inferior hacia el centro** hasta quedar en una línea, y vuelve a abrirse; el reflejo se encoge con ella. Además de dar vida, apaga casi todos los píxeles de los ojos durante un instante, lo que contribuye a la protección AMOLED (REQ-CAR-15). Precisión del usuario del 2026-12-07;
  - **mueve la mirada** cada 3 a 10 s: los dos ojos se desplazan juntos (hasta ±26 px en horizontal y ±16 px en vertical), y el **reflejo blanco hace de pupila**, adelantándose dentro del ojo hacia donde mira (hasta ±22 px), para que se note a qué lado mira. Propuesta del usuario del 2026-12-07; se ve en la hoja (`look left`, `look up`, `look right`).
- **REQ-CAR-09:** sin interacción, la cara pasa a `bored` a los 5 min y a `sleepy` a los 15 min. Cualquier toque o un agitado la devuelven a `neutral`, pasando por `surprised` si estaba en `sleepy`.
- **REQ-CAR-10:** reacciones:

  | Evento | Reacción |
  |---|---|
  | Toque corto en la cara | `happy` durante 2 s y vuelta al reposo |
  | Agitar la placa | `dizzy` mientras dura y 3 s después, con su **sonido de mareo** |
  | Notificación de información | Un parpadeo y una mirada hacia arriba |
  | Notificación de aviso | `surprised` durante 2 s |
  | Notificación urgente | `surprised` durante 2 s y después `sad` hasta que se abra o se lea |
  | Batería baja (REQ-SIS-37) | `sad` durante 5 s |

  Las reacciones dependen de la **prioridad**, nunca del origen (REQ-SIS-36). El banner y el tono de la SPEC-003 se mantienen.
- **REQ-CAR-11:** una función pública `face_set(expresion, duracion_ms)` permite fijar una expresión temporal desde otros módulos (pomodoro en la fase 3, Discord en la etapa 2). La consola de pruebas añade `face <expresion> [segundos]` y `face auto`.

### Movimiento (IMU)

- **REQ-CAR-12:** un módulo `components/motion` lee el QMI8658 por el bus I2C del BSP (REQ-CON-04) a 50 Hz como mínimo. Un detector de **agitado** en lógica pura, con tests en host, lo declara cuando la variación de la aceleración supera un umbral durante 300 ms o más. Una sola sacudida o un golpe en la mesa no cuentan.
- **REQ-CAR-13:** si el IMU no responde, la cara funciona igual pero sin reacción al agitado, y queda un aviso en el log y en el diagnóstico (REQ-SIS-27).

### Sonido

- **REQ-CAR-14:** el sonido de mareo y un «chirrido» corto de alegría (opcional en el toque) se **generan en el firmware** (barrido de frecuencia con envolvente) en el módulo `sound` existente, con el volumen de los ajustes. No se usa ningún archivo de audio de terceros.

### Protección AMOLED

- **REQ-CAR-15:** ningún píxel de la cara debe quedar encendido y fijo más de 60 s:
  - los ojos se mueven y parpadean (REQ-CAR-08);
  - además, toda la cara se desplaza unos píxeles (hasta ±12 px) cada 2 min.
- **REQ-CAR-16:** en `sleepy`, el brillo baja al 30 % del ajuste del usuario, y se recupera al volver a `neutral`. El apagado nocturno lo define la SPEC-005.

### Rendimiento y memoria

- **REQ-CAR-17:** las animaciones de la cara (parpadeo, mirada, transición, espiral) deben ir a **30 fps o más**, medido en la placa con una orden de consola, y redibujar solo el rectángulo que ocupan los ojos.
- **REQ-CAR-18:** la cara no debe empeorar el presupuesto de REQ-SIS-38 (≥ 80 KB internos en reposo y ≥ 30 KB de mínimo). Sus búferes, si los hay, van en PSRAM.

## Decisiones

- **Dibujo con objetos de LVGL** (rectángulos redondeados para los ojos y objetos negros como párpados), animados con sus propias animaciones. LVGL invalida solo lo que cambia. La espiral es un arco o una imagen generada en el arranque, rotada. Alternativa descartada: un canvas propio de pantalla completa, demasiado caro de redibujar (~40 ms por fotograma).
- **El reloj no desaparece:** pasa a su propia pantalla, a la derecha de la cara.
- **Orden de trabajo:**
  1. `face` puro con sus tests y `tools/facesheet.py`;
  2. **aprobación de la hoja por el usuario**;
  3. dibujo en LVGL y medida de fps;
  4. IMU y agitado;
  5. sonidos;
  6. protección AMOLED.

## Enmiendas

### Enmienda 1 · Ojos más grandes y con vida propia (usuario, 2026-12-07)

Tras verlos en la placa, el usuario pidió:
- ojos «un poco más grandes, anchos y altos», cuidando la proporción;
- que no se muevan en espejo, sino que la figura naranja entera vaya a un lado y a otro y suba y baje un poco, de la forma más natural y graciosa posible.

Cambios:
- **REQ-CAR-02 (tamaño):** neutral pasa de 88×128 a **104×148 px**, con proporción 1,42 (antes 1,45) y centros a 186 px (antes 168). El resto de expresiones crece en la misma medida: sorprendido 146, feliz 124 y mareado 132, con espiral de 140 px.
- **REQ-CAR-08 (mirada), ampliado.** Lo decide `components/face/face_anim.c`, en lógica pura y con tests. Sobre la geometría de la expresión, **cada ojo tiene su propia pose**:
  - se mueve **entero**: ±34 px en horizontal y ±22 px en vertical, y el reflejo se desplaza además dentro del ojo;
  - lo mueve un **muelle con rebote** (~4 Hz, amortiguamiento 0,5): llega en ~150 ms y se pasa un poco;
  - el ojo del lado hacia el que mira **va delante**, y el otro le sigue **45 ms después**;
  - **perspectiva:** el ojo del lado hacia el que mira crece un 7 % y el otro encoge;
  - **mirar abajo baja el párpado**, y mirar arriba abre más los ojos;
  - se **estira** en la dirección del movimiento;
  - **respira**: ±2 px cada 4,2 s, y más lento y profundo cuando está dormido;
  - hace **micromovimientos** cada 0,6–2 s.
  - La mirada cambia cada **1,5–5 s** (antes cada 3–10 s).
- **REQ-CAR-08b (gestos), nuevo.** En reposo (neutral o aburrido), cada 12–40 s hace uno de estos gestos:
  - mirar alrededor (35 %);
  - **curioso**, con un ojo muy abierto y el otro entornado (30 %);
  - **guiño** (20 %);
  - **saltito** con dos botes (15 %).
  - Al tocarla, además de alegrarse, da el saltito.
  - Los cambios de expresión **rebotan** un poco (*ease-out-back*); el parpadeo no.
- **Pantalla:** ningún ojo se sale de la pantalla redonda (6 px de margen). Si con el rebote y la perspectiva fuera a salirse, se acerca al centro lo justo. Hay un test que recorre todas las combinaciones.
- **Consola:** `face look <x> <y>` y `face quirk <wink-left|wink-right|curious-left|curious-right|hop|scan>`.
- **Hoja de expresiones** regenerada con 16 paneles: las 8 expresiones, más miradas, guiño, curioso, saltito, sorprendido mirando abajo a la derecha y triste mirando abajo. **Aprobada por el usuario el 2026-12-07 (AC-CAR-01).**
- **Memoria (REQ-CAR-18):** como los ojos ya no se quedan quietos, la pantalla envía trozos casi siempre. La RAM interna oscila entre ~65 y ~100 KB, según haya o no trozos en vuelo, y el mínimo medido es de 32 KB (límite: 30). Quedó resuelto con la enmienda 2: al girar sobre búferes propios aptos para DMA, la RAM interna queda fija en 82 KB, con un mínimo de 50 KB.

### Enmienda 2 · Orientación de la pantalla (usuario, 2026-12-07)

- **REQ-CAR-19 (nuevo):** la placa se usa con el **puerto USB abajo y los botones arriba**, girada **90°** respecto a la orientación del BSP. La orientación es **fija**, sin giro automático por el IMU, según indicó el usuario.
- **Implementación (definitiva): giro por software en el último paso.**
  - El panel se deja como lo configura el BSP: desfase 6,0, sin espejos.
  - `main/display_bus.c` intercepta `esp_lcd_panel_draw_bitmap` con `--wrap`. Cada trozo que envía LVGL se gira 90° por franjas, sobre dos búferes internos aptos para DMA de 9,3 KB, y se envía tal cual: se gira una franja mientras se envía la otra.
  - LVGL y el adaptador no se enteran, porque la pantalla es cuadrada.
  - El táctil intercambia ejes y refleja el eje Y en bruto. Se intercepta `esp_lcd_touch_new_i2c_cst9217`.
  - Se configura con `CCX_DISPLAY_ROTATION` en `main/config.h`, y la orden de consola `display` lo cambia en caliente.
- **Por qué no por hardware:** el giro con el MADCTL del CO5300 (intercambio de filas y columnas, MV) dejaba una **línea verde** en un borde. No desaparecía cambiando el desfase (6 u 8) ni borrando toda la memoria del panel. En su orientación de fábrica nunca aparece. No hemos aislado la causa; Arduino_GFX, en los ejemplos de Waveshare, comenta en `Arduino_CO5300.cpp`: «CO5300 does not support rotation». Con el giro por software, el usuario confirmó que ya se ve bien (2026-12-07).
- **Historia:**
  - Primero se probó 180°: boca abajo, con la línea verde a la izquierda.
  - Luego 90° por hardware: bien orientado, pero con la línea abajo.
  - El táctil iba en sentido contrario porque se reflejaba el eje equivocado; corregido, el usuario confirmó que ya va bien.
  - El firmware original (Arduino_GFX y LVGL 8) no aclaraba la orientación.
- **Coste medido (2026-12-07):**
  - Animación de la cara: 35 fps.
  - **Deslizamiento entre pantallas: 14–18 fps**, frente a 21–26 sin girar. Las ventanas que se envían al panel pasan a ser franjas verticales estrechas, y cada trozo se envía en dos partes que no se solapan con el dibujo.
  - **Memoria interna:** al enviar desde búferes propios aptos para DMA, la RAM interna deja de oscilar (explicación probable, sin aislar: el driver SPI ya no tiene que copiar cada trozo a un búfer temporal apto para DMA). Queda **fija en 82 KB, con un mínimo de 50 KB**, frente a la oscilación entre 65 y 100 KB con mínimo de 32. Esto resuelve la cuestión de memoria de la enmienda 1.
  - El deslizamiento queda por debajo de los 24 fps de REQ-SIS-12. **Decisión del usuario (2026-12-07):** se acepta y REQ-SIS-12 pasa a ≥ 15 fps con la pantalla girada (enmienda en la SPEC-003).
- **AC-CAR-12 (nuevo):** con el USB abajo, el texto de Estado, del Reloj y de Ajustes se lee derecho, no hay franjas en los bordes y los toques y gestos caen donde se tocan (deslizar desde arriba abre las notificaciones). Verificado por el usuario el 2026-12-07: la imagen sin línea y los deslizamientos en el sentido correcto.

### Enmienda 3 · Los ojos se deslizan al inclinar la placa (usuario, 2026-12-07)

Estado: **aprobada** (2026-12-07, «apruebo, impleméntala y haz las pruebas»: decisiones con la opción propuesta) e implementada (`components/face/face_tilt.c`, `main/ui/ui_face.c`, `motion_get_accel`, `CCX_TILT_MAP`). Idea tomada de `deskbot` (Apache-2.0, `docs/referencias.md`). La lógica se escribe aquí, en C y con tests propios; si se adapta alguna parte de su código, el fichero lo dirá en la cabecera y se conservará su `NOTICE`.

- **REQ-CAR-20 (nuevo):** al inclinar la placa respecto a su posición de reposo, los dos ojos se **deslizan hacia el lado que baja**, como si pesaran, y se quedan ahí mientras siga inclinada:
  - desplazamiento proporcional a la inclinación: unos **6 px por grado**, con una **zona muerta de 1,5°** (el pulso o la mesa no los mueven) y un **máximo de 60 px**, siempre dentro del círculo con el margen de `FACE_EDGE_MARGIN`;
  - movimiento con **muelle amortiguado**: llega en ~0,3 s, sin rebotes visibles;
  - si la placa se **queda quieta en la nueva posición 3 s** (apoyada inclinada), esa pasa a ser la nueva posición de reposo y los ojos vuelven al centro con suavidad. Así, una placa apoyada en ángulo no deja los ojos desplazados para siempre;
  - mientras está inclinada, la **mirada aleatoria** (REQ-CAR-08) se atenúa, y vuelve al recuperar el reposo;
  - los ejes se corresponden con la orientación de la pantalla (REQ-CAR-19, 90°): inclinar a la izquierda de quien mira mueve los ojos a la izquierda en pantalla.
- **REQ-CAR-21 (nuevo):** convivencia:
  - con `dizzy` (agitado) manda el mareo, sin deslizamiento;
  - funciona en todas las demás expresiones, incluida `sleepy`;
  - con la pantalla apagada (SPEC-005) no se calcula ni se dibuja nada; inclinarla sigue contando como «movida» (REQ-PRE-06).
- **REQ-CAR-22 (nuevo):** la inclinación se calcula con el **acelerómetro** que ya se lee a 50 Hz (REQ-CAR-12), sin activar el giroscopio: «quieta» es que la aceleración apenas cambie durante 0,8 s. El cálculo (ángulos, zona muerta, muelle y nueva posición de reposo) es **lógica pura con tests en host**. Si en la placa resulta tembloroso, se activará el giroscopio del QMI8658 en una revisión de esta enmienda.
- **Rendimiento:** la cara sigue a ≥ 30 fps (REQ-CAR-17) y sin memoria interna nueva (REQ-CAR-18).
- **Consola:** `face tilt` muestra los ángulos, la posición de reposo y el desplazamiento; `face tilt off|on` lo desactiva para comparar.
- **AC-CAR-13 (nuevo):** tests en host:
  - nada dentro de la zona muerta;
  - desplazamiento proporcional hasta el máximo;
  - sin sobrepasar el destino más de un 10 %;
  - nueva posición de reposo tras 3 s quieta y vuelta al centro;
  - ningún ojo fuera del círculo;
  - sin deslizamiento en `dizzy`.
- **AC-CAR-14 (nuevo):** en la placa:
  - inclinarla a cada lado y hacia delante y atrás mueve los ojos hacia el lado que baja;
  - al volver a plano vuelven al centro;
  - apoyada inclinada 3 s, se recentran;
  - `face bench` sigue a ≥ 30 fps.
  - Verificación: observación del usuario y `face tilt`.
- **Decisiones (aprobadas con la opción propuesta):** intensidad sutil (6 px/°, máximo de 60 px) y sin giro de la cara.
- **Geometría:** el desplazamiento es la proyección del cambio de la gravedad sobre el plano de la pantalla. Con la placa plana, las dos inclinaciones mueven los ojos en primer orden. Con la placa de pie, inclinarla hacia los lados los mueve en arco hacia el nuevo «abajo», e inclinarla hacia delante o atrás apenas los mueve, porque la gravedad casi no cambia en el plano de la pantalla.
- **Evidencia (2026-12-07):**
  - tests en host (AC-CAR-13): zona muerta, ~27 px a 6°, rebase < 10 %, llega en 0,3 s, máximo de 60 px, nueva posición de reposo a los 3 s, sin deslizamiento con mareo, lecturas inválidas, mapa de ejes y ningún ojo fuera del círculo;
  - en la placa (AC-CAR-14): el usuario levantó el borde derecho y los ojos fueron a la izquierda; levantó el de arriba y fueron hacia abajo. `face tilt` registró −32° → −60 px y +37° → +59 px. Plana y quieta: 0 px y nueva posición de reposo a los 3 s;
  - `face bench`: 35 fps con la inclinación activa; RAM interna 71,8 KB libres, mínimo 39,6 KB.

## Criterios de aceptación

| AC | Criterio | Evidencia |
|---|---|---|
| AC-CAR-01 | La hoja de expresiones (PNG) generada desde la geometría del firmware está aprobada por el usuario antes de implementar el dibujo | Aprobada por el usuario el 2026-12-07 (`docs/img/spec-004-expresiones.png`) |
| AC-CAR-02 | Al arrancar, la pantalla inicial es la cara; Estado queda a la izquierda y el reloj a la derecha; BOOT vuelve a la cara | Observación |
| AC-CAR-03 | `face <expresión>` muestra cada una de las 8 expresiones y las transiciones son suaves (sin saltos) | Observación del usuario |
| AC-CAR-04 | En reposo parpadea y mueve la mirada; a los 5 min pasa a `bored` y a los 15 min a `sleepy`, con el brillo al 30 %; un toque la despierta | Observación y log con marcas de tiempo (tiempos reducibles por consola para la prueba) |
| AC-CAR-05 | Agitar la placa pone `dizzy` con su sonido; un golpe en la mesa no | Observación del usuario y log del detector |
| AC-CAR-06 | Notificaciones de cada prioridad desde la consola provocan la reacción de REQ-CAR-10, y el punto de no leídas aparece con su color | Observación |
| AC-CAR-07 | Animaciones de la cara a ≥ 30 fps | Orden de consola de medida, log |
| AC-CAR-08 | Memoria tras 30 min con la cara activa: ≥ 80 KB internos en reposo y ≥ 30 KB de mínimo | Diagnóstico y orden `mem` |
| AC-CAR-09 | Tests en host para la máquina de estados (tiempos de reposo, reacciones por prioridad, vuelta al reposo, `face_set`), la interpolación de geometría y el detector de agitado (agitado sí, golpe no) | `make -C tests/host` en verde |
| AC-CAR-10 | Ningún color literal fuera de `theme.h`, ningún recurso de audio o imagen de terceros en el repo | `grep` y revisión |
| AC-CAR-11 | Sin IMU (simulado por consola o sin respuesta), la cara funciona y el log avisa | Log |

## Pendientes

- ~~Decisión abierta 1~~ (usuario, 2026-12-07): la cara queda **limpia, sin hora**. La hora está en la pantalla de reloj, a un deslizamiento.
- ~~Decisión abierta 2~~ (usuario, 2026-12-07): el toque en la cara es **silencioso**. El chirrido de REQ-CAR-14 no se usa por ahora; el sonido queda para el mareo y las notificaciones.
- ~~Licencia de `waveshare/qmi8658`~~ (2026-12-07): es «Custom», así que se usa un driver propio (ADR-007).
- **SPEC-005 (presencia, ciclo del día y modo noche):** horario y apagado de madrugada. Además, **apagado por inactividad a cualquier hora** (usuario, 2026-12-07): si durante un tiempo no detecta sonido (micrófonos ES7210) ni movimiento (IMU), la pantalla se apaga, y se reactiva con una notificación, un sonido sostenido en el entorno o movimiento. Se apoya en `sleepy` (REQ-CAR-09 y REQ-CAR-16) y en el detector de movimiento (REQ-CAR-12).

## Trazabilidad

| REQ | Implementación | AC | Evidencia |
|---|---|---|---|
| REQ-CAR-01..04 | `tools/facesheet.py`, `tools/facedump.c`, `components/face/face_geom.c` | AC-CAR-01, AC-CAR-03, AC-CAR-10 | Hoja aprobada (2026-12-07) |
| REQ-CAR-05..06 | `main/ui/ui.c`, `main/ui/ui_face.c`, `main/ui/ui_home.c` | AC-CAR-02, AC-CAR-06 | Pendiente de la observación del usuario |
| REQ-CAR-07..11 | `components/face/face_brain.c`, `main/ui/ui_face.c`, `main/console.c` (`face …`) | AC-CAR-04, AC-CAR-06, AC-CAR-09 | Tests en host (2026-12-07) |
| REQ-CAR-12..13 | `components/motion` (ADR-007) | AC-CAR-05, AC-CAR-09, AC-CAR-11 | Tests en host del detector; IMU detectado en la placa (`imu=ok`); `face shake on/off` simula sin IMU (2026-12-07) |
| REQ-CAR-14 | `main/sound.c` (`SND_DIZZY`, glissando con vibrato) | AC-CAR-05 | — |
| REQ-CAR-15..16 | `components/face`, `main/ui/ui_face.c` | AC-CAR-04 | — |
| REQ-CAR-08 (enm. 1) | `components/face/face_anim.c`, `face_brain.c` (gestos), `main/ui/ui_face.c` | AC-CAR-09 | Tests en host (perspectiva, retardo, rebote, gestos, ningún ojo fuera de la pantalla): 2195 comprobaciones (2026-12-07) |
| REQ-CAR-17..18 | `main/ui/ui_face.c` | AC-CAR-07, AC-CAR-08 | 2026-12-07, con la enmienda 1: `face bench` a 37 fps. AC-CAR-08 cumplido (2026-12-07, con el giro por software): 31 min con la cara animada y el WiFi conectado, sin reinicios; RAM interna fija en 82 KB y mínimo de 49,8 KB |
| REQ-CAR-20..22 (enm. 3) | `components/face/face_tilt.c`, `main/ui/ui_face.c`, `components/motion/motion.c` | AC-CAR-13, AC-CAR-14 | Tests en host; usuario en la placa: izquierda y abajo correctos; 35 fps (2026-12-07) |
| REQ-CAR-19 | `main/config.h`, `main/display_bus.c`, `main/main.c` | AC-CAR-12 | Pendiente de la observación del usuario |
