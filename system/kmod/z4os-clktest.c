// SPDX-License-Identifier: GPL-2.0
/*
 * z4os-clktest —— 绕过 OPP/cpufreq，直接对 CPU 时钟调 clk_set_rate
 *
 * 目的（2026-12-07）：定位 2016MHz 失效发生在哪一层
 *   - 直接 set_rate(2016000000) 能到 ~2016MHz  → 问题在 OPP 层
 *   - 直接 set_rate 仍然 ~505MHz              → 问题在 clk/SCMI 层
 *
 * 用法：
 *   insmod z4os-clktest.ko rate=2016000000
 *   dmesg | tail
 *   cat /sys/kernel/debug/clk/clk_summary | grep scmi_clk_cpu
 */
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/clk.h>
#include <linux/of.h>
#include <linux/err.h>
#include <linux/delay.h>

static unsigned long rate = 2016000000UL;
module_param(rate, ulong, 0644);
MODULE_PARM_DESC(rate, "target rate in Hz (default 2016000000)");

static struct clk *cpu_clk;

static int __init clktest_init(void)
{
	struct device_node *np;
	unsigned long before, after, want;
	int ret;

	np = of_find_node_by_path("/cpus/cpu@0");
	if (!np) {
		pr_err("z4os-clktest: 找不到 /cpus/cpu@0\n");
		return -ENODEV;
	}

	cpu_clk = of_clk_get(np, 0);
	of_node_put(np);
	if (IS_ERR(cpu_clk)) {
		pr_err("z4os-clktest: of_clk_get 失败 %ld\n", PTR_ERR(cpu_clk));
		return PTR_ERR(cpu_clk);
	}



	ret = clk_prepare_enable(cpu_clk);
	if (ret) {
		pr_err("z4os-clktest: prepare_enable 失败 %d\n", ret);
		clk_put(cpu_clk);
		return ret;
	}

	before = clk_get_rate(cpu_clk);
	pr_info("z4os-clktest: 设置前 clk_get_rate = %lu Hz\n", before);

	want = rate;
	pr_info("z4os-clktest: clk_set_rate(%lu) 开始\n", want);
	ret = clk_set_rate(cpu_clk, want);
	if (ret)
		pr_err("z4os-clktest: clk_set_rate 返回 %d\n", ret);

	/* 给固件一点时间把频率切过去 */
	msleep(50);

	after = clk_get_rate(cpu_clk);
	pr_info("z4os-clktest: 设置后 clk_get_rate = %lu Hz（请求 %lu）\n",
		after, want);
	pr_info("z4os-clktest: 如果这个值是 %lu 但 PMU 实测偏低，说明 SCMI 回报与实际不符\n",
		want);

	return 0;
}

static void __exit clktest_exit(void)
{
	if (!IS_ERR_OR_NULL(cpu_clk)) {
		clk_disable_unprepare(cpu_clk);
		clk_put(cpu_clk);
	}
	pr_info("z4os-clktest: 卸载\n");
}

module_init(clktest_init);
module_exit(clktest_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Z4OS CPU clock set_rate probe (bypass OPP/cpufreq)");
MODULE_AUTHOR("Z4OS");
