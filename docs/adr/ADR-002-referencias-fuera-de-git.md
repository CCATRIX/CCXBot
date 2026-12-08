# ADR-002 · Material de referencia fuera de git

Estado: Aceptada (2026-12-06, decisión del usuario)

## Contexto

`repos-referencias/` contiene 5 repos con su propio `.git` (4 al aceptar este ADR; `deskbot` se añadió el 2026-12-07), y `Recursos/` contiene los PDF de la placa y del ESP32-S3. Versionarlos dentro de este repo duplicaría historiales, haría el repo pesado y mezclaría licencias ajenas, dos de ellas sin licencia.

## Decisión

- Las dos carpetas quedan en `.gitignore`. Viven solo en local.
- `docs/referencias.md` anota, para cada repo, su remoto, el commit leído y su licencia. Así cualquiera puede reconstruir el material con `git clone` y `git checkout <commit>`.
- Son de solo lectura (REQ-CON-08).

## Alternativas descartadas

- **Submódulos:** fijan el commit, pero complican el clonado y el flujo de trabajo, y no hay intención de modificarlos.
- **Versionarlos tal cual:** se descarta por el peso, los historiales anidados y las licencias.
