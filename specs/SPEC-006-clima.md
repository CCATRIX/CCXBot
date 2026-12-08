# SPEC-006 · Clima: pronóstico y avisos

Estado: Aprobada (2026-12-07); implementada y verificada en la placa (2026-12-07) salvo la revisión del usuario (AC-CLI-06 en la placa, decisiones). Orden del usuario: «implementa el estado del tiempo con API libre como habíamos quedado, haz las pruebas necesarias». Las decisiones abiertas se resolvieron con las recomendaciones de esta spec y quedan marcadas para su revisión.
Implementación: `components/weather` (lógica pura: análisis del pronóstico y de los avisos, iconos, caché y planificación; cliente HTTPS), `main/ui/ui_weather.c` (pantallas) · Tests: `tests/host/`

## Contexto

- Es la **fase 4 («Clima»)** de la etapa 1 de `docs/vision.md`. Los servicios se eligieron y comprobaron el 2026-12-06 y se volvieron a comprobar el 2026-12-07:
  - **Pronóstico: MET Norway** `locationforecast/2.0/compact`. Sin clave, mundial, unos 38 KB y 88 tramos: horarios las primeras ~60 h y luego cada 6 h, hasta unos 9,5 días por delante (10 fechas de calendario; en el fixture del 2026-12-07, de 01:00 del día 7 a 12:00 del 16). MET Norway lo describe como «up to nine days».
    - Trae la cabecera `Expires` y admite `If-Modified-Since`.
    - Condiciones de uso (`api.met.no/doc/TermsOfService`, revisadas de nuevo el 2026-12-08): **CC BY 4.0** (atribución obligatoria), **User-Agent identificativo**, como mucho 4 decimales en las coordenadas, no pedir antes de `Expires` y menos de 20 peticiones/s.
  - **Avisos: Meteoalarm** (EUMETNET). Un feed Atom/CAP por país, sin clave, en unos 38 países europeos (España: unos 52 KB y 33 avisos el 2026-12-07). Licencia CC BY 4.0.
    - Cada entrada trae la zona (`EMMA_ID` y nombre), el evento, la severidad, el inicio, la caducidad y el identificador CAP. **No trae polígonos**, así que la zona no se puede deducir de las coordenadas sin descargar mapas.
- **Referencia:** `esp32-s3-weather` (MIT) usa Open-Meteo y avisos de Canadá. De ahí se toman **solo lecciones**:
  - TLS con `CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC`;
  - respuestas en PSRAM;
  - una sola descarga TLS a la vez;
  - medir la RAM interna en cada etapa.
  - No se copia su código.
- La enmienda de REQ-SIS-38 (SPEC-003) ya preveía TLS en PSRAM en esta fase.

## Requisitos

### Ubicación y ajustes

- **REQ-CLI-01:** la ubicación del clima es **una sola**:
  - latitud y longitud, redondeadas a 4 decimales, y un nombre opcional para la pantalla;
  - se guarda en NVS (espacio `weather`, propio del componente), nunca en el repo;
  - se configura desde la consola (`location <lat> <lon> [nombre]`, `location clear`). Configurarla desde el portal o desde la pantalla queda **pendiente** (no bloquea esta spec);
  - sin ubicación, la pantalla de clima lo indica («Set location») y no se pide nada a la red.
- **REQ-CLI-02:** los avisos usan:
  - un **país de Meteoalarm**, que por defecto se deduce de la zona horaria (`Europe/Madrid` → `spain`) y se puede fijar a mano;
  - una **zona de avisos**: el código `EMMA_ID` (por ejemplo, `ES094`) o parte del nombre de la zona, sin distinguir mayúsculas.
  - Se configuran con `alerts <país|auto> <zona>` y se desactivan con `alerts off` en la consola.
  - Sin zona, o fuera de los países de Meteoalarm, no se consultan avisos y la pantalla lo dice («No alerts service here» o «Set alert zone»); no finge que no hay avisos.

### Pronóstico

