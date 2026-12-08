# CCXBot

[English](README.en.md) · **Español**

Un compañero de escritorio con cara. Firmware para la **Waveshare ESP32-S3-Touch-AMOLED-1.75**, una placa con pantalla AMOLED redonda y táctil de 466×466: tiene ojos que reaccionan, reloj, tiempo y avisos meteorológicos, pomodoro y notificaciones. Se apaga solo cuando no hay nadie.

<p align="center">
  <img src="docs/img/foto-cara.jpg" height="300" alt="CCXBot en la placa, con los ojos encendidos">
  &nbsp;
  <img src="docs/img/caras.gif" height="300" alt="Las expresiones de CCXBot">
</p>

## Pantallas

La fila se recorre deslizando a izquierda y derecha. La cara es la pantalla de inicio y el botón BOOT siempre vuelve a ella.

| Estado | Cara | Pomodoro |
|:---:|:---:|:---:|
| <img src="docs/img/estado.png" width="220"> | <img src="docs/img/cara.png" width="220"> | <img src="docs/img/pomodoro.png" width="220"> |
| **Reloj** | **Tiempo: ahora** | **Tiempo: próximos días** |
| <img src="docs/img/reloj.png" width="220"> | <img src="docs/img/tiempo-ahora.png" width="220"> | <img src="docs/img/tiempo-dias.png" width="220"> |

