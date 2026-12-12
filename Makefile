# Z4OS 顶层构建
#   make frontend  前端 z4os-ui（交叉）
#   make z4run     libretro 宿主
#   make system    系统镜像（调用 system/build.sh，主线提供）
Z4OS_BUILDROOT ?= /path/to/buildroot/output

.PHONY: all frontend z4run system image clean
all: frontend

frontend:
	$(MAKE) -C frontend dev Z4OS_BUILDROOT="$(Z4OS_BUILDROOT)"

z4run:
	$(MAKE) -C frontend dev-z4run Z4OS_BUILDROOT="$(Z4OS_BUILDROOT)"

system image:
	@if [ -x system/build.sh ]; then ./system/build.sh; else echo "system/build.sh 尚未提供（主线待补）"; exit 1; fi

clean:
	$(MAKE) -C frontend clean
	rm -rf frontend/build-dev frontend/build
