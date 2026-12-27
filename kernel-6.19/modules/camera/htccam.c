// SPDX-License-Identifier: GPL-2.0-only
/*
 * Camera chips of the HTC 10: Sony IMX377 (back) and Samsung S5K4E6 (front), for the mainline
 * Qualcomm camera receiver (camss). Power-up order and register lists are HTC's (htccam-regs.h).
 */
#include <linux/clk.h>
#include <linux/delay.h>
#include <linux/gpio/consumer.h>
#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/of_platform.h>
#include <linux/platform_device.h>
#include <linux/pm_runtime.h>
#include <linux/regulator/consumer.h>
#include <media/v4l2-cci.h>
#include <media/v4l2-ctrls.h>
#include <media/v4l2-device.h>
#include <media/v4l2-event.h>
#include <media/v4l2-fwnode.h>
#include <media/v4l2-subdev.h>

struct cam_reg { u16 addr, val; u32 wait_us; };

#include "htccam-regs.h"

struct cam_mode {
	u32 width, height;
	u32 left, top, crop_w, crop_h;	/* the part of the chip this picture shows */
	u32 code;
	u32 line, frame;		/* whole line in pixels, whole frame in lines */
	u64 pixel_rate;
	u32 link;			/* index into the link frequencies */
	const struct cam_reg *regs;
	u32 num;
};
#define REGS(x) .regs = x, .num = ARRAY_SIZE(x)

struct cam;
struct cam_chip {
	const char *name;
	u32 id_reg;
	u64 id;
	bool wide;			/* registers hold 16 bits, not 8 */
	u32 width, height;
	const s64 *links;
	int num_links, lanes;
	const struct cam_mode *modes;
	int num_modes;
	const struct cam_reg *start, *stop;
	int num_start, num_stop;
	u32 frame_max, exp_margin, exp_min;
	u32 gain_min, gain_max, gain_def;
	int (*set_exposure)(struct cam *c, u32 frame, u32 lines);
	int (*set_gain)(struct cam *c, u32 gain);
	int (*set_frame)(struct cam *c, u32 frame);
	int (*set_pattern)(struct cam *c, u32 pattern);
	bool lens;			/* lens motor LC898214 with factory values in the module's memory */
};

static const char * const cam_supplies[] = { "vaf", "vdig", "vio", "vana" };

struct cam {
	struct v4l2_subdev sd;
	struct media_pad pad;
	struct device *dev;
	struct regmap *map;
	const struct cam_chip *chip;
	struct clk *mclk;
	struct regulator *supply[ARRAY_SIZE(cam_supplies)];
	struct gpio_descs *early, *late;
	struct gpio_desc *reset;
	struct v4l2_ctrl_handler ctrls;
	struct v4l2_ctrl *link, *rate, *hblank, *vblank, *exposure;
	const struct cam_mode *mode;
	struct i2c_client *lens;
	struct v4l2_ctrl *focus;
	s16 far, near;			/* lens positions for infinity and closest */
};
#define to_cam(s) container_of(s, struct cam, sd)

/* ---- Sony IMX377: exposure counts from the end of the frame ---- */

#define IMX377_SHR	CCI_REG16_LE(0x300b)
#define IMX377_APGC	CCI_REG16_LE(0x3009)
#define IMX377_VMAX	CCI_REG24_LE(0x30f7)
#define IMX377_HOLD	CCI_REG8(0x302d)

static int imx377_exposure(struct cam *c, u32 frame, u32 lines)
{
	return cci_write(c->map, IMX377_SHR, frame - lines, NULL);
}

static int imx377_gain(struct cam *c, u32 gain)
{
	/* 64 = 1x; the chip wants 2048 - 2048 / times */
	return cci_write(c->map, IMX377_APGC, 2048 - 2048 * 64 / gain, NULL);
}

static int imx377_frame(struct cam *c, u32 frame)
{
	return cci_write(c->map, IMX377_VMAX, frame, NULL);
}

