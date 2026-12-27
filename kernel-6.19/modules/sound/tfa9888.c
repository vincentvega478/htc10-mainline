// SPDX-License-Identifier: GPL-2.0-only
/*
 * HTC 10 speaker amplifier (NXP TFA9888) for Linux 6.19.
 *
 * New, small outer part around the unchanged NXP/HTC code in tfa/, which starts the
 * amplifier's own processor with the speaker protection from the container file.
 * Playback only. The factory calibration is required and is never written.
 */
#include <linux/delay.h>
#include <linux/firmware.h>
#include <linux/gpio/consumer.h>
#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/regmap.h>
#include <linux/workqueue.h>
#include <sound/pcm_params.h>
#include <sound/soc.h>

#include "config.h"
#include "tfa98xx_tfafieldnames.h"
#include "tfa_internal.h"
#include "tfa.h"
#include "tfa_service.h"
#include "tfa_container.h"

#define I2C_RETRIES	10
#define START_TRIES	10

static char *profile = "music";
module_param(profile, charp, 0444);
MODULE_PARM_DESC(profile, "Profile of the container file used for playback");

static int verbose;
module_param(verbose, int, 0444);

struct htc_tfa {
	struct device *dev;
	struct i2c_client *i2c;
	struct regmap *regmap;
	struct delayed_work start_work;
	struct mutex lock;		/* one start/stop at a time */
	void *container;
	int profile;
	int tries;
	bool ready, wanted, running;
	bool warm;			/* the amplifier's processor has been started once */
};

static struct htc_tfa *amp;	/* the NXP code knows devices by number; there is one */

enum Tfa98xx_Error tfa98xx_write_register16(Tfa98xx_handle_t handle, unsigned char reg,
					    unsigned short value)
{
	int i, ret = -ENODEV;

	for (i = 0; amp && i < I2C_RETRIES; i++) {
		ret = regmap_write(amp->regmap, reg, value);
		if (!ret)
			return Tfa98xx_Error_Ok;
		msleep(5);
	}
	pr_err("tfa9888: write of register 0x%02x failed: %d\n", reg, ret);
	return Tfa98xx_Error_Fail;
}

enum Tfa98xx_Error tfa98xx_read_register16(Tfa98xx_handle_t handle, unsigned char reg,
					   unsigned short *value)
{
	unsigned int v;
	int i, ret = -ENODEV;

	for (i = 0; amp && i < I2C_RETRIES; i++) {
		ret = regmap_read(amp->regmap, reg, &v);
		if (!ret) {
			*value = v;
			return Tfa98xx_Error_Ok;
		}
		msleep(5);
	}
	pr_err("tfa9888: read of register 0x%02x failed: %d\n", reg, ret);
	return Tfa98xx_Error_Fail;
}

enum Tfa98xx_Error tfa98xx_read_data(Tfa98xx_handle_t handle, unsigned char reg, int len,
				     unsigned char value[])
{
	struct i2c_msg msgs[] = {
		{ .addr = amp->i2c->addr, .len = 1, .buf = &reg },
		{ .addr = amp->i2c->addr, .flags = I2C_M_RD, .len = len, .buf = value },
	};
	int i;

	for (i = 0; i < I2C_RETRIES; i++) {
		if (i2c_transfer(amp->i2c->adapter, msgs, 2) == 2)
			return Tfa98xx_Error_Ok;
		msleep(5);
	}
	return Tfa98xx_Error_Fail;
}

enum Tfa98xx_Error tfa98xx_write_raw(Tfa98xx_handle_t handle, int len, const unsigned char data[])
{
	int i, ret = 0;

	for (i = 0; i < I2C_RETRIES; i++) {
		ret = i2c_master_send(amp->i2c, data, len);
		if (ret == len)
			return Tfa98xx_Error_Ok;
		msleep(5);
	}
	pr_err("tfa9888: write of %d bytes failed: %d\n", len, ret);
	return Tfa98xx_Error_Fail;
}

void tfa98xx_deferred_calibration_status(Tfa98xx_handle_t handle, int done)
{
}

/* The amplifier needs the bus clock, which runs once the sound processor has opened the port. */
static void htc_tfa_start_work(struct work_struct *work)
{
	struct htc_tfa *t = container_of(work, struct htc_tfa, start_work.work);
	int vstep[4] = { 0, 0, 0, 0 };
	ktime_t begin = ktime_get();
	int ret, i;

	mutex_lock(&t->lock);
	if (!t->wanted || t->running)
		goto out;
	if (!t->warm) {
		/* Cold: it shows no clock until it is powered, and only starts after this reset. */
		usleep_range(2000, 2200);
		tfa_reset();
	} else {
		for (i = 0; i < 20 && TFA_GET_BF(0, NOCLK); i++)
			usleep_range(1000, 1200);
	}
	ret = tfa_start(t->profile, vstep);
	if (ret == tfa_error_ok) {
		t->running = true;
		t->warm = true;
		dev_info(t->dev, "started, profile %s, %lld ms, state %d\n",
			 tfaContProfileName(0, t->profile), ktime_ms_delta(ktime_get(), begin),
			 TFA_GET_BF(0, MANSTATE));
	} else {
		dev_err(t->dev, "start failed: %d (try %d, state %d)\n", ret, t->tries + 1,
			TFA_GET_BF(0, MANSTATE));
		t->warm = false;
		if (++t->tries < START_TRIES)
			schedule_delayed_work(&t->start_work, msecs_to_jiffies(10));
	}
out:
	mutex_unlock(&t->lock);
}

