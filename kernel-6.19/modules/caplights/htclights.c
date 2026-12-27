// SPDX-License-Identifier: GPL-2.0-only
/*
 * htclights: the lights of the two touch buttons below the HTC 10's screen.
 * PMI8994 MPP4 draws the current of one light, MPP1 (inverted) switches the other; both follow DTEST4, the output of dimming channel 4.
 * Same register values as HTC (msm8996-htc_pme.dtsi, leds-qpnp-rgb.c): MPP1 mode 0x1f, MPP4 mode 0x6e and 40 mA, period 1 ms.
 * /sys/class/leds/white:buttons/brightness 0..255. The lights are on only while the screen is on.
 */
#include <linux/backlight.h>
#include <linux/leds.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/pinctrl/consumer.h>
#include <linux/pinctrl/machine.h>
#include <linux/pinctrl/pinconf-generic.h>
#include <linux/platform_device.h>
#include <linux/pwm.h>
#include <linux/workqueue.h>

#define DEV "htclights"
#define MPPS "400f000.spmi:pmic@2:mpps@a000"
#define PERIOD 1000000
#define DTEST (PIN_CONFIG_END + 3)	/* PMIC_MPP_CONF_DTEST_SELECTOR in pinctrl-spmi-mpp.c */
#define C(p, a) PIN_CONF_PACKED(p, a)

static int level = 60;
module_param(level, int, 0444);
MODULE_PARM_DESC(level, "brightness at start, 0..255 (60 = as on the normal system)");

static struct pwm_device *pwm;
static struct pinctrl *pc;
static struct pinctrl_state *s_on, *s_off, *s_test;
static struct delayed_work look;
static struct platform_device *pd;
static DEFINE_MUTEX(lock);
static int want, shown = -1;

static unsigned long on1[] = { C(PIN_CONFIG_INPUT_ENABLE, 0), C(PIN_CONFIG_POWER_SOURCE, 0), C(DTEST, 4), C(PIN_CONFIG_LEVEL, 1) };
static unsigned long on4[] = { C(PIN_CONFIG_INPUT_ENABLE, 0), C(PIN_CONFIG_POWER_SOURCE, 0), C(DTEST, 4), C(PIN_CONFIG_LEVEL, 0), C(PIN_CONFIG_DRIVE_STRENGTH, 7) };
static unsigned long test1[] = { C(PIN_CONFIG_INPUT_ENABLE, 1), C(PIN_CONFIG_POWER_SOURCE, 0), C(DTEST, 4), C(PIN_CONFIG_LEVEL, 1) };
static unsigned long off[] = { C(DTEST, 0), C(PIN_CONFIG_LEVEL, 0), C(PIN_CONFIG_BIAS_HIGH_IMPEDANCE, 0) };
#define BOTH(state, c1, c4) \
	PIN_MAP_MUX_GROUP(DEV, state, MPPS, "mpp1", "digital"), PIN_MAP_CONFIGS_GROUP(DEV, state, MPPS, "mpp1", c1), \
	PIN_MAP_MUX_GROUP(DEV, state, MPPS, "mpp4", "sink"), PIN_MAP_CONFIGS_GROUP(DEV, state, MPPS, "mpp4", c4)
static const struct pinctrl_map maps[] = { BOTH("on", on1, on4), BOTH("off", off, off), BOTH("test", test1, on4) };

/* Add-on drivers may not use the kernel's table of dimming channels: find the chip by name instead. Channel 4 (number 3) has no other user. */
static int is_chip(struct device *d, const void *x)
{
	return !strncmp(dev_name(d), "pwmchip", 7);
}

static struct device *pwm_dev;
static struct pwm_device *find_pwm(void)
{
	struct device *p = bus_find_device_by_name(&platform_bus_type, NULL, "400f000.spmi:pmic@3:pwm");
	struct pwm_chip *c;

	pwm_dev = p ? device_find_child(p, NULL, is_chip) : NULL;
	put_device(p);
	if (!pwm_dev)
		return NULL;
	c = container_of(pwm_dev, struct pwm_chip, dev);
	if (c->npwm != 4 || test_bit(PWMF_REQUESTED, &c->pwms[3].flags)) {
		put_device(pwm_dev);
		return NULL;
	}
	return &c->pwms[3];
}

