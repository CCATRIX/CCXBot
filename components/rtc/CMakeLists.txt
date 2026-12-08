# CCXBot · RTC PCF85063 (REQ-SIS-22, REQ-SIS-23, ADR-005)
idf_component_register(
    SRCS "rtc_pcf85063.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_driver_i2c
)
