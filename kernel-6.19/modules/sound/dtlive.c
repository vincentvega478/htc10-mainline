// SPDX-License-Identifier: GPL-2.0-only
/*
 * Adds a part to the hardware description of the running system: insmod dtlive.ko overlay=FILE
 * (from /lib/firmware). It does not stay loaded: "Operation canceled" (-ECANCELED) means it worked.
 */
#include <linux/firmware.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>

static char *overlay = "";
module_param(overlay, charp, 0444);

static int __init dtlive_init(void)
{
	struct platform_device *pdev = platform_device_register_simple("dtlive", -1, NULL, 0);
	const struct firmware *fw;
	int ret, id = 0;

	if (IS_ERR(pdev))
		return PTR_ERR(pdev);
	ret = request_firmware_direct(&fw, overlay, &pdev->dev);
	if (!ret) {
		ret = of_overlay_fdt_apply(fw->data, fw->size, &id, NULL);
		release_firmware(fw);
	}
	pr_info("dtlive: overlay %s: %d\n", overlay, ret);
	platform_device_unregister(pdev);
	return ret ? ret : -ECANCELED;
}
module_init(dtlive_init);
MODULE_DESCRIPTION("HTC 10 live hardware description");
MODULE_LICENSE("GPL");
