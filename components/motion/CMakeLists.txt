# CCXBot · movimiento: IMU QMI8658 (driver propio, ADR-007) y detector de agitado (SPEC-004)
idf_component_register(SRCS "motion.c" "shake.c" INCLUDE_DIRS "include"
                       REQUIRES esp_driver_i2c PRIV_REQUIRES esp_timer)
