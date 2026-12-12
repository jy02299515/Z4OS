################################################################################
#
# z4os-libmali
#
# Rockchip Mali 用户态驱动（闭源 blob），支持**多版本共存 + 按进程切换**。
#   内核侧：drivers/gpu/arm/bifrost，DDK g29p1-12eac0（固定，不随用户态变）
#   用户态：可装多套 DDK，运行时用 LD_LIBRARY_PATH 选（z4os-gpu run）
#
# 为什么多版本：下游项目（ROCKNIX/dArkOS）把 g29p1 当"按需启用"的性能/兼容增强包；
# 应用多的系统若全局只用一个版本，会遇到某些应用的兼容问题。
#   g29p1 —— **默认**：RK 回移版（GLES 3.2 + Vulkan 1.3 API；缺 push_descriptor 等可选能力）
#   （g24p0 已移除：上游资料确认其实质上不优于 g29p1，且不含 Vulkan）
#
# 目录布局：
#   /usr/lib/mali/<ver>/libmali.so.1  + libEGL/libGLESv2/... 软链
#   /usr/lib/mali/current -> <ver>            （全局默认）
#   /usr/lib/libmali.so.1 -> mali/current/libmali.so.1
#   /usr/lib/libEGL.so.1  -> libmali.so.1     （原有软链不变，跟着 current 走）
# Vulkan 的 ICD 壳（libMaliVulkan.so.1 + libmali-hook）保持全局，
# 它按名字 dlopen("libmali.so.1")，所以 LD_LIBRARY_PATH 同样能选到对应 blob。
#
################################################################################

Z4OS_LIBMALI_VERSION = 1.0
Z4OS_LIBMALI_SITE = $(Z4OS_LIBMALI_PKGDIR)/files
Z4OS_LIBMALI_SITE_METHOD = local
Z4OS_LIBMALI_LICENSE = Proprietary (ARM Mali End User Licence Agreement)
Z4OS_LIBMALI_INSTALL_STAGING = YES
Z4OS_LIBMALI_DEPENDENCIES = host-patchelf libdrm
Z4OS_LIBMALI_PROVIDES = libegl libgles libgbm

# 装哪些 DDK 版本（每个都要有对应的 blob 文件）
Z4OS_LIBMALI_BLOBS = g29p1
Z4OS_LIBMALI_DEFAULT_BLOB = g29p1

Z4OS_LIBMALI_BLOB_g29p1 = libmali-bifrost-g52-g29p1-wayland-gbm.so

Z4OS_LIBMALI_PKGCONFIG_FILES = egl gbm glesv2 mali wayland-egl
Z4OS_LIBMALI_HEADERS = EGL GLES2 GLES3 KHR gbm.h

# libmali 依赖 libstdc++.so.6，而我们的工具链没开 C++。
# 直接带一份 ABI 兼容的 libstdc++（取自 ROCKNIX/AURKNIX）。
define Z4OS_LIBMALI_INSTALL_CMDS
	$(INSTALL) -D -m 0755 $(@D)/lib/libstdc++.so.6.0.33 $(1)/usr/lib/libstdc++.so.6.0.33
	ln -sf libstdc++.so.6.0.33 $(1)/usr/lib/libstdc++.so.6
	ln -sf libstdc++.so.6.0.33 $(1)/usr/lib/libstdc++.so

	# ── 各 DDK 版本目录 ──────────────────────────────────────
	$(foreach ver,$(Z4OS_LIBMALI_BLOBS), \
		$(INSTALL) -D -m 0755 $(@D)/$(Z4OS_LIBMALI_BLOB_$(ver)) \
			$(1)/usr/lib/mali/$(ver)/libmali.so.1 ; \
		$(HOST_DIR)/bin/patchelf --set-soname libmali.so.1 \
			$(1)/usr/lib/mali/$(ver)/libmali.so.1 ; \
		for s in libMali.so libEGL.so libGLESv1_CM.so libGLESv2.so libgbm.so \
		         libEGL.so.1 libGLESv1_CM.so.1 libGLESv2.so.2 libgbm.so.1 \
		         libMaliVulkan.so.1 ; do \
			ln -sf libmali.so.1 $(1)/usr/lib/mali/$(ver)/$$s ; \
		done ; \
	)

	# ── 全局默认 + current ───────────────────────────────────
	ln -sfn $(Z4OS_LIBMALI_DEFAULT_BLOB) $(1)/usr/lib/mali/current
	ln -sfn mali/current/libmali.so.1 $(1)/usr/lib/libmali.so.1
	for s in libMali.so libEGL.so libGLESv1_CM.so libGLESv2.so libgbm.so \
	         libEGL.so.1 libGLESv1_CM.so.1 libGLESv2.so.2 libgbm.so.1; do \
		ln -sf libmali.so.1 $(1)/usr/lib/$$s; \
	done

	# ── 头文件 / pkgconfig（链接期）─────────────────────────
	mkdir -p $(1)/usr/lib/pkgconfig
	$(foreach pkgconfig,$(Z4OS_LIBMALI_PKGCONFIG_FILES), \
		sed -e 's%@CMAKE_INSTALL_LIBDIR@%lib%;s%@CMAKE_INSTALL_INCLUDEDIR@%include%' \
			$(@D)/pkgconfig/$(pkgconfig).pc.cmake > \
			$(1)/usr/lib/pkgconfig/$(pkgconfig).pc; \
		sed -i -e 's%^Libs: \(.*\)$$%Libs: \1 -lstdc++%' \
			$(1)/usr/lib/pkgconfig/$(pkgconfig).pc; \
	)
	$(foreach d,$(Z4OS_LIBMALI_HEADERS), \
		cp -dpfr $(@D)/include/$(d) $(1)/usr/include/; \
	)
endef

define Z4OS_LIBMALI_INSTALL_TARGET_CMDS
	$(call Z4OS_LIBMALI_INSTALL_CMDS,$(TARGET_DIR))
endef

define Z4OS_LIBMALI_INSTALL_STAGING_CMDS
	$(call Z4OS_LIBMALI_INSTALL_CMDS,$(STAGING_DIR))
endef

$(eval $(generic-package))
