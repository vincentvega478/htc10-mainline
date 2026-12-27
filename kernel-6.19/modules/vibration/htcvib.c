// SPDX-License-Identifier: GPL-2.0-only
/*
 * htcvib: the vibration motor of the HTC 10 (a linear one, LRA), driven by the haptics part of the power chip PMI8994.
 * All values are HTC's own (msm8996-htc_pme.dtsi, qpnp-haptic.c): direct mode, sine, 800 mA limit, brake 3 3 0 0, auto resonance "qwd".
 * Up to 40 ms: at most 2121 mV, period 4878 us; longer: at most 2828 mV, period 4255 us. This driver never sets more than that.
 * The community driver qcom-spmi-haptics is not used: it goes up to 3596 mV whatever the motor stands.
 * Input device with FF_RUMBLE and FF_PERIODIC (played as a steady rumble); the strength scales the voltage. A single play ends after 15 s at
 * the latest, as with HTC; repeat counts are not used.
 * The touch buttons below the screen and the home button, which does not move either, answer with a short tap (button_mv).
 */
#include <linux/hrtimer.h>
#include <linux/input.h>
#include <linux/interrupt.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/of_irq.h>
#include <linux/reboot.h>
#include <linux/regmap.h>
#include <linux/spmi.h>
#include <linux/workqueue.h>

#define BASE		0xc000
#define TYPE		0x04
#define STATUS		0x0a
#define  BUSY		BIT(1)
#define  SHORT		BIT(3)
#define EN_CTL		0x46
#define EN_CTL2		0x48
#define ACT_TYPE	0x4c
#define SHAPE		0x4d
#define SOURCE		0x4e
#define AUTO_RES	0x4f
#define VMAX		0x51
#define ILIM		0x52
#define SC_DEB		0x53
#define RATE1		0x54
#define RATE2		0x55
#define INT_PWM		0x56
#define PWM_CAP		0x58
#define SC_CLR		0x59
#define BRAKE		0x5c
#define PLAY		0x70
#define UNLOCK		0xd0
#define TEST2		0xe3
#define SPARE		0x88c	/* on the chip's first half: HTC sets bit 1 while the motor runs ("vcc_pon") */

#define STEP_MV		116
#define LONG_MV		2828
#define SHORT_MV	2121
#define LONG_US		4255
#define SHORT_US	4878
#define SHORT_MS	40
#define LIMIT_MS	15000
#define TAP_MS		20
#define EMF_US		20000	/* the motor must swing before its own frequency can be measured */

static int max_percent = 100;
module_param(max_percent, int, 0644);
MODULE_PARM_DESC(max_percent, "strength of all vibration, percent of HTC's voltage, 0..100");

static bool look;
module_param(look, bool, 0444);
MODULE_PARM_DESC(look, "only print the present values, then give up on purpose");

static int button_mv = 1160;
module_param(button_mv, int, 0644);
MODULE_PARM_DESC(button_mv, "voltage of the tap when a touch button or the home button is pressed, 0 = none");

static struct spmi_device *sdev, *sdev2;
static struct regmap *map, *map2;
static struct input_dev *in;
static struct hrtimer off_timer;
static struct workqueue_struct *wq;
static DEFINE_MUTEX(lock);
static DEFINE_SPINLOCK(req_lock);
static int irq, shorts;
static ktime_t last_short;
static bool dead, on, have_buttons;
static u16 gain = 0xffff;
static struct { int mv, ms; ktime_t end; } req;	/* mv 0 = off */

static int wr(int reg, int v) { return regmap_write(map, BASE + reg, v); }
static int bits(int reg, int mask, int v) { return regmap_update_bits(map, BASE + reg, mask, v); }

static int auto_res(bool enable)
{
	unsigned int v;
	int r = regmap_read(map, BASE + TEST2, &v);

	if (r)
		return r;
	r = wr(UNLOCK, 0xa5);
	return r ? r : wr(TEST2, (v & 0x7f) | (enable ? 0x80 : 0));
}

