# SPEC-003 · Núcleo del sistema: ajustes, navegación, WiFi, hora y notificaciones

Estado: Aprobada (2026-12-06)
Implementación: `main/` (arranque, `ui/`, `sound.c`, `power.c`, `console.c`, `fonts/`), `components/settings`, `components/net` (+ `components/dns_server`), `components/clock`, `components/notify`, `components/rtc` (ADR-005), `main/theme.h` (SPEC-002), `main/strings.h` · Configuración: `sdkconfig.defaults`, `main/config.h` · Herramientas: `tools/fontgen.py`, `tools/fonts.sh`, `tools/tzgen.py` · Tests: `tests/host/` (`make -C tests/host`)

## Contexto

- Es la **fase 1 de la etapa 1** de `docs/vision.md`: CCXBot autónomo, sin backend. Las fases siguientes (cara, pomodoro, clima y OTA) se apoyan en lo que deja esta spec.
- Hoy el firmware es la demo de la SPEC-001: texto «nexo», punto que sigue al toque, brillo con BOOT y log de la PMU cada 10 s. Esta spec la sustituye por el esqueleto real del producto.
- **Lo que da el BSP** (`waveshare/esp32_s3_touch_amoled_1_75` 3.0.2, leído el 2026-12-06):
  - pantalla y táctil (`bsp_display_start`, lock);
  - brillo (`bsp_display_brightness_set`, en %);
  - audio (`bsp_audio_codec_speaker_init` → `esp_codec_dev`, ES8311 y amplificador);
  - el bus I2C compartido.
  
  **No cubre** el RTC PCF85063 ni la PMU (esta ya tiene `components/pmu`, ADR-003).
- **Referencia:** `esp32-s3-weather` (MIT) resolvió en esta misma placa la configuración del WiFi con QR y portal cautivo, los reintentos de conexión, la pantalla de ajustes y la navegación (`docs/ARCHITECTURE.md`, secciones «Wi-Fi setup», «Settings screen», «Pager», «Moves»). Lecciones que esta spec recoge:
  - mientras el modo de configuración está activo hay que **pausar los reintentos** del WiFi guardado, porque cambian de canal y el móvil no logra unirse;
  - la contraseña de la red de configuración debe ser **propia de cada dispositivo**, no una publicada;
  - según su `docs/ARCHITECTURE.md`, el desplazamiento de LVGL redibujaba toda la pantalla en cada fotograma (~10 fps); weather lo resolvió deslizando imágenes ya renderizadas.
- **Servicios de hora verificados** el 2026-12-06: `hora.roa.es` y `minuto.roa.es` (Real Observatorio de la Armada; estrato 1 según su respuesta NTP, comprobado de nuevo el 2026-12-08) y `es.pool.ntp.org`. Como CCXBot debe funcionar en cualquier país, el servidor por defecto es el `pool.ntp.org` mundial.
- **Decisiones del usuario** que aplican: sin Bluetooth, fondo negro y colores de la SPEC-002, nombre CCXBot (ADR-004), etapa 1 sin backend pero preparada para la etapa 2.

## Requisitos

### Identidad y arranque

- **REQ-SIS-01:** el proyecto IDF debe llamarse `ccxbot` (`project(ccxbot)`), y el nombre visible del producto en pantalla y en la red de configuración debe ser «CCXBot» (ADR-004). Sustituye al texto «nexo» de la REQ-BAS-08.
- **REQ-SIS-02:** cuando la placa arranque, el firmware debe:
  1. mantener el log de sistema y el escaneo I2C de la SPEC-001 (REQ-BAS-06 y REQ-BAS-07);
  2. cargar los ajustes guardados;
  3. aplicar el brillo y el volumen guardados;
  4. mostrar la pantalla de inicio.
  
  Todo ello **sin esperar a la red**: la conexión WiFi y la hora llegan después, en segundo plano.
