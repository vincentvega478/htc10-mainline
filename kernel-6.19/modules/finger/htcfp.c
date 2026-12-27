// SPDX-License-Identifier: GPL-2.0-only
/*
 * HTC 10 home button: the fingerprint sensor (fpc1155) below the screen, used as a button.
 *
 * Only the secure area may talk to the sensor, so HTC's own signed program (htc_fpc_ta) is started there and asked
 * to wait for a finger; the sensor then raises gpio86 by itself. The sensor's data lines are powered by the sensor
 * processor (SLPI), which is asked by a QMI message (service 0x138), the way HTC's htc_smi.c does it.
 *
 * Nothing is stored: every request of the secure program for files or protected storage is answered with "failed".
 *
 * stage: 1 power line only, 2 + data lines on and off once, 3 + start the secure program, 4 wait for fingers.
 */
#include <linux/arm-smccc.h>
#include <linux/delay.h>
#include <linux/dma-mapping.h>
#include <linux/elf.h>
#include <linux/firmware.h>
#include <linux/gpio/consumer.h>
#include <linux/input.h>
#include <linux/interrupt.h>
#include <linux/kthread.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/of_platform.h>
#include <linux/platform_device.h>
#include <linux/soc/qcom/qmi.h>
#include <linux/soc/qcom/smd-rpm.h>

static int stage = 4;
module_param(stage, int, 0644);
MODULE_PARM_DESC(stage, "how far to go: 1 power, 2 data lines, 3 secure program, 4 fingers");
static int keycode = KEY_HOMEPAGE;
module_param(keycode, int, 0444);
static bool verbose;
module_param(verbose, bool, 0644);

#define APP		"htc_fpc_ta"
#define SPI_PORT	2
#define SPI_HZ		4800000
#define OWNER_TZ	1
#define OWNER_SSC	5

/* commands of the secure program */
#define CMD_INIT		0
#define CMD_FINGER_LOST		10
#define CMD_WAKEUP_SETUP	11
#define CMD_WAKEUP_QUALIFY	12
#define CMD_STORAGE_TYPE	0x19
#define CMD_DEEP_SLEEP		0x26
/* its answers */
#define ANS_FALSE_WAKE		2
#define ANS_FINGER		3
#define ANS_LOST		4
#define ANS_SPI			7
#define ANS_BROKEN		8

struct fp {
	struct device *dev;
	struct gpio_desc *reset, *irq_gpio;
	int irq;
	struct input_dev *input;
	struct task_struct *thread;
	struct completion wake;
	struct qmi_handle qmi;
	struct sockaddr_qrtr sq;
	bool service, spi_on, app_ready;
	void *buf;		/* shared with the secure program */
	dma_addr_t buf_dma;
	u32 app;
	int done;		/* last stage reached */
	unsigned int presses, false_wakes, errors, on_us;
	char state[48];
};

static void say(struct fp *fp, const char *what)
{
	strscpy(fp->state, what, sizeof(fp->state));
	if (verbose)
		dev_info(fp->dev, "%s\n", what);
}

/* ---- power line of the sensors: lvs2, always on with HTC's kernel ---- */

static int fp_power(struct fp *fp)
{
	struct { __le32 key, nbytes, value; } req = {
		cpu_to_le32(0x6e657773 /* "swen" */), cpu_to_le32(4), cpu_to_le32(1) };
	struct device_node *np = of_find_compatible_node(NULL, NULL, "qcom,rpm-pm8994-regulators");
	struct platform_device *pdev = np ? of_find_device_by_node(np) : NULL;
	int ret = -ENODEV;

	of_node_put(np);
	if (!pdev)
		return ret;
	if (pdev->dev.parent && dev_get_drvdata(pdev->dev.parent))
		ret = qcom_rpm_smd_write(dev_get_drvdata(pdev->dev.parent), QCOM_SMD_RPM_ACTIVE_STATE,
					 QCOM_SMD_RPM_VSA, 2, &req, sizeof(req));
	put_device(&pdev->dev);
	return ret;
}

/* ---- data lines: ask the sensor processor ---- */

struct spi_open_req { u8 port, slave; u32 hz; };
struct spi_alive_req { u8 on; };
struct spi_none { u8 dummy; };
struct sns_resp { u8 result, error; };

