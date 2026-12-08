# Visión de CCXBot

Proyecto personal y experimental (repo público con licencia MIT). Este documento ordena las ideas: qué hace CCXBot, dónde vive cada pieza y en qué orden se construye. **No es una spec**: cada bloque se convierte en una spec propia (`specs/SPEC-NNN-*.md`) cuando le toque, y la spec manda sobre este documento.

Última revisión: 2026-12-08.

## Qué es

Un compañero de escritorio sobre la placa Waveshare ESP32-S3-Touch-AMOLED-1.75: una **cara expresiva** que además muestra el clima, lleva un pomodoro y avisa de lo importante (correo, calendario, incidencias de servidores, mensajes desde Discord). Toda la interfaz usa una paleta naranja sobre fondo negro (SPEC-002).

## Principios de arquitectura

1. **Tres lugares, cada cosa en el suyo:**

   | Dónde | Qué | Por qué |
   |---|---|---|
   | **En el dispositivo** (local) | Cara y expresiones, modo noche por sonido, pomodoro, ajustes, WiFi, hora | Funciona sin internet |
   | **Dispositivo → servicios públicos** (directo) | Clima, alertas meteorológicas, hora oficial | Datos públicos y gratuitos: no necesitan backend |
   | **Backend en Google Cloud** (privado) | Gmail, Calendar, incidencias de servidores, bot de Discord | Necesita tus credenciales y procesa datos privados |

2. **Servicios oficiales, internacionales, públicos y gratuitos, sin clave** (decisión del usuario, 2026-12-06): CCXBot debe poder usarlo cualquiera en cualquier parte del mundo.
3. **El backend procesa lo privado y lo que necesita claves** (como los avisos locales de AEMET en la etapa 2). No sabe nada del clima ni de la ubicación. Al dispositivo le llega lo mínimo («Correo de X: asunto»); el contenido se queda en GCP.
4. **Degradación elegante:** sin internet, CCXBot sigue siendo útil (cara, reloj, pomodoro y el último clima guardado). Sin backend, todo funciona menos los avisos privados.
5. **Sin secretos en el repo:** credenciales en Secret Manager (backend) o en NVS (dispositivo). Las claves gratuitas de servicios públicos se configuran en el dispositivo, nunca en el código.
6. **Sin Bluetooth** por ahora: no hace falta para nada de lo previsto, y desactivado no reserva memoria para su pila (no se ha medido cuánta) (decisión del usuario, 2026-12-06). La configuración se hace en la pantalla, en una página web servida por el dispositivo o en remoto.

## Dispositivo: módulos

| Módulo | Qué incluye |
|---|---|
| **Núcleo del sistema** | Ajustes persistentes en NVS (brillo, volumen, jornada, ubicación, zona horaria); batería y carga (AXP2101); WiFi con configuración desde el móvil (QR + portal cautivo, y Easy Connect en Android, como weather); hora (NTP + RTC); diagnóstico; OTA con vuelta atrás |
| **Navegación** | Pantallas en fila con deslizamiento; pantalla de ajustes; capa de avisos sobre cualquier pantalla |
| **Cara (pantalla inicial)** | Expresiones rediseñadas a partir del firmware original (neutral, parpadeo, aburrido, sorprendido, triste, feliz y mareado al agitar, con sonido propio generado), con transiciones naturales; reacciona al toque, al movimiento y a los avisos |
| **Ciclo del día** | Jornada configurable. **De madrugada, pantalla apagada salvo que detecte sonido** (micrófonos). Al empezar la jornada se despierta. Lógica de presencia inspirada en weather (calibración del ruido de fondo, puntuación de ruido sostenido). **Apagado por inactividad a cualquier hora** (decisión del usuario, 2026-12-07): si durante un tiempo no detecta sonido ni movimiento a su alrededor, la pantalla se apaga; se reactiva con una notificación, un sonido sostenido en el entorno o movimiento (IMU) |
| **Protección AMOLED** | Contra el quemado de la pantalla por una imagen fija: movimiento continuo de los ojos, desplazamiento de píxeles, atenuado en reposo y apagado nocturno. **Requisito desde la primera spec de la cara** |
| **Clima** | Una o dos pantallas (ahora y próximas horas/días) para **una sola ubicación**, configurada en el dispositivo (nunca en el repo). Inspiradas en weather, con datos de servicios públicos y caché si no hay red |
| **Pomodoro** | Trabajo, descanso corto y largo, y ciclos configurables. La cara acompaña cada fase y suena al cambiar |
| **Notificaciones** | Centro de notificaciones como en un móvil o un reloj: se acumulan, se listan, se abren y se borran, y sobreviven a un reinicio. Fuentes locales en la etapa 1, backend en la etapa 2; con prioridad: sonido y expresión según la importancia; tocar marca como visto |