static const s64 imx377_links[] = { 720000000, 576000000 };
static const struct cam_mode imx377_modes[] = {
	{ 4104, 3046, 0, 0, 4104, 3046, MEDIA_BUS_FMT_SRGGB10_1X10, 4800, 3200, 460800000, 1, REGS(imx377_4104x3046_10) },
	{ 4104, 2298, 0, 374, 4104, 2298, MEDIA_BUS_FMT_SRGGB10_1X10, 4800, 3200, 460800000, 1, REGS(imx377_4104x2298_10) },
	{ 2052, 1520, 0, 0, 4104, 3040, MEDIA_BUS_FMT_SRGGB10_1X10, 2400, 3200, 230400000, 1, REGS(imx377_2052x1520_10) },
	/* 12 bits: for raw pictures only, Nura's software cannot read them */
	{ 4104, 3046, 0, 0, 4104, 3046, MEDIA_BUS_FMT_SRGGB12_1X12, 5000, 3200, 480000000, 0, REGS(imx377_4104x3046_12) },
};

/* ---- Samsung S5K4E6 ---- */

static int s5k4e6_exposure(struct cam *c, u32 frame, u32 lines)
{
	return cci_write(c->map, CCI_REG16(0x0202), lines, NULL);
}

static int s5k4e6_gain(struct cam *c, u32 gain)
{
	int ret = 0;

	/* 32 = 1x; the second register is for red and blue, HTC always writes both. */
	cci_write(c->map, CCI_REG16(0x0204), gain, &ret);
	return cci_write(c->map, CCI_REG16(0x0220), gain, &ret);
}

static int s5k4e6_frame(struct cam *c, u32 frame)
{
	return cci_write(c->map, CCI_REG16(0x0340), frame, NULL);
}

static int s5k4e6_pattern(struct cam *c, u32 pattern)
{
	return cci_write(c->map, CCI_REG16(0x0600), pattern, NULL);
}

static const s64 s5k4e6_links[] = { 450000000 };
static const struct cam_mode s5k4e6_modes[] = {
	{ 2592, 1944, 0, 0, 2592, 1944, MEDIA_BUS_FMT_SGBRG10_1X10, 2920, 2040, 180000000, 0, REGS(s5k4e6_2592x1944_10) },
};

static const struct cam_chip chips[] = {
	{
		.name = "imx377", .id_reg = CCI_REG16(0x3044), .id = 0x32,
		.width = 4104, .height = 3046, .lanes = 4,
		.links = imx377_links, .num_links = ARRAY_SIZE(imx377_links),
		.modes = imx377_modes, .num_modes = ARRAY_SIZE(imx377_modes),
		.start = imx377_start, .num_start = ARRAY_SIZE(imx377_start),
		.stop = imx377_stop, .num_stop = ARRAY_SIZE(imx377_stop),
		.frame_max = 0xfff0, .exp_margin = 8, .exp_min = 4,
		.gain_min = 64, .gain_max = 1440, .gain_def = 128, .lens = true,
		.set_exposure = imx377_exposure, .set_gain = imx377_gain, .set_frame = imx377_frame,
	}, {
		.name = "s5k4e6", .id_reg = CCI_REG16(0x0000), .id = 0x4e60, .wide = true,
		.width = 2592, .height = 1944, .lanes = 2,
		.links = s5k4e6_links, .num_links = ARRAY_SIZE(s5k4e6_links),
		.modes = s5k4e6_modes, .num_modes = ARRAY_SIZE(s5k4e6_modes),
		.start = s5k4e6_start, .num_start = ARRAY_SIZE(s5k4e6_start),
		.stop = s5k4e6_stop, .num_stop = ARRAY_SIZE(s5k4e6_stop),
		.frame_max = 0xfff0, .exp_margin = 10, .exp_min = 4,
		.gain_min = 32, .gain_max = 512, .gain_def = 128,
		.set_exposure = s5k4e6_exposure, .set_gain = s5k4e6_gain, .set_frame = s5k4e6_frame,
		.set_pattern = s5k4e6_pattern,
	},
};

/* ---- power, in HTC's order ---- */

static void cam_gpios(struct gpio_descs *g, int on)
{
	int i;

	for (i = 0; g && i < g->ndescs; i++) {
		gpiod_set_value_cansleep(g->desc[on ? i : g->ndescs - 1 - i], on);
		usleep_range(1000, 1200);
	}
}

static int cam_supply(struct cam *c, int i, bool on)
{
	int ret;

	if (!c->supply[i])
		return 0;
	ret = on ? regulator_enable(c->supply[i]) : regulator_disable(c->supply[i]);
	if (ret)
		dev_err(c->dev, "%s %s: %d\n", cam_supplies[i], on ? "on" : "off", ret);
	usleep_range(1000, 1200);
	return ret;
}

