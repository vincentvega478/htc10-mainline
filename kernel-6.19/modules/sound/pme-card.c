// SPDX-License-Identifier: GPL-2.0-only
/*
 * HTC 10 sound card: speaker amplifier on the quaternary I2S bus of the sound processor (48 kHz, two channels,
 * 24 bits in 32-bit slots, clocks from the processor, as in HTC's kernel), and the sound chip WCD9335 with the
 * microphones (48 kHz, 16 bits) and the headphone jack (48 kHz, 24 bits as in HTC's Android) on the SLIMbus.
 * The wiring has two cards, the full one and one with only the speaker; jack=0 takes the second, for a phone whose
 * sound chip does not answer.
 */
#include <linux/input-event-codes.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/sort.h>
#include <sound/jack.h>
#include <sound/pcm_params.h>
#include <sound/soc.h>
#include <dt-bindings/sound/qcom,q6afe.h>
#include "../mainline/sound/soc/qcom/common.h"
#include "../mainline/sound/soc/qcom/qdsp6/q6afe.h"

#define BIT_CLOCK (48000 * 2 * 32)
#define CHIP_CLOCK 9600000
#define CHIP_PORTS 16

static bool jack = true;
module_param(jack, bool, 0444);

/* May be changed at any time, counts from the next time the headphones start playing: to compare by ear. */
static int hp_bits = 24;
module_param(hp_bits, int, 0644);
MODULE_PARM_DESC(hp_bits, "bits per sample for the headphones, 16 or 24");

struct pme_card {
	struct snd_soc_card card;
	struct snd_soc_jack jack;
	bool jack_ready;
};

static bool pme_is_chip(const struct snd_soc_dai_link *link)
{
	return link->no_pcm && link->id >= SLIMBUS_0_RX && link->id <= SLIMBUS_6_TX;
}

static int pme_fixup(struct snd_soc_pcm_runtime *rtd, struct snd_pcm_hw_params *params)
{
	struct snd_interval *rate = hw_param_interval(params, SNDRV_PCM_HW_PARAM_RATE);
	struct snd_interval *channels = hw_param_interval(params, SNDRV_PCM_HW_PARAM_CHANNELS);
	unsigned int tx[CHIP_PORTS], rx[CHIP_PORTS], tx_num = 0, rx_num = 0;
	snd_pcm_format_t format = SNDRV_PCM_FORMAT_S24_LE;
	int count = 2;

	if (pme_is_chip(rtd->dai_link)) {
		if (rtd->dai_link->id != SLIMBUS_6_RX || hp_bits != 24)
			format = SNDRV_PCM_FORMAT_S16_LE;
		/* As many channels as the chip's mixer has switched on for this link. */
		if (!snd_soc_dai_get_channel_map(snd_soc_rtd_to_codec(rtd, 0), &tx_num, tx, &rx_num, rx) &&
		    (tx_num || rx_num))
			count = tx_num ? tx_num : rx_num;
	}
	rate->min = rate->max = 48000;
	channels->min = channels->max = count;
	snd_mask_none(hw_param_mask(params, SNDRV_PCM_HW_PARAM_FORMAT));
	params_set_format(params, format);
	return 0;
}

static int pme_startup(struct snd_pcm_substream *substream)
{
	struct snd_soc_pcm_runtime *rtd = snd_soc_substream_to_rtd(substream);
	struct snd_soc_dai *cpu = snd_soc_rtd_to_cpu(rtd, 0);
	struct snd_soc_dai *codec = snd_soc_rtd_to_codec(rtd, 0);
	int ret;

	if (cpu->id != QUATERNARY_MI2S_RX)
		return 0;
	ret = snd_soc_dai_set_fmt(codec, SND_SOC_DAIFMT_I2S | SND_SOC_DAIFMT_NB_NF | SND_SOC_DAIFMT_CBC_CFC);
	if (ret)
		return ret;
	ret = snd_soc_dai_set_fmt(cpu, SND_SOC_DAIFMT_I2S | SND_SOC_DAIFMT_NB_NF | SND_SOC_DAIFMT_BP_FP);
	if (ret)
		return ret;
	ret = snd_soc_dai_set_sysclk(cpu, Q6AFE_LPASS_CLK_ID_QUAD_MI2S_IBIT, BIT_CLOCK,
				     SNDRV_PCM_STREAM_PLAYBACK);
	if (ret)
		dev_err(rtd->dev, "bit clock on failed: %d\n", ret);
	return ret;
}

static void pme_shutdown(struct snd_pcm_substream *substream)
{
	struct snd_soc_pcm_runtime *rtd = snd_soc_substream_to_rtd(substream);
	struct snd_soc_dai *cpu = snd_soc_rtd_to_cpu(rtd, 0);
	int ret;

	if (cpu->id != QUATERNARY_MI2S_RX)
		return;
	ret = snd_soc_dai_set_sysclk(cpu, Q6AFE_LPASS_CLK_ID_QUAD_MI2S_IBIT, 0,
				     SNDRV_PCM_STREAM_PLAYBACK);
	if (ret)
		dev_err(rtd->dev, "bit clock off failed: %d\n", ret);
}

/* Tells the sound processor which SLIMbus channels the chip uses. */
static int pme_chip_hw_params(struct snd_pcm_substream *substream, struct snd_pcm_hw_params *params)
{
	struct snd_soc_pcm_runtime *rtd = snd_soc_substream_to_rtd(substream);
	unsigned int tx[CHIP_PORTS], rx[CHIP_PORTS], tx_num = 0, rx_num = 0;
	struct snd_soc_dai *cpu = snd_soc_rtd_to_cpu(rtd, 0);
	int ret;

	ret = snd_soc_dai_get_channel_map(snd_soc_rtd_to_codec(rtd, 0), &tx_num, tx, &rx_num, rx);
	if (ret)
		return ret;
	if (!tx_num && !rx_num) {
		dev_err(rtd->dev, "no channel of the sound chip is switched on\n");
		return -EINVAL;
	}
	if (substream->stream == SNDRV_PCM_STREAM_PLAYBACK)
		return snd_soc_dai_set_channel_map(cpu, 0, NULL, rx_num, rx);
	return snd_soc_dai_set_channel_map(cpu, tx_num, tx, 0, NULL);
}