- **Estado:** versión, Wi-Fi e IP, señal, hora, batería, alimentación y memoria.
- **Cara:** ojos animados (ver abajo). Una pulsación larga abre los **Ajustes**: brillo, volumen, Wi-Fi, zona horaria y reinicio. Deslizar desde arriba abre el **centro de notificaciones**.
- **Pomodoro:** 25 min de trabajo, 5 de descanso y 15 de descanso largo cada 4 pomodoros, todo configurable. Mientras corre, un anillo fino alrededor de la pantalla muestra el progreso en cualquier pantalla. Al acabar el trabajo, el descanso empieza solo. Al acabar el descanso, espera a que lo arranques. Con un pomodoro de trabajo en marcha la pantalla no se apaga.
- **Reloj:** hora, fecha, y temperatura y humedad actuales.
- **Tiempo:** pronóstico de [MET Norway](https://api.met.no/) con iconos dibujados en la placa, y los próximos días. Los avisos de [Meteoalarm](https://meteoalarm.org/) de tu zona llegan como notificaciones. Los colores cambian según el tiempo: lluvia y nieve azules, y la temperatura en azul si hace frío y en naranja si hace calor.

<p align="center"><img src="docs/img/pomodoro-en-marcha.png" width="220" alt="Pomodoro en marcha"></p>

Sin tocar la pantalla, a los 60 s se vuelve a la cara.

## La cara

| Expresión | Cuándo |
|---|---|
| `neutral` | En reposo: parpadea y mira a su alrededor |
| `happy` | Al tocarla |
| `surprised` | Al despertar, con una notificación de aviso o al acabar una fase del pomodoro |
| `sad` | Con una notificación urgente sin leer o con la batería baja |
| `dizzy` | Al agitarla, con un sonido de mareo |
| `focused` | Durante un pomodoro de trabajo |
| `bored` | Tras 5 min sin interacción |
| `sleepy` | Tras 15 min sin interacción, con el brillo bajado |

Los ojos siguen la inclinación de la placa. Un punto de color arriba avisa de que hay notificaciones sin leer. Para cuidar la AMOLED, la cara no se queda quieta: los ojos parpadean y se mueven, y toda la cara se desplaza unos píxeles cada 2 min (está en la spec; no se ha medido el tiempo que cada píxel pasa encendido).

## Presencia y noche

- La pantalla se apaga tras 10 min en `sleepy` (25 min sin interacción en total).
- Se enciende al tocarla, al pulsar el botón, al moverla, con una notificación o, si está apagada, con sonido sostenido (por ejemplo, hablándole). Con la pantalla encendida, el sonido no la mantiene encendida: así la tele no impide que se apague.
- **Noche** (00:00–07:00 por defecto): la pantalla se apaga tras 2 min, el sonido no la enciende y las notificaciones de información esperan en silencio. Al acabar la noche se enciende sola.
- El micrófono solo mide el **nivel** de sonido. El audio no se graba ni sale de la placa.

## Red, hora y notificaciones

- **Wi-Fi:** sin red guardada, la placa abre su propia red y muestra un QR. Lo escaneas con el móvil y eliges tu Wi-Fi en el portal.
- **Hora:** se sincroniza por NTP y se guarda en el RTC, así que la mantiene sin red. La zona horaria se elige en Ajustes.
- **Notificaciones:** tienen tres prioridades (información, aviso y urgente), cada una con su color, su banner, su tono y su reacción de la cara. Se guardan en la flash, así que sobreviven a un reinicio, y se consultan en el centro de notificaciones.

## Instalar sin compilar

En [Releases](https://github.com/CCATRIX/CCXBot/releases) está el firmware listo para flashear con [esptool](https://github.com/espressif/esptool):

```bash
pip install esptool
# Primera instalación: imagen completa en 0x0 (borra los ajustes guardados)
esptool.py --chip esp32s3 -b 460800 write_flash 0x0 ccxbot-vX.Y.Z-full.bin
# Actualizar: desde la carpeta del .zip (conserva los ajustes)
esptool.py --chip esp32s3 -b 460800 write_flash @flash_args
```

## Compilar y flashear

Requiere ESP-IDF **v5.5.5**:

```bash
mkdir -p ~/esp && cd ~/esp
git clone -b v5.5.5 --recursive https://github.com/espressif/esp-idf.git
./esp-idf/install.sh esp32s3

. ~/esp/esp-idf/export.sh
idf.py set-target esp32s3
idf.py build
idf.py -p /dev/ttyACM0 flash monitor
```

En Linux, si no hay acceso al puerto serie: `sudo usermod -aG dialout $USER` y volver a iniciar sesión.

Tests de la lógica pura en el PC: `make -C tests/host`.

## Consola

Por el puerto serie USB hay una consola (`help` lista las órdenes). Las más útiles:

| Orden | Para qué |
|---|---|
| `location <lat> <lon> [nombre]` | Ubicación del tiempo |
| `alerts <país> <zona>` | Zona de avisos de Meteoalarm (`alerts off` para quitarlos) |
| `presence` · `presence set <clave> <valor>` | Estado y ajustes de presencia: apagado, noche, sensibilidad del micrófono y del movimiento |
| `pomodoro` · `pomodoro set <clave> <valor>` | Estado, órdenes y duraciones del pomodoro |
| `face <expresión> [s]` | Mostrar una expresión |
| `tile <n>` · `snap` | Cambiar de pantalla y capturarla (`tools/snap.py` la guarda como PNG) |
| `screen on\|off` · `mem` · `weather` | Pantalla, memoria y estado del tiempo |

## La placa

<p align="center"><img src="docs/img/foto-trasera.jpg" width="480" alt="Parte trasera de la Waveshare ESP32-S3-Touch-AMOLED-1.75, con altavoz conectado"></p>

Todo lo que hace CCXBot sale de lo que trae esta placa, sin añadir nada más que un altavoz:

| Bloque | Chip | Para qué lo usa CCXBot |
|---|---|---|
| SoC | ESP32-S3R8: 2 núcleos a 240 MHz, Wi-Fi y BLE, **8 MB de PSRAM** | Todo el firmware. La PSRAM guarda la memoria de LVGL y las descargas del tiempo |
| Flash | 16 MB | Firmware, ajustes, notificaciones guardadas y caché del tiempo |
| Pantalla | AMOLED 1,75" de 466×466, CO5300 por QSPI | Las pantallas y la cara. En una AMOLED el negro es el píxel apagado, así que la cara es naranja sobre negro |
| Táctil | CST9217 | Navegar, despertar y hacer reaccionar a la cara |
| IMU | QMI8658 | Los ojos siguen la inclinación, agitarla marea a la cara y moverla la despierta |
| Micrófonos | ES7210 (dos micrófonos) | Despertar con la voz. Solo mide el nivel |
| Audio | ES8311 y amplificador | Tonos de notificación y del pomodoro, y el sonido de mareo, generados en el firmware |
| RTC | PCF85063 | La hora se mantiene sin red |
| PMU | AXP2101 | Batería LiPo opcional: carga, nivel y aviso de batería baja (aún sin probar con batería) |
| microSD | SDMMC | Todavía no se usa |
| USB-C | USB nativo | Flashear y la consola |

### Cuerpo o carcasa

La placa puede ir con la carcasa de Waveshare o dentro de un cuerpo impreso en 3D. Los modelos 3D se pueden buscar en mercados como MakerWorld, Printables, Thingiverse o Cults3D.

Más detalles:
- [`docs/hardware.md`](docs/hardware.md): pines, direcciones I2C y peculiaridades encontradas al desarrollar (en español).
- [Página del producto en Waveshare](https://www.waveshare.com/product/esp32-s3-touch-amoled-1.75.htm) y su [repo oficial con ejemplos y esquemático](https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-1.75).
- [Hoja de datos del ESP32-S3](https://www.espressif.com/sites/default/files/documentation/esp32-s3_datasheet_en.pdf) (Espressif).

Stack: ESP-IDF 5.5.5, el [BSP oficial de Waveshare](https://components.espressif.com/components/waveshare/esp32_s3_touch_amoled_1_75) y LVGL 9.4.

## Cómo se desarrolla

Con **SDD spec-anchored**: cada función tiene su spec en [`specs/`](specs/), con requisitos y criterios de aceptación, y el código cita el requisito que cumple. Metodología en [`docs/metodologia-sdd.md`](docs/metodologia-sdd.md), plan en [`docs/vision.md`](docs/vision.md) y decisiones en [`docs/adr/`](docs/adr/).

## Licencia

MIT (ver `LICENSE`). Dependencias de terceros, descargadas por el Component Manager y no incluidas en el repo: ESP-IDF (Apache-2.0), el BSP de Waveshare (Apache-2.0) y LVGL (MIT). `components/pmu` usa el mapa de registros de XPowersLib (MIT), citado en su cabecera.

Incluidos en el repo:
- `main/fonts/`: fuentes generadas a partir de **IBM Plex Sans** (IBM) y **Space Grotesk** (Florian Karsten), ambas con licencia SIL OFL 1.1 (sus licencias están junto a ellas).
- `components/clock/tz_db.c`: tabla generada a partir de [posix_tz_db](https://github.com/nayarsystems/posix_tz_db) (MIT, Nayar Systems).
- `components/dns_server/`: copia del ejemplo de portal cautivo de ESP-IDF (Unlicense o CC0-1.0).
