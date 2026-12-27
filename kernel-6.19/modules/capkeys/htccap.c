// SPDX-License-Identifier: GPL-2.0-only
/*
 * htccap: the two touch buttons below the HTC 10's screen (Cypress chip at 0x64 on the touchscreen's I2C bus).
 * Order, pins and registers are from HTC's drivers/input/touchscreen/cypress_cap.c. On purpose there is no firmware
 * updater: register 6 (enter bootloader) and the update address 0x62 are never used. Unload with rmmod htccap.
 */
#include <linux/backlight.h>
#include <linux/delay.h>
#include <linux/gpio/consumer.h>
#include <linux/gpio/machine.h>
#include <linux/i2c.h>
#include <linux/input.h>
#include <linux/interrupt.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/pinctrl/machine.h>
#include <linux/pinctrl/pinconf-generic.h>
#include <linux/platform_device.h>
#include <linux/soc/qcom/smd-rpm.h>
#include <linux/workqueue.h>

#define REG_STATUS 0x00		/* bit per button: 1 = touched */
#define REG_VERSION 0x03
#define REG_SLEEP 0x04
#define REG_PROJECT 0x05
#define REG_SENSE 0x0a
#define PROJECT_PME 0x10
#define TLMM "1010000.pinctrl"
#define LOOK_MS 150		/* while touched: look again, so a lost "released" can't leave a button stuck */
#define STUCK_LOOKS 66		/* about 10 s: reset the chip */

static struct gpio_desc *rst, *ind;
static struct i2c_client *cl;
static struct input_dev *in;
static struct platform_device *pd;
static struct delayed_work look;
static DEFINE_MUTEX(lock);
static unsigned int keys[2] = { KEY_SCALE, KEY_BACK };	/* app overview, back */
static u8 held;
static int looks;
static bool ready;

static unsigned long cfg_in[] = { PIN_CONF_PACKED(PIN_CONFIG_BIAS_DISABLE, 0), PIN_CONF_PACKED(PIN_CONFIG_DRIVE_STRENGTH, 2) };
static const struct pinctrl_map maps[] = {
	PIN_MAP_MUX_GROUP_DEFAULT("htccap", TLMM, "gpio92", "gpio"),
	PIN_MAP_CONFIGS_GROUP_DEFAULT("htccap", TLMM, "gpio92", cfg_in),
	PIN_MAP_MUX_GROUP_DEFAULT("htccap", TLMM, "gpio85", "gpio"),
	PIN_MAP_CONFIGS_GROUP_DEFAULT("htccap", TLMM, "gpio85", cfg_in),
	PIN_MAP_MUX_GROUP_DEFAULT("htccap", TLMM, "gpio107", "gpio"),
	PIN_MAP_CONFIGS_GROUP_DEFAULT("htccap", TLMM, "gpio107", cfg_in),
};
static struct gpiod_lookup_table pins = {
	.dev_id = "htccap",
	.table = {
		GPIO_LOOKUP(TLMM, 92, "irq", GPIO_ACTIVE_HIGH),
		GPIO_LOOKUP(TLMM, 85, "rst", GPIO_ACTIVE_HIGH),
		GPIO_LOOKUP(TLMM, 107, "ind", GPIO_ACTIVE_HIGH),
		{ }
	},
};

/*
 * The chip runs from L29 (3.3 V). HTC's kernel keeps it on all the time (msm8996-regulator.dtsi); this kernel has no
 * user for it, so it is off. Ask the power controller for it the same way as the kernel's own supply driver does.
 */
static int supply(bool on)
{
	struct device *d = bus_find_device_by_name(&platform_bus_type, NULL, "remoteproc:glink-edge:rpm-requests:regulators-0");
	struct { __le32 key, nbytes, value; } q[2] = {
		{ cpu_to_le32(0x6e657773) /* "swen" */, cpu_to_le32(4), cpu_to_le32(on) },
		{ cpu_to_le32(0x7675) /* "uv" */, cpu_to_le32(4), cpu_to_le32(3300000) },
	};
	struct qcom_smd_rpm *rpm;
	int r = -ENODEV;

	if (!d)
		return r;
	rpm = d->parent ? dev_get_drvdata(d->parent) : NULL;
	if (rpm)
		r = qcom_rpm_smd_write(rpm, QCOM_SMD_RPM_ACTIVE_STATE, QCOM_SMD_RPM_LDOA, 29, q, sizeof(q[0]) * (on ? 2 : 1));
	put_device(d);
	return r;
}

/* "ind" low tells the chip that somebody wants to talk to it */
static int xfer(struct i2c_msg *m, int n)
{
	int i, r = -EIO;

	gpiod_set_value_cansleep(ind, 0);
	for (i = 0; i < 5; i++) {
		r = i2c_transfer(cl->adapter, m, n);
		if (r == n)
			break;
		msleep(10);
	}
	gpiod_set_value_cansleep(ind, 1);
	return r == n ? 0 : r < 0 ? r : -EIO;
}

static int rd(u8 reg)
{
	u8 v[2] __aligned(8) = { reg, 0 };
	struct i2c_msg m[] = {
		{ .addr = cl->addr, .len = 1, .buf = &v[0] },
		{ .addr = cl->addr, .flags = I2C_M_RD, .len = 1, .buf = &v[1] },
	};
	int r = xfer(m, 2);

	return r ? r : v[1];
}

static int wr(u8 reg, u8 val)
{
	u8 v[2] = { reg, val };
	struct i2c_msg m = { .addr = cl->addr, .len = 2, .buf = v };

	return xfer(&m, 1);
}