- **REQ-SIS-03:** Bluetooth debe estar desactivado en la configuración (`CONFIG_BT_ENABLED` sin activar, con su comentario en `sdkconfig.defaults`). Decisión del usuario del 2026-12-06 (`docs/vision.md`).

### Ajustes persistentes

- **REQ-SIS-04:** el firmware debe guardar sus ajustes en NVS, en un único módulo (`components/settings`). Cada ajuste tiene:
  - clave;
  - valor por defecto;
  - rango válido;
  - versión del esquema.
  
  El resto del código no accede a NVS directamente para ajustes.
- **REQ-SIS-05:** los ajustes de esta spec y sus valores por defecto deben ser:
  - brillo: 10–100 %, por defecto 80 %;
  - volumen: 0–100 %, por defecto 40 %; 0 significa silencio;
  - zona horaria: nombre IANA y su cadena POSIX, por defecto `Europe/Madrid` (`CET-1CEST,M3.5.0,M10.5.0/3`). CCXBot debe poder usarse en cualquier parte del mundo (decisión del usuario, 2026-12-06).
  
  - servidor NTP: por defecto `pool.ntp.org`.

  Cada fase posterior añade los suyos (jornada, pomodoro, ubicación) con su propia spec.
- **REQ-SIS-06:** si un ajuste leído de NVS falta, está fuera de rango o tiene una versión de esquema desconocida, entonces el firmware debe usar el valor por defecto, registrar un aviso en el log y seguir arrancando.
- **REQ-SIS-07:** cuando un ajuste cambie, el firmware debe aplicarlo al momento y guardarlo en NVS. Un control que se arrastra (el brillo) se guarda al soltarlo, no en cada movimiento.

### Navegación y pantallas

- **REQ-SIS-08:** el firmware debe organizar las pantallas principales en una fila que se recorre deslizando el dedo a izquierda y derecha. En esta spec la fila es **Estado ↔ Inicio**. Las fases siguientes añaden pantallas a la fila (clima, pomodoro) sin cambiar el mecanismo.
- **REQ-SIS-09:** la pantalla de **Inicio** es la pantalla de arranque. Hasta que exista la cara (fase 2), debe mostrar:
  - la hora en grande;
  - la fecha;
  - iconos pequeños de WiFi y batería.
- **REQ-SIS-10:** la pantalla de **Estado** debe mostrar:
  - versión del firmware;
  - red WiFi, IP e intensidad de la señal;
  - si la hora está sincronizada y desde qué fuente (NTP o RTC);
  - batería: porcentaje, tensión y si está cargando o hay alimentación USB;
  - heap interno y PSRAM libres.
  
  Se refresca cada segundo mientras está visible.
- **REQ-SIS-11:** cuando el usuario mantenga pulsada la pantalla de Inicio (pulsación larga), el firmware debe abrir la pantalla de **Ajustes**, que contiene:
  - brillo con un control deslizante, con efecto inmediato;
  - volumen con un control deslizante y un botón «Probar sonido»;
  - WiFi: red actual y «Configurar otra red»;
  - zona horaria (solo lectura en esta spec; se cambia en el portal, REQ-SIS-16);
  - reiniciar, con un segundo toque de confirmación en menos de 4 s.

  Los nombres de pantallas y controles de esta spec se escriben aquí en español; en la placa aparecen en inglés (REQ-SIS-14).
  
  Se cierra con un botón «Hecho» o deslizando a la derecha.