static const struct qmi_elem_info open_req_ei[] = {
	{ QMI_UNSIGNED_1_BYTE, 1, sizeof(u8), NO_ARRAY, 0x01, offsetof(struct spi_open_req, port) },
	{ QMI_UNSIGNED_1_BYTE, 1, sizeof(u8), NO_ARRAY, 0x02, offsetof(struct spi_open_req, slave) },
	{ QMI_UNSIGNED_4_BYTE, 1, sizeof(u32), NO_ARRAY, 0x03, offsetof(struct spi_open_req, hz) },
	{}
};
static const struct qmi_elem_info alive_req_ei[] = {
	{ QMI_UNSIGNED_1_BYTE, 1, sizeof(u8), NO_ARRAY, 0x01, offsetof(struct spi_alive_req, on) },
	{}
};
static const struct qmi_elem_info none_ei[] = { {} };
static const struct qmi_elem_info sns_resp_ei[] = {
	{ QMI_UNSIGNED_1_BYTE, 1, sizeof(u8), NO_ARRAY, 0, offsetof(struct sns_resp, result) },
	{ QMI_UNSIGNED_1_BYTE, 1, sizeof(u8), NO_ARRAY, 0, offsetof(struct sns_resp, error) },
	{}
};
struct sns_answer { struct sns_resp r; };
static const struct qmi_elem_info sns_answer_ei[] = {
	{ QMI_STRUCT, 1, sizeof(struct sns_resp), NO_ARRAY, 0x01, offsetof(struct sns_answer, r), sns_resp_ei },
	{}
};

static int fp_ask(struct fp *fp, int msg, int len, const struct qmi_elem_info *ei, const void *req)
{
	struct sns_answer ans = { { 0xff, 0xff } };
	struct qmi_txn txn;
	int ret;

	if (!READ_ONCE(fp->service))
		return -ENODEV;
	ret = qmi_txn_init(&fp->qmi, &txn, sns_answer_ei, &ans);
	if (ret < 0)
		return ret;
	ret = qmi_send_request(&fp->qmi, &fp->sq, &txn, msg, len, ei, req);
	if (ret < 0) {
		qmi_txn_cancel(&txn);
		return ret;
	}
	ret = qmi_txn_wait(&txn, msecs_to_jiffies(1000));
	if (ret < 0)
		return ret;
	if (verbose)
		dev_info(fp->dev, "sensor processor: message %#x: result %d, error %d\n", msg, ans.r.result, ans.r.error);
	return ans.r.result ? -EIO : 0;
}

static int fp_new_server(struct qmi_handle *qmi, struct qmi_service *svc)
{
	struct fp *fp = container_of(qmi, struct fp, qmi);

	fp->sq.sq_family = AF_QIPCRTR;
	fp->sq.sq_node = svc->node;
	fp->sq.sq_port = svc->port;
	WRITE_ONCE(fp->service, true);
	dev_info(fp->dev, "sensor processor: data line service is there (node %u, port %u)\n", svc->node, svc->port);
	return 0;
}

static void fp_del_server(struct qmi_handle *qmi, struct qmi_service *svc)
{
	struct fp *fp = container_of(qmi, struct fp, qmi);

	WRITE_ONCE(fp->service, false);
	dev_warn(fp->dev, "sensor processor: data line service is gone\n");
}

static const struct qmi_ops fp_qmi_ops = { .new_server = fp_new_server, .del_server = fp_del_server };

/* ---- the secure area ---- */

#define ARGS(n, a, b, c, d, e) ((n) | (a) << 4 | (b) << 6 | (c) << 8 | (d) << 10 | (e) << 12)
#define VAL 0
#define RW 2
enum { OWNER_SIP = 2, OWNER_APPS = 48, OWNER_OS = 50 };
struct tz { u64 result, type, data; };

