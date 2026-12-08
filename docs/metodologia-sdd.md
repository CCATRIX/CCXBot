# Metodología: SDD spec-anchored para el firmware de CCXBot

**SDD (Spec-Driven Development) spec-anchored:** la especificación no se escribe una vez y se olvida. Se queda **anclada** al firmware:

- cada cambio nace de una spec aprobada;
- cada módulo cita el requisito (`REQ`) que cumple;
- cada criterio de aceptación (`AC`) tiene una evidencia comprobable (build, test en host o log de la placa).

La spec es la fuente de verdad y el firmware es su ejecución. Es una metodología general de SDD, adaptada a un sistema embebido.

## Ciclo

```
 1. ENTENDER      → hardware (docs/hardware.md), referencias (docs/referencias.md), conversación
 2. ESPECIFICAR   → specs/SPEC-NNN-*.md (REQ, AC)  +  estado deseado en datos:
                    sdkconfig.defaults, partitions.csv, main/idf_component.yml, main/config.h
 3. APROBAR       → el usuario revisa la spec  → Estado: Aprobada (fecha)
 4. IMPLEMENTAR   → código que cita su REQ (comentario `// REQ-XXX-NN`)
 5. VERIFICAR     → idf.py build  +  tests en host  +  log/observación en la placa (AC-XXX-NN)
 6. REGISTRAR     → docs/diario.md  +  estado de la spec = «Verificada en placa <fecha>»
```

### Deriva

En firmware, hay **deriva** cuando:

- un AC deja de cumplirse (la regresión se detecta en build, test o placa);
- hay código o configuración (`CONFIG_*`, particiones, dependencias) sin un `REQ` que lo justifique;
- un `REQ` aprobado no tiene implementación ni evidencia.

En cualquiera de los tres casos se actualiza la spec (si el cambio era bueno) o el código (si era un error). Nunca se quedan los dos sin cuadrar.

Más adelante, `tools/trazabilidad.py` cruzará los `REQ` de `specs/` con las citas del código y de `sdkconfig.defaults`, y listará los huérfanos en ambos sentidos.

## Artefactos

| Artefacto | Dónde | Qué contiene |
|---|---|---|
| Constitución | `specs/SPEC-000-constitucion.md` | Principios no negociables |
| Spec | `specs/SPEC-NNN-<tema>.md` | Contexto, requisitos `REQ-XXX-NN`, criterios `AC-XXX-NN`, trazabilidad, estado |
| Estado deseado | `sdkconfig.defaults`, `partitions.csv`, `main/idf_component.yml`, `main/config.h` | Lo que la spec exige, en datos. Cada línea relevante cita su `REQ` en un comentario |
| ADR | `docs/adr/ADR-NNN-*.md` | Decisión de diseño con las alternativas descartadas |
| Implementación | `main/`, `components/` | Módulos que citan su `REQ` |
| Pruebas | `tests/host/` (lógica pura, `make -C tests/host`) y consola serie de pruebas (placa) | Evidencia de los AC |
| Diario | `docs/diario.md` | Qué se hizo, cuándo, en qué placa o entorno y con qué resultado (log, memoria, fps) |
| Pendientes | `docs/pendientes.md` | Índice vivo de lo que falta |

## Plantilla de spec

```markdown
# SPEC-NNN · Título
Estado: Borrador | Aprobada (fecha) | Verificada en placa (fecha)
Implementación: main/..., components/... · Configuración: sdkconfig.defaults, ...

## Contexto           — por qué, qué hay hoy (datos leídos del hardware o las referencias, no supuestos)
## Requisitos         — REQ-XXX-NN en forma EARS: «Cuando <condición>, el firmware debe <comportamiento>»
## Decisiones         — enlaces a ADR
## Criterios de aceptación — AC-XXX-NN, cada uno con su forma de comprobarlo (build, test, log, observación)
## Pendientes         — dudas abiertas
## Trazabilidad       — REQ → código → AC → evidencia (fecha, placa, commit)
```

## Formas EARS

- **Ubicua:** «El firmware debe <comportamiento>».
- **Por evento:** «Cuando <evento>, el firmware debe <comportamiento>».
- **Por estado:** «Mientras <estado>, el firmware debe <comportamiento>».
- **No deseada:** «Si <fallo>, entonces el firmware debe <reacción>».
- **Opcional:** «Donde <característica presente>, el firmware debe <comportamiento>».

## IDs

- `REQ-<ÁREA>-NN` para requisitos y `AC-<ÁREA>-NN` para criterios de aceptación.
- Áreas en uso:
  - `CON`: constitución.
  - `BAS`: base, entorno y placa.
  - `VIS`: identidad visual (colores, contraste).
  - `SIS`: núcleo del sistema (ajustes, navegación, WiFi, hora, avisos).
  - `CAR`: cara y expresiones.
  - `CLI`: clima (pronóstico y avisos).
  - `PRE`: presencia, apagado por inactividad y modo noche.
  - `POM`: pomodoro.
  - `NAV`: navegación entre pantallas (volver a la cara).
- Las áreas nuevas se añaden aquí al crear su spec.
- Los IDs no se reutilizan. Un requisito retirado se marca como ~~tachado~~ con la fecha y el motivo.

## Evidencia en placa

Cada AC verificado en hardware anota en la sección de trazabilidad de su spec y en `docs/diario.md`:

- fecha;
- variante de la placa (31261, -B o -G);
- versión de ESP-IDF;
- commit, o `sin commit`;
- fragmento de log relevante;
- cuando aplique: heap interno y PSRAM libres y fps.
