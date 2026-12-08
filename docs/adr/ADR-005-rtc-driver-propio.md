# ADR-005 · RTC PCF85063: driver mínimo propio

Estado: Aceptada (2026-12-06), dentro de la SPEC-003 aprobada por el usuario

## Contexto

- La SPEC-003 necesita guardar y leer la hora en el RTC PCF85063 (REQ-SIS-22, REQ-SIS-23). El BSP de Waveshare no lo cubre.
- Búsqueda en el ESP Component Registry (2026-12-06):

  | Componente | Licencia | Valoración |
  |---|---|---|
  | `waveshare/pcf85063a` 2.1.0 | «Custom» | Licencia no estándar: no se usa en un repo público con licencia MIT sin revisarla |
  | `espp/pcf85063` 1.5.0 | MIT | C++, con la capa de I2C y la base de espp como dependencias. Demasiado para leer 7 registros |
  | `lewisxhe/sensorlib` 0.4.1 | MIT | Librería C++ de muchos sensores |

## Decisión

Driver mínimo propio en `components/rtc`, como en la PMU (ADR-003). Usa el bus I2C del BSP (REQ-CON-04) y el mapa de registros de la hoja de datos de NXP: hora en BCD de 0x04 a 0x0A, y flag OS en el bit 7 de los segundos para saber si se perdió la alimentación. No copia código de terceros.

## Consecuencias

- Unas 100 líneas en C, sin dependencias.
- Solo cubre lo que pide la spec: leer y escribir la hora. Alarmas, temporizador y salida de reloj quedan fuera.
