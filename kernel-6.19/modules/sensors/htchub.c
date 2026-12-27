// SPDX-License-Identifier: GPL-2.0-only
/*
 * HTC 10 sensor hub: motion and light sensors for mainline Linux.
 *
 * HTC did not connect these sensors to Qualcomm's sensor processor but to a small controller of its own ("CwMcu",
 * SPI on gpio45-48). It runs HTC's program from its own flash. This driver only wakes it, switches the sensors on and
 * reads values; the protocol is from HTC's GPL driver drivers/staging/iio/sensors/CwMcuSensor*.c (kernel 3.18).
 *
 * On purpose NOT here: the controller's boot loader, flash, crash and dump commands. hub_write() refuses every register
 * that is not in its short list, and the boot-mode line is only ever driven low (normal program).
 *
 * The sensors switch off by themselves when nobody has read them for a while.
 */
#include <linux/delay.h>
#include <linux/gpio/consumer.h>
#include <linux/iio/iio.h>
#include <linux/jiffies.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/of_platform.h>
#include <linux/platform_device.h>
#include <linux/slab.h>
#include <linux/soc/qcom/smd-rpm.h>
#include <linux/spi/spi.h>
#include <linux/unaligned.h>
#include <linux/workqueue.h>

/* registers (names as in HTC's CwMcuSensor.h) */
#define REG_ENABLE		0x01	/* bit 0 acceleration, bit 3 light */
#define REG_INT_ST1		0x08
#define REG_INT_ST2		0x09	/* bit 5: program has started */
#define REG_INT_ST_ALL		0x0f
#define REG_FW_VERSION		0x10
#define REG_REBOOT_MODE		0x13	/* only in the report mode, only "start normally" */
#define REG_FW_INFO		0x15
#define REG_DISPLAY_STATE	0x16
#define REG_ERR_ST		0x1f
#define REG_READ_ACC		0x20
#define REG_READ_LIGHT		0x23
#define REG_ACC_HW_ID		0x63
#define REG_ACC_RATE		0x66
#define REG_ACC_CAL		0x68
#define REG_LIGHT_STATUS	0x90
#define REG_LIGHT_CAL		0x98
#define REG_LIGHT_LEVELS	0x99
#define REG_CPU_STATUS		0xd1

#define ST2_BOOTED		BIT(5)
#define EN_ACC			BIT(0)
#define EN_LIGHT		BIT(3)
#define LIGHT_POLLING		BIT(5)
#define RATE_10HZ		5
#define RATE_NONE		0

#define FRAME_EXTRA		32	/* room for the answer to arrive in */
#define FRAME_TRIES		3
#define MAX_DATA		40
#define SPI_HZ			960000	/* HTC: 1 MHz; the next clock step here would be 4.8 MHz */

#define START_NORMALLY		0x77665500

/* The controller speaks the same frames in its normal program and in its crash report mode, with other marks. */
struct hub_marks { u8 read, write, ack[2]; };
static const struct hub_marks normal = { 0x55, 0xaa, { 0x5a, 0xa5 } };
static const struct hub_marks report = { 0x33, 0xcc, { 0x3c, 0xc3 } };

#define LIGHT_GOLD		0x03fa	/* HTC's reference phone */
#define LUX_N			85
#define LUX_D			100

#define IDLE_MS			4000

static bool verbose;
module_param(verbose, bool, 0644);
static bool faulty_ok;
module_param(faulty_ok, bool, 0444);
MODULE_PARM_DESC(faulty_ok, "stay loaded when the hub does not answer (for tests)");

struct hub {
	struct spi_device *spi;
	struct gpio_desc *reset, *mode, *wake, *status;
	struct mutex lock;		/* everything below and the bus */
	struct delayed_work idle;
	u8 enabled;
	unsigned long used_acc, used_light;
	bool ready;
	unsigned int errors, resets;
	unsigned long last_reset;
	u8 tx[MAX_DATA + FRAME_EXTRA] ____cacheline_aligned;
	u8 rx[(MAX_DATA + FRAME_EXTRA) * FRAME_TRIES] ____cacheline_aligned;
};

/* ---- one command and its answer ---- */

static u8 hub_sum(const u8 *data, int len)
{
	u8 sum = 0xff;

	while (len--)
		sum ^= *data++;
	return sum;
}

