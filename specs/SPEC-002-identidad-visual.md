# SPEC-002 · Identidad visual: colores y contraste

Estado: Aprobada (2026-12-06)
Implementación: `main/theme.h` (constantes de color)

## Contexto

- CCXBot necesita una paleta propia, cerrada y con contraste comprobado: naranja como color principal, azul noche para las superficies y tonos de estado. Todo cumple **WCAG 2.1 AA**, es decir, contraste ≥ 4,5:1 en texto normal y ≥ 3:1 en texto grande y en elementos gráficos.
- CCXBot es una **pantalla AMOLED redonda** cuyo uso principal es una cara con ojos, como el firmware original de la placa (ver `docs/diario.md`):
  - en AMOLED, un píxel negro está apagado: casi no consume y da el máximo contraste (no lo hemos medido);
  - un fondo claro consumiría más y deslumbraría en un objeto de escritorio.

  Por eso la paleta es **sobre oscuro**, y los contrastes se calculan sobre los fondos de CCXBot.
- **Referencia del firmware original**: ojos de un solo color cálido (naranja/ámbar) sobre negro. Las expresiones de CCXBot recrean ese estilo (SPEC-004), y el naranja principal #F28C28 se eligió parecido, a ojo, al tono de los ojos originales (no se midió el color del firmware original).
- **Formato del panel:** el CO5300 trabaja en RGB565 (16 bits). LVGL recibe el color en hexadecimal de 24 bits (`lv_color_hex`) y lo cuantiza, así que la tabla da también el valor RGB565 resultante.

## Requisitos

- **REQ-VIS-01:** el firmware debe tomar todos sus colores de la paleta de esta spec, definidos en un único fichero (`main/theme.h`) con el nombre de su token. El código de interfaz no contiene colores literales (`lv_color_hex(0x…)` fuera de `theme.h`).
- **REQ-VIS-02:** el fondo de todas las pantallas debe ser **siempre negro #000000** (píxel apagado), en la cara y en toda la interfaz (decisión del usuario, 2026-12-06). Las superficies elevadas de los menús (tarjetas, botones, barras) usan **navy-900 #15304D** o **navy-950 #0B1C2E**.
- **REQ-VIS-03:** el color principal de la cara (ojos y sus formas) y del acento de la interfaz debe ser el **naranja principal #F28C28** (contraste 8,56:1 sobre negro). Los brillos o reflejos del ojo van en blanco #FFFFFF. Para matices de una emoción se pueden usar las variantes naranja-300 #F7B470 (más luminosa) y naranja-600 #D9741A (más profunda).
- **REQ-VIS-04:** el texto debe cumplir WCAG 2.1 AA sobre su fondo real:
  - texto principal: blanco #FFFFFF;
  - texto secundario: navy-200 #C9D3DE;
  - texto destacado: naranja-300 #F7B470 o naranja #F28C28;
  - tabla de contraste más abajo.
- **REQ-VIS-05:** los estados deben usar estos tonos:
  - éxito: verde-600 #1C9468;
  - aviso: ámbar-600 #B7791F;
  - error: rojo-600 #C2412D, **solo en iconos y texto grande**, porque da 4,09:1 sobre negro;
  - información: navy-200 #C9D3DE.
- **REQ-VIS-06:** si un par de colores no está en la tabla de contraste de esta spec, entonces no se debe usar hasta añadirlo con su contraste calculado y cumpliendo AA.
- **REQ-VIS-07:** el firmware no debe usar como texto ni como único indicador de un estado navy-500 #5A6B7E, navy-700 #2C5279 ni navy-900 #15304D sobre negro (3,84, 2,59 y 1,56:1). navy-700 solo vale para bordes o separadores decorativos.

## Paleta de CCXBot

| Rol en CCXBot | Token | Hex | RGB565 | Hex tras cuantizar |
|---|---|---|---|---|
| Fondo | — (píxel apagado) | #000000 | 0x0000 | #000000 |
| Superficie | navy-950 | #0B1C2E | 0x08E5 | #081C29 |
| Superficie alternativa | navy-900 | #15304D | 0x1189 | #10304A |
| Borde decorativo | navy-700 | #2C5279 | 0x2A8F | #29507B |
| **Principal: ojos y acento** | orange-500 | **#F28C28** | 0xF465 | #F68D29 |
| Principal, más luminoso | orange-300 | #F7B470 | 0xF5AE | #F6B673 |
| Principal, más profundo | orange-600 | #D9741A | 0xDBA3 | #DE7518 |
| Brillo del ojo y texto principal | white | #FFFFFF | 0xFFFF | #FFFFFF |
| Texto secundario | navy-200 | #C9D3DE | 0xCE9B | #CDD2DE |
| Texto apagado (solo grande o iconos) | navy-300 | #9AA6B4 | 0x9D36 | #9CA5B4 |
| Éxito | green-600 | #1C9468 | 0x1CAD | #18956A |
| Aviso | amber-600 | #B7791F | 0xB3C3 | #B47918 |
| Error | red-600 | #C2412D | 0xC205 | #C54029 |

«Hex tras cuantizar» expande el RGB565 truncando (`v × 255 / 31` sin redondear). Con otro método de expansión puede variar ±1 por canal. Los valores RGB565 y los contrastes se recalcularon el 2026-12-08 y coinciden.

