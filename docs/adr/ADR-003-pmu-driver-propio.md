# ADR-003 · Driver mínimo propio del AXP2101 en lugar de XPowersLib

Estado: Aceptada (2026-12-06, aprobada por el usuario). Enmienda la REQ-BAS-03 de la SPEC-001.

## Contexto

- La SPEC-001 preveía usar XPowersLib para la PMU, «del Component Registry si existe; si no, como copia en `components/`».
- En el Registry no hay una versión publicada y mantenida: solo una subida de terceros (`cube32esp/xpowerslib`) sin versiones.
- La copia del ejemplo `01_AXP2101` es C++ con plantillas (`.tpp`) y no trae el fichero `LICENSE`; el MIT solo aparece en la cabecera de cada fuente.
- La SPEC-001 solo necesita leer el estado (VBUS, batería, tensión, porcentaje, carga) y desactivar la medida del pin TS.

## Decisión

Se crea `components/pmu`: unas 100 líneas de C sobre `i2c_master` y el handle del bus del BSP.
- Solo usa 9 registros, cuyas direcciones y bits se tomaron del mapa de XPowersLib (MIT, citado en la cabecera del fuente).
- No se copia código.
- La API es `pmu_init()`, `pmu_read()` y `pmu_charge_state_str()`.

## Alternativas descartadas

| Alternativa | Por qué no |
|---|---|
| Copiar XPowersLib en `components/` | Mete C++ y plantillas para usar 9 registros, más una librería ajena que hay que mantener. Se puede reconsiderar si una spec futura necesita control fino de los raíles, la carga o las IRQ |
| `cube32esp/xpowerslib` del Registry | No tiene versiones publicadas ni un mantenedor reconocible (REQ-CON-09) |

## Consecuencias

- No se ajustan los parámetros de carga: se quedan los valores por defecto del AXP2101. El ejemplo oficial fija 400 mA, 4,2 V y 25 mA de terminación. Si hace falta, irá en una spec de energía.