static int hub_xfer(struct hub *hub, const u8 *tx, u8 *rx, int len)
{
	struct spi_transfer t = { .tx_buf = tx, .rx_buf = rx, .len = len, .bits_per_word = 8, .speed_hz = SPI_HZ };

	return spi_sync_transfer(hub->spi, &t, 1);
}

/* Sends the frame in hub->tx and looks for the mark in what comes back; want = bytes of data that must follow. */
static int hub_talk(struct hub *hub, const struct hub_marks *m, int len, int want, u8 *out)
{
	int part = len + FRAME_EXTRA, got = 0, try, i, ret;

	memset(hub->rx, 0, sizeof(hub->rx));
	for (try = 0; try < FRAME_TRIES; try++) {
		ret = hub_xfer(hub, try ? NULL : hub->tx, hub->rx + got, part);
		if (ret)
			return ret;
		got += part;
		for (i = want ? 4 : 0; i + 2 + (want ? want + 1 : 0) <= got; i++) {
			if (hub->rx[i] != m->ack[0] || hub->rx[i + 1] != m->ack[1])
				continue;
			if (!want)
				return 0;
			if (hub_sum(hub->rx + i + 2, want) != hub->rx[i + 2 + want])
				continue;
			memcpy(out, hub->rx + i + 2, want);
			return 0;
		}
	}
	return -EIO;
}

static int hub_head(struct hub *hub, u8 kind, u8 reg, int len)
{
	if (len < 1 || len > MAX_DATA)
		return -EINVAL;
	memset(hub->tx, 0, sizeof(hub->tx));
	hub->tx[0] = kind;
	hub->tx[1] = reg;
	hub->tx[2] = len;
	hub->tx[3] = hub_sum(hub->tx, 3);
	return 0;
}

static void hub_wake(struct hub *hub, bool on)
{
	if (on) {
		gpiod_set_value(hub->wake, 1);
		gpiod_set_value(hub->wake, 0);
		udelay(10);
		gpiod_set_value(hub->wake, 1);
		udelay(10);
		gpiod_set_value(hub->wake, 0);
		usleep_range(500, 600);
	} else {
		gpiod_set_value(hub->wake, 1);
	}
}

static int hub_read(struct hub *hub, u8 reg, u8 *data, int len)
{
	int ret = -EIO, try;

	for (try = 0; try < 3; try++) {
		ret = hub_head(hub, normal.read, reg, len);
		if (!ret)
			ret = hub_talk(hub, &normal, len, len, data);
		if (!ret)
			return 0;
		hub->errors++;
		hub_wake(hub, true);
	}
	return ret;
}

static int hub_write(struct hub *hub, u8 reg, const u8 *data, int len)
{
	int ret = -EIO, try;

	switch (reg) {		/* the only registers this driver may write */
	case REG_ENABLE: case REG_INT_ST1: case REG_INT_ST2: case REG_ERR_ST:
	case REG_DISPLAY_STATE: case REG_ACC_RATE: case REG_ACC_CAL:
	case REG_LIGHT_STATUS: case REG_LIGHT_CAL: case REG_LIGHT_LEVELS: case REG_CPU_STATUS:
		break;
	default:
		return -EPERM;
	}
	if (len > 32)
		return -EINVAL;
	for (try = 0; try < 3; try++) {
		ret = hub_head(hub, normal.write, reg, len);
		if (ret)
			return ret;
		memcpy(hub->tx + 4, data, len);
		hub->tx[4 + len] = hub_sum(data, len);
		ret = hub_talk(hub, &normal, len, 0, NULL);
		if (!ret)
			return 0;
		hub->errors++;
		hub_wake(hub, true);
	}
	return ret;
}

/*
 * After losing its power (or after a crash) the controller waits in its report mode, status line high, for somebody to
 * collect a crash report. HTC's driver then tells it to start normally and resets it; so does this. The word is kept in
 * a memory register of the controller, not in its flash.
 */