## Contraste (WCAG 2.1, calculado el 2026-12-06)

| Color | Sobre negro #000000 | Sobre navy-950 #0B1C2E | Sobre navy-900 #15304D | Uso permitido |
|---|---|---|---|---|
| Blanco #FFFFFF | 21,00 | 17,22 | 13,45 | Todo |
| naranja-300 #F7B470 | 11,72 | 9,61 | 7,50 | Todo |
| navy-200 #C9D3DE | 13,86 | 11,36 | 8,87 | Todo |
| **naranja #F28C28** | **8,56** | **7,02** | **5,48** | Todo |
| navy-300 #9AA6B4 | 8,49 | 6,96 | 5,43 | Todo (texto apagado) |
| naranja-600 #D9741A | 6,46 | 5,30 | 4,14 | Todo sobre negro o navy-950; sobre navy-900 solo grande o gráfico |
| ámbar-600 #B7791F | 5,77 | 4,73 | 3,69 | Igual que naranja-600 |
| verde-600 #1C9468 | 5,49 | 4,50 | 3,51 | Igual que naranja-600 |
| rojo-600 #C2412D | 4,09 | 3,35 | 2,62 | Solo grande o gráfico sobre negro o navy-950; nunca sobre navy-900 |
| navy-500 #5A6B7E | 3,84 | 3,15 | 2,46 | Solo gráfico decorativo |
| navy-700 #2C5279 | 2,59 | 2,12 | 1,66 | Solo borde decorativo |

## Decisiones

- Paleta sobre oscuro para la AMOLED (ver Contexto): fondo negro y los tonos de la tabla.

### Enmienda 1 · Tonos del tiempo (usuario, 2026-12-07)

Estado: **aprobada** («sí, haz las tres e impleméntalo», tras ver la pantalla Ahora de noche toda en gris y blanco). Implementada en `main/theme.h`.

La paleta no tenía ningún azul que se lea sobre negro: navy-700 da 2,59:1. Para la lluvia, la nieve y el frío se añaden dos tonos, cielo y hielo. Solo los usa la información del tiempo (SPEC-006, Enmienda 2).

- **REQ-VIS-08:** la paleta añade:
  - **cielo #5AB4F0**, para la lluvia y la temperatura fría;
  - **hielo #BFE6FF**, para la nieve.
  - Los dos cumplen AA como texto sobre negro, navy-950 y navy-900 (tabla de abajo).
  - Fuera de los iconos y la temperatura del tiempo no se usan, y nunca sustituyen al naranja principal como acento.

| Rol en CCXBot | Token | Hex | RGB565 | Hex tras cuantizar | Sobre negro | Sobre navy-950 | Sobre navy-900 | Uso permitido |
|---|---|---|---|---|---|---|---|---|
| Lluvia y frío | `sky` (propio) | #5AB4F0 | 0x5DBE | #5AB6F7 | 9,22 | 7,56 | 5,90 | Todo |
| Nieve | `ice` (propio) | #BFE6FF | 0xBF3F | #BDE7FF | 15,98 | 13,10 | 10,23 | Todo |

## Criterios de aceptación

| ID | Criterio | Comprobación |
|---|---|---|
| AC-VIS-01 | Fuera de `main/theme.h` no aparece ningún color literal en el código de interfaz | `grep -rn "lv_color_hex(0x" main components` solo encuentra `theme.h` |
| AC-VIS-02 | `theme.h` contiene exactamente los colores de la tabla, con el nombre de su token en un comentario | Revisión |
| AC-VIS-03 | Toda combinación de texto y fondo usada en pantalla está en la tabla de contraste y cumple su uso permitido | Revisión de cada pantalla, cuando existan |
| AC-VIS-04 | En la placa, el naranja de los ojos se ve como el #F28C28 de referencia, sin dominante, comparado con una muestra en otra pantalla | Observación del usuario |

## Pendientes

- ~~Confirmar el fondo negro puro frente a navy-950~~ (2026-12-06): el usuario elige negro siempre (REQ-VIS-02).
- ~~Tipografía~~ (2026-12-06): Space Grotesk para la hora y los títulos e IBM Plex Sans para el texto, convertidas a fuentes de LVGL (SPEC-003, Decisiones).

## Trazabilidad

| REQ | Código | AC | Evidencia |
|---|---|---|---|
| REQ-VIS-01 | `main/theme.h` | AC-VIS-01, AC-VIS-02 | — |
| REQ-VIS-02 | `main/theme.h` | AC-VIS-03 | — |
| REQ-VIS-03 | `main/theme.h` | AC-VIS-04 | — |
| REQ-VIS-04 | `main/theme.h` | AC-VIS-03 | — |
| REQ-VIS-05 | `main/theme.h` | AC-VIS-03 | — |
| REQ-VIS-06 | — | AC-VIS-03 | — |
| REQ-VIS-07 | — | AC-VIS-03 | — |
| REQ-VIS-08 (enm. 1) | `main/theme.h` | AC-VIS-02, AC-VIS-03 | 2026-12-07: contraste calculado (tabla de la enmienda); el usuario da el visto bueno en la placa |