- **REQ-CLI-03:** el firmware pide el pronóstico a MET Norway por HTTPS cuando hay WiFi y la hora es válida:
  - verifica el certificado con el paquete de certificados de ESP-IDF;
  - envía el User-Agent `CCXBot/<versión> github.com/CCATRIX/CCXBot`: identifica la aplicación sin datos personales;
  - pide como mucho 4 decimales en las coordenadas;
  - envía `If-Modified-Since` con el `Last-Modified` anterior;
  - no repite la petición antes de `Expires`, ni antes de 10 min.
  - Tras un fallo reintenta con espera creciente: 1, 2, 5, 15 y 30 min.
- **REQ-CLI-04:** del JSON se obtiene, en una función pura con tests en host:
  - **ahora:** temperatura, símbolo de la próxima hora, viento (velocidad y dirección), humedad y precipitación de la próxima hora;
  - **próximas horas:** 6 tramos horarios con hora local, símbolo, temperatura y precipitación;
  - **próximos días:** 5 días con fecha local, mínima, máxima, precipitación total y el símbolo más representativo, el del tramo que cubre las 12:00 locales o, si no hay, el más cercano;
  - la hora de actualización del servicio.
- **REQ-CLI-05:** el JSON (~40 KB) se recibe y se analiza en **PSRAM**. Ninguna asignación de la descarga o del análisis va a la RAM interna salvo las del propio TLS y lwIP. Solo hay **una descarga TLS a la vez** (pronóstico o avisos).
- **REQ-CLI-06:** el último pronóstico analizado se guarda en `/storage/weather.bin` (nombre 8.3), con su hora de descarga y la ubicación.
  - Al arrancar se muestra desde ahí, sin esperar a la red.
  - Si tiene más de 3 h, la pantalla lo marca como antiguo.
  - Si la ubicación cambió, se descarta.

### Avisos

- **REQ-CLI-07:** con zona configurada, el firmware descarga cada 15 min el feed Atom del país:
  - lo analiza en una función pura con tests en host;
  - se queda con los avisos de la zona configurada que estén en vigor, es decir, no caducados;
  - cada uno pasa al centro de notificaciones:
    - **origen** `weather` e **identificador externo** el CAP, de modo que un aviso renovado actualiza la notificación en lugar de duplicarla (REQ-SIS-30);
    - **título:** el del feed, por ejemplo «Yellow Rain Warning»;
    - **texto:** zona e intervalo;
    - **caducidad:** la del CAP;
    - **prioridad**, según la severidad CAP: `Minor` y `Moderate` (amarillo) → información; `Severe` (naranja) → aviso; `Extreme` (rojo) → urgente.
  - La cara y el sonido reaccionan solos por la prioridad (REQ-SIS-36 y REQ-CAR-10).

### Pantallas

- **REQ-CLI-08:** dos pantallas nuevas a la derecha del Reloj: **Ahora** y **Días**. La fila queda Estado | Cara (inicio) | Reloj | Ahora | Días, y BOOT sigue volviendo a la cara.
  - **Ahora:** nombre del lugar, icono grande, temperatura, descripción, máxima y mínima del día, viento y humedad, y una fila con las 6 próximas horas (hora, icono pequeño y temperatura).
  - **Días:** 5 filas con día de la semana, icono, mínima y máxima, y la precipitación si la hay.
  - Las dos muestran la atribución **«MET Norway»** (CC BY 4.0), la hora de actualización y el estado de los avisos («No alerts», «N alerts», «Set alert zone»…). Si el dato es antiguo o no hay red, lo indican.
- **REQ-CLI-09:** los **iconos** del tiempo se **dibujan con primitivas de LVGL** (círculos, arcos y líneas) en los colores de `theme.h`. No hay imágenes de terceros (AC-CAR-10).
  - Los códigos de símbolo de MET Norway se agrupan en: despejado (día y noche), poco nuboso, nuboso, niebla, lluvia, lluvia fuerte, aguanieve, nieve y tormenta.
  - La agrupación es lógica pura con tests.
- **REQ-CLI-10:** los textos de la interfaz van en inglés (como el resto de la interfaz); las temperaturas, en °C redondeadas.

### Memoria, consola y diagnóstico

