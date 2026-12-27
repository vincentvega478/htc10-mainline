// SPDX-License-Identifier: GPL-2.0-only
/* supclean: once: put LVS2, L23, L19 (off) and L18 (low power mode) back as they are after a normal start. Never stays loaded. */
#include <linux/module.h>
#include <linux/platform_device.h>
#include <linux/soc/qcom/smd-rpm.h>
static int __init c_init(void)
{
	static const struct { u32 type, id, key; } t[] = { { QCOM_SMD_RPM_VSA, 2, 0x6e657773 }, { QCOM_SMD_RPM_LDOA, 23, 0x6e657773 }, { QCOM_SMD_RPM_LDOA, 19, 0x6e657773 }, { QCOM_SMD_RPM_LDOA, 18, 0x616d } };
	struct device *d = bus_find_device_by_name(&platform_bus_type, NULL, "remoteproc:glink-edge:rpm-requests:regulators-0");
	struct qcom_smd_rpm *rpm = d && d->parent ? dev_get_drvdata(d->parent) : NULL;
	int i;

	for (i = 0; rpm && i < ARRAY_SIZE(t); i++) {
		struct { __le32 key, nbytes, value; } q = { cpu_to_le32(t[i].key), cpu_to_le32(4), 0 };

		pr_info("supclean: %d: %d\n", i, qcom_rpm_smd_write(rpm, QCOM_SMD_RPM_ACTIVE_STATE, t[i].type, t[i].id, &q, sizeof(q)));
	}
	put_device(d);
	return -ENODEV;
}
module_init(c_init);
MODULE_DESCRIPTION("HTC 10: undo test supplies");
MODULE_LICENSE("GPL");