static int fp_smc(struct fp *fp, int owner, int svc, int cmd, u32 arginfo, const u64 *args, struct tz *out)
{
	int i, n = arginfo & 0xf, tries = 0;
	unsigned long a5 = n > 3 ? args[3] : 0;
	struct arm_smccc_res res;
	__le64 *ext = fp->buf + 0xf00;

	if (n > 4) {
		for (i = 3; i < n; i++)
			ext[i - 3] = cpu_to_le64(args[i]);
		a5 = fp->buf_dma + 0xf00;
	}
	wmb();
	do {
		struct arm_smccc_quirk quirk = { .id = ARM_SMCCC_QUIRK_QCOM_A6 };
		unsigned long a0 = ARM_SMCCC_CALL_VAL(ARM_SMCCC_STD_CALL, ARM_SMCCC_SMC_64, owner, svc << 8 | cmd);

		if (tries)
			msleep(30);
		quirk.state.a6 = 0;
		do {
			arm_smccc_smc_quirk(a0, arginfo, n > 0 ? args[0] : 0, n > 1 ? args[1] : 0,
					    n > 2 ? args[2] : 0, a5, quirk.state.a6, 0, &res, &quirk);
			if (res.a0 == 1) /* interrupted: go on */
				a0 = 1;
		} while (res.a0 == 1);
	} while ((long)res.a0 == -12 && ++tries < 20); /* busy */
	rmb();
	if (out) {
		out->result = res.a1;
		out->type = res.a2;
		out->data = res.a3;
	}
	if ((long)res.a0 < 0 || verbose)
		dev_info(fp->dev, "secure call %d/%d/%d: %ld, answer %#lx %#lx %#lx\n", owner, svc, cmd, (long)res.a0,
			 res.a1, res.a2, res.a3);
	return (long)res.a0 < 0 ? -EIO : 0;
}

/* The secure side may ask for services (files, protected storage) in between: always say "failed". */
static int fp_os(struct fp *fp, int owner, int svc, int cmd, u32 arginfo, const u64 *args, struct tz *out)
{
	int ret = fp_smc(fp, owner, svc, cmd, arginfo, args, out), rounds = 0;

	while (!ret && (u32)out->result == 1 /* incomplete */) {
		u64 no[2] = { out->data, 0xffffffff };

		dev_info(fp->dev, "secure area asks for service %#llx: refused\n", out->data);
		if (++rounds > 50)
			return -ELOOP;
		ret = fp_smc(fp, OWNER_OS, 2, 3, ARGS(2, VAL, VAL, 0, 0, 0), no, out);
	}
	if (!ret && (u32)out->result)
		ret = -EREMOTEIO;
	return ret;
}

static int fp_load(struct fp *fp, const char *name, int cmd, u32 *app)
{
	const struct firmware *fw;
	size_t size = SZ_1M + SZ_128K, len = 0, mdt = 0;
	int i, ret, parts = 0;
	dma_addr_t dma;
	struct tz out;
	char file[48];
	void *img = dma_alloc_coherent(fp->dev, size, &dma, GFP_KERNEL);

	if (!img)
		return -ENOMEM;
	for (i = -1; i < parts; i++) {
		if (i < 0)
			snprintf(file, sizeof(file), "htc10-fp/%s.mdt", name);
		else
			snprintf(file, sizeof(file), "htc10-fp/%s.b%02d", name, i);
		ret = request_firmware_direct(&fw, file, fp->dev);
		if (ret) {
			dev_err(fp->dev, "%s is missing\n", file);
			goto out;
		}
		if (len + fw->size > size || (i < 0 && fw->size < sizeof(struct elf32_hdr))) {
			release_firmware(fw);
			ret = -EFBIG;
			goto out;
		}
		memcpy(img + len, fw->data, fw->size);
		len += fw->size;
		if (i < 0) {
			mdt = len;
			parts = ((struct elf32_hdr *)fw->data)->e_phnum;
		}
		release_firmware(fw);
	}
	ret = fp_os(fp, OWNER_OS, 1, cmd, ARGS(3, VAL, VAL, VAL, 0, 0), (u64[]){ mdt, len, dma }, &out);
	dev_info(fp->dev, "%s: %zu bytes, start: %d (answer %#llx, number %#llx)\n", name, len, ret, out.result, out.data);
	if (!ret && app)
		*app = out.data;
out:
	dma_free_coherent(fp->dev, size, img, dma);
	return ret;
}