static int htc_tfa_prepare(struct snd_pcm_substream *substream, struct snd_soc_dai *dai)
{
	struct htc_tfa *t = snd_soc_component_get_drvdata(dai->component);

	if (!t->ready)
		return -ENODEV;
	mutex_lock(&t->lock);
	t->wanted = true;
	t->tries = 0;
	mutex_unlock(&t->lock);
	mod_delayed_work(system_wq, &t->start_work, 0);
	return 0;
}

static void htc_tfa_shutdown(struct snd_pcm_substream *substream, struct snd_soc_dai *dai)
{
	struct htc_tfa *t = snd_soc_component_get_drvdata(dai->component);

	mutex_lock(&t->lock);
	t->wanted = false;
	if (t->ready)
		tfa_stop();
	t->running = false;
	mutex_unlock(&t->lock);
	cancel_delayed_work_sync(&t->start_work);
}

static int htc_tfa_set_fmt(struct snd_soc_dai *dai, unsigned int fmt)
{
	if ((fmt & SND_SOC_DAIFMT_FORMAT_MASK) != SND_SOC_DAIFMT_I2S ||
	    (fmt & SND_SOC_DAIFMT_CLOCK_PROVIDER_MASK) != SND_SOC_DAIFMT_CBC_CFC)
		return -EINVAL;
	return 0;
}

static const struct snd_soc_dai_ops htc_tfa_dai_ops = {
	.prepare = htc_tfa_prepare,
	.shutdown = htc_tfa_shutdown,
	.set_fmt = htc_tfa_set_fmt,
};

static struct snd_soc_dai_driver htc_tfa_dai = {
	.name = "tfa9888-aif",
	.playback = {
		.stream_name = "Speaker Playback",
		.channels_min = 2,
		.channels_max = 2,
		.rates = SNDRV_PCM_RATE_48000,
		.formats = SNDRV_PCM_FMTBIT_S24_LE,
	},
	.ops = &htc_tfa_dai_ops,
};

static const struct snd_soc_dapm_widget htc_tfa_widgets[] = {
	SND_SOC_DAPM_OUTPUT("SPK OUT"),
};

static const struct snd_soc_dapm_route htc_tfa_routes[] = {
	{ "SPK OUT", NULL, "Speaker Playback" },
};

static const struct snd_soc_component_driver htc_tfa_component = {
	.dapm_widgets = htc_tfa_widgets,
	.num_dapm_widgets = ARRAY_SIZE(htc_tfa_widgets),
	.dapm_routes = htc_tfa_routes,
	.num_dapm_routes = ARRAY_SIZE(htc_tfa_routes),
	.endianness = 1,
};

static const struct regmap_config htc_tfa_regmap = {
	.reg_bits = 8,
	.val_bits = 16,
	.max_register = TFA98XX_MAX_REGISTER,
};

static int htc_tfa_load(struct htc_tfa *t, bool n1b)
{
	const char *name = n1b ? "tfa98xx_n1b.cnt" : "tfa98xx.cnt";
	const struct firmware *fw;
	int ret, i, dev, count;
	u8 slave;

	ret = request_firmware(&fw, name, t->dev);
	if (ret)
		return dev_err_probe(t->dev, ret, "no %s\n", name);
	t->container = devm_kmemdup(t->dev, fw->data, fw->size, GFP_KERNEL);
	i = fw->size;
	release_firmware(fw);
	if (!t->container)
		return -ENOMEM;
	if (tfa_load_cnt(t->container, i) != tfa_error_ok)
		return dev_err_probe(t->dev, -EINVAL, "%s is not usable\n", name);
	if (tfa98xx_cnt_max_device() != 1 || tfaContGetSlave(0, &slave) || slave != t->i2c->addr)
		return dev_err_probe(t->dev, -EINVAL, "%s is for another amplifier\n", name);
	if (tfa_probe(t->i2c->addr << 1, &dev) != Tfa98xx_Error_Ok)
		return dev_err_probe(t->dev, -EIO, "amplifier not recognised\n");

	count = tfaContMaxProfile(0);
	t->profile = -1;
	for (i = 0; i < count; i++) {
		dev_info(t->dev, "profile %d: %s, %u Hz\n", i, tfaContProfileName(0, i),
			 tfa98xx_get_profile_sr(0, i));
		if (!strcmp(tfaContProfileName(0, i), profile))
			t->profile = i;
	}
	if (t->profile < 0)
		return dev_err_probe(t->dev, -EINVAL, "no profile %s\n", profile);
	return 0;
}

