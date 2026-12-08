# CCXBot · hora (REQ-SIS-21..25)
idf_component_register(
    SRCS "clock.c" "tz_db.c" "tz_lookup.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_driver_i2c
    PRIV_REQUIRES esp_netif lwip rtc settings
)
# REQ-SIS-23: una hora anterior a la compilación no es válida.
string(TIMESTAMP CCX_BUILD_EPOCH "%s" UTC)
target_compile_definitions(${COMPONENT_LIB} PRIVATE CCX_BUILD_EPOCH=${CCX_BUILD_EPOCH})
