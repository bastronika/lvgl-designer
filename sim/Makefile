# Bangun simulator SDL untuk satu versi LVGL dan satu mode proyek.
#   make V=9 MODE=contoh     (V = 8 | 9, MODE = contoh | semua)
# Biasanya cukup lewat ./uji.sh.

V    ?= 9
MODE ?= contoh

ARCH   := $(shell gcc -dumpmachine)
LVGL   := lib/lvgl$(V)
SDLINC := lib/sdl2/usr/include
LIBSDL := $(firstword $(wildcard /usr/lib/$(ARCH)/libSDL2-2.0.so.0 /usr/lib/libSDL2-2.0.so.0))
B      := build/v$(V)
APP    := $(B)/$(MODE)

CFLAGS := -O2 -g -DLV_CONF_INCLUDE_SIMPLE -D_REENTRANT -Iconf$(V) -I$(LVGL) -I$(SDLINC) -I$(SDLINC)/SDL2 -I$(SDLINC)/$(ARCH) -Wno-psabi

LVGL_SRC := $(shell find $(LVGL)/src -name '*.c')
LVGL_OBJ := $(patsubst $(LVGL)/%.c,$(B)/lvgl/%.o,$(LVGL_SRC))

ifeq ($(MODE),contoh)
UJI := -DUJI_CONTOH
endif

all: $(APP)/sim

$(B)/lvgl/%.o: $(LVGL)/%.c conf$(V)/lv_conf.h
	@mkdir -p $(dir $@)
	@$(CC) $(CFLAGS) -w -c $< -o $@

$(B)/liblvgl.a: $(LVGL_OBJ)
	@echo "  AR  $@ ($(words $(LVGL_OBJ)) berkas)"
	@ar rcs $@ $^

$(APP)/ui.c: ../index.html gen.js
	@node gen.js $(MODE) $(V) $(APP)

$(APP)/ui.h: $(APP)/ui.c

# ui.c keluaran designer dikompilasi seketat mungkin: peringatan = galat.
$(APP)/ui.o: $(APP)/ui.c $(APP)/ui.h conf$(V)/lv_conf.h
	$(CC) $(CFLAGS) -Wall -Wextra -Werror -c $< -o $@

$(APP)/sim: $(APP)/ui.o main.c port_sdl_v8.c port_sdl_v9.c img_logo.c port_sdl.h $(B)/liblvgl.a
	$(CC) $(CFLAGS) -Wall $(UJI) -I$(APP) main.c port_sdl_v8.c port_sdl_v9.c img_logo.c $(APP)/ui.o \
		$(B)/liblvgl.a $(LIBSDL) -lm -o $@

clean:
	rm -rf build

.PHONY: all clean