static int htc_tfa_probe(struct i2c_client *i2c)
{
	struct device *dev = &i2c->dev;
	struct gpio_desc *reset;
	struct htc_tfa *t;
	unsigned int rev, mtp;
	int ret;

	if (amp)
		return -EBUSY;
	t = devm_kzalloc(dev, sizeof(*t), GFP_KERNEL);
	if (!t)
		return -ENOMEM;
	t->dev = dev;
	t->i2c = i2c;
	mutex_init(&t->lock);
	INIT_DELAYED_WORK(&t->start_work, htc_tfa_start_work);
	i2c_set_clientdata(i2c, t);
	t->regmap = devm_regmap_init_i2c(i2c, &htc_tfa_regmap);
	if (IS_ERR(t->regmap))
		return PTR_ERR(t->regmap);

	reset = devm_gpiod_get(dev, "reset", GPIOD_OUT_HIGH);
	if (IS_ERR(reset))
		return dev_err_probe(dev, PTR_ERR(reset), "no reset pin\n");
	usleep_range(1000, 2000);
	gpiod_set_value_cansleep(reset, 0);
	usleep_range(5000, 6000);

	ret = regmap_read(t->regmap, 0x03, &rev);
	if (ret)
		return dev_err_probe(dev, ret, "amplifier does not answer\n");
	if ((rev & 0xff) != 0x88)
		return dev_err_probe(dev, -ENODEV, "not a TFA9888: 0x%04x\n", rev);

	amp = t;
	tfa_verbose(verbose);
	ret = htc_tfa_load(t, rev == 0x3b88);
	if (ret)
		goto err;

	/* Without the factory calibration the amplifier would calibrate and store it for good. */
	ret = regmap_read(t->regmap, 0xf0, &mtp);
	if (ret)
		goto err;
	dev_info(dev, "TFA9888 revision 0x%04x, permanent memory 0x%04x, calibrated %d\n", rev, mtp,
		 (int)TFA_GET_BF(0, MTPEX));
	if (TFA_GET_BF(0, MTPEX) != 1) {
		ret = dev_err_probe(dev, -EPERM, "no factory calibration, not used\n");
		goto err;
	}
	t->ready = true;
	ret = devm_snd_soc_register_component(dev, &htc_tfa_component, &htc_tfa_dai, 1);
	if (!ret)
		return 0;
err:
	amp = NULL;
	return ret;
}

static void htc_tfa_remove(struct i2c_client *i2c)
{
	struct htc_tfa *t = i2c_get_clientdata(i2c);

	mutex_lock(&t->lock);
	t->ready = false;
	t->wanted = false;
	tfa_stop();
	mutex_unlock(&t->lock);
	cancel_delayed_work_sync(&t->start_work);
}

/* Read-only state for tests; 9 is "operating". */
static ssize_t status_show(struct device *dev, struct device_attribute *attr, char *buf)
{
	struct htc_tfa *t = dev_get_drvdata(dev);
	int n;

	mutex_lock(&t->lock);
	n = sysfs_emit(buf, "running %d state %d amplifier %d engaged %d clocks %d noclock %d speaker-error %d overheat %d undervoltage %d battery %d chip-temperature %d\n",
		       t->running, (int)TFA_GET_BF(0, MANSTATE), (int)TFA_GET_BF(0, AMPS), (int)TFA_GET_BF(0, SWS),
		       (int)TFA_GET_BF(0, CLKS), (int)TFA_GET_BF(0, NOCLK), (int)TFA_GET_BF(0, SPKS),
		       !(int)TFA_GET_BF(0, OTDS), !(int)TFA_GET_BF(0, UVDS),
		       (int)TFA_GET_BF(0, BATS), (int)TFA_GET_BF(0, TEMPS));
	mutex_unlock(&t->lock);
	return n;
}
static DEVICE_ATTR_RO(status);
static struct attribute *htc_tfa_attrs[] = { &dev_attr_status.attr, NULL };
ATTRIBUTE_GROUPS(htc_tfa);

static const struct of_device_id htc_tfa_match[] = {
	{ .compatible = "htc,pme-tfa9888" },
	{ }
};
MODULE_DEVICE_TABLE(of, htc_tfa_match);

static struct i2c_driver htc_tfa_driver = {
	.driver = { .name = "htc-tfa9888", .of_match_table = htc_tfa_match,
		    .dev_groups = htc_tfa_groups,
		    .suppress_bind_attrs = true },
	.probe = htc_tfa_probe,
	.remove = htc_tfa_remove,
};
module_i2c_driver(htc_tfa_driver);
MODULE_DESCRIPTION("HTC 10 speaker amplifier");
MODULE_LICENSE("GPL");
