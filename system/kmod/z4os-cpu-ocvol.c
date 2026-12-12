// SPDX-License-Identifier: GPL-2.0
/*
 * z4os-cpu-ocvol v2 —— 通过调整 OPP 表电压实现超频（更正规的方式）
 *
 * 背景（2026-12-08）：
 *   RK3562 的 ATF 频率表最大只到 2016000063Hz，无法请求更高频率；
 *   但同一频率下实测频率随电压上升（固件 AVS 行为）：
 *     1.20V -> ~2086MHz
 *     1.30V -> ~2232MHz
 *     1.35V -> ~2290MHz
 *   所以超频 = 把 2016 档（OPP rate = 2016000063）的电压抬高。
 *
 * v1 直接用 regulator_set_voltage 会返回 -EINVAL（与 OPP 的电压约束冲突），
 * 改为 dev_pm_opp_adjust_voltage()，让 OPP 框架自己记录新电压并应用。
 *
 * 用法：
 *   insmod z4os-cpu-ocvol.ko uv=1300000
 *   rmmod z4os-cpu-ocvol
 */
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/cpu.h>
#include <linux/pm_opp.h>
#include <linux/err.h>

#define OPP_RATE 2016000063UL	/* ATF 表里的 2016MHz 精确值 */

static unsigned int uv = 1300000;
module_param(uv, uint, 0444);
MODULE_PARM_DESC(uv, "target OPP voltage for 2016MHz (uV), default 1300000");

static unsigned int restore_uv = 1200000;
module_param(restore_uv, uint, 0444);
MODULE_PARM_DESC(restore_uv, "voltage to restore on unload (uV), default 1200000");

static struct device *cpu_dev;

static int apply_uv(unsigned int u_volt)
{
	int ret;

	ret = dev_pm_opp_adjust_voltage(cpu_dev, OPP_RATE,
					u_volt, u_volt, u_volt);
	if (ret) {
		pr_err("z4os-ocvol: adjust_voltage(%u) failed: %d\n", u_volt, ret);
		return ret;
	}

	/* 让 OPP 框架把新电压写进 regulator */
	ret = dev_pm_opp_set_rate(cpu_dev, OPP_RATE);
	if (ret)
		pr_err("z4os-ocvol: set_rate failed: %d\n", ret);

	return ret;
}

static int __init ocvol_init(void)
{
	int ret;

	cpu_dev = get_cpu_device(0);
	if (!cpu_dev) {
		pr_err("z4os-ocvol: no cpu0 device\n");
		return -ENODEV;
	}

	pr_info("z4os-ocvol: 调整 OPP %lu Hz 的电压 -> %u uV\n",
		(unsigned long)OPP_RATE, uv);

	ret = apply_uv(uv);
	if (ret)
		return ret;

	pr_info("z4os-ocvol: done\n");
	return 0;
}

static void __exit ocvol_exit(void)
{
	if (cpu_dev) {
		pr_info("z4os-ocvol: 恢复 OPP 电压 -> %u uV\n", restore_uv);
		if (apply_uv(restore_uv))
			pr_err("z4os-ocvol: restore failed\n");
	}
	pr_info("z4os-ocvol: unloaded\n");
}

module_init(ocvol_init);
module_exit(ocvol_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Z4OS CPU overclock via OPP voltage adjust");
MODULE_AUTHOR("Z4OS");
