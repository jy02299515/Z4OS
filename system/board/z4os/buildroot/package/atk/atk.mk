################################################################################
#
# atk — Accessibility Toolkit
#
# 为什么在外部树里：NW.js(v0.120)/Chromium 的 libnw.so 的 DT_NEEDED 里有
# libatk-1.0.so.0，而 Buildroot 2025.02 主树的 at-spi2-core(2.50) 已不再提供
# atk（ATK 被并入 at-spi2-core 更晚的版本），也没有独立的 atk 包。
#
# 只提供运行库，不需要 introspection/docs。
#
################################################################################

ATK_VERSION = 2.38.0
ATK_SITE = https://download.gnome.org/sources/atk/2.38
ATK_SOURCE = atk-$(ATK_VERSION).tar.xz
ATK_LICENSE = LGPL-2.1+
ATK_LICENSE_FILES = COPYING
ATK_INSTALL_STAGING = YES
ATK_DEPENDENCIES = libglib2
ATK_CONF_OPTS = -Dintrospection=false -Ddocs=false

$(eval $(meson-package))