- **REQ-SIS-12:** el deslizamiento entre pantallas debe seguir al dedo y asentarse en la pantalla más cercana. Debe ir a **24 fps o más**, medidos en la placa (**≥ 15 fps con la pantalla girada**, enmienda del 2026-12-07). Si con el desplazamiento nativo de LVGL no se alcanza, se adopta la técnica de imágenes pre-renderizadas de weather con un ADR.
- **REQ-SIS-13:** toda la interfaz de esta spec debe usar los colores de `main/theme.h` (SPEC-002, REQ-VIS-01..07) sobre fondo negro. Es la primera implementación de `theme.h`.
- **REQ-SIS-14:** todos los textos de la interfaz (pantallas, portal de configuración, avisos del sistema) deben estar **en inglés** (decisión del usuario, 2026-12-06), reunidos en un único fichero de textos (`main/strings.h`) para poder traducirlos en el futuro sin tocar el resto del código. Las fuentes deben incluir el rango Latin-1 para mostrar bien los nombres propios con tildes que introduzca el usuario (por ejemplo, el nombre de su red WiFi). Las specs, la documentación y los comentarios siguen en español (REQ-CON-12).
- **REQ-SIS-15:** cuando se pulse el botón BOOT (GPIO0), el firmware debe volver a la pantalla de Inicio desde cualquier pantalla. Sustituye al ciclo de brillo de la SPEC-001.

### WiFi

- **REQ-SIS-16:** si no hay red WiFi guardada, o el usuario pulsa «Configurar otra red», el firmware debe activar el **modo de configuración**:
  - crea una red WiFi propia `CCXBot-XXXX`, donde XXXX son los 4 últimos dígitos hexadecimales de la MAC;
  - la red usa WPA2/WPA3 con una contraseña de 8 caracteres propia del dispositivo, generada en el primer arranque y guardada en NVS;
  - muestra en pantalla un **código QR** para unirse y la contraseña en texto;
  - sirve un **portal cautivo** por HTTP en `192.168.4.1`, que se abre solo en el móvil. El portal lista las redes cercanas (la más fuerte primero), pide la contraseña y deja elegir la zona horaria de **una lista mundial** (nombres IANA, como `Europe/Madrid` o `America/Havana`, traducidos a su regla POSIX por una tabla incluida en el firmware). Si el móvil informa de su zona, el portal la propone por defecto.
  
  Al guardar, el dispositivo se reinicia y se conecta.
- **REQ-SIS-17:** mientras el modo de configuración esté activo, el firmware debe pausar los reintentos de conexión a la red guardada. Si el modo se abrió con una red ya guardada, se cierra solo a los 10 minutos sin actividad y se reanudan los reintentos.
- **REQ-SIS-18:** cuando se pierda la conexión con la red guardada, el firmware debe reintentar con esperas crecientes:
  - 1 s durante los primeros 8 intentos;
  - después, 3 s;
  - tras 2 minutos sin éxito, 30 s.
  
  La interfaz sigue funcionando y el icono de WiFi indica «sin conexión».
- **REQ-SIS-19:** el firmware no debe escribir en el log ni mostrar en pantalla la contraseña de la red del usuario. La contraseña de la red de configuración sí se muestra, porque está pensada para leerse.
- **REQ-SIS-20:** las credenciales y los datos del portal deben validarse:
  - nombre de red de 1 a 32 bytes;
  - contraseña vacía, de 8 a 63 caracteres o de 64 dígitos hexadecimales.
  
  Se copian a los campos fijos del driver con su longitud, sin depender del terminador nulo (lección de weather con los nombres de 32 bytes).

### Hora

- **REQ-SIS-21:** cuando haya conexión, el firmware debe sincronizar la hora por SNTP con `pool.ntp.org` (servidores de todo el mundo, sin depender de un país) y `time.cloudflare.com` como respaldo. El servidor NTP es un ajuste: quien quiera uno oficial de su país (en España, `hora.roa.es`) lo cambia. Después debe resincronizar cada 6 h.
- **REQ-SIS-22:** cuando la sincronización NTP tenga éxito, el firmware debe guardar la hora UTC en el RTC PCF85063.
- **REQ-SIS-23:** cuando la placa arranque, si el RTC tiene una hora válida (no se perdió la alimentación y es posterior a la fecha de compilación), el firmware debe usarla como hora del sistema hasta que llegue la del NTP. Así hay reloj sin red.
- **REQ-SIS-24:** si no hay hora válida ni por NTP ni por RTC, entonces la pantalla de Inicio debe mostrar «--:--» en lugar de una hora inventada.
- **REQ-SIS-25:** la hora local debe calcularse con la zona horaria del ajuste (REQ-SIS-05), con el cambio de horario de verano automático.