static int cam_power_off(struct device *dev)
{
	struct cam *c = to_cam(dev_get_drvdata(dev));

	clk_disable_unprepare(c->mclk);
	gpiod_set_value_cansleep(c->reset, 1);
	usleep_range(1000, 1200);
	cam_supply(c, 3, false);
	cam_gpios(c->late, 0);
	cam_supply(c, 2, false);
	cam_supply(c, 1, false);
	cam_supply(c, 0, false);
	cam_gpios(c->early, 0);
	return 0;
}

static int cam_power_on(struct device *dev)
{
	struct cam *c = to_cam(dev_get_drvdata(dev));
	int ret, i;

	gpiod_set_value_cansleep(c->reset, 1);
	usleep_range(1000, 1200);
	cam_gpios(c->early, 1);
	for (i = 0; i < 3; i++) {
		ret = cam_supply(c, i, true);
		if (ret)
			goto off;
	}
	cam_gpios(c->late, 1);
	ret = cam_supply(c, 3, true);
	if (ret)
		goto off_late;
	gpiod_set_value_cansleep(c->reset, 0);
	usleep_range(1000, 1200);
	ret = clk_prepare_enable(c->mclk);
	if (ret) {
		gpiod_set_value_cansleep(c->reset, 1);
		cam_supply(c, 3, false);
		goto off_late;
	}
	usleep_range(10000, 11000);
	return 0;

off_late:
	cam_gpios(c->late, 0);
off:
	while (--i >= 0)
		cam_supply(c, i, false);
	cam_gpios(c->early, 0);
	return ret;
}

/* ---- lens motor of the back camera ---- */

static int cam_focus(struct cam *c, int val)
{
	int pos = c->far + (c->near - c->far) * val / 1023;

	return i2c_smbus_write_word_swapped(c->lens, 0xa0, pos);
}

/* The motor chip loads its own factory settings: write 1, wait until it reads 0. */
static int cam_lens_wake(struct cam *c)
{
	int i, ret = i2c_smbus_write_byte_data(c->lens, 0xe0, 1);

	for (i = 0; !ret && i < 20; i++) {
		usleep_range(5000, 6000);
		if (i2c_smbus_read_byte_data(c->lens, 0xe0) == 0)
			return 0;
	}
	return ret ? ret : -ETIMEDOUT;
}

static void cam_lens_probe(struct cam *c, struct i2c_client *client)
{
	struct i2c_client *mem = i2c_new_dummy_device(client->adapter, 0x50);
	int i, ret = 0;
	u8 b[11];

	if (IS_ERR(mem))
		return;
	for (i = 0; i < sizeof(b) && ret >= 0; i++) {
		ret = i2c_smbus_read_byte_data(mem, i);
		b[i] = ret;
	}
	i2c_unregister_device(mem);
	if (ret < 0) {
		dev_warn(c->dev, "lens values: %d\n", ret);
		return;
	}
	c->far = b[5] << 8 | b[6];
	c->near = b[9] << 8 | b[10];
	c->lens = devm_i2c_new_dummy_device(c->dev, client->adapter, 0x72);
	ret = IS_ERR(c->lens) ? PTR_ERR(c->lens) : cam_lens_wake(c);
	dev_info(c->dev, "lens: infinity %d, closest %d, answer %d\n", c->far, c->near, ret);
	if (ret || c->far == c->near)
		c->lens = NULL;
}

/* ---- the chip ---- */

static int cam_write(struct cam *c, const struct cam_reg *r, int n)
{
	int ret = 0;

	for (; n--; r++) {
		cci_write(c->map, c->chip->wide ? CCI_REG16(r->addr) : CCI_REG8(r->addr), r->val, &ret);
		if (ret)
			return dev_err_probe(c->dev, ret, "register %04x\n", r->addr);
		if (r->wait_us)
			fsleep(r->wait_us);
	}
	return 0;
}

