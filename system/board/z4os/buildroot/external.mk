# Z4OS 外部树
# 目前只放板级配置；后续自定义包（libmali、retroarch 等）再往 package/ 下加。
include $(sort $(wildcard $(BR2_EXTERNAL_Z4OS_PATH)/package/*/*.mk))