static void reset_chip(void)
{
	gpiod_set_value_cansleep(rst, 0);
	msleep(5);
	gpiod_set_value_cansleep(rst, 1);
	msleep(50);
	wr(REG_SENSE, 2);	/* normal finger, no glove: HTC does this after each reset too */
	wr(REG_SENSE + 1, 2);
}

static bool screen_off(void)
{
	struct backlight_device *b = backlight_device_get_by_name("backlight");
	bool off = b && backlight_is_blank(b);

	if (b)
		put_device(&b->dev);
	return off;
}

/* with lock held */
static void tell(u8 now)
{
	int i;

	now &= 3;
	if ((now & ~held) && screen_off())
		now = held & now;	/* no new presses in a pocket */
	for (i = 0; i < 2; i++)
		if ((now ^ held) & BIT(i))
			input_report_key(in, keys[i], !!(now & BIT(i)));
	input_sync(in);
	if (now && !held)
		looks = 0;
	held = now;
	if (held)
		mod_delayed_work(system_wq, &look, msecs_to_jiffies(LOOK_MS));
}

static irqreturn_t irq_fn(int irq, void *d)
{
	int v;

	mutex_lock(&lock);
	v = rd(REG_STATUS);
	if (v >= 0 && ready)
		tell(v);
	mutex_unlock(&lock);
	return IRQ_HANDLED;
}

static void look_fn(struct work_struct *w)
{
	int v;

	mutex_lock(&lock);
	if (ready && held) {
		v = rd(REG_STATUS);
		if (v < 0)
			v = 0;
		if (v && ++looks > STUCK_LOOKS) {
			pr_info("htccap: button %x touched for 10 s, chip reset\n", v);
			reset_chip();
			v = 0;
		}
		tell(v);
	}
	mutex_unlock(&lock);
}

static int cap_probe(struct platform_device *p)
{
	struct device *d = &p->dev;
	struct gpio_desc *irq;
	int ver, id, n, r;

	irq = devm_gpiod_get(d, "irq", GPIOD_IN);
	rst = devm_gpiod_get(d, "rst", GPIOD_OUT_HIGH);
	ind = devm_gpiod_get(d, "ind", GPIOD_OUT_HIGH);
	if (IS_ERR(irq) || IS_ERR(rst) || IS_ERR(ind))
		return dev_err_probe(d, -ENODEV, "pins\n");
	r = supply(true);
	if (r)
		return dev_err_probe(d, r, "supply\n");
	msleep(50);
	reset_chip();
	ver = rd(REG_VERSION);
	id = rd(REG_PROJECT);
	dev_info(d, "version %x, project %x, touched %x, irq pin %d\n", ver, id, rd(REG_STATUS), gpiod_get_value_cansleep(irq));
	if (ver < 0 || id != PROJECT_PME) {
		supply(false);
		return -ENODEV;
	}
	in = devm_input_allocate_device(d);
	if (!in)
		return -ENOMEM;
	in->name = "htc-touch-buttons";
	in->id.bustype = BUS_I2C;
	in->id.version = ver;
	input_set_capability(in, EV_KEY, keys[0]);
	input_set_capability(in, EV_KEY, keys[1]);
	r = input_register_device(in);
	if (r)
		return r;
	n = gpiod_to_irq(irq);
	if (n < 0)
		return n;
	ready = true;
	r = devm_request_threaded_irq(d, n, NULL, irq_fn, IRQF_TRIGGER_FALLING | IRQF_ONESHOT, "htccap", p);
	if (r)
		ready = false;
	return r;
}

static void cap_remove(struct platform_device *p)
{
	mutex_lock(&lock);
	ready = false;
	mutex_unlock(&lock);
	cancel_delayed_work_sync(&look);
	wr(REG_SLEEP, 1);
	gpiod_set_value_cansleep(rst, 0);
	supply(false);
}

static struct platform_driver drv = { .probe = cap_probe, .remove = cap_remove, .driver = { .name = "htccap" } };

static int __init cap_init(void)
{
	struct i2c_adapter *a = i2c_get_adapter(0);
	int r = -ENODEV;

	if (!a)
		return r;
	INIT_DELAYED_WORK(&look, look_fn);
	if (!a->dev.of_node || !of_node_name_eq(a->dev.of_node, "i2c") || !strstr(a->dev.of_node->full_name, "757a000")) {
		pr_err("htccap: bus 0 is not the touchscreen's bus\n");
		goto put;
	}
	cl = i2c_new_dummy_device(a, 0x64);
	if (IS_ERR(cl)) {
		r = PTR_ERR(cl);
		goto put;
	}
	r = pinctrl_register_mappings(maps, ARRAY_SIZE(maps));
	if (r)
		goto client;
	gpiod_add_lookup_table(&pins);
	r = platform_driver_register(&drv);
	if (r)
		goto table;
	pd = platform_device_register_simple("htccap", PLATFORM_DEVID_NONE, NULL, 0);
	if (IS_ERR(pd))
		r = PTR_ERR(pd);
	else if (ready)
		goto put;
	else {
		platform_device_unregister(pd);
		r = -ENODEV;
	}
	platform_driver_unregister(&drv);
table:
	gpiod_remove_lookup_table(&pins);
	pinctrl_unregister_mappings(maps);
client:
	i2c_unregister_device(cl);
put:
	i2c_put_adapter(a);
	return r;
}

static void __exit cap_exit(void)
{
	platform_device_unregister(pd);
	platform_driver_unregister(&drv);
	gpiod_remove_lookup_table(&pins);
	pinctrl_unregister_mappings(maps);
	i2c_unregister_device(cl);
}
module_init(cap_init);
module_exit(cap_exit);
MODULE_DESCRIPTION("HTC 10 touch buttons below the screen, no firmware updater");
MODULE_LICENSE("GPL");