### Energía y diagnóstico

- **REQ-SIS-26:** el firmware debe leer la PMU cada 5 s con `components/pmu` (ADR-003) y publicar el estado de batería y alimentación para las pantallas (icono, Estado).
- **REQ-SIS-27:** cada 60 s, el firmware debe escribir en el log una línea de diagnóstico con:
  - heap interno libre y mínimo histórico;
  - PSRAM libre;
  - estado de la red y RSSI;
  - batería y alimentación;
  - hora sincronizada (sí o no).
  
  Sustituye al log de la PMU cada 10 s de la SPEC-001.

### Notificaciones: centro de notificaciones (preparado para la etapa 2)

Funciona como en un móvil o un reloj: las notificaciones se acumulan, y si no las ves al llegar, quedan en un apartado donde listarlas, abrirlas y borrarlas (decisión del usuario, 2026-12-06).

- **REQ-SIS-28:** el firmware debe tener un módulo de notificaciones (`components/notify`) que guarde **hasta 50 notificaciones**. Cada notificación tiene:
  - identificador único: origen + identificador externo;
  - origen: `system` en esta spec; luego `weather`, `pomodoro` y, en la etapa 2, `backend`;
  - prioridad: información, aviso o urgente;
  - título corto (≤ 40 caracteres);
  - detalle (≤ 400 caracteres);
  - hora de llegada;
  - caducidad opcional, por ejemplo el fin de un aviso meteorológico;
  - estado: no leída o leída.
- **REQ-SIS-29:** las notificaciones deben **sobrevivir a un reinicio**: se guardan en flash al cambiar, agrupando las escrituras para no desgastarla (como máximo una escritura cada 10 s).
- **REQ-SIS-30:** cuando llegue una notificación con el mismo identificador que una existente, el firmware debe **actualizarla en lugar de duplicarla**. Pasa a «no leída» solo si sube de prioridad o cambia su título. Así, un aviso meteorológico que se renueva no llena la lista.
- **REQ-SIS-31:** cuando una notificación caduque, el firmware debe retirarla del centro.
- **REQ-SIS-32:** si el centro está lleno, entonces el firmware debe descartar la notificación leída más antigua. Si todas están sin leer, descarta la de menor prioridad y, a igual prioridad, la más antigua.
- **REQ-SIS-33:** cuando llegue una notificación nueva, el firmware debe:
  - mostrarla como un **banner** sobre cualquier pantalla, con el color de su prioridad (SPEC-002, REQ-VIS-05);
  - emitir un tono distinto por prioridad, generado por el firmware y respetando el volumen.
  
  Un toque en el banner abre su detalle y la marca como leída. Si no se toca, el banner se oculta a los 8 s y la notificación queda sin leer en el centro.
- **REQ-SIS-34:** la pantalla de Inicio debe mostrar un **indicador con el número de notificaciones sin leer**, con el color de la prioridad más alta. Sin notificaciones pendientes no muestra nada.
- **REQ-SIS-35:** cuando el usuario deslice hacia abajo desde el borde superior de Inicio, el firmware debe abrir el **centro de notificaciones**:
  - lista de la más reciente a la más antigua, con prioridad (color), título, origen y hora;
  - un toque abre el **detalle** (texto completo, origen, hora y caducidad) y la marca como leída;
  - desde el detalle o deslizando un elemento hacia la izquierda, se **borra**;
  - «Clear all» borra todas, con un segundo toque de confirmación;
  - sin notificaciones, muestra «No notifications».
- **REQ-SIS-36:** la forma de mostrar y hacer sonar una notificación debe depender solo de su prioridad, no de su origen. Así, las que envíe el backend en la etapa 2 (por ejemplo, avisos de AEMET) no cambian la interfaz.
- **REQ-SIS-37:** cuando la batería baje del 15 % sin alimentación USB, el firmware debe publicar una notificación de prioridad «aviso». Por debajo del 5 %, «urgente». Ambas con el mismo identificador, para que la segunda actualice a la primera, y una vez por descarga.

