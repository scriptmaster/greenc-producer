GREENC_ROOT ?= C:/Projects/greenc
GREENC ?= $(GREENC_ROOT)/greenc.exe
BINARY ?= greenc_producer.exe
SHELL := cmd.exe
.SHELLFLAGS := /D /C
CC = gcc
WINDRES = windres
LIB = $(GREENC_ROOT)/compiler/libs
JSON = vendor/data-json
CFLAGS = -O2 -std=c17 -Wall -Wextra -Werror -D_WIN32_WINNT=0x0A00
CPPFLAGS = -Isrc/app -I$(LIB) -I$(JSON)
LDLIBS = -lgdi32 -luser32 -lcomdlg32 -lcomctl32 -lshell32 -lole32 -lmfreadwrite -lmfplat -lmfuuid -ld2d1 -ldwrite -ldwmapi -lwinmm -luuid -lwindowscodecs -lwinhttp -lws2_32 -lcrypt32 -lbcrypt
APP = $(wildcard src/app/*.c)
GENERATED = $(patsubst src/app/%.c,build/%.c,$(APP))
UI_SOURCES = $(LIB)/ui/ui_window_win32.c $(LIB)/ui/ui_dialog_win32.c $(LIB)/sys/fs/write_atomic_win32.c
JSON_SOURCES = $(JSON)/data_json_parse.c $(JSON)/data_json_fields.c $(JSON)/data_json_scan.c $(JSON)/data_json_string.c

.PHONY: all check-binary capture-binary
all: $(BINARY)
check-binary: bin/producer_checks.exe
capture-binary: bin/producer_capture.exe

build bin:
	if not exist "$@" mkdir "$@"

build/main.c: src/app/main.gc | build
	"$(GREENC)" "$<" --hosted-module -o "$@"

build/%.c: src/app/%.c | build
	"$(GREENC)" "$<" --hosted-module -o "$@"

build/producer-icon.o: assets/producer.rc assets/producer.ico assets/live-platter.png | build
	$(WINDRES) -I assets -i "$<" -o "$@"

$(BINARY): build/main.c $(GENERATED) $(wildcard src/app/*.h) $(UI_SOURCES) $(JSON_SOURCES) build/producer-icon.o | bin
	$(CC) $(CPPFLAGS) $(CFLAGS) $(filter %.c %.o,$^) -mwindows -o "$@" $(LDLIBS)

bin/producer_checks.exe: test/producer_checks.c test/audio_editor_checks.c test/transport_checks.c test/review_checks.c test/audio_cancellation_checks.c $(GENERATED) $(wildcard src/app/*.h) $(UI_SOURCES) $(JSON_SOURCES) | bin
	$(CC) $(CPPFLAGS) $(CFLAGS) $(filter %.c,$^) -o "$@" $(LDLIBS)

bin/producer_capture.exe: test/producer_capture.c test/live_checks.c $(GENERATED) $(wildcard src/app/*.h) $(UI_SOURCES) $(JSON_SOURCES) build/producer-icon.o | bin
	$(CC) $(CPPFLAGS) $(CFLAGS) $(filter %.c %.o,$^) -o "$@" $(LDLIBS)