static int fp_app(struct fp *fp)
{
	struct tz out;
	int ret;

	ret = fp_smc(fp, OWNER_SIP, 6, 3, ARGS(1, VAL, 0, 0, 0, 0), (u64[]){ 10 }, &out);
	dev_info(fp->dev, "secure system version %#llx (%d)\n", out.result, ret);
	if (ret)
		return ret;
	memset(fp->buf + 0xe00, 0, 64);
	strscpy(fp->buf + 0xe00, APP, 32);
	ret = fp_smc(fp, OWNER_OS, 1, 3, ARGS(2, RW, VAL, 0, 0, 0), (u64[]){ fp->buf_dma + 0xe00, strlen(APP) }, &out);
	if (!ret && !(u32)out.result && out.data) {
		fp->app = out.data;
		dev_info(fp->dev, "secure program runs already (number %u)\n", fp->app);
		return 0;
	}
	ret = fp_load(fp, "cmnlib", 7, NULL);
	if (ret)
		dev_warn(fp->dev, "helper library: %d, trying without\n", ret);
	return fp_load(fp, APP, 1, &fp->app);
}

/* One command to the secure program; returns its answer (>= 0) or an error. */
static int fp_cmd(struct fp *fp, u32 cmd, u32 *value)
{
	u32 *req = fp->buf, *rsp = fp->buf + 0x200;
	struct tz out;
	int ret;

	memset(fp->buf, 0, 0x400);
	req[0] = cmd;
	rsp[1] = 9;
	ret = fp_os(fp, OWNER_APPS, 0, 1, ARGS(5, VAL, RW, VAL, RW, VAL),
		    (u64[]){ fp->app, fp->buf_dma, 0x40, fp->buf_dma + 0x200, 0x40 }, &out);
	if (ret)
		return ret;
	if (value)
		*value = req[1];
	if (verbose)
		dev_info(fp->dev, "command %#x: answer %u, value %u\n", cmd, rsp[1], req[1]);
	return rsp[1] & 0x7fffffff;
}

/* ---- */

static void fp_spi_off(struct fp *fp)
{
	if (!fp->spi_on)
		return;
	fp->spi_on = false;
	fp_smc(fp, OWNER_SIP, 4, 3, ARGS(2, VAL, VAL, 0, 0, 0), (u64[]){ SPI_PORT + 11, OWNER_SSC }, NULL);
	fp_ask(fp, 0x22, 4, alive_req_ei, &(struct spi_alive_req){ 0 });
	fp_ask(fp, 0x21, 0, none_ei, &(struct spi_none){ 0 });
}

static int fp_spi(struct fp *fp)
{
	ktime_t t = ktime_get();
	int ret;

	if (fp->spi_on)
		return 0;
	ret = fp_ask(fp, 0x20, 15, open_req_ei, &(struct spi_open_req){ SPI_PORT, 0, SPI_HZ });
	if (ret)
		return ret;
	ret = fp_ask(fp, 0x22, 4, alive_req_ei, &(struct spi_alive_req){ 1 });
	if (!ret)
		ret = fp_smc(fp, OWNER_SIP, 4, 3, ARGS(2, VAL, VAL, 0, 0, 0), (u64[]){ SPI_PORT + 11, OWNER_TZ }, NULL);
	if (ret) {
		fp_ask(fp, 0x22, 4, alive_req_ei, &(struct spi_alive_req){ 0 });
		fp_ask(fp, 0x21, 0, none_ei, &(struct spi_none){ 0 });
		return ret;
	}
	fp->spi_on = true;
	fp->on_us = ktime_us_delta(ktime_get(), t);
	return 0;
}