### Memoria (preparación para la etapa 2)

- **REQ-SIS-38** (enmendado el 2026-12-07; véase Enmiendas): con WiFi conectado, SNTP activo y todas las pantallas de esta spec creadas, el heap interno libre **en reposo** debe ser **de 80 KB o más**, y el **mínimo** desde el arranque **de 30 KB o más**, medidos en la placa. Los búferes de LVGL y los datos grandes van en PSRAM. Las conexiones TLS de las fases 4 y 6 reservarán su memoria en PSRAM (`CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC`) y se volverá a medir con HTTPS real.

## Decisiones

- **Tipografía** (2026-12-06, el usuario acepta la recomendación): **Space Grotesk** para la hora grande y los títulos e **IBM Plex Sans** para el resto de textos. Ambas tienen licencia SIL OFL 1.1: se convierten a fuentes de LVGL desde los TTF originales de sus autores, en 2–3 tamaños, con el rango ASCII + Latin-1, y su licencia se incluye en el repo. Se mide su peso en flash.
- **Una spec para toda la fase 1**, en lugar de tres (sistema, navegación y WiFi y hora), porque las piezas son pequeñas y dependen unas de otras.
- **El portal cautivo va en esta spec; Easy Connect (DPP), no.** En Android, Easy Connect necesita la versión 10 o superior (documentación de Android, comprobado el 2026-12-08). En weather necesitó varias correcciones, documentadas en su `CLAUDE.md` (canal de escucha y tiempos de espera). Queda en Pendientes.
- **Sin página web de ajustes en la red de casa** (HTTPS con certificado propio) en esta spec. Brillo y volumen se ajustan en la pantalla; WiFi y zona horaria, en el portal. Si la fase 4 la necesita para la ubicación, se especifica allí.
- **RTC PCF85063:** el BSP no lo cubre. Antes de implementarlo se busca un componente mantenido en el Registry de ESP. Si no lo hay, se escribe un driver mínimo propio en `components/rtc`, como en la PMU, con un ADR (ADR-005).
- **Primero se prueba el desplazamiento nativo de LVGL 9.4** (REQ-SIS-12): esta spec solo tiene dos pantallas sencillas. La técnica de imágenes de weather se adopta solo si la medida no llega a 24 fps.

## Criterios de aceptación