static void stop(void)
{
	unsigned int v;

	wr(PLAY, 0);
	if (on) {
		/* time for the brake, as with HTC: 5 periods if it still moves */
		if (!regmap_read(map, BASE + STATUS, &v) && (v & BUSY))
			usleep_range(5 * LONG_US, 5 * LONG_US + 500);
	}
	wr(EN_CTL, 0);
	regmap_update_bits(map2, SPARE, BIT(1), 0);
	on = false;
}

static int start(int mv, int ms)
{
	bool brief = ms <= SHORT_MS;
	int code = (brief ? SHORT_US : LONG_US) / 5, r;

	mv = min(mv, brief ? SHORT_MV : LONG_MV);
	r = regmap_update_bits(map2, SPARE, BIT(1), BIT(1));
	r = r ?: bits(VMAX, 0x3e, (mv / STEP_MV) << 1);
	r = r ?: wr(RATE1, code & 0xff);
	r = r ?: bits(RATE2, 0x0f, code >> 8);
	r = r ?: auto_res(false);
	r = r ?: wr(EN_CTL, 0x80);
	r = r ?: wr(PLAY, 0x80);
	on = true;
	if (!r && ms * 1000 > EMF_US) {
		usleep_range(EMF_US, EMF_US + 500);
		r = auto_res(true);
	}
	return r;
}

static void work_fn(struct work_struct *w)
{
	int mv, ms, r;

	mutex_lock(&lock);
	spin_lock_irq(&req_lock);
	mv = req.mv;
	ms = req.ms;
	spin_unlock_irq(&req_lock);
	if (!mv || dead) {
		stop();
	} else {
		r = start(mv, ms);
		if (r) {
			dev_err(&sdev->dev, "htcvib: can't start: %d\n", r);
			stop();
		}
	}
	mutex_unlock(&lock);
}
static DECLARE_WORK(work, work_fn);

static enum hrtimer_restart off_fn(struct hrtimer *t)
{
	unsigned long f;

	spin_lock_irqsave(&req_lock, f);
	/* a new play may have come while this one was ending: its own timer ends it */
	if (ktime_us_delta(req.end, ktime_get()) < 500)
		req.mv = 0;
	spin_unlock_irqrestore(&req_lock, f);
	queue_work(wq, &work);
	return HRTIMER_NORESTART;
}

/* called with the input device's event lock held, interrupts off */
static int playback(struct input_dev *dev, int id, int times)
{
	struct ff_effect *e = &dev->ff->effects[id];
	int ms = e->replay.length ?: LIMIT_MS, top, s;

	if (e->type == FF_RUMBLE)
		s = max(e->u.rumble.strong_magnitude, e->u.rumble.weak_magnitude);
	else
		s = min(abs((int)e->u.periodic.magnitude) * 2, 0xffff);
	s = s * (gain >> 1) / 0x7fff;

	hrtimer_try_to_cancel(&off_timer);
	spin_lock(&req_lock);
	if (times <= 0 || !s || max_percent <= 0) {
		req.mv = 0;
	} else {
		ms = min(ms, LIMIT_MS);
		top = (ms <= SHORT_MS ? SHORT_MV : LONG_MV) * min(max_percent, 100) / 100;
		req.mv = clamp(top * s / 0xffff, STEP_MV, top);
		req.ms = ms;
		req.end = ktime_add_ms(ktime_get(), ms);
		hrtimer_start(&off_timer, ms_to_ktime(ms), HRTIMER_MODE_REL);
	}
	spin_unlock(&req_lock);
	queue_work(wq, &work);
	return 0;
}

/* The buttons: a tap at each press, unless something else is playing. Called with interrupts off. */
static void button_event(struct input_handle *h, unsigned int type, unsigned int code, int value)
{
	int mv = min(READ_ONCE(button_mv), SHORT_MV) * clamp(max_percent, 0, 100) / 100;

	if (type != EV_KEY || value != 1 || mv < STEP_MV)
		return;
	spin_lock(&req_lock);
	if (!req.mv) {
		req.mv = mv;
		req.ms = TAP_MS;
		req.end = ktime_add_ms(ktime_get(), TAP_MS);
		hrtimer_start(&off_timer, ms_to_ktime(TAP_MS), HRTIMER_MODE_REL);
		queue_work(wq, &work);
	}
	spin_unlock(&req_lock);
}

