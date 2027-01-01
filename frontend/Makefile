# z4os-shell 构建
# - make         → host 构建（需 pkg-config sdl2 SDL2_ttf；本机 SDL2_ttf 未装）
# - make dev     → 设备交叉编译（buildroot aarch64）
# - make clean

CC      ?= gcc
PKG     ?= sdl2 SDL2_ttf
CFLAGS  ?= -O2 -g -Wall -Wextra -Wmissing-prototypes -Wstrict-prototypes \
           -Wno-unused-parameter -Wno-sign-compare
CFLAGS  += -Iinclude -Ivendor $(shell pkg-config --cflags $(PKG) libdrm 2>/dev/null)
LDLIBS  ?= $(shell pkg-config --libs $(PKG) 2>/dev/null) -ldrm -lm -lpthread

SRC := $(wildcard src/*.c)
OBJ := $(SRC:src/%.c=build/%.o)
# 头文件依赖跟踪（-MMD -MP）：改 z4os.h/结构体后 make 会自动重编受影响的 .o
CFLAGS += -MMD -MP
DEPS   := $(OBJ:.o=.d)

all: app volkeyd z4watch
app: $(OBJ)
	$(CC) $(OBJ) -o $@ $(LDLIBS)
build/%.o: src/%.c | build
	$(CC) $(CFLAGS) -c $< -o $@
build:
	mkdir -p build
volkeyd: build/z4os-volkeyd
build/z4os-volkeyd: z4os-volkeyd.c | build
	$(CC) $(CFLAGS) -o $@ z4os-volkeyd.c
z4watch: build/z4watch
build/z4watch: z4watch.c | build
	$(CC) $(CFLAGS) -o $@ z4watch.c

# ---- 设备交叉编译 ----
Z4OS_BUILDROOT ?= $(HOME)/z4os/src/buildroot/output
BR_HOST     ?= $(Z4OS_BUILDROOT)/host
DEV_CC      ?= $(BR_HOST)/bin/aarch64-buildroot-linux-gnu-gcc
DEV_SYSROOT ?= $(BR_HOST)/aarch64-buildroot-linux-gnu/sysroot
DEV_CFLAGS  := -O2 -Wall -Wextra -Wno-unused-parameter -Wno-sign-compare \
               -Iinclude -I"$(CURDIR)/vendor" -ffile-prefix-map=src/app.c=z4os-shell.c -ffile-prefix-map=$(CURDIR)/src/app.c=z4os-shell.c -I$(DEV_SYSROOT)/usr/include -I$(DEV_SYSROOT)/usr/include/SDL2 -I$(DEV_SYSROOT)/usr/include/libdrm
DEV_LIBS    := -L$(DEV_SYSROOT)/usr/lib -lSDL2 -lSDL2_ttf -lGLESv2 -ldrm -lm -lpthread
dev:
	mkdir -p build-dev
	$(DEV_CC) $(DEV_CFLAGS) $(SRC) -o build-dev/z4os-ui $(DEV_LIBS)
	@wc -c < build-dev/z4os-ui | awk '{print "  build-dev/z4os-ui", $$1, "字节"}'
	$(DEV_CC) -O2 -Wall -Wextra -Werror -Iinclude z4os-volkeyd.c -o build-dev/z4os-volkeyd
	@wc -c < build-dev/z4os-volkeyd | awk '{print "  build-dev/z4os-volkeyd", $$1, "字节"}'

Z4RUN_SRC := $(wildcard z4run*.c)

# ---- z4os-osd：sway layer-shell 全局音量/亮度 OSD（独立 target，不进 all）----
# 依赖：wayland-client + pangocairo（host: libwayland-dev libcairo2-dev libpango1.0-dev；
#       设备 rootfs 已有 libwayland-client + cairo/pango/gdk-pixbuf，sysroot 有 dev 头/库）。
# 协议代码在 frontend/osd/（wlr-layer-shell v1 + xdg-shell，已生成，无需构建时 scanner）。
OSD_PROTO := osd/wlr-layer-shell-unstable-v1-protocol.c osd/xdg-shell-protocol.c
OSD_SRC   := z4os-osd.c $(OSD_PROTO)
OSD_PKG   := $(shell pkg-config --exists wayland-client pangocairo 2>/dev/null && echo 1)
OSD_CFLAGS := $(shell pkg-config --cflags wayland-client pangocairo 2>/dev/null)
OSD_LIBS  := $(shell pkg-config --libs wayland-client pangocairo 2>/dev/null) -lm -lfontconfig
osd: build $(OSD_SRC)
	$(CC) -O2 -g -Wall -Wextra -Wmissing-prototypes -Wstrict-prototypes -Wno-unused-parameter -Wno-sign-compare -Iinclude -Iosd $(OSD_CFLAGS) $(OSD_SRC) -o build/z4os-osd $(OSD_LIBS)

# 交叉编译 OSD（aarch64；DEV_SYSROOT 的 wayland-client/pangocairo .pc）
DEV_PKG_ENV = PKG_CONFIG_SYSROOT_DIR="$(DEV_SYSROOT)" PKG_CONFIG_LIBDIR="$(DEV_SYSROOT)/usr/lib/pkgconfig:$(DEV_SYSROOT)/usr/share/pkgconfig" pkg-config
build-dev:
	mkdir -p build-dev
dev-osd: build-dev $(OSD_SRC)
	$(DEV_CC) $(DEV_CFLAGS) -Iinclude -Iosd $$($(DEV_PKG_ENV) --cflags wayland-client pangocairo fontconfig) $(OSD_SRC) -o build-dev/z4os-osd $$($(DEV_PKG_ENV) --libs wayland-client pangocairo fontconfig) -lm

dev-z4watch:
	mkdir -p build-dev
	$(DEV_CC) -O2 -Wall -Wextra -Werror -Iinclude z4watch.c -o build-dev/z4watch
	@wc -c < build-dev/z4watch | awk '{print "  build-dev/z4watch", $$1, "字节"}'

dev-z4run:
	mkdir -p build-dev
	$(DEV_CC) -O2 -Wall -Wextra -Wno-unused-parameter -Wno-sign-compare \
	  -Iinclude -I"$(CURDIR)/vendor" -I$(DEV_SYSROOT)/usr/include -I$(DEV_SYSROOT)/usr/include/SDL2 -I$(DEV_SYSROOT)/usr/include/libdrm \
	  $(Z4RUN_SRC) -o build-dev/z4run $(DEV_LIBS) -ldl -rdynamic
	@wc -c < build-dev/z4run | awk '{print "  build-dev/z4run", $$1, "字节"}'

# ---- 主机单元测试（纯逻辑；make test / make test SAN=1）----
SAN ?= 0
ifeq ($(SAN),1)
TEST_SAN := -fsanitize=address,undefined -fno-omit-frame-pointer -g -O1
else
TEST_SAN := -O2 -g
endif
TEST_FLAGS := -Wall -Wextra -Werror -Iinclude -Ivendor $(TEST_SAN)
SDL_CFLAGS := $(shell pkg-config --cflags $(PKG) libdrm 2>/dev/null)
TEST_BINS := build/tests/test_util build/tests/test_nav build/tests/test_ring build/tests/test_json build/tests/test_nav_handoff build/tests/test_nav_state build/tests/test_osk_state build/tests/test_state_defaults build/tests/test_wifi_state build/tests/test_cover_index build/tests/test_ui_lang build/tests/test_game_sort
build/tests:
	mkdir -p build/tests
build/tests/test_util: tests/unit/test_util.c src/z4util.c | build/tests
	$(CC) $(TEST_FLAGS) $^ -o $@
build/tests/test_nav: tests/unit/test_nav.c src/nav_logic.c | build/tests
	$(CC) $(TEST_FLAGS) $^ -o $@
build/tests/test_ring: tests/unit/test_ring.c z4run_ring.c | build/tests
	$(CC) $(TEST_FLAGS) $^ -o $@
build/tests/test_nav_handoff: tests/unit/test_nav_handoff.c src/nav_handoff.c | build/tests
	$(CC) $(TEST_FLAGS) $^ -o $@
build/tests/test_nav_state: tests/unit/test_nav_state.c src/nav_state.c | build/tests
	$(CC) $(TEST_FLAGS) $^ -o $@
build/tests/test_osk_state: tests/unit/test_osk_state.c src/osk_state.c | build/tests
	$(CC) $(TEST_FLAGS) $^ -o $@
build/tests/test_state_defaults: tests/unit/test_state_defaults.c src/settings_state.c src/ui_pages_state.c src/core_state.c src/library_state.c | build/tests
	$(CC) $(TEST_FLAGS) $(SDL_CFLAGS) $^ -o $@
build/tests/test_wifi_state: tests/unit/test_wifi_state.c src/wifi_state.c | build/tests
	$(CC) $(TEST_FLAGS) $(SDL_CFLAGS) $^ -o $@
build/tests/test_cover_index: tests/unit/test_cover_index.c src/cover_index.c | build/tests
	$(CC) $(TEST_FLAGS) $^ -o $@
build/tests/test_ui_lang: tests/unit/test_ui_lang.c src/ui_lang.c | build/tests
	$(CC) $(TEST_FLAGS) $^ -o $@
build/tests/test_json: tests/unit/test_json.c src/json.c | build/tests
	$(CC) $(TEST_FLAGS) $(SDL_CFLAGS) $^ -o $@
build/tests/test_game_sort: tests/unit/test_game_sort.c src/game_sort.c src/pinyin_table.c | build/tests
	$(CC) $(TEST_FLAGS) $(SDL_CFLAGS) $^ -o $@
test: $(TEST_BINS)
	@for t in $(TEST_BINS); do echo "== $$t"; ./$$t || exit 1; done
	@echo "ALL UNIT TESTS PASSED"

-include $(DEPS)

clean:
	rm -rf build build-dev app
.PHONY: all app volkeyd z4watch dev dev-z4watch dev-z4run osd dev-osd test clean