## Servicios públicos (verificados el 2026-12-06)

Comprobados desde el equipo de desarrollo con peticiones reales (coordenadas de prueba de Madrid). Las condiciones de uso se vuelven a revisar en la spec de cada uno.

| Dato | Servicio | Resultado de la comprobación | Veredicto |
|---|---|---|---|
| **Pronóstico** | **MET Norway** `api.met.no/weatherapi/locationforecast/2.0/compact` (instituto meteorológico oficial de Noruega) | Responde sin clave para **cualquier punto del mundo**: JSON de ~40 KB (`compact`) o ~62 KB (`complete`), 90 tramos (horarios y luego cada 6 h) y unos 9,5 días por delante (MET Norway dice «up to nine days»). Temperatura, humedad, viento, presión, nubes y símbolo del tiempo. Cabecera `Expires` para la caché. Condiciones, según sus condiciones de uso: **CC BY 4.0** (atribución obligatoria), **User-Agent identificativo** (nombre de la aplicación y forma de contacto; se rechazan los genéricos o aleatorios) y menos de 20 peticiones/s en total | ✅ **Servicio único de pronóstico** (decisión del usuario, 2026-12-06): internacional y sin clave, para que CCXBot funcione en cualquier parte del mundo sin registrarse en nada. El JSON se procesa en PSRAM o en streaming. El contacto del User-Agent será la URL del repo, nunca un correo personal |
| **Avisos meteorológicos** | **Meteoalarm** (EUMETNET) | Feed Atom/CAP por país, sin clave, para **unos 38 países europeos** (España: ~80 KB, 52 entradas, cada una con su zona). La API JSON (~1,5 MB) no es apta. Licencia CC BY 4.0 enlazada desde la página de feeds | ✅ En Europa. **Fuera de Europa no hemos encontrado una fuente mundial, oficial y gratuita**: allí CCXBot funciona sin avisos meteorológicos. La pantalla lo indica en lugar de fingir que no hay avisos |
| Descartado: AEMET OpenData | Agencia Estatal de Meteorología | API leída el 2026-12-06: pronóstico por municipio y avisos, **solo de España** (no hay pronóstico mundial en la API). Clave gratuita que **caduca a los 3 meses** | ➡️ **Etapa 2, en el backend** (decisión del usuario, 2026-12-06): el backend consulta los avisos y alertas locales de AEMET y los envía al dispositivo como notificaciones. La clave vive en Secret Manager y se renueva allí, sin tocar el dispositivo. El flujo normal del dispositivo sigue con fuentes internacionales |
| Calidad del aire | **Copernicus CAMS** (UE) | El acceso oficial (ADS) exige cuenta, clave y descarga de ficheros GRIB/NetCDF con un cliente Python. No hay una consulta JSON ligera por punto. El servicio de calidad del aire de MET Norway (`airqualityforecast`) solo cubre Noruega, según su catálogo | ❌ **No apto para el dispositivo.** Opciones: prescindir, o que lo resuma el backend (pero el backend es solo para lo privado). Por decidir |
| Hora | NTP: **`pool.ntp.org`** (mundial) por defecto; servidor configurable | El ROA (`hora.roa.es`, estrato 1 según su respuesta NTP; custodia la hora legal en España) y `es.pool.ntp.org` responden. Para uso mundial, el pool global por defecto, y cada uno puede poner el oficial de su país | ✅ El RTC mantiene la hora sin red |
| Amanecer, anochecer y fase lunar | **Cálculo local** | MET Norway también tiene una API oficial de sol y luna (`sunrise/3.0`, ~0,5 KB) | ✅ Cálculo local; la API de MET Norway como alternativa |
| Radar de lluvia | Aplazado | — | Necesita descargar y dibujar mapas, como hace weather; su coste en memoria no se ha evaluado. Solo si de verdad aporta |

