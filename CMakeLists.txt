# CCXBot · proyecto ESP-IDF (REQ-BAS-02, REQ-SIS-01)
cmake_minimum_required(VERSION 3.16)

# Versión del firmware, la que muestran el log y la pantalla de Estado (REQ-BAS-06, REQ-SIS-10)
set(PROJECT_VER "0.2.0")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
# REQ-SIS-01 (ADR-004)
project(ccxbot)