- **REQ-CLI-11:** TLS con `CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC=y`. Durante una descarga, la RAM interna mínima debe quedarse en **≥ 30 KB** (REQ-SIS-38), medida en la placa.
- **REQ-CLI-12:** órdenes de consola:
  - `weather`: estado, último dato y próximo intento;
  - `weather fetch`: fuerza una descarga, respetando un mínimo de 1 min;
  - `location …` y `alerts …`.
  - La línea de diagnóstico (REQ-SIS-27) añade el estado del clima.
- **REQ-CLI-13 (herramienta de desarrollo):**
  - la orden `snap` vuelca la pantalla activa por la consola en base64 (RGB565);
  - la orden `tile <0..4>` muestra una pantalla de la fila sin tocar la placa;
  - `tools/snap.py` convierte la captura en PNG en `build/snaps/`, para revisar las pantallas sin mirar la placa;
  - necesita `LV_USE_SNAPSHOT`.

## Decisiones

- **Zona de avisos configurada a mano** (recomendación; revisión pendiente del usuario). Meteoalarm no da polígonos en el feed, y descargar los mapas de zonas o un documento CAP por aviso costaría previsiblemente más memoria y red (no se ha medido). El código `EMMA_ID` de cada zona aparece en las entradas del feed.
- **País deducido de la zona horaria** (recomendación): evita otro ajuste en el caso normal.
- **Severidad → prioridad** como en REQ-CLI-07 (recomendación): el amarillo no hace sonar el aviso urgente.
- **Sin calidad del aire ni radar** (como en la visión).
- **cJSON con asignación en PSRAM** en lugar de un analizador en streaming: es más sencillo y la PSRAM sobra (6 MB libres).

### Enmienda 1 · Temperatura y humedad en el Reloj (usuario, 2026-12-07)

Estado: **aprobada** («en la pantalla del reloj, se le puede agregar la temperatura y la humedad […] anota spec e implementa esto»), e implementada en `main/ui/ui_home.c` y `main/ui/ui_weather.c`.

- **REQ-CLI-14:** la pantalla **Reloj** muestra, bajo la fecha, una línea breve con la **temperatura actual** y la **humedad**, por ejemplo «18°C   Hum 65%».
  - Usa el mismo pronóstico que Ahora, sin descargas nuevas, y se actualiza con él.
  - Si no hay dato (sin ubicación o sin descarga ni caché), la línea no aparece.
  - Si el dato es antiguo (REQ-CLI-06), va en ámbar (`CCX_WARN`).
  - Para más detalle se desliza hasta Ahora y Días; el Reloj no gana controles nuevos.
- **AC-CLI-08:** con dato, la línea aparece en el Reloj sin solaparse con la fecha ni con la insignia de notificaciones, y coincide con la temperatura y la humedad de Ahora. Se verifica con `snap` y la observación del usuario.

### Enmienda 2 · Más color en el tiempo (usuario, 2026-12-07)

Estado: **aprobada** («sí, haz las tres e impleméntalo»). Implementada en `components/weather` (franja de temperatura) y `main/ui/ui_weather.c`.

De noche y con cielo despejado, Ahora salía toda en gris y blanco, porque solo el sol y el rayo llevaban naranja. Los tonos nuevos vienen de la SPEC-002, Enmienda 1.

- **REQ-CLI-15:** colores de los iconos (REQ-CLI-09), en Ahora, en las horas y en Días:

  | Elemento | Color |
  |---|---|
  | Luna | naranja-300 (`CCX_ACCENT_LIGHT`) |
  | Gotas de lluvia y aguanieve | cielo (`CCX_SKY`) |
  | Copos de nieve | hielo (`CCX_ICE`) |

  Las nubes, la niebla, el sol y el rayo no cambian.
- **REQ-CLI-16:** la **temperatura grande** de Ahora se colorea por franja. La franja se calcula sobre el valor redondeado que se muestra:

  | Franja | Temperatura | Color |
  |---|---|---|
  | Frío | ≤ 9 °C | cielo |
  | Templado | 10–24 °C | blanco |
  | Calor | ≥ 25 °C | naranja principal |

  El resto de temperaturas (horas, Días y Reloj) siguen en blanco.
- **AC-CLI-09:** tests en host de la franja (límites 9/10 y 24/25, también con valores negativos y redondeo). En la placa, `snap` de Ahora con la luna en naranja claro y la temperatura en su franja, más el visto bueno del usuario.

