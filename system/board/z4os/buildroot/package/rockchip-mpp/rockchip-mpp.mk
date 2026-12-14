################################################################################
#
# rockchip-mpp — Rockchip Media Process Platform (VPU 硬解/硬编库)
#
################################################################################

ROCKCHIP_MPP_VERSION = 9b56348cc61393c84662e6d6dd78feae67773a36
ROCKCHIP_MPP_SITE = $(call github,rockchip-linux,mpp,$(ROCKCHIP_MPP_VERSION))
ROCKCHIP_MPP_LICENSE = Apache-2.0, MIT
ROCKCHIP_MPP_LICENSE_FILES = LICENSES/Apache-2.0 LICENSES/MIT
ROCKCHIP_MPP_INSTALL_STAGING = YES

# 不编 test/demo 程序
ROCKCHIP_MPP_CONF_OPTS = -DBUILD_TEST=ON

$(eval $(cmake-package))
