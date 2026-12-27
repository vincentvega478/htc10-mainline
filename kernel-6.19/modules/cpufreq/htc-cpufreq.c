// SPDX-License-Identifier: GPL-2.0
/* HTC 10: switch on processor speed control by hand (the speeds and voltages are in the hardware description). */
#include <linux/err.h>
#include <linux/module.h>
#include <linux/platform_device.h>
static struct platform_device *pd;
static int __init hc_init(void)
{
	pd = platform_device_register_simple("cpufreq-dt", -1, NULL, 0);
	return PTR_ERR_OR_ZERO(pd);
}
module_init(hc_init);
/* No exit on purpose: it stays until the restart. */
MODULE_DESCRIPTION("HTC 10 processor speed switch");
MODULE_LICENSE("GPL");
