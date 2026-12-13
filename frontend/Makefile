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

all: app
app: $(OBJ)
	$(CC) $(OBJ) -o $@ $(LDLIBS)
build/%.o: src/%.c | build
	$(CC) $(CFLAGS) -c $< -o $@
build:
	mkdir -p build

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

Z4RUN_SRC := $(wildcard z4run*.c)

dev-z4run:
	mkdir -p build-dev
	$(DEV_CC) -O2 -Wall -Wextra -Wno-unused-parameter -Wno-sign-compare \
	  -Iinclude -I"$(CURDIR)/vendor" -I$(DEV_SYSROOT)/usr/include -I$(DEV_SYSROOT)/usr/include/SDL2 -I$(DEV_SYSROOT)/usr/include/libdrm \
	  $(Z4RUN_SRC) -o build-dev/z4run $(DEV_LIBS) -ldl -rdynamic
	@wc -c < build-dev/z4run | awk '{print "  build-dev/z4run", $$1, "字节"}'

clean:
	rm -rf build build-dev app
.PHONY: all app dev clean
