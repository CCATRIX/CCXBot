# CCXBot · tests en host de la lógica pura (AC-SIS-13, AC-SIS-19). Uso: make -C tests/host
ROOT := ../..
IDF_PATH ?= $(HOME)/esp/esp-idf
CFLAGS := -std=c11 -D_DEFAULT_SOURCE -Wall -Wextra -Werror -g -fsanitize=address,undefined \
          -I$(ROOT)/components/settings/include -I$(ROOT)/components/net/include \
          -I$(ROOT)/components/notify/include -I$(ROOT)/components/face/include -I$(ROOT)/components/motion/include -I$(ROOT)/main \
          -I$(ROOT)/components/weather/include -I$(ROOT)/components/presence/include -I$(ROOT)/components/pomodoro/include -I$(IDF_PATH)/components/json/cJSON
SRCS := test_main.c test_settings.c test_net.c test_notify.c test_power.c test_face.c test_face_brain.c test_shake.c test_face_anim.c test_weather.c test_presence.c test_face_tilt.c test_pomodoro.c \
        $(ROOT)/components/settings/settings_logic.c $(ROOT)/components/net/net_logic.c \
        $(ROOT)/components/notify/notify_core.c $(ROOT)/main/power_logic.c $(ROOT)/components/face/face_geom.c $(ROOT)/components/face/face_brain.c $(ROOT)/components/face/face_anim.c $(ROOT)/components/face/face_tilt.c $(ROOT)/components/motion/shake.c \
        $(ROOT)/components/weather/weather_logic.c $(ROOT)/components/weather/alerts_logic.c $(ROOT)/components/presence/presence_logic.c $(ROOT)/components/pomodoro/pomodoro_logic.c \
        $(IDF_PATH)/components/json/cJSON/cJSON.c

run: build/tests
	./build/tests

build/tests: $(SRCS) *.h
	mkdir -p build
	$(CC) $(CFLAGS) -o $@ $(SRCS) -lm

clean:
	rm -rf build
.PHONY: run clean