static int button_connect(struct input_handler *handler, struct input_dev *dev, const struct input_device_id *id)
{
	struct input_handle *h;
	int r;

	if (!dev->name || (strcmp(dev->name, "htc-touch-buttons") && strcmp(dev->name, "htc-home-button")))
		return -ENODEV;
	h = kzalloc(sizeof(*h), GFP_KERNEL);
	if (!h)
		return -ENOMEM;
	h->dev = dev;
	h->handler = handler;
	h->name = "htcvib";
	r = input_register_handle(h);
	if (!r) {
		r = input_open_device(h);
		if (r)
			input_unregister_handle(h);
	}
	if (r)
		kfree(h);
	return r;
}

static void button_disconnect(struct input_handle *h)
{
	input_close_device(h);
	input_unregister_handle(h);
	kfree(h);
}

static const struct input_device_id button_ids[] = {
	{ .flags = INPUT_DEVICE_ID_MATCH_EVBIT, .evbit = { BIT_MASK(EV_KEY) } },
	{ }
};
static struct input_handler buttons = {
	.name = "htcvib", .event = button_event, .connect = button_connect, .disconnect = button_disconnect, .id_table = button_ids,
};

static int upload(struct input_dev *dev, struct ff_effect *e, struct ff_effect *old)
{
	return e->type == FF_RUMBLE || e->type == FF_PERIODIC ? 0 : -EINVAL;
}

static void set_gain(struct input_dev *dev, u16 g)
{
	gain = g;
}

/* The chip reports a short circuit in the motor's line: clear it, and give up if it stays */
static irqreturn_t short_fn(int n, void *x)
{
	unsigned int v;
	ktime_t now = ktime_get();

	if (regmap_read(map, BASE + STATUS, &v) || !(v & SHORT))
		return IRQ_HANDLED;
	shorts = ktime_ms_delta(now, last_short) > 1000 ? 1 : shorts + 1;
	last_short = now;
	wr(SC_CLR, 1);
	if (shorts >= 5 && !dead) {
		dead = true;
		dev_err(&sdev->dev, "htcvib: short circuit, vibration is off for good\n");
		queue_work(wq, &work);
	}
	return IRQ_HANDLED;
}

static int reboot_fn(struct notifier_block *b, unsigned long a, void *x)
{
	hrtimer_cancel(&off_timer);
	mutex_lock(&lock);
	dead = true;
	stop();
	mutex_unlock(&lock);
	return NOTIFY_DONE;
}
static struct notifier_block reboot_nb = { .notifier_call = reboot_fn };

static int setup(void)
{
	int r = bits(ACT_TYPE, 0x01, 0);			/* linear motor */

	r = r ?: bits(AUTO_RES, 0x7f, 2 << 4 | 1 << 2);	/* qwd, high-z opt1, calibrate every 4 periods */
	r = r ?: bits(SOURCE, 0x30, 0);			/* direct: the voltage of VMAX */
	r = r ?: bits(VMAX, 0x3e, (SHORT_MV / STEP_MV) << 1);
	r = r ?: bits(ILIM, 0x01, 1);			/* 800 mA */
	r = r ?: bits(SC_DEB, 0x07, 1);			/* 8 cycles */
	r = r ?: bits(INT_PWM, 0x03, 1);			/* 505 kHz */
	r = r ?: bits(PWM_CAP, 0x03, 1);
	r = r ?: bits(SHAPE, 0x01, 0);			/* sine */
	r = r ?: bits(EN_CTL2, 0x01, 1);			/* brake */
	return r ?: wr(BRAKE, 0x0f);
}

static struct spmi_device *half(struct device_node *any, u32 sid)
{
	struct device_node *bus = of_get_parent(any), *n;
	struct spmi_device *d = NULL;
	u32 v;

	for_each_child_of_node(bus, n)
		if (!of_property_read_u32(n, "reg", &v) && v == sid) {
			d = spmi_find_device_by_of_node(n);
			of_node_put(n);
			break;
		}
	of_node_put(bus);
	return d;
}