## Criterios de aceptación

| AC | Criterio | Verificación |
|---|---|---|
| AC-CLI-01 | Tests en host: análisis del pronóstico (ahora, horas, días con la zona horaria local), agrupación de símbolos, análisis de los avisos (filtro por zona y caducidad, severidad → prioridad), país por zona horaria, planificación de reintentos y caché | `make -C tests/host` en verde |
| AC-CLI-02 | Con WiFi y ubicación, la placa descarga el pronóstico (200), lo analiza y lo muestra; la siguiente petición respeta `Expires` | Log |
| AC-CLI-03 | Tras reiniciar sin red, la pantalla muestra el pronóstico guardado, marcado como antiguo si tiene más de 3 h | Log y `snap` |
| AC-CLI-04 | Con una zona con aviso en vigor, aparece una notificación con su prioridad; al repetir la descarga, no se duplica | Log y `notify` |
| AC-CLI-05 | RAM interna mínima ≥ 30 KB durante las descargas; sin reinicios en 30 min con el clima activo | Diagnóstico y `mem` |
| AC-CLI-06 | Las pantallas Ahora y Días se ven completas y legibles en el círculo, con la atribución | `snap` y observación del usuario |
| AC-CLI-07 | Ningún color literal fuera de `theme.h`; ninguna imagen de terceros; ningún dato de ubicación en el repo | `grep` y revisión |

## Trazabilidad

| REQ | Implementación | AC | Evidencia |
|---|---|---|---|
| REQ-CLI-01..02 | `components/weather/weather.c` (NVS), `components/weather/weather_logic.c`, `main/console.c` | AC-CLI-01, AC-CLI-07 | 2026-12-07: tests en host; ubicación y zona guardadas en NVS desde la consola; ningún dato de ubicación en el repo salvo la de prueba de `docs/vision.md` en los fixtures |
| REQ-CLI-03..06 | `components/weather` | AC-CLI-01..03, AC-CLI-05 | 2026-12-07: HTTP 200 (41 KB en 2,9 s) y análisis correcto; la siguiente petición, al vencer `Expires`; tras reiniciar, caché cargada al arrancar y respuesta 304 con `If-Modified-Since`. Falta ver en pantalla la marca de dato antiguo (> 3 h) |
| REQ-CLI-07 | `components/weather/alerts_logic.c`, `components/weather/weather.c` | AC-CLI-01, AC-CLI-04 | 2026-12-07: zona ES094 con un aviso amarillo en vigor → notificación de información; al repetir, «sin cambios». Un aviso reemitido (dos emisiones en vigor) salía duplicado: ahora queda la más reciente (con test) |
| REQ-CLI-08..10 | `main/ui/ui_weather.c` | AC-CLI-06, AC-CLI-07 | 2026-12-07: capturas con `snap` de Ahora y Días, completas y legibles; solo se han visto iconos de despejado y poco nuboso con datos reales. Pendiente: visto bueno del usuario en la placa |
| REQ-CLI-14 (enm. 1) | `main/ui/ui_home.c`, `main/ui/ui_weather.c` | AC-CLI-08 | 2026-12-07: `snap` del Reloj con «12°C   Hum 59%» bajo la fecha, sin solapes; coincide con Ahora (12 °C, 59 %). Pendiente: visto bueno del usuario en la placa |
| REQ-CLI-15..16 (enm. 2) | `components/weather/weather_logic.c`, `main/ui/ui_weather.c` | AC-CLI-09 | 2026-12-07: tests de la franja en verde (2557 comprobaciones); `snap` de Ahora de noche con la luna en naranja claro y «8» en cielo. El usuario da el visto bueno a los colores en la placa. Lluvia y nieve aún sin ver con datos reales |
| REQ-CLI-11..13 | `sdkconfig.defaults`, `main/console.c`, `tools/snap.py` | AC-CLI-05 | 2026-12-07: 32 min con el clima activo (3 descargas de avisos y 1 de pronóstico), sin reinicios; RAM interna en reposo 72,7 KB y mínimo de 32,6 KB (el pico es el handshake TLS, ~33 KB momentáneos) |
