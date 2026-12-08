# SPEC-000 · Constitución del proyecto

Estado: Aprobada (2026-12-06)

Principios que cumple toda spec, todo módulo y toda persona o agente que toque el firmware de CCXBot. Metodología completa: `docs/metodologia-sdd.md`.

| ID | Principio |
|---|---|
| REQ-CON-01 | **Primero entender, después especificar, después implementar.** No se escribe código ni configuración de firmware sin una spec en estado «Aprobada». Lo único que se puede escribir sin spec es la documentación de `docs/` y los borradores de spec. |
| REQ-CON-02 | **Trazabilidad.** Cada módulo, función pública o bloque de configuración relevante cita el `REQ` que lo justifica (`// REQ-XXX-NN` o `# REQ-XXX-NN`). Cada spec mantiene su tabla REQ → código → AC → evidencia. |
| REQ-CON-03 | **Hardware solo a través de una capa.** El acceso a pines y periféricos se hace con el BSP oficial (`waveshare/esp32_s3_touch_amoled_1_75`) o con componentes propios en `components/`. El código de aplicación no contiene números de GPIO ni direcciones I2C: los toma del BSP o de `main/config.h`. |
| REQ-CON-04 | **Un único dueño por recurso compartido.** El bus I2C se inicializa una sola vez (handle del BSP). LVGL solo se llama desde su task o con el lock de pantalla tomado (`bsp_display_lock`). El audio (códecs y GPIO46) tiene un solo dueño. |
| REQ-CON-05 | **Secretos fuera de git.** Las credenciales Wi-Fi, claves API y certificados van en NVS (configuradas en el dispositivo) o en `.env` para las herramientas del host, que no se sube a git. En el código y la documentación solo aparecen nombres de clave. |
| REQ-CON-06 | **Configuración explicada.** Cada opción de `sdkconfig.defaults` y cada fila de `partitions.csv` lleva un comentario con su porqué y su `REQ`. No se confirma un `sdkconfig` completo: solo los defaults. |
| REQ-CON-07 | **Evidencia medida.** Un AC sobre memoria, rendimiento o consumo se da por cumplido solo con una medida en la placa (heap interno y PSRAM libres, fps, mA), anotada en `docs/diario.md`. No se dan por buenos los supuestos. |
| REQ-CON-08 | **Las referencias son de solo lectura.** `repos-referencias/` y `Recursos/` no se modifican ni se suben a git (ADR-002). El código copiado de ellas cita su origen y conserva su licencia; de los repos sin licencia no se copia código. |
| REQ-CON-09 | **Versiones fijadas.** La versión de ESP-IDF se fija en la spec de base. Las dependencias del Component Manager se fijan en `idf_component.yml` y en `dependencies.lock`, que sí se versiona. Cambiar una versión mayor requiere un ADR. |
| REQ-CON-10 | **Recuperable siempre.** Ningún cambio puede impedir flashear por USB (GPIO19/20, GPIO0 BOOT). En cuanto haya OTA, se exige rollback automático. |
| REQ-CON-11 | **Commits solo cuando el usuario lo pide.** Cada commit cita en el mensaje las specs y REQ que toca. |
| REQ-CON-12 | **Idioma.** Las specs, la documentación y los comentarios de alto nivel van en español. Los identificadores de código y los mensajes de log van en inglés. |

## Pendientes

- Ninguno: aprobada el 2026-12-06.