static int __init vib_init(void)
{
	struct device_node *np = of_find_compatible_node(NULL, NULL, "qcom,pmi8994-haptics"), *pmic;
	static const u8 show[] = { STATUS, EN_CTL, EN_CTL2, ACT_TYPE, SHAPE, SOURCE, AUTO_RES, VMAX, ILIM, SC_DEB, RATE1, RATE2, INT_PWM, PWM_CAP, BRAKE, PLAY, TEST2 };
	unsigned int type, sub, i;
	int r = -ENODEV;

	if (!np)
		return -ENODEV;
	pmic = of_get_parent(np);
	sdev = spmi_find_device_by_of_node(pmic);
	sdev2 = half(pmic, 2);
	of_node_put(pmic);
	if (!sdev || !sdev2)
		goto err;
	map = dev_get_regmap(&sdev->dev, NULL);
	map2 = dev_get_regmap(&sdev2->dev, NULL);
	if (!map || !map2)
		goto err;
	r = regmap_read(map, BASE + TYPE, &type) ?: regmap_read(map, BASE + TYPE + 1, &sub);
	if (r)
		goto err;
	dev_info(&sdev->dev, "htcvib: type %#x, subtype %#x\n", type, sub);
	for (i = 0; i < ARRAY_SIZE(show); i++)
		if (!regmap_read(map, BASE + show[i], &type))
			dev_info(&sdev->dev, "htcvib: before: %#04x = %#04x\n", show[i], type);
	if (look)	/* only look: change nothing, stay out */
		goto err_look;

	r = wr(EN_CTL, 0) ?: setup();
	if (r)
		goto err;
	wq = alloc_ordered_workqueue("htcvib", WQ_HIGHPRI);
	in = input_allocate_device();
	r = -ENOMEM;
	if (!wq || !in)
		goto err_in;
	hrtimer_setup(&off_timer, off_fn, CLOCK_MONOTONIC, HRTIMER_MODE_REL);
	in->name = "htc10-vibration";
	in->id.bustype = BUS_SPI;
	in->dev.parent = &sdev->dev;
	input_set_capability(in, EV_FF, FF_RUMBLE);
	input_set_capability(in, EV_FF, FF_PERIODIC);
	input_set_capability(in, EV_FF, FF_SINE);
	input_set_capability(in, EV_FF, FF_GAIN);
	r = input_ff_create(in, 16);
	if (r)
		goto err_in;
	in->ff->upload = upload;
	in->ff->playback = playback;
	in->ff->set_gain = set_gain;

	irq = of_irq_get_byname(np, "short");
	r = irq > 0 ? request_threaded_irq(irq, NULL, short_fn, IRQF_ONESHOT, "htcvib-short", &sdev) : irq ?: -ENXIO;
	if (r) {
		dev_err(&sdev->dev, "htcvib: no short circuit guard: %d\n", r);
		goto err_in;
	}
	r = input_register_device(in);
	if (r)
		goto err_irq;
	register_reboot_notifier(&reboot_nb);
	have_buttons = !input_register_handler(&buttons);
	if (!have_buttons)
		dev_warn(&sdev->dev, "htcvib: the buttons stay without vibration\n");
	of_node_put(np);
	return 0;

err_irq:
	free_irq(irq, &sdev);
err_in:
	input_free_device(in);
	if (wq)
		destroy_workqueue(wq);
err_look:
	r = r ?: -ECANCELED;
err:
	of_node_put(np);
	if (sdev)
		put_device(&sdev->dev);
	if (sdev2)
		put_device(&sdev2->dev);
	return r;
}

static void __exit vib_exit(void)
{
	unregister_reboot_notifier(&reboot_nb);
	if (have_buttons)
		input_unregister_handler(&buttons);
	input_unregister_device(in);
	hrtimer_cancel(&off_timer);
	free_irq(irq, &sdev);
	destroy_workqueue(wq);
	stop();
	put_device(&sdev->dev);
	put_device(&sdev2->dev);
}

module_init(vib_init);
module_exit(vib_exit);
MODULE_DESCRIPTION("Vibration motor of the HTC 10");
MODULE_LICENSE("GPL");
