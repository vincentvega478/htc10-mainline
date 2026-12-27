// SPDX-License-Identifier: GPL-2.0
/* HTC 10: shows the battery's charge and whether the phone is charging. Only reads five registers of the power chip (PMI8996); never writes to it, so charging itself stays as the chip does it. */
#include <linux/device.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/power_supply.h>
#include <linux/regmap.h>
#include <linux/spmi.h>
#include <linux/workqueue.h>

#define CHGR_STS	0x100e	/* bits 2:1: 0 not charging, 1 pre, 2 fast, 3 taper */
#define CHGR_RT_STS	0x1010
#define BATIF_RT_STS	0x1210
#define USB_RT_STS	0x1310	/* bit 1 over-voltage, bit 2 source found */
#define FG_SOC		0x4009	/* two copies, 0..255 */

static struct device *pmic;
static struct regmap *map;
static struct power_supply *batt, *usb;
static struct delayed_work work;
static int cap = -1, chg = -1, plugged = -1, full;

static int read_cap(int *v)
{
	u8 c[2];
	int i, r;

	for (i = 0; i < 5; i++) {
		r = regmap_bulk_read(map, FG_SOC, c, 2);
		if (r)
			return r;
		if (c[0] == c[1])
			break;
	}
	if (c[0] != c[1])
		return -EAGAIN;
	*v = !c[0] ? 0 : c[0] == 255 ? 100 : DIV_ROUND_CLOSEST((c[0] - 1) * 98, 253) + 1;
	return 0;
}

static void look(bool tell)
{
	unsigned int s, u, t;
	int c = cap, n = chg, p = plugged, f = full;

	read_cap(&c);
	if (!regmap_read(map, CHGR_STS, &s))
		n = (s >> 1) & 3;
	if (!regmap_read(map, CHGR_RT_STS, &t))
		f = !!(t & (BIT(1) | BIT(7))); /* held off because full, or end of charge reached */
	if (!regmap_read(map, USB_RT_STS, &u))
		p = (u & BIT(2)) && !(u & BIT(1));
	if (c == cap && n == chg && p == plugged && f == full)
		return;
	cap = c; chg = n; plugged = p; full = f;
	if (tell) {
		power_supply_changed(usb);
		power_supply_changed(batt);
	}
}

static void work_fn(struct work_struct *w)
{
	look(true);
	queue_delayed_work(system_power_efficient_wq, &work, 3 * HZ);
}

static int batt_get(struct power_supply *p, enum power_supply_property q, union power_supply_propval *v)
{
	switch (q) {
	case POWER_SUPPLY_PROP_PRESENT:
		v->intval = 1;
		return 0;
	case POWER_SUPPLY_PROP_TECHNOLOGY:
		v->intval = POWER_SUPPLY_TECHNOLOGY_LION;
		return 0;
	case POWER_SUPPLY_PROP_CAPACITY:
		if (cap < 0)
			return -ENODATA;
		v->intval = cap;
		return 0;
	case POWER_SUPPLY_PROP_STATUS:
		if (chg < 0 || plugged < 0)
			v->intval = POWER_SUPPLY_STATUS_UNKNOWN;
		else if (!plugged)
			v->intval = POWER_SUPPLY_STATUS_DISCHARGING;
		else if (full)
			v->intval = POWER_SUPPLY_STATUS_FULL;
		else
			v->intval = chg ? POWER_SUPPLY_STATUS_CHARGING : POWER_SUPPLY_STATUS_NOT_CHARGING;
		return 0;
	default:
		return -EINVAL;
	}
}

static int usb_get(struct power_supply *p, enum power_supply_property q, union power_supply_propval *v)
{
	if (q != POWER_SUPPLY_PROP_ONLINE)
		return -EINVAL;
	v->intval = plugged > 0;
	return 0;
}

static const enum power_supply_property batt_p[] = {
	POWER_SUPPLY_PROP_PRESENT, POWER_SUPPLY_PROP_TECHNOLOGY, POWER_SUPPLY_PROP_CAPACITY, POWER_SUPPLY_PROP_STATUS,
};
static const enum power_supply_property usb_p[] = { POWER_SUPPLY_PROP_ONLINE };
static const struct power_supply_desc batt_d = {
	.name = "battery", .type = POWER_SUPPLY_TYPE_BATTERY, .properties = batt_p, .num_properties = ARRAY_SIZE(batt_p), .get_property = batt_get,
};
static const struct power_supply_desc usb_d = {
	.name = "usb", .type = POWER_SUPPLY_TYPE_USB, .properties = usb_p, .num_properties = ARRAY_SIZE(usb_p), .get_property = usb_get,
};

static int __init hb_init(void)
{
	static const u16 a[] = { CHGR_STS, CHGR_RT_STS, BATIF_RT_STS, USB_RT_STS, 0x1005, 0x4005, FG_SOC, FG_SOC + 1 };
	struct device_node *np;
	unsigned int v;
	int i, r;

	for_each_compatible_node(np, NULL, "qcom,pmi8994") {
		struct spmi_device *sd;
		u32 sid;

		if (of_property_read_u32(np, "reg", &sid) || sid != 2)
			continue;
		sd = spmi_find_device_by_of_node(np);
		pmic = sd ? &sd->dev : NULL;
		of_node_put(np);
		break;
	}
	map = pmic ? dev_get_regmap(pmic, NULL) : NULL;
	if (!map) {
		pr_info("htcbatt: power chip not found\n");
		r = -ENODEV;
		goto err;
	}
	for (i = 0; i < ARRAY_SIZE(a); i++) {
		r = regmap_read(map, a[i], &v);
		pr_info("htcbatt: %04x = %02x (%d)\n", a[i], v, r);
		if (r)
			goto err;
	}
	look(false);
	batt = power_supply_register(pmic, &batt_d, NULL);
	if (IS_ERR(batt)) {
		r = PTR_ERR(batt);
		goto err;
	}
	usb = power_supply_register(pmic, &usb_d, NULL);
	if (IS_ERR(usb)) {
		r = PTR_ERR(usb);
		power_supply_unregister(batt);
		goto err;
	}
	INIT_DELAYED_WORK(&work, work_fn);
	queue_delayed_work(system_power_efficient_wq, &work, HZ);
	pr_info("htcbatt: %d%%, charger state %d, plugged in %d\n", cap, chg, plugged);
	return 0;
err:
	put_device(pmic);
	return r;
}

static void __exit hb_exit(void)
{
	cancel_delayed_work_sync(&work);
	power_supply_unregister(usb);
	power_supply_unregister(batt);
	put_device(pmic);
}
module_init(hb_init);
module_exit(hb_exit);
MODULE_DESCRIPTION("HTC 10 battery display, read only");
MODULE_LICENSE("GPL");
