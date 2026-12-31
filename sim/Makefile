# Bangun simulator SDL untuk satu versi LVGL dan satu mode proyek.
#   make V=9 MODE=contoh     (V = 8 | 9, MODE = contoh | semua)
#   make V=9 wasm            pustaka LVGL WebAssembly untuk simulator web
# Biasanya cukup lewat ./uji.sh (native) atau ../web/siapkan.sh (web).

V    ?= 9
MODE ?= contoh

ARCH   := $(shell gcc -dumpmachine)
LVGL   := lib/lvgl$(V)
SDLINC := lib/sdl2/usr/include
LIBSDL := $(firstword $(wildcard /usr/lib/$(ARCH)/libSDL2-2.0.so.0 /usr/lib/libSDL2-2.0.so.0))
B      := build/v$(V)
APP    := $(B)/$(MODE)

CFLAGS := -O2 -g -DLV_CONF_INCLUDE_SIMPLE -D_REENTRANT -Iconf$(V) -I../aset -I$(LVGL) -I$(SDLINC) -I$(SDLINC)/SDL2 -I$(SDLINC)/$(ARCH) -Wno-psabi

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
	$(CC) $(CFLAGS) -Wall -Wextra -Werror -c $(APP)/ui_semua.c -o $@

$(APP)/sim: $(APP)/ui.o main.c port_sdl_v8.c port_sdl_v9.c gambar.c ../aset/ui_hubungan.c ../aset/ui_efek.c ../aset/ui_widget.c gambar_pengganti.h port_sdl.h $(B)/liblvgl.a
	$(CC) $(CFLAGS) -Wall $(UJI) -I$(APP) main.c port_sdl_v8.c port_sdl_v9.c gambar.c ../aset/ui_hubungan.c ../aset/ui_efek.c ../aset/ui_widget.c $(APP)/ui.o \
		$(B)/liblvgl.a $(LIBSDL) -lm -o $@

# ---------- WebAssembly (Emscripten) ----------
# LVGL + driver SDL dikompilasi sekali per versi; server web hanya
# mengompilasi ui.c tiap desain lalu me-link-nya ke pustaka ini.
EMSDK ?= $(HOME)/emsdk
EMCC  := $(EMSDK)/upstream/emscripten/emcc
EMAR  := $(EMSDK)/upstream/emscripten/emar
WB    := build/wasm-v$(V)
WFLAGS := -O2 -DLV_CONF_INCLUDE_SIMPLE -Iconf$(V) -I$(LVGL) -sUSE_SDL=2
WASM_OBJ := $(patsubst $(LVGL)/%.c,$(WB)/lvgl/%.o,$(LVGL_SRC)) $(WB)/port_sdl_v8.o $(WB)/port_sdl_v9.o

wasm: $(WB)/liblvgl.a

$(WB)/lvgl/%.o: $(LVGL)/%.c conf$(V)/lv_conf.h
	@mkdir -p $(dir $@)
	@$(EMCC) $(WFLAGS) -w -c $< -o $@

$(WB)/port_%.o: port_%.c port_sdl.h conf$(V)/lv_conf.h
	@mkdir -p $(dir $@)
	$(EMCC) $(WFLAGS) -Wall -c $< -o $@

$(WB)/liblvgl.a: $(WASM_OBJ)
	@echo "  AR  $@ ($(words $(WASM_OBJ)) berkas)"
	@$(EMAR) rcs $@ $^

clean:
	rm -rf build

.PHONY: all clean wasm
