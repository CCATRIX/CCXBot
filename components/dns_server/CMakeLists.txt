# CCXBot · copia sin cambios del ejemplo de ESP-IDF v5.5.5 examples/protocols/http_server/captive_portal
# (licencia Unlicense OR CC0-1.0). Portal cautivo: responde a todos los nombres con la IP del AP (REQ-SIS-16).
idf_component_register(SRCS dns_server.c
                       INCLUDE_DIRS include
                       PRIV_REQUIRES esp_netif)