El orden de preferencia: **internacional**, oficial, público, gratuito y sin clave, para que cualquiera pueda usar CCXBot en cualquier parte del mundo sin registrarse en ningún servicio.

## Backend privado (Google Cloud)

| Pieza | Función | Servicio |
|---|---|---|
| API del dispositivo | Entregar los avisos pendientes y recibir «visto»; configuración remota | Cloud Run |
| Canal de avisos | Notificación inmediata al dispositivo | Por decidir en su spec. Opción recomendada: conexión persistente (WebSocket/SSE) con Cloud Run más una consulta periódica de respaldo. Google retiró Cloud IoT Core (MQTT) el 16 de agosto de 2023, según su documentación |
| Avisos locales | Consultar los avisos de AEMET de la ubicación y enviarlos como notificaciones, con el identificador CAP como identificador externo (así un aviso renovado actualiza la notificación en lugar de duplicarla). Si el dispositivo también recibe Meteoalarm, se evita el aviso doble: el mismo aviso español llega por las dos vías | Cloud Scheduler + Cloud Run + AEMET OpenData |
| Correo | Leer Gmail y decidir qué es importante (remitentes, etiquetas o clasificación con IA) | Cloud Run + Gmail API |
| Calendario | Avisar antes de cada evento | Cloud Scheduler + Calendar API |
| Servidores | Recibir las alertas de la monitorización y reenviarlas | Webhook en Cloud Run |
| Discord | Bot con comandos (mensaje a la pantalla, cambiar la expresión, estado del dispositivo) y réplica de incidencias en un canal | Cloud Run (interactions endpoint) |
| Estado | Configuración del dispositivo y cola de avisos | Firestore |
| Secretos | Tokens de Google y Discord, y la clave del dispositivo | Secret Manager |

Lenguaje propuesto: Python.

## Lo que se toma de las referencias

De **esp32-s3-weather** (MIT), adaptado y sin depender de espforge:
- configuración del WiFi por QR y portal cautivo, y Easy Connect;
- lógica de presencia para el modo noche;
- navegación por pantallas con deslizamiento;
- diseño de la pantalla de clima;
- sonidos generados por el firmware;
- OTA con vuelta atrás;
- heap de LVGL en PSRAM;
- y las lecciones de su `CLAUDE.md`, como el táctil CST9217 o la memoria TLS.

Del **firmware original** de la placa: solo la idea de las expresiones y sus transiciones. Sus imágenes y sonidos no se usan (autor desconocido y sin licencia conocida: solo tenemos el binario). Ver `docs/referencias.md`.

## Fases

El proyecto se hace en **dos etapas** (decisión del usuario, 2026-12-06). La etapa 2 no empieza hasta que la etapa 1 esté terminada y verificada en la placa.

### Etapa 1: CCXBot autónomo, sin backend

| Fase | Bloques (una spec cada uno) | Resultado |
|---|---|---|
| 0. Base ✔ | SPEC-001 entorno y placa · SPEC-002 identidad visual | Placa verificada y paleta definida |
| 1. Núcleo | Sistema y ajustes · navegación · WiFi y hora | Dispositivo configurable y conectado |
| 2. Personalidad | Cara y expresiones · ciclo del día y modo noche · protección AMOLED | Pantalla inicial viva |
| 3. Local útil | Pomodoro | Útil sin nube |
| 4. Clima | Pronóstico (MET Norway, mundial) y avisos (Meteoalarm, Europa) para una ubicación | Clima en pantalla |
| 5. Mantenimiento | OTA con vuelta atrás | Actualizar sin cable |

