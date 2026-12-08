# CCXBot · clima: pronóstico de MET Norway y avisos de Meteoalarm (SPEC-006)
idf_component_register(
    SRCS "weather.c" "weather_logic.c" "alerts_logic.c"
    INCLUDE_DIRS "include"
    REQUIRES json esp_http_client mbedtls esp_timer nvs_flash esp_app_format
    PRIV_REQUIRES clock net notify settings
)