static int hub_leave_report(struct hub *hub)
{
	u8 word[4], back[4] = { };
	int ret;

	put_unaligned_le32(START_NORMALLY, word);
	ret = hub_head(hub, report.write, REG_REBOOT_MODE, 4);
	if (ret)
		return ret;
	memcpy(hub->tx + 4, word, 4);
	hub->tx[8] = hub_sum(word, 4);
	ret = hub_talk(hub, &report, 4, 0, NULL);
	if (!ret)
		ret = hub_head(hub, report.read, REG_REBOOT_MODE, 4);
	if (!ret)
		ret = hub_talk(hub, &report, 4, 4, back);
	dev_info(&hub->spi->dev, "was in its report mode, told to start normally: %d, reads back %*ph\n", ret, 4, back);
	if (!ret && memcmp(word, back, 4))
		ret = -EIO;
	return ret;
}

static int hub_write1(struct hub *hub, u8 reg, u8 value)
{
	return hub_write(hub, reg, &value, 1);
}

/* ---- power and start ---- */

static int hub_power(void)
{
	struct { __le32 key, nbytes, value; } req[] = {
		{ cpu_to_le32(0x6e657773 /* "swen" */), cpu_to_le32(4), cpu_to_le32(1) },
		{ cpu_to_le32(0x00007675 /* "uv" */), cpu_to_le32(4), cpu_to_le32(2850000) },
	};
	struct device_node *np = of_find_compatible_node(NULL, NULL, "qcom,rpm-pm8994-regulators");
	struct platform_device *pdev = np ? of_find_device_by_node(np) : NULL;
	struct qcom_smd_rpm *rpm;
	int ret = -ENODEV;

	of_node_put(np);
	if (!pdev)
		return ret;
	rpm = pdev->dev.parent ? dev_get_drvdata(pdev->dev.parent) : NULL;
	if (rpm) {
		/* As with HTC's kernel: l19 = 2.85 V for the sensors, lvs2 = 1.8 V for their data lines, both always on. */
		ret = qcom_rpm_smd_write(rpm, QCOM_SMD_RPM_ACTIVE_STATE, QCOM_SMD_RPM_LDOA, 19, req, sizeof(req));
		if (!ret)
			ret = qcom_rpm_smd_write(rpm, QCOM_SMD_RPM_ACTIVE_STATE, QCOM_SMD_RPM_VSA, 2, req, sizeof(req[0]));
	}
	put_device(&pdev->dev);
	return ret;
}

static int hub_calibrate(struct hub *hub)
{
	static const u16 levels[] = { 5, 16, 23, 91, 421, 2832, 5379, 8194, 11721, 65535 };
	struct device_node *np = of_find_node_by_path("/calibration_data");
	u8 cal[4], buf[2 * ARRAY_SIZE(levels)];
	u16 light = LIGHT_GOLD;
	int i, ret;

	/* Values HTC measured in the factory; the boot loader hands them over. */
	if (np && !of_property_read_u8_array(np, "gs_flash", cal, 4) && cal[3] == 0x67) {
		u8 xyz[3] = { cal[2], cal[1], cal[0] };

		ret = hub_write(hub, REG_ACC_CAL, xyz, 3);
		if (ret)
			goto out;
	}
	if (np && !of_property_read_u8_array(np, "als_flash", cal, 4) && cal[3] == 0x6d && cal[2] == 0xa5)
		light = cal[0] | cal[1] << 8;
	put_unaligned_le16(LIGHT_GOLD, buf);
	put_unaligned_le16(light, buf + 2);
	ret = hub_write(hub, REG_LIGHT_CAL, buf, 4);
	if (ret)
		goto out;
	for (i = 0; i < ARRAY_SIZE(levels); i++)
		put_unaligned_le16(levels[i], buf + 2 * i);
	ret = hub_write(hub, REG_LIGHT_LEVELS, buf, sizeof(buf));
out:
	of_node_put(np);
	return ret;
}

