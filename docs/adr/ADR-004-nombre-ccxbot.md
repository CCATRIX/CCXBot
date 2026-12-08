# ADR-004 · Nombre del producto: CCXBot

Estado: Aceptada (2026-12-06, decisión del usuario)

## Contexto

- El proyecto arrancó con el nombre provisional `nexo`, pero `nexo.com` ya existe.
- El usuario quiere un nombre corto que empiece por las siglas **CCX**, que ya usa en otros proyectos.
- Opciones descartadas por estar en uso (comprobado por el usuario o por DNS el 2026-12-06): Trix (`trix.business`), Rix (`rix.com`), Botrix, Trixbot, Ccabot, Cbot y Botix.

## Decisión

El producto se llama **CCXBot**.

## Alternativas descartadas

| Alternativa | Por qué no |
|---|---|
| nexo | `nexo.com` ya existe |
| Trix, Rix, Botrix, Trixbot | Nombres en uso |
| Catribot, Ccatbot, Ccatrixbot | Viables, pero más largos que CCXBot |

## Consecuencias

- Hablado, «ce-ce-equis-bot» es largo para la palabra de activación. Esta se decidirá en la spec del asistente de voz, con un apodo corto si hace falta.
- Renombrado dentro del firmware y la documentación: proyecto IDF `project(ccxbot)` y nombre en pantalla «CCXBot» (REQ-SIS-01, SPEC-003); comentarios y documentos, el 2026-12-08 por orden del usuario. Las menciones a `nexo` que quedan son históricas (evidencia de la SPEC-001, diario) o la URL real del repo. El repo se renombró en GitHub a `CCATRIX/CCXBot` (2026-12-08) y se actualizaron el remoto, el User-Agent del clima, el README y el CLAUDE.md. Pendiente: la carpeta local.
- Es un proyecto personal y experimental, en un repo público (2026-12-06): de momento no se prevé registrar el nombre ni como marca comercial ni como dominio.