static int cam_set_ctrl(struct v4l2_ctrl *ctrl)
{
	struct cam *c = container_of(ctrl->handler, struct cam, ctrls);
	const struct cam_chip *chip = c->chip;
	u32 frame = c->mode->height + c->vblank->val;
	int ret = 0;

	if (ctrl->id == V4L2_CID_VBLANK)
		__v4l2_ctrl_modify_range(c->exposure, chip->exp_min, frame - chip->exp_margin, 1,
					 min_t(u32, c->exposure->default_value, frame - chip->exp_margin));
	if (!pm_runtime_get_if_active(c->dev))
		return 0;

	switch (ctrl->id) {
	case V4L2_CID_VBLANK:
		ret = chip->set_frame(c, frame);
		if (!ret)
			ret = chip->set_exposure(c, frame, c->exposure->val);
		break;
	case V4L2_CID_EXPOSURE:
		ret = chip->set_exposure(c, frame, ctrl->val);
		break;
	case V4L2_CID_ANALOGUE_GAIN:
		ret = chip->set_gain(c, ctrl->val);
		break;
	case V4L2_CID_FOCUS_ABSOLUTE:
		ret = cam_focus(c, ctrl->val);
		break;
	case V4L2_CID_TEST_PATTERN:
		ret = chip->set_pattern(c, ctrl->val);
		break;
	}
	pm_runtime_put_autosuspend(c->dev);
	return ret;
}
static const struct v4l2_ctrl_ops cam_ctrl_ops = { .s_ctrl = cam_set_ctrl };

static const char * const cam_patterns[] = { "Off", "One colour", "Colour bars", "Fading colour bars", "Noise" };

static int cam_controls(struct cam *c)
{
	const struct cam_chip *chip = c->chip;
	const struct cam_mode *m = c->mode;
	struct v4l2_ctrl_handler *h = &c->ctrls;
	struct v4l2_fwnode_device_properties props;
	int ret;

	v4l2_ctrl_handler_init(h, 10);
	c->link = v4l2_ctrl_new_int_menu(h, NULL, V4L2_CID_LINK_FREQ, chip->num_links - 1, m->link, chip->links);
	if (c->link)
		c->link->flags |= V4L2_CTRL_FLAG_READ_ONLY;
	c->rate = v4l2_ctrl_new_std(h, NULL, V4L2_CID_PIXEL_RATE, m->pixel_rate, m->pixel_rate, 1, m->pixel_rate);
	c->hblank = v4l2_ctrl_new_std(h, NULL, V4L2_CID_HBLANK, m->line - m->width, m->line - m->width, 1, m->line - m->width);
	if (c->hblank)
		c->hblank->flags |= V4L2_CTRL_FLAG_READ_ONLY;
	c->vblank = v4l2_ctrl_new_std(h, &cam_ctrl_ops, V4L2_CID_VBLANK, m->frame - m->height,
				      chip->frame_max - m->height, 1, m->frame - m->height);
	c->exposure = v4l2_ctrl_new_std(h, &cam_ctrl_ops, V4L2_CID_EXPOSURE, chip->exp_min,
					m->frame - chip->exp_margin, 1, m->frame / 2);
	v4l2_ctrl_new_std(h, &cam_ctrl_ops, V4L2_CID_ANALOGUE_GAIN, chip->gain_min, chip->gain_max, 1, chip->gain_def);
	if (chip->set_pattern)
		v4l2_ctrl_new_std_menu_items(h, &cam_ctrl_ops, V4L2_CID_TEST_PATTERN,
					     ARRAY_SIZE(cam_patterns) - 1, 0, 0, cam_patterns);
	/* 30 = about 3.5 m: sharp from 2 m to infinity as long as nothing focuses */
	if (c->lens)
		c->focus = v4l2_ctrl_new_std(h, &cam_ctrl_ops, V4L2_CID_FOCUS_ABSOLUTE, 0, 1023, 1, 30);
	ret = v4l2_fwnode_device_parse(c->dev, &props);
	if (!ret)
		v4l2_ctrl_new_fwnode_properties(h, NULL, &props);
	if (h->error)
		return h->error;
	c->sd.ctrl_handler = h;
	return 0;
}

static int cam_start(struct v4l2_subdev *sd, struct v4l2_subdev_state *state, u32 pad, u64 streams)
{
	struct cam *c = to_cam(sd);
	int ret = pm_runtime_resume_and_get(c->dev);

	if (ret)
		return ret;
	if (c->lens && cam_lens_wake(c))
		dev_warn(c->dev, "lens does not answer\n");
	ret = cam_write(c, c->mode->regs, c->mode->num);
	if (!ret)
		ret = __v4l2_ctrl_handler_setup(&c->ctrls);
	if (!ret)
		ret = cam_write(c, c->chip->start, c->chip->num_start);
	if (ret)
		pm_runtime_put_autosuspend(c->dev);
	return ret;
}