static int hub_start(struct hub *hub)
{
	struct device *dev = &hub->spi->dev;
	u8 st[6], ver[6], info[6], id = 0;
	int ret, i, again = 0;

	hub->ready = false;
	hub->enabled = 0;
	hub->last_reset = jiffies;
	hub->resets++;
restart:
	gpiod_direction_output(hub->mode, 0);	/* low = its normal program; never anything else */
	gpiod_direction_output(hub->reset, 0);
	usleep_range(10000, 15000);
	gpiod_direction_input(hub->reset);
	msleep(550);				/* HTC: "HUB need at least 500ms to be ready" */

	if (gpiod_get_value(hub->status) && !again++) {
		ret = hub_leave_report(hub);
		if (!ret)
			goto restart;
	}

	hub_wake(hub, true);
	for (i = 0; i < 10; i++) {
		ret = hub_read(hub, REG_INT_ST_ALL, st, sizeof(st));
		if (!ret && (st[1] & ST2_BOOTED))
			break;
		msleep(100);
	}
	if (ret) {
		dev_err(dev, "no answer: %d (status line %d)\n", ret, gpiod_get_value(hub->status));
		dev_info(dev, "last bytes: %*ph\n", 48, hub->rx);
		goto out;
	}
	if (verbose || !(st[1] & ST2_BOOTED))
		dev_info(dev, "status %*ph\n", 6, st);
	hub_write1(hub, REG_INT_ST2, ST2_BOOTED);
	ret = hub_read(hub, REG_FW_VERSION, ver, sizeof(ver));
	if (!ret)
		ret = hub_read(hub, REG_FW_INFO, info, sizeof(info));
	if (!ret)
		ret = hub_read(hub, REG_ACC_HW_ID, &id, 1);
	if (!ret)
		ret = hub_calibrate(hub);
	if (!ret)
		ret = hub_write1(hub, REG_CPU_STATUS, 1);
	if (!ret)
		ret = hub_write1(hub, REG_DISPLAY_STATE, 1);
	if (ret) {
		dev_err(dev, "start failed: %d\n", ret);
		goto out;
	}
	hub->ready = true;
	dev_info(dev, "ready: program %*ph, build %u, motion sensor %u\n", 6, ver, info[0] << 8 | info[1], id);
out:
	hub_wake(hub, false);
	return ret;
}

/* ---- values ---- */

static int hub_enable(struct hub *hub, u8 bits)
{
	u8 was = hub->enabled;
	int ret = 0;

	if (was == bits)
		return 0;
	ret = hub_write1(hub, REG_ENABLE, bits);
	if (!ret && ((was ^ bits) & EN_ACC))
		ret = hub_write1(hub, REG_ACC_RATE, bits & EN_ACC ? RATE_10HZ : RATE_NONE);
	if (!ret && (bits & ~was & EN_LIGHT))
		ret = hub_write1(hub, REG_LIGHT_STATUS, LIGHT_POLLING);
	if (!ret)
		hub->enabled = bits;
	if (verbose)
		dev_info(&hub->spi->dev, "sensors on: %#x -> %#x: %d\n", was, bits, ret);
	return ret;
}

static int hub_value(struct hub *hub, u8 bit, u8 reg, u8 *data, int len)
{
	bool fresh;
	int ret;

	mutex_lock(&hub->lock);
	if (!hub->ready) {
		ret = -EIO;
		if (time_after(jiffies, hub->last_reset + 30 * HZ))	/* it may have got stuck: start it again */
			ret = hub_start(hub);
		if (ret)
			goto out;
	}
	hub_wake(hub, true);
	fresh = !(hub->enabled & bit);
	ret = hub_enable(hub, hub->enabled | bit);
	if (!ret && fresh)
		msleep(bit == EN_ACC ? 150 : 300);	/* the first value after switching on */
	if (!ret)
		ret = hub_read(hub, reg, data, len);
	hub_wake(hub, false);
	if (ret) {
		dev_err_ratelimited(&hub->spi->dev, "reading failed: %d\n", ret);
		hub->ready = false;
	}
	if (bit == EN_ACC)
		hub->used_acc = jiffies;
	else
		hub->used_light = jiffies;
	mod_delayed_work(system_wq, &hub->idle, msecs_to_jiffies(IDLE_MS));
out:
	mutex_unlock(&hub->lock);
	return ret;
}

static void hub_idle(struct work_struct *work)
{
	struct hub *hub = container_of(work, struct hub, idle.work);
	unsigned long wait = msecs_to_jiffies(IDLE_MS - 100);
	u8 bits;

	mutex_lock(&hub->lock);
	bits = hub->enabled;
	if ((bits & EN_ACC) && time_after(jiffies, hub->used_acc + wait))
		bits &= ~EN_ACC;
	if ((bits & EN_LIGHT) && time_after(jiffies, hub->used_light + wait))
		bits &= ~EN_LIGHT;
	if (hub->ready && bits != hub->enabled) {
		hub_wake(hub, true);
		if (hub_enable(hub, bits))
			hub->ready = false;
		hub_wake(hub, false);
	}
	if (hub->ready && hub->enabled)
		mod_delayed_work(system_wq, &hub->idle, msecs_to_jiffies(IDLE_MS));
	mutex_unlock(&hub->lock);
}