/* Two switches for the sound server: something to play to, and with a microphone. */
static struct snd_soc_jack_pin pme_pins[] = {
	{ .pin = "Headphone Jack", .mask = SND_JACK_HEADPHONE },
	{ .pin = "Mic Jack", .mask = SND_JACK_MICROPHONE },
};

static int pme_chip_init(struct snd_soc_pcm_runtime *rtd)
{
	struct pme_card *pme = snd_soc_card_get_drvdata(rtd->card);
	struct snd_soc_dai *codec = snd_soc_rtd_to_codec(rtd, 0);
	unsigned int rx[13], tx[16];
	int i, ret;

	for (i = 0; i < ARRAY_SIZE(rx); i++)
		rx[i] = 144 + i;
	for (i = 0; i < ARRAY_SIZE(tx); i++)
		tx[i] = 128 + i;
	/* The same for every link of the chip; setting it twice would empty lists that are in use. */
	if (pme->jack_ready)
		return 0;
	ret = snd_soc_dai_set_channel_map(codec, ARRAY_SIZE(tx), tx, ARRAY_SIZE(rx), rx);
	if (ret)
		return ret;
	ret = snd_soc_dai_set_sysclk(codec, 0, CHIP_CLOCK, SNDRV_PCM_STREAM_PLAYBACK);
	if (ret)
		return ret;
	ret = snd_soc_card_jack_new_pins(rtd->card, "Headset Jack", SND_JACK_HEADSET | SND_JACK_MECHANICAL |
					 SND_JACK_BTN_0 | SND_JACK_BTN_1 | SND_JACK_BTN_2, &pme->jack,
					 pme_pins, ARRAY_SIZE(pme_pins));
	if (ret)
		return ret;
	/* Buttons of the headset, as HTC has them */
	snd_jack_set_key(pme->jack.jack, SND_JACK_BTN_0, KEY_MEDIA);
	snd_jack_set_key(pme->jack.jack, SND_JACK_BTN_1, KEY_VOLUMEUP);
	snd_jack_set_key(pme->jack.jack, SND_JACK_BTN_2, KEY_VOLUMEDOWN);
	pme->jack_ready = true;
	ret = snd_soc_component_set_jack(codec->component, &pme->jack, NULL);
	if (ret && ret != -ENOTSUPP)
		dev_warn(rtd->dev, "no plug detection: %d\n", ret);
	return 0;
}

static void pme_chip_exit(struct snd_soc_pcm_runtime *rtd)
{
	struct pme_card *pme = snd_soc_card_get_drvdata(rtd->card);

	if (pme->jack_ready)
		snd_soc_component_set_jack(snd_soc_rtd_to_codec(rtd, 0)->component, NULL, NULL);
	pme->jack_ready = false;
}

static const struct snd_soc_ops pme_ops = {
	.startup = pme_startup,
	.shutdown = pme_shutdown,
};

static const struct snd_soc_ops pme_chip_ops = {
	.hw_params = pme_chip_hw_params,
};

/* The playback channels must be there before the routing connects to them, whatever the node order. */
static int pme_channels_first(const void *a, const void *b)
{
	const struct snd_soc_dai_link *x = a, *y = b;

	if (x->no_pcm != y->no_pcm)
		return x->no_pcm ? 1 : -1;
	return x->id - y->id;
}

static int pme_probe(struct platform_device *pdev)
{
	struct snd_soc_dai_link *link;
	struct snd_soc_card *card;
	struct pme_card *pme;
	int i, ret;

	if (jack != !!of_device_is_compatible(pdev->dev.of_node, "htc,pme-sndcard"))
		return -ENODEV;
	pme = devm_kzalloc(&pdev->dev, sizeof(*pme), GFP_KERNEL);
	if (!pme)
		return -ENOMEM;
	card = &pme->card;
	card->driver_name = "htc-pme";
	card->dev = &pdev->dev;
	card->owner = THIS_MODULE;
	dev_set_drvdata(&pdev->dev, card);
	snd_soc_card_set_drvdata(card, pme);
	ret = qcom_snd_parse_of(card);
	if (ret)
		return ret;
	sort(card->dai_link, card->num_links, sizeof(*link), pme_channels_first, NULL);
	for_each_card_prelinks(card, i, link) {
		if (!link->no_pcm)
			continue;
		link->be_hw_params_fixup = pme_fixup;
		link->ops = &pme_ops;
		if (pme_is_chip(link)) {
			link->ops = &pme_chip_ops;
			link->init = pme_chip_init;
			link->exit = pme_chip_exit;
		}
	}
	return devm_snd_soc_register_card(&pdev->dev, card);
}

static const struct of_device_id pme_match[] = {
	{ .compatible = "htc,pme-sndcard" },
	{ .compatible = "htc,pme-speaker" },
	{ }
};
MODULE_DEVICE_TABLE(of, pme_match);

static struct platform_driver pme_driver = {
	.probe = pme_probe,
	.driver = { .name = "htc-pme-sound", .of_match_table = pme_match },
};
module_platform_driver(pme_driver);
MODULE_DESCRIPTION("HTC 10 sound card");
MODULE_LICENSE("GPL");
