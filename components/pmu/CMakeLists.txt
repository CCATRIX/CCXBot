# CCXBot · componente PMU AXP2101 (REQ-BAS-10, ADR-003)
idf_component_register(
    SRCS "pmu_axp2101.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_driver_i2c
)
