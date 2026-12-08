# SPEC-008 · Volver a la cara tras un rato sin actividad

Estado: **Aprobada** (2026-12-07; el usuario pidió implementarla: «y la implementación de que cuando se está mucho tiempo en una pantalla estática, se mueve para la pantalla del inicio»; las decisiones toman la opción propuesta) e **implementada**. Verificada en la placa salvo AC-NAV-02 desde Ajustes y el centro de notificaciones, y AC-NAV-03, que quedan para el usuario.
Petición original del usuario: «si en una pantalla se está más de un tiempo x y sin actividad, pues se regresa a la pantalla inicial de las caras y esta apagará según corresponde».
Implementación prevista: lógica pura en `components/presence` (decisión de volver, con tests en host), `main/ui/ui_presence.c` y `main/ui/ui.c` (navegación) · Tests: `tests/host/`

## Contexto

- La cara es la pantalla de inicio (REQ-CAR-05), pero hoy, si el usuario deja la placa en Reloj, Ahora, Estado o Ajustes, se queda ahí hasta que se apaga (SPEC-005). La cara es lo que da vida al dispositivo y lo que gestiona la protección AMOLED (REQ-CAR-15).
- Al volver a la cara, todo sigue como ya está especificado: la cara se aburre, se duerme y la pantalla se apaga según la SPEC-005 (25 min de día, 2 min de noche).
- Se apoya en SPEC-003 (fila de pantallas, Ajustes, configuración de red), SPEC-004 (cara) y SPEC-005 (presencia), y respeta SPEC-007 (pomodoro).

## Requisitos

- **REQ-NAV-01:** cuando la pantalla visible no es la Cara y pasan **`home_s` segundos sin tocar la pantalla**, el firmware vuelve a la Cara con una transición suave. Por defecto son **60 s**; con 0 no se vuelve nunca. Solo cuenta la actividad táctil: el sonido o el movimiento no retienen la pantalla, porque nadie la está mirando de cerca.
- **REQ-NAV-02:** excepciones, que no vuelven:
  - la **configuración de red** abierta (REQ-SIS-16): se está configurando;
  - la pantalla **Pomodoro** con un pomodoro en marcha o en pausa: se quiere ver el tiempo (REQ-POM-14);
  - un **diálogo de confirmación** abierto (por ejemplo, borrar notificaciones): se cierra sin aplicar.
- **REQ-NAV-03:** **Ajustes** y el **centro de notificaciones** también se cierran y vuelven a la Cara; un cambio de ajuste ya guardado se conserva y uno a medias no se aplica. Las notificaciones vistas en el centro quedan como estaban (no se marcan como leídas por cerrarse solas).
- **REQ-NAV-04:** volver a la cara **no cuenta como presencia**: no reinicia el temporizador de apagado de la SPEC-005, que sigue contando desde la última actividad real.
- **REQ-NAV-05:** el ajuste se guarda en NVS en el espacio `presence`, con la clave `home_s` (0 o de 15 a 600 s), y se cambia con `presence set home_s <s>`. `presence` muestra el valor y cuánto falta para volver.

## Criterios de aceptación

| AC | Criterio | Verificación |
|---|---|---|
| AC-NAV-01 | Tests en host: vuelve a los `home_s` sin toque; un toque reinicia la cuenta; con 0 no vuelve; excepciones (red, pomodoro en curso); no cambia la última presencia | `make -C tests/host` |
| AC-NAV-02 | En la placa, con `presence set home_s 15`: desde Reloj, Ahora, Días, Estado, Ajustes y el centro de notificaciones vuelve a la Cara a los 15 s; desde Pomodoro con uno en marcha no vuelve | Log y observación |
| AC-NAV-03 | Tras volver, la pantalla se apaga cuando le toca según la SPEC-005, contando desde el último toque | Log con `presence test` |

## Decisiones (aprobadas con la opción propuesta)

1. **Tiempo por defecto:** 60 s.
2. **Pantalla Pomodoro parada:** también vuelve a la cara.
3. **Reloj:** también vuelve.

## Notas de implementación

- **Decisión:** `pres_nav_return` (lógica pura, `components/presence`).
- **Cuándo se comprueba:** `ui_presence_tick` lo hace cada 200 ms con `lv_display_get_inactive_time`, que solo cuenta la actividad táctil. Con la pantalla apagada no se navega.
- **Cómo vuelve:**
  - dentro de la fila, deslizando con animación;
  - desde Ajustes o el centro de notificaciones, con un fundido.
  - No llama a `ui_face_wake` ni a ningún evento de presencia (REQ-NAV-04).
- **Diálogos de confirmación:** el único que hay, «Clear all», ya se revierte solo a los pocos segundos. Al volver a la cara no se aplica.
- **Consola:** `presence` muestra el tiempo sin tocar, si la cara está a la vista y si hay excepción.
- **Pruebas con la consola:** la orden `tile` no cuenta como toque. Si la pantalla lleva más de `home_s` sin tocarse, la vuelta es inmediata.

## Trazabilidad

| REQ | Implementación | AC | Evidencia |
|---|---|---|---|
| REQ-NAV-01..05 | `components/presence/presence_logic.c`, `components/presence/presence.c`, `main/ui/ui_presence.c`, `main/ui/ui.c`, `main/ui/ui_pomodoro.c`, `main/console.c` | AC-NAV-01..03 | 2026-12-07: tests en host. En la placa, con `home_s 15`: vuelve a la cara desde Reloj, Ahora, Días y Estado; desde Pomodoro con uno en marcha no vuelve (excepción) y al pararlo sí; `home_s 14` se rechaza. En una primera tanda, recién flasheada, no volvió; tras añadir el diagnóstico no se ha repetido en 6 intentos. Pendiente: Ajustes, centro de notificaciones y tiempo exacto con el dedo (usuario) |