static int cam_stop(struct v4l2_subdev *sd, struct v4l2_subdev_state *state, u32 pad, u64 streams)
{
	struct cam *c = to_cam(sd);
	int ret = cam_write(c, c->chip->stop, c->chip->num_stop);

	pm_runtime_put_autosuspend(c->dev);
	return ret;
}

static void cam_fill(const struct cam_mode *m, struct v4l2_mbus_framefmt *f)
{
	*f = (struct v4l2_mbus_framefmt){
		.width = m->width, .height = m->height, .code = m->code, .field = V4L2_FIELD_NONE,
		.colorspace = V4L2_COLORSPACE_RAW, .ycbcr_enc = V4L2_YCBCR_ENC_601,
		.quantization = V4L2_QUANTIZATION_FULL_RANGE, .xfer_func = V4L2_XFER_FUNC_NONE,
	};
}

static int cam_enum_code(struct v4l2_subdev *sd, struct v4l2_subdev_state *state, struct v4l2_subdev_mbus_code_enum *e)
{
	const struct cam_chip *chip = to_cam(sd)->chip;
	int i, j, n = 0;

	for (i = 0; i < chip->num_modes; i++) {
		for (j = 0; j < i && chip->modes[j].code != chip->modes[i].code; j++)
			;
		if (j == i && n++ == e->index) {
			e->code = chip->modes[i].code;
			return 0;
		}
	}
	return -EINVAL;
}

static int cam_enum_size(struct v4l2_subdev *sd, struct v4l2_subdev_state *state, struct v4l2_subdev_frame_size_enum *e)
{
	const struct cam_chip *chip = to_cam(sd)->chip;
	int i, n = 0;

	for (i = 0; i < chip->num_modes; i++)
		if (chip->modes[i].code == e->code && n++ == e->index) {
			e->min_width = e->max_width = chip->modes[i].width;
			e->min_height = e->max_height = chip->modes[i].height;
			return 0;
		}
	return -EINVAL;
}

static int cam_set_fmt(struct v4l2_subdev *sd, struct v4l2_subdev_state *state, struct v4l2_subdev_format *fmt)
{
	struct cam *c = to_cam(sd);
	const struct cam_mode *m, *best = NULL;
	u32 diff, least = U32_MAX;
	int i;

	if (fmt->which == V4L2_SUBDEV_FORMAT_ACTIVE && v4l2_subdev_is_streaming(sd))
		return -EBUSY;
	for (i = 0; i < c->chip->num_modes; i++) {
		m = &c->chip->modes[i];
		diff = abs((int)m->width - (int)fmt->format.width) + abs((int)m->height - (int)fmt->format.height);
		if (m->code != fmt->format.code)
			diff += 100000;		/* the wanted colour depth goes first */
		if (diff < least) {
			least = diff;
			best = m;
		}
	}
	cam_fill(best, &fmt->format);
	*v4l2_subdev_state_get_format(state, 0) = fmt->format;
	*v4l2_subdev_state_get_crop(state, 0) = (struct v4l2_rect){ best->left, best->top, best->crop_w, best->crop_h };
	if (fmt->which == V4L2_SUBDEV_FORMAT_TRY || c->mode == best)
		return 0;

	c->mode = best;
	__v4l2_ctrl_s_ctrl(c->link, best->link);
	__v4l2_ctrl_modify_range(c->rate, best->pixel_rate, best->pixel_rate, 1, best->pixel_rate);
	__v4l2_ctrl_modify_range(c->hblank, best->line - best->width, best->line - best->width, 1, best->line - best->width);
	__v4l2_ctrl_modify_range(c->vblank, best->frame - best->height, c->chip->frame_max - best->height, 1,
				 best->frame - best->height);
	__v4l2_ctrl_s_ctrl(c->vblank, best->frame - best->height);
	return 0;
}

static int cam_get_selection(struct v4l2_subdev *sd, struct v4l2_subdev_state *state, struct v4l2_subdev_selection *s)
{
	struct cam *c = to_cam(sd);

	switch (s->target) {
	case V4L2_SEL_TGT_CROP:
		s->r = *v4l2_subdev_state_get_crop(state, 0);
		return 0;
	case V4L2_SEL_TGT_NATIVE_SIZE:
	case V4L2_SEL_TGT_CROP_BOUNDS:
	case V4L2_SEL_TGT_CROP_DEFAULT:
		s->r = (struct v4l2_rect){ 0, 0, c->chip->width, c->chip->height };
		return 0;
	}
	return -EINVAL;
}

