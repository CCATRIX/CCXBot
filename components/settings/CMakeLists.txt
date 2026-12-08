# CCXBot · ajustes persistentes (REQ-SIS-04..07)
idf_component_register(
    SRCS "settings.c" "settings_logic.c"
    INCLUDE_DIRS "include"
    REQUIRES nvs_flash
)