/* ---- the two devices Linux sees ---- */

struct hub_iio {
	struct hub *hub;
	unsigned long when;
	bool valid;
	s16 xyz[3];
};

/*
 * The hub gives Android's axes: x to the right, y up along the screen, z out of it, and the direction pointing away from
 * the ground is positive. The programs behind IIO count x and y the other way round.
 */
static const struct iio_mount_matrix acc_mount = { .rotation = { "-1", "0", "0", "0", "-1", "0", "0", "0", "1" } };

static const struct iio_mount_matrix *acc_get_mount(const struct iio_dev *iio, const struct iio_chan_spec *chan)
{
	return &acc_mount;
}

static const struct iio_chan_spec_ext_info acc_ext[] = {
	IIO_MOUNT_MATRIX(IIO_SHARED_BY_TYPE, acc_get_mount),
	{ }
};

#define ACC(i, a) { .type = IIO_ACCEL, .modified = 1, .channel2 = IIO_MOD_##a, .address = i, \
	.info_mask_separate = BIT(IIO_CHAN_INFO_RAW), .info_mask_shared_by_type = BIT(IIO_CHAN_INFO_SCALE), .ext_info = acc_ext }

static const struct iio_chan_spec acc_channels[] = { ACC(0, X), ACC(1, Y), ACC(2, Z) };

static int acc_read_raw(struct iio_dev *iio, struct iio_chan_spec const *chan, int *val, int *val2, long mask)
{
	struct hub_iio *p = iio_priv(iio);
	u8 data[6];
	int ret, i;

	if (mask == IIO_CHAN_INFO_SCALE) {
		*val = 0;
		*val2 = 10000;		/* 0.01 m/s2 */
		return IIO_VAL_INT_PLUS_MICRO;
	}
	if (mask != IIO_CHAN_INFO_RAW)
		return -EINVAL;
	/* x, y and z are asked for one after the other: take them from one measurement */
	if (!p->valid || chan->address == 0 || time_after(jiffies, p->when + HZ / 20)) {
		ret = hub_value(p->hub, EN_ACC, REG_READ_ACC, data, sizeof(data));
		if (ret)
			return ret;
		for (i = 0; i < 3; i++)
			p->xyz[i] = get_unaligned_le16(data + 2 * i);
		p->when = jiffies;
		p->valid = true;
	}
	*val = p->xyz[chan->address];
	return IIO_VAL_INT;
}

static const struct iio_info acc_info = { .read_raw = acc_read_raw };

static const struct iio_chan_spec light_channels[] = {
	{ .type = IIO_LIGHT, .info_mask_separate = BIT(IIO_CHAN_INFO_PROCESSED) | BIT(IIO_CHAN_INFO_RAW) },
};

static int light_read_raw(struct iio_dev *iio, struct iio_chan_spec const *chan, int *val, int *val2, long mask)
{
	struct hub_iio *p = iio_priv(iio);
	u8 data[6];
	int ret, adc;

	ret = hub_value(p->hub, EN_LIGHT, REG_READ_LIGHT, data, sizeof(data));
	if (ret)
		return ret;
	if (verbose)
		dev_info(&p->hub->spi->dev, "light %*ph\n", 6, data);
	adc = get_unaligned_le16(data + 1);
	if (mask == IIO_CHAN_INFO_RAW) {
		*val = adc;
		return IIO_VAL_INT;
	}
	if (mask != IIO_CHAN_INFO_PROCESSED)
		return -EINVAL;
	*val = adc * LUX_N / LUX_D;
	*val2 = adc * LUX_N % LUX_D * (1000000 / LUX_D);
	return IIO_VAL_INT_PLUS_MICRO;
}

static const struct iio_info light_info = { .read_raw = light_read_raw };

