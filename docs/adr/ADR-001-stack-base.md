# ADR-001 · Stack base: ESP-IDF + BSP oficial de Waveshare + LVGL 9.4

Estado: Aceptada (2026-12-06, decisión del usuario)

## Contexto

La placa se puede programar con tres stacks, y cada repo de referencia usa uno distinto (ver `docs/referencias.md`):

- **Waveshare oficial:** ESP-IDF 5.5.5/6.0.2 con el BSP `waveshare/esp32_s3_touch_amoled_1_75` 3.0.x y LVGL 9.4, con los que su CI compila los ejemplos (`examples.yml`: v5.5.5 y v6.0.2). La CI compila; no prueba en placa. En Arduino usa LVGL 8.4.
- **esp32-s3-weather:** ESP-IDF 5.5.4 con drivers propios de pantalla, táctil, IMU y audio, LVGL 9.2 y el framework externo espforge para red, OTA y presencia.
- **robot-face:** ESP-IDF con render propio, sin LVGL.

## Decisión

- **ESP-IDF v5.5.5** (C).
- **BSP oficial `waveshare/esp32_s3_touch_amoled_1_75` 3.0.x**: inicializa I2C, pantalla CO5300, táctil CST9217, TCA9554, códecs y SD.
- **LVGL 9.4** a través del adaptador del BSP (`esp_lvgl_adapter`).
- **Lo que el BSP no cubre:**
  - AXP2101 con XPowersLib (sustituido después por un driver mínimo propio, ADR-003);
  - QMI8658 con `waveshare/qmi8658`.
  
  Cada uno va en su componente propio bajo `components/`.
- **Patrones de esp32-s3-weather (MIT):** se copian a mano y adaptados, citando el origen. Son el heap de LVGL en PSRAM, el lock de pantalla, las particiones OTA con coredump, el `sdkconfig.defaults` comentado y los tests en host. **No se depende de espforge.**

## Alternativas descartadas

| Alternativa | Por qué no |
|---|---|
| Drivers propios copiados de weather | Más control y rendimiento probado, pero hay que mantener a mano la secuencia de init del CO5300, el táctil y los códecs. El BSP lo mantiene Waveshare y su CI compila los ejemplos que lo usan. Se puede volver a esta opción en un componente concreto si una medida lo justifica (ADR nuevo). |
| espforge (red, OTA, portal) | Es una dependencia externa de un solo autor, fijada a un tag y no clonada en local. Su diseño sirve de referencia, pero el código propio queda trazable a nuestras specs. |
| Arduino-ESP32 3.3 + LVGL 8.4 | LVGL antiguo, menos control sobre particiones, sdkconfig y tareas, y trazabilidad de configuración más difícil. (Corregido el 2026-12-08: el `pin_config.h` de Arduino no tiene errores que afecten a los ejemplos, solo nombres confusos; ver `docs/hardware.md`, punto 9. No fue un motivo de la decisión.) |
| ESP-IDF 6.0 | El BSP lo soporta, pero el firmware de fábrica y weather siguen en 5.5.x, y en 6.0 hacen falta ajustes (`sdkconfig.defaults.v6`). Se reevaluará más adelante. |

## Consecuencias

- Una sola dependencia inicializa casi toda la placa, y la spec de base puede centrarse en verificar.
- Si sube la versión mayor del BSP o de LVGL, hace falta un ADR nuevo (REQ-CON-09).
- La PMU y el IMU quedan como componentes propios con sus propias specs.