| ID | Criterio | Comprobación |
|---|---|---|
| AC-SIS-01 | `idf.py build` sin avisos propios; el binario se llama `ccxbot.bin`; `CONFIG_BT_ENABLED` no está activo en `sdkconfig` | Build y `grep` |
| AC-SIS-02 | Con la NVS borrada, la placa arranca con brillo 80 %, volumen 40 % y zona horaria peninsular, y entra en modo de configuración (QR y contraseña en pantalla) | Placa y log |
| AC-SIS-03 | El móvil escanea el QR, se une a `CCXBot-XXXX`, el portal se abre solo, lista las redes; al guardar, la placa se reinicia y se conecta | Observación del usuario y log |
| AC-SIS-04 | Tras conectarse, la hora se sincroniza por NTP en menos de 30 s y la pantalla de Inicio la muestra en hora local | Log y observación |
| AC-SIS-05 | Sin red (router apagado) y tras reiniciar, la pantalla de Inicio muestra la hora correcta tomada del RTC | Placa y log («hora desde RTC») |
| AC-SIS-06 | Brillo y volumen cambiados en Ajustes se aplican al momento y se mantienen tras un reinicio | Observación y log |
| AC-SIS-07 | «Probar sonido» suena por el altavoz al volumen elegido; con volumen 0 no suena | Observación del usuario |
| AC-SIS-08 | El deslizamiento Inicio ↔ Estado y la apertura de Ajustes funcionan; el deslizamiento va a ≥ 24 fps | Observación y medida en el log |
| AC-SIS-09 | BOOT vuelve a Inicio desde Estado y desde Ajustes | Observación |
| AC-SIS-10 | Al apagar el router, el icono pasa a «sin conexión» y los reintentos siguen la secuencia de REQ-SIS-18; al encenderlo, reconecta solo | Log con marcas de tiempo |
| AC-SIS-11 | La contraseña de la red del usuario no aparece en ningún log | `grep` de un log completo de configuración y conexión |
| AC-SIS-12 | Un ajuste corrupto o fuera de rango en NVS hace arrancar con el valor por defecto y un aviso en el log | Test en host del módulo de ajustes + prueba en placa |
| AC-SIS-13 | Tests en host para la validación de ajustes (rango, defecto y versión), la validación de credenciales (REQ-SIS-20), la secuencia de reintentos y el centro de notificaciones (orden, actualización por identificador, caducidad, descarte y estados) | `tests/host`, todos en verde |
| AC-SIS-14 | Una notificación de prueba de cada prioridad (orden de la consola serie) se muestra como banner con su color y tono sobre Inicio, Estado y Ajustes. Si no se toca, el contador de Inicio la refleja | Observación del usuario |
| AC-SIS-18 | En el centro de notificaciones se listan, se abren (pasan a leídas), se borran una a una y se borran todas; tras un reinicio siguen las que no se borraron | Observación del usuario |
| AC-SIS-19 | Publicar dos veces el mismo identificador deja una sola notificación actualizada; una con caducidad desaparece al caducar | Test en host y consola serie |
| AC-SIS-15 | Toda la interfaz está en inglés y ningún texto visible está fuera de `main/strings.h`; un nombre de red con tildes o «ñ» se ve correctamente | Revisión, `grep` y observación del usuario |
| AC-SIS-16 | Con WiFi conectado durante 30 min, el heap interno libre en reposo es ≥ 80 KB, el mínimo es ≥ 30 KB y ninguno de los dos baja de forma sostenida | Líneas de diagnóstico (REQ-SIS-27) y orden `mem` |
| AC-SIS-17 | Ningún color literal fuera de `main/theme.h` (AC-VIS-01) | `grep` |

## Enmiendas

- **2026-12-07 · REQ-SIS-38 y AC-SIS-16**, aprobada por el usuario. El mínimo de 80 KB no se alcanza con el BSP 3.0.2 sin bajar de 24 fps:
  - trozos de pantalla de 10 filas: 25–27 fps y mínimo ~36 KB;
  - trozos de 5 filas: 21–22 fps y mínimo ~57 KB.

  El margen se pedía para TLS, que puede ir en PSRAM. Se exige ≥ 80 KB en reposo y ≥ 30 KB de mínimo. ADR-006.
- **2026-12-07 · REQ-SIS-38, modo de configuración de red**, aprobada por el usuario. Mientras está abierta la configuración (AP, DNS, portal y escaneo), el mínimo exigido baja a **≥ 15 KB**: medido, ~21 KB al abrirla y ~62 KB libres de forma estable. Ese modo no hace conexiones TLS.
- **2026-12-07 · REQ-SIS-12, pantalla girada**, aprobada por el usuario. Con la pantalla girada 90° (SPEC-004, REQ-CAR-19), el giro se hace por software y la imagen se envía en franjas verticales estrechas. En nuestras pruebas, el giro por hardware del CO5300 dejaba una línea verde. Medido: deslizamiento a 14–18 fps (21–26 sin girar). El mínimo exigido pasa a **≥ 15 fps con la pantalla girada**. El usuario eligió aceptarlo antes que gastar ~30 KB de RAM interna en enviar cada trozo de una vez.

## Pendientes