static int fp_start(struct fp *fp)
{
	u32 v = 0;
	int ret;

	gpiod_set_value_cansleep(fp->reset, 0);
	usleep_range(100, 200);
	gpiod_set_value_cansleep(fp->reset, 1);
	usleep_range(1000, 1100);
	gpiod_set_value_cansleep(fp->reset, 0);
	usleep_range(1250, 2000);
	dev_info(fp->dev, "sensor after reset: signal %d\n", gpiod_get_value_cansleep(fp->irq_gpio));

	if (!fp->app) {
		ret = fp_app(fp);
		if (ret)
			return ret;
	}
	ret = fp_cmd(fp, CMD_INIT, NULL);
	dev_info(fp->dev, "secure program: start answer %d, signal %d\n", ret, gpiod_get_value_cansleep(fp->irq_gpio));
	if (ret)
		return ret < 0 ? ret : -EPROTO;
	ret = fp_cmd(fp, CMD_STORAGE_TYPE, &v);
	dev_info(fp->dev, "secure program: storage type %u (%d)\n", v, ret);
	fp_cmd(fp, CMD_DEEP_SLEEP, NULL);
	return 0;
}

/* Wait until a finger is there; 0 = finger, 1 = nothing, look again, < 0 = error */
static int fp_wait(struct fp *fp)
{
	int ret = fp_spi(fp);

	if (ret)
		return ret;
	reinit_completion(&fp->wake);
	ret = fp_cmd(fp, CMD_WAKEUP_SETUP, NULL);
	if (ret)
		return ret < 0 ? ret : -EPROTO;
	fp_spi_off(fp);
	say(fp, "waiting for a finger");
	while (!kthread_should_stop() && stage >= 4 && !gpiod_get_value_cansleep(fp->irq_gpio))
		wait_for_completion_interruptible_timeout(&fp->wake, HZ);
	if (kthread_should_stop() || stage < 4)
		return 1;
	ret = fp_spi(fp);
	if (ret)
		return ret;
	ret = fp_cmd(fp, CMD_WAKEUP_QUALIFY, NULL);
	switch (ret) {
	case ANS_FINGER:
		return 0;
	case ANS_FALSE_WAKE:
	case ANS_LOST:
		fp->false_wakes++;
		return 1;
	case ANS_SPI:
		fp_spi_off(fp);
		usleep_range(1000, 2000);
		return 1;
	}
	return ret < 0 ? ret : -EPROTO;
}

static int fp_thread(void *data)
{
	struct fp *fp = data;
	int ret, i;

	while (!kthread_should_stop()) {
		int want = READ_ONCE(stage);

		if (want < 1 || (fp->done >= want && want < 4)) {
			schedule_timeout_interruptible(HZ / 4);
			continue;
		}
		if (fp->done < 1) {
			ret = fp_power(fp);
			dev_info(fp->dev, "power line: %d\n", ret);
			fp->done = 1;
			continue;
		}
		if (!READ_ONCE(fp->service)) {
			say(fp, "waiting for the sensor processor");
			schedule_timeout_interruptible(HZ / 4);
			continue;
		}
		if (fp->done < 2) {
			ret = fp_spi(fp);
			dev_info(fp->dev, "data lines on: %d (%u us)\n", ret, fp->on_us);
			fp_spi_off(fp);
			if (ret)
				goto wrong;
			fp->done = 2;
			continue;
		}
		if (!fp->app_ready) {
			ret = fp_spi(fp);
			if (!ret)
				ret = fp_start(fp);
			fp_spi_off(fp);
			if (ret)
				goto wrong;
			fp->app_ready = true;
			fp->done = 3;
			say(fp, "secure program ready");
			continue;
		}
		ret = fp_wait(fp);
		if (ret > 0)
			continue;
		if (ret < 0)
			goto wrong;
		fp->presses++;
		fp->errors = 0;
		input_report_key(fp->input, keycode, 1);
		input_sync(fp->input);
		say(fp, "finger on the sensor");
		do {
			msleep(20);
			ret = fp_cmd(fp, CMD_FINGER_LOST, NULL);
		} while (!kthread_should_stop() && stage >= 4 && ret >= 0 && ret != ANS_LOST && ret != ANS_SPI &&
			 ret != ANS_BROKEN);
		input_report_key(fp->input, keycode, 0);
		input_sync(fp->input);
		if (ret == ANS_SPI) {
			fp_spi_off(fp);
			usleep_range(1000, 2000);
		}
		continue;
wrong:
		dev_err(fp->dev, "failed: %d\n", ret);
		say(fp, "failed, trying again");
		fp_spi_off(fp);
		fp->app_ready = false;
		if (++fp->errors > 4) {
			say(fp, "given up");
			dev_err(fp->dev, "given up\n");
			while (!kthread_should_stop())
				schedule_timeout_interruptible(HZ);
			break;
		}
		for (i = 0; i < 20 && !kthread_should_stop(); i++)
			schedule_timeout_interruptible(HZ / 4);
	}
	fp_spi_off(fp);
	return 0;
}