/* with lock held */
static int show(int v)
{
	struct pwm_state s;
	int r;

	if (v == shown)
		return 0;
	pwm_get_state(pwm, &s);
	s.polarity = PWM_POLARITY_NORMAL;
	s.usage_power = false;
	s.period = PERIOD;
	s.duty_cycle = div_u64((u64)PERIOD * v, 255);
	s.enabled = v > 0;
	if (!v)
		pinctrl_select_state(pc, s_off);
	r = pwm_apply_might_sleep(pwm, &s);
	if (!r && v)
		r = pinctrl_select_state(pc, s_on);
	if (!r)
		shown = v;
	return r;
}

static bool screen_off(void)
{
	struct backlight_device *b = backlight_device_get_by_name("backlight");
	bool o = !b || backlight_is_blank(b) || !b->props.brightness;

	if (b)
		put_device(&b->dev);
	return o;
}

/* The kernel tells nobody when the screen goes on or off, so look 4 times a second; does not wake a sleeping processor. */
static void look_fn(struct work_struct *w)
{
	mutex_lock(&lock);
	show(screen_off() ? 0 : want);
	mutex_unlock(&lock);
	schedule_delayed_work(&look, HZ / 4);
}

static int set(struct led_classdev *c, enum led_brightness v)
{
	int r;

	mutex_lock(&lock);
	want = v;
	r = show(screen_off() ? 0 : want);
	mutex_unlock(&lock);
	return r;
}

static ssize_t test_store(struct device *d, struct device_attribute *a, const char *b, size_t n)
{	/* pin 1 can be read back while it is driven: shows that the dimming signal arrives */
	int r;

	mutex_lock(&lock);
	r = pinctrl_select_state(pc, b[0] == '1' ? s_test : shown > 0 ? s_on : s_off);
	mutex_unlock(&lock);
	return r ? r : n;
}
static DEVICE_ATTR_WO(test);

static struct led_classdev led = { .name = "white:buttons", .max_brightness = 255, .brightness_set_blocking = set };

static int l_probe(struct platform_device *p)
{
	struct device *d = &p->dev;
	int r;

	pc = devm_pinctrl_get(d);
	if (IS_ERR(pc))
		return dev_err_probe(d, PTR_ERR(pc), "pins\n");
	s_on = pinctrl_lookup_state(pc, "on");
	s_off = pinctrl_lookup_state(pc, "off");
	s_test = pinctrl_lookup_state(pc, "test");
	if (IS_ERR(s_on) || IS_ERR(s_off) || IS_ERR(s_test))
		return dev_err_probe(d, -ENODEV, "pin states\n");
	r = show(0);
	if (r)
		return dev_err_probe(d, r, "off\n");
	want = led.brightness = clamp(level, 0, 255);
	r = devm_led_classdev_register(d, &led);
	if (!r)
		r = device_create_file(d, &dev_attr_test);
	if (r)
		return r;
	schedule_delayed_work(&look, 0);
	dev_info(d, "ready, level %d\n", want);
	return 0;
}

static void l_remove(struct platform_device *p)
{
	device_remove_file(&p->dev, &dev_attr_test);
	cancel_delayed_work_sync(&look);
	mutex_lock(&lock);
	want = 0;
	show(0);
	mutex_unlock(&lock);
}

static struct platform_driver drv = { .probe = l_probe, .remove = l_remove, .driver = { .name = DEV } };

static int __init l_init(void)
{
	int r = pinctrl_register_mappings(maps, ARRAY_SIZE(maps));

	if (r)
		return r;
	INIT_DEFERRABLE_WORK(&look, look_fn);
	pwm = find_pwm();
	if (!pwm) {
		r = -EPROBE_DEFER;
		goto table;
	}
	r = platform_driver_register(&drv);
	if (r)
		goto put;
	pd = platform_device_register_simple(DEV, PLATFORM_DEVID_NONE, NULL, 0);
	if (!IS_ERR(pd) && device_is_bound(&pd->dev))
		return 0;
	r = IS_ERR(pd) ? PTR_ERR(pd) : -ENODEV;
	if (!IS_ERR(pd))
		platform_device_unregister(pd);
	platform_driver_unregister(&drv);
put:
	put_device(pwm_dev);
table:
	pinctrl_unregister_mappings(maps);
	return r;
}

static void __exit l_exit(void)
{
	platform_device_unregister(pd);
	platform_driver_unregister(&drv);
	put_device(pwm_dev);
	pinctrl_unregister_mappings(maps);
}
module_init(l_init);
module_exit(l_exit);
MODULE_DESCRIPTION("HTC 10 lights of the touch buttons");
MODULE_LICENSE("GPL");