**Preparado para la etapa 2, sin construirla.** La etapa 1 deja los puntos de enganche, pero no contiene código ni configuración del backend:
- **Centro de notificaciones genérico:** cada notificación tiene identificador, origen, prioridad, texto, caducidad y estado. En la etapa 1 la alimentan fuentes locales (avisos de Meteoalarm, fin de pomodoro, batería baja). En la etapa 2 se añade el origen «backend» sin cambiar la pantalla ni la cara.
- **Reacciones de la cara a los avisos** por prioridad, no por origen.
- **Ajustes y red** pensados para una conexión más: la de la etapa 2 se añadirá con su propia spec. Se mide desde ya la RAM libre con WiFi y TLS, porque cada conexión HTTPS consume RAM interna: medido en la SPEC-006, el handshake toma unos 33 KB durante un instante, aun con TLS en PSRAM.

### Etapa 2: backend privado en Google Cloud

| Fase | Bloques (una spec cada uno) | Resultado |
|---|---|---|
| 6. Backend base | Arquitectura GCP y contrato API dispositivo↔nube · canal de avisos | Primer aviso remoto |
| 7. Avisos privados y locales | Calendar · Gmail importante · avisos y alertas locales de AEMET | Notificaciones reales |
| 8. Operación | Incidencias de servidores · bot de Discord | Panel de guardia en el escritorio |

## Decisiones tomadas

| Fecha | Decisión | Dónde |
|---|---|---|
| 2026-12-06 | Stack: ESP-IDF 5.5.5 + BSP oficial + LVGL 9.4 | ADR-001 |
| 2026-12-06 | Nombre: CCXBot | ADR-004 |
| 2026-12-06 | Paleta naranja sobre negro, fondo negro siempre | SPEC-002 |
| 2026-12-06 | Expresiones del firmware original, rediseñadas; sonido nuevo | `docs/pendientes.md` |
| 2026-12-06 | Proyecto personal y experimental, repo público con licencia MIT (público desde el 2026-12-08) | `LICENSE`, `README.md` |
| 2026-12-06 | Sin Bluetooth | Este documento |
| 2026-12-06 | Una sola ubicación para el clima | Este documento |
| 2026-12-06 | Sin asistente de voz por ahora | Este documento |
| 2026-12-06 | Interfaz en inglés (documentación en español) | SPEC-003 |
| 2026-12-06 | Centro de notificaciones acumulativo (listar, ver, borrar) | SPEC-003 |
| 2026-12-06 | Avisos locales de AEMET desde el backend en la etapa 2; en el dispositivo, fuentes internacionales | Este documento |
| 2026-12-06 | Dos etapas: primero todo sin backend; el backend de GCP en la etapa 2 | Este documento |
| 2026-12-06 | Servicios públicos verificados: MET Norway (pronóstico), Meteoalarm (avisos), ROA (hora); CAMS descartado en el dispositivo | Este documento |
| 2026-12-06 | Fuentes internacionales y sin clave, para uso en cualquier parte del mundo: MET Norway (pronóstico) y Meteoalarm (avisos en Europa). AEMET descartado | Este documento |
| 2026-12-06 | Datos públicos directos desde el dispositivo, preferiblemente de servicios europeos oficiales; el backend solo para lo privado | Este documento |

## Preguntas abiertas

Para la etapa 1 solo queda abierta la 5; el resto se decide al empezar la etapa 2.

1. ¿Firmware y backend en el mismo repo (`firmware/` + `backend/` + `specs/` comunes)? Recomendado, pero hay que mover el firmware de la raíz.
2. ¿Qué monitorización usan hoy los servidores (Uptime Kuma, Zabbix, Netdata, Cloud Monitoring…)? Define cómo llegan las incidencias.
3. Correo: ¿Gmail personal o Google Workspace? ¿Qué es «importante»?
4. Jornada: ¿horario fijo o configurable (en la pantalla, en la web del dispositivo o desde Discord)?
5. Calidad del aire: ¿se prescinde de ella o se busca otra fuente? (CAMS no es apto para el dispositivo).