static irqreturn_t fp_irq(int irq, void *data)
{
	struct fp *fp = data;

	complete(&fp->wake);
	return IRQ_HANDLED;
}

static ssize_t status_show(struct device *dev, struct device_attribute *attr, char *buf)
{
	struct fp *fp = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%s; stage %d, service %d, program %u, signal %d, presses %u, false wakes %u, lines on in %u us\n",
			  fp->state, fp->done, fp->service, fp->app, gpiod_get_value_cansleep(fp->irq_gpio), fp->presses,
			  fp->false_wakes, fp->on_us);
}
static DEVICE_ATTR_RO(status);
static struct attribute *fp_attrs[] = { &dev_attr_status.attr, NULL };
ATTRIBUTE_GROUPS(fp);

static int fp_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct fp *fp = devm_kzalloc(dev, sizeof(*fp), GFP_KERNEL);
	int ret;

	if (!fp)
		return -ENOMEM;
	fp->dev = dev;
	platform_set_drvdata(pdev, fp);
	init_completion(&fp->wake);
	say(fp, "starting");
	fp->reset = devm_gpiod_get(dev, "reset", GPIOD_OUT_LOW);
	if (IS_ERR(fp->reset))
		return dev_err_probe(dev, PTR_ERR(fp->reset), "reset pin\n");
	fp->irq_gpio = devm_gpiod_get(dev, "irq", GPIOD_IN);
	if (IS_ERR(fp->irq_gpio))
		return dev_err_probe(dev, PTR_ERR(fp->irq_gpio), "signal pin\n");
	ret = dma_set_mask_and_coherent(dev, DMA_BIT_MASK(32));
	if (ret)
		return ret;
	fp->buf = dmam_alloc_coherent(dev, SZ_4K, &fp->buf_dma, GFP_KERNEL);
	if (!fp->buf)
		return -ENOMEM;
	fp->input = devm_input_allocate_device(dev);
	if (!fp->input)
		return -ENOMEM;
	fp->input->name = "htc-home-button";
	fp->input->id.bustype = BUS_HOST;
	input_set_capability(fp->input, EV_KEY, keycode);
	ret = input_register_device(fp->input);
	if (ret)
		return ret;
	fp->irq = gpiod_to_irq(fp->irq_gpio);
	if (fp->irq < 0)
		return fp->irq;
	ret = devm_request_irq(dev, fp->irq, fp_irq, IRQF_TRIGGER_RISING, "htc-home-button", fp);
	if (ret)
		return ret;
	ret = qmi_handle_init(&fp->qmi, 64, &fp_qmi_ops, NULL);
	if (ret < 0)
		return ret;
	ret = qmi_add_lookup(&fp->qmi, 0x138, 1, 0);
	if (ret < 0)
		goto release;
	fp->thread = kthread_run(fp_thread, fp, "htcfp");
	if (IS_ERR(fp->thread)) {
		ret = PTR_ERR(fp->thread);
		goto release;
	}
	return 0;
release:
	qmi_handle_release(&fp->qmi);
	return ret;
}

static void fp_remove(struct platform_device *pdev)
{
	struct fp *fp = platform_get_drvdata(pdev);

	/* The secure program stays loaded and is found again next time: ending it would need the data lines. */
	kthread_stop(fp->thread);
	qmi_handle_release(&fp->qmi);
}

static const struct of_device_id fp_of[] = { { .compatible = "htc,pme-fingerprint" }, {} };
MODULE_DEVICE_TABLE(of, fp_of);
static struct platform_driver fp_driver = {
	.probe = fp_probe,
	.remove = fp_remove,
	.driver = { .name = "htcfp", .of_match_table = fp_of, .dev_groups = fp_groups },
};
module_platform_driver(fp_driver);
MODULE_DESCRIPTION("HTC 10 home button (fingerprint sensor)");
MODULE_LICENSE("GPL");