static int cam_init_state(struct v4l2_subdev *sd, struct v4l2_subdev_state *state)
{
	struct cam *c = to_cam(sd);
	struct v4l2_subdev_format fmt = { .which = V4L2_SUBDEV_FORMAT_TRY };

	cam_fill(&c->chip->modes[0], &fmt.format);
	return cam_set_fmt(sd, state, &fmt);
}

static const struct v4l2_subdev_core_ops cam_core_ops = {
	.subscribe_event = v4l2_ctrl_subdev_subscribe_event,
	.unsubscribe_event = v4l2_event_subdev_unsubscribe,
};
static const struct v4l2_subdev_video_ops cam_video_ops = { .s_stream = v4l2_subdev_s_stream_helper };
static const struct v4l2_subdev_pad_ops cam_pad_ops = {
	.enum_mbus_code = cam_enum_code,
	.enum_frame_size = cam_enum_size,
	.get_fmt = v4l2_subdev_get_fmt,
	.set_fmt = cam_set_fmt,
	.get_selection = cam_get_selection,
	.enable_streams = cam_start,
	.disable_streams = cam_stop,
};
static const struct v4l2_subdev_ops cam_ops = { .core = &cam_core_ops, .video = &cam_video_ops, .pad = &cam_pad_ops };
static const struct v4l2_subdev_internal_ops cam_internal_ops = { .init_state = cam_init_state };

static int cam_probe(struct i2c_client *client)
{
	struct device *dev = &client->dev;
	struct gpio_desc *sid;
	struct cam *c;
	u64 id = 0;
	int ret, i;

	c = devm_kzalloc(dev, sizeof(*c), GFP_KERNEL);
	if (!c)
		return -ENOMEM;
	c->dev = dev;
	c->chip = i2c_get_match_data(client);
	c->mode = &c->chip->modes[0];
	v4l2_i2c_subdev_init(&c->sd, client, &cam_ops);
	v4l2_i2c_subdev_set_name(&c->sd, client, c->chip->name, NULL);
	c->sd.internal_ops = &cam_internal_ops;

	c->map = devm_cci_regmap_init_i2c(client, 16);
	if (IS_ERR(c->map))
		return PTR_ERR(c->map);
	for (i = 0; i < ARRAY_SIZE(cam_supplies); i++) {
		c->supply[i] = devm_regulator_get_optional(dev, cam_supplies[i]);
		if (PTR_ERR_OR_ZERO(c->supply[i]) == -ENODEV)
			c->supply[i] = NULL;
		else if (IS_ERR(c->supply[i]))
			return dev_err_probe(dev, PTR_ERR(c->supply[i]), "%s\n", cam_supplies[i]);
	}
	c->reset = devm_gpiod_get(dev, "reset", GPIOD_OUT_HIGH);
	if (IS_ERR(c->reset))
		return dev_err_probe(dev, PTR_ERR(c->reset), "reset pin\n");
	sid = devm_gpiod_get_optional(dev, "address", GPIOD_OUT_LOW);	/* front: low = address 0x35 */
	if (IS_ERR(sid))
		return dev_err_probe(dev, PTR_ERR(sid), "address pin\n");
	c->early = devm_gpiod_get_array_optional(dev, "early", GPIOD_OUT_LOW);
	if (IS_ERR(c->early))
		return dev_err_probe(dev, PTR_ERR(c->early), "early pins\n");
	c->late = devm_gpiod_get_array_optional(dev, "late", GPIOD_OUT_LOW);
	if (IS_ERR(c->late))
		return dev_err_probe(dev, PTR_ERR(c->late), "late pins\n");
	c->mclk = devm_clk_get(dev, NULL);
	if (IS_ERR(c->mclk))
		return dev_err_probe(dev, PTR_ERR(c->mclk), "clock\n");
	ret = clk_set_rate(c->mclk, 24000000);
	if (ret)
		return dev_err_probe(dev, ret, "clock speed\n");

	ret = cam_power_on(dev);
	if (ret)
		return ret;
	ret = cci_read(c->map, c->chip->id_reg, &id, NULL);
	dev_info(dev, "%s: answer %d, number %llx (expected %llx), clock %lu\n", c->chip->name, ret, id, c->chip->id,
		 clk_get_rate(c->mclk));
	if (!ret && id != c->chip->id)
		ret = -ENODEV;
	if (ret)
		goto off;

	if (c->chip->lens)
		cam_lens_probe(c, client);
	ret = cam_controls(c);
	if (ret)
		goto ctrls;
	c->sd.flags |= V4L2_SUBDEV_FL_HAS_DEVNODE | V4L2_SUBDEV_FL_HAS_EVENTS;
	c->sd.entity.function = MEDIA_ENT_F_CAM_SENSOR;
	c->pad.flags = MEDIA_PAD_FL_SOURCE;
	ret = media_entity_pads_init(&c->sd.entity, 1, &c->pad);
	if (ret)
		goto ctrls;
	c->sd.state_lock = c->ctrls.lock;
	ret = v4l2_subdev_init_finalize(&c->sd);
	if (ret)
		goto entity;
	pm_runtime_set_active(dev);
	pm_runtime_enable(dev);
	pm_runtime_set_autosuspend_delay(dev, 1000);
	pm_runtime_use_autosuspend(dev);
	ret = v4l2_async_register_subdev_sensor(&c->sd);
	pm_runtime_mark_last_busy(dev);
	pm_runtime_idle(dev);
	if (!ret)
		return 0;

	pm_runtime_disable(dev);
	pm_runtime_set_suspended(dev);
	v4l2_subdev_cleanup(&c->sd);
entity:
	media_entity_cleanup(&c->sd.entity);
ctrls:
	v4l2_ctrl_handler_free(&c->ctrls);
off:
	cam_power_off(dev);
	return ret;
}