- ~~Fuente (REQ-SIS-14)~~ (2026-12-06): decidida, ver Decisiones.
- **Easy Connect (DPP)** para Android: más adelante, con su spec, si el portal resulta incómodo.
- ~~Consola de pruebas por USB~~ (2026-12-06): implementada en `main/console.c` con `notify`, `notify-id` y `settings`.
- ~~ADR-005 (RTC)~~ (2026-12-06): driver mínimo propio (`docs/adr/ADR-005-rtc-driver-propio.md`).
- **SPEC-001:** al aprobarse esta spec, las REQ-BAS-08 (texto «nexo»), REQ-BAS-09 (punto al tocar), REQ-BAS-10 (log cada 10 s) y el ciclo de brillo con BOOT quedan sustituidas por REQ-SIS-01, -09, -27 y -15. Se anotan como enmiendas en la SPEC-001, sin borrar su evidencia.
- **Batería:** los avisos de REQ-SIS-31 solo se pueden verificar con una LiPo conectada; hasta entonces, con un test en host de la lógica de umbrales.

## Trazabilidad

| REQ | Código | AC | Evidencia |
|---|---|---|---|
| REQ-SIS-01 | `CMakeLists.txt`, `components/net/net.c` (nombre del AP) | AC-SIS-01 | Build 2026-12-06: `ccxbot.bin` 0x181480 B (62 % libre) |
| REQ-SIS-02 | `main/main.c` | AC-SIS-02 | — |
| REQ-SIS-03 | `sdkconfig.defaults` | AC-SIS-01 | 2026-12-06: `# CONFIG_BT_ENABLED is not set` en `sdkconfig` |
| REQ-SIS-04..07 | `components/settings` | AC-SIS-06, AC-SIS-12, AC-SIS-13 | Tests en host 2026-12-06. AC-SIS-06: brillo 58 y volumen 47 se mantienen tras reiniciar (2026-12-07) |
| REQ-SIS-08..15 | `main/ui/`, `main/fonts/`, `main/strings.h`, `main/theme.h` | AC-SIS-08, AC-SIS-09, AC-SIS-15, AC-SIS-17 | AC-SIS-17: `grep` (2026-12-06). AC-SIS-08: orden `swipe`, 25–27 fps (2026-12-07). AC-SIS-09: BOOT a Inicio (2026-12-07) |
| REQ-SIS-16..20 | `components/net`, `components/dns_server`, `main/ui/ui_setup.c` | AC-SIS-02, AC-SIS-03, AC-SIS-10, AC-SIS-11, AC-SIS-13 | Tests en host 2026-12-06. Placa 2026-12-07: QR → portal → guardar → reinicio → conectado (AC-SIS-02, 03); reintentos 1 s×8 y luego 3 s, vistos con una contraseña errónea |
| REQ-SIS-21..25 | `components/clock` (`tz_db.c` generado), `components/rtc` | AC-SIS-04, AC-SIS-05 | 2026-12-07: NTP en <5 s tras conectar y escritura del RTC; tras reiniciar, «time from RTC»; hora correcta confirmada por el usuario |
| REQ-SIS-26..27 | `main/power.c`, `main/main.c`, `components/pmu` | AC-SIS-16 | — |
| REQ-SIS-28..37 | `components/notify`, `main/ui/ui_notify.c`, `main/ui/ui_home.c`, `main/power_logic.c` | AC-SIS-13, AC-SIS-14, AC-SIS-18, AC-SIS-19 | Tests en host 2026-12-06. Placa 2026-12-07: banner urgente y tono confirmados por el usuario; actualización por id por consola; «Clear all»; persistencia tras reinicio |
| REQ-SIS-38 | `main/lvgl_mem.c`, `main/display_bus.c`, `sdkconfig.defaults` (ADR-006) | AC-SIS-16 | 2026-12-07: prueba de 33 min con 95 KB estables y sin fugas. al abrir la configuración de red, el mínimo baja a ~21 KB (una vez a ~9 KB con el móvil cargando el portal); queda dentro de la enmienda de ≥ 15 KB para ese modo, salvo el pico de ~9 KB, que hay que repetir con el portal |