static int hub_iio(struct hub *hub, const char *name, const struct iio_info *info,
		   const struct iio_chan_spec *channels, int num)
{
	struct iio_dev *iio = devm_iio_device_alloc(&hub->spi->dev, sizeof(struct hub_iio));

	if (!iio)
		return -ENOMEM;
	((struct hub_iio *)iio_priv(iio))->hub = hub;
	iio->name = name;
	iio->info = info;
	iio->channels = channels;
	iio->num_channels = num;
	iio->modes = INDIO_DIRECT_MODE;
	return devm_iio_device_register(&hub->spi->dev, iio);
}

static ssize_t state_show(struct device *dev, struct device_attribute *attr, char *buf)
{
	struct hub *hub = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%s, sensors on %#x, errors %u, starts %u\n", hub->ready ? "ready" : "not ready",
			  hub->enabled, hub->errors, hub->resets);
}
static DEVICE_ATTR_RO(state);
static struct attribute *hub_attrs[] = { &dev_attr_state.attr, NULL };
ATTRIBUTE_GROUPS(hub);

static void hub_stop(void *data)
{
	struct hub *hub = data;

	cancel_delayed_work_sync(&hub->idle);
	mutex_lock(&hub->lock);
	if (hub->ready && hub->enabled) {
		hub_wake(hub, true);
		hub_enable(hub, 0);
		hub_wake(hub, false);
	}
	mutex_unlock(&hub->lock);
}

static int hub_probe(struct spi_device *spi)
{
	struct device *dev = &spi->dev;
	struct hub *hub = devm_kzalloc(dev, sizeof(*hub), GFP_KERNEL);
	int ret;

	if (!hub)
		return -ENOMEM;
	hub->spi = spi;
	spi_set_drvdata(spi, hub);
	ret = devm_mutex_init(dev, &hub->lock);
	if (ret)
		return ret;
	INIT_DELAYED_WORK(&hub->idle, hub_idle);

	spi->bits_per_word = 8;
	spi->mode = SPI_MODE_0;
	spi->max_speed_hz = SPI_HZ;
	ret = spi_setup(spi);
	if (ret)
		return dev_err_probe(dev, ret, "data line\n");

	ret = hub_power();
	if (ret)
		return dev_err_probe(dev, ret, "power lines\n");
	msleep(20);

	hub->mode = devm_gpiod_get(dev, "mode", GPIOD_OUT_LOW);
	if (IS_ERR(hub->mode))
		return dev_err_probe(dev, PTR_ERR(hub->mode), "mode line\n");
	hub->wake = devm_gpiod_get(dev, "wake", GPIOD_OUT_LOW);
	if (IS_ERR(hub->wake))
		return dev_err_probe(dev, PTR_ERR(hub->wake), "wake line\n");
	hub->status = devm_gpiod_get(dev, "status", GPIOD_IN);
	if (IS_ERR(hub->status))
		return dev_err_probe(dev, PTR_ERR(hub->status), "status line\n");
	hub->reset = devm_gpiod_get(dev, "reset", GPIOD_ASIS);
	if (IS_ERR(hub->reset))
		return dev_err_probe(dev, PTR_ERR(hub->reset), "reset line\n");

	mutex_lock(&hub->lock);
	ret = hub_start(hub);
	mutex_unlock(&hub->lock);
	if (ret && !faulty_ok)
		return ret;
	ret = devm_add_action_or_reset(dev, hub_stop, hub);
	if (ret)
		return ret;
	ret = hub_iio(hub, "htc-hub-accel", &acc_info, acc_channels, ARRAY_SIZE(acc_channels));
	if (!ret)
		ret = hub_iio(hub, "htc-hub-light", &light_info, light_channels, ARRAY_SIZE(light_channels));
	return ret;
}

static const struct of_device_id hub_of[] = { { .compatible = "htc,pme-sensor-hub" }, { } };
MODULE_DEVICE_TABLE(of, hub_of);
static const struct spi_device_id hub_id[] = { { "pme-sensor-hub" }, { } };
MODULE_DEVICE_TABLE(spi, hub_id);

static struct spi_driver hub_driver = {
	.driver = { .name = "htchub", .of_match_table = hub_of, .dev_groups = hub_groups },
	.probe = hub_probe,
	.id_table = hub_id,
};
module_spi_driver(hub_driver);
MODULE_DESCRIPTION("HTC 10 sensor hub (motion, light)");
MODULE_LICENSE("GPL");