static void cam_remove(struct i2c_client *client)
{
	struct v4l2_subdev *sd = i2c_get_clientdata(client);
	struct cam *c = to_cam(sd);

	v4l2_async_unregister_subdev(sd);
	v4l2_subdev_cleanup(sd);
	media_entity_cleanup(&sd->entity);
	v4l2_ctrl_handler_free(&c->ctrls);
	pm_runtime_disable(c->dev);
	if (!pm_runtime_status_suspended(c->dev))
		cam_power_off(c->dev);
	pm_runtime_set_suspended(c->dev);
}

static DEFINE_RUNTIME_DEV_PM_OPS(cam_pm, cam_power_off, cam_power_on, NULL);
static const struct of_device_id cam_of[] = {
	{ .compatible = "htc,pme-imx377", .data = &chips[0] },
	{ .compatible = "htc,pme-s5k4e6", .data = &chips[1] },
	{}
};
MODULE_DEVICE_TABLE(of, cam_of);
static struct i2c_driver cam_driver = {
	.driver = { .name = "htccam", .of_match_table = cam_of, .pm = pm_ptr(&cam_pm) },
	.probe = cam_probe,
	.remove = cam_remove,
};

/*
 * The four supply lines of the cameras. Test 14 does not know them, and lines added live need the
 * power chip's device as parent, which only a driver can give them.
 */
static int campower_probe(struct platform_device *pdev)
{
	struct device_node *np = of_find_compatible_node(NULL, NULL, "qcom,rpm-pm8994-regulators");
	struct platform_device *known = np ? of_find_device_by_node(np) : NULL;
	int ret;

	of_node_put(np);
	if (!known)
		return -EPROBE_DEFER;
	ret = of_platform_populate(pdev->dev.of_node, NULL, NULL, known->dev.parent);
	put_device(&known->dev);
	return ret;
}

static const struct of_device_id campower_of[] = { { .compatible = "htc,pme-camera-power" }, {} };
static struct platform_driver campower_driver = {
	.driver = { .name = "htc-camera-power", .of_match_table = campower_of, .suppress_bind_attrs = true },
	.probe = campower_probe,
};

static int __init cam_init(void)
{
	int ret = platform_driver_register(&campower_driver);

	if (ret)
		return ret;
	ret = i2c_add_driver(&cam_driver);
	if (ret)
		platform_driver_unregister(&campower_driver);
	return ret;
}
module_init(cam_init);

static void __exit cam_exit(void)
{
	i2c_del_driver(&cam_driver);
	platform_driver_unregister(&campower_driver);
}
module_exit(cam_exit);

MODULE_DESCRIPTION("HTC 10 cameras: Sony IMX377 and Samsung S5K4E6");
MODULE_LICENSE("GPL");
