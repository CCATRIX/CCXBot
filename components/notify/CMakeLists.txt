# CCXBot · centro de notificaciones (REQ-SIS-28..37)
idf_component_register(
    SRCS "notify.c" "notify_core.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_timer
)
