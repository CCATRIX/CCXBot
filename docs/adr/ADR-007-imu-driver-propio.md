# ADR-007 · IMU QMI8658: driver mínimo propio

Estado: Aceptada (2026-12-07), dentro de la SPEC-004 aprobada por el usuario (REQ-CAR-12)

## Contexto

- La SPEC-004 necesita el acelerómetro del QMI8658 (I2C 0x6B) para detectar que se agita la placa. El BSP no cubre el IMU (`BSP_CAPS_IMU=0`).
- ADR-001 preveía `waveshare/qmi8658`. Consultado en el ESP Component Registry el 2026-12-07: versión 2.0.2, licencia **«Custom»**. Es el mismo caso que `waveshare/pcf85063a` (ADR-005): no se usa en un repo público con licencia MIT sin revisarla.
- Solo hacen falta 5 registros. El mapa sale de la hoja de datos del QMI8658 y coincide con el que usan `esp32-s3-weather` (`main/imu.c`, MIT) y SensorLib (`QMI8658Constants.h`, MIT, en el repo oficial de Waveshare).

## Decisión

Driver mínimo propio en `components/motion`:
- reinicio (0x60 ← 0xB0) y comprobación de `WHO_AM_I` (0x00 = 0x05);
- autoincremento (CTRL1 0x02 ← 0x40);
- acelerómetro a ±4 g y 62,5 Hz (CTRL2 0x03 ← 0x17), encendido sin giroscopio (CTRL7 0x08 ← 0x01);
- lectura de 6 bytes desde 0x35 cada 20 ms.

Usa el bus I2C del BSP (REQ-CON-04). El detector de agitado (`shake.c`) es lógica pura con tests en host. No copia código de terceros.

## Consecuencias

- Sin dependencias con licencia dudosa.
- Si más adelante hace falta el giroscopio o el detector de movimiento del propio chip (por ejemplo, para despertar en la SPEC-005), se amplía este driver.
