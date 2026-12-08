# CCXBot · WiFi y portal de configuración (REQ-SIS-16..20)
idf_component_register(
    SRCS "net.c" "net_logic.c" "portal.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_wifi esp_netif esp_event
    PRIV_REQUIRES nvs_flash esp_http_server esp_timer json dns_server settings clock
)
