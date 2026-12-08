# CCXBot · aplicación (SPEC-003)
file(GLOB FONT_SRCS "fonts/*.c")
idf_component_register(
    SRCS "main.c" "board_check.c" "power.c" "power_logic.c" "sound.c" "console.c" "lvgl_mem.c" "display_bus.c" "mic.c"
         "ui/ui.c" "ui/ui_home.c" "ui/ui_status.c" "ui/ui_settings.c" "ui/ui_setup.c" "ui/ui_notify.c" "ui/ui_face.c" "ui/ui_weather.c" "ui/ui_presence.c" "ui/ui_pomodoro.c"
         ${FONT_SRCS}
    INCLUDE_DIRS "." "ui"
    REQUIRES pmu face motion settings weather presence pomodoro esp_timer mbedtls net clock notify esp_driver_gpio esp_app_format esp_psram spi_flash nvs_flash fatfs
             console esp_event esp_driver_spi lvgl
)
# REQ-SIS-38: envío a la pantalla en trozos pequeños (display_bus.c, ADR-006)
target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=spi_bus_initialize" "-u __wrap_spi_bus_initialize"
                       "-Wl,--wrap=esp_lcd_panel_draw_bitmap" "-u __wrap_esp_lcd_panel_draw_bitmap"
                       "-Wl,--wrap=esp_lcd_touch_new_i2c_cst9217" "-u __wrap_esp_lcd_touch_new_i2c_cst9217" "-u lv_malloc_core")
