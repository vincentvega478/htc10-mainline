// SPDX-License-Identifier: GPL-2.0
/*
 * HTC 10: the two entries in shared memory that HTC's modem program expects, after HTC's htc_radio_smem.c.
 * Must be loaded before the modem starts: the first entry also holds an address for the modem's own log. It is
 * always written as "no log" here. The second one passes on the phone's identity from the boot loader; its
 * contents are never printed.
 */
#include <linux/module.h>
#include <linux/of.h>
#include <linux/soc/qcom/smem.h>

#define VENDOR0		134
#define VENDOR1		135
#define HTC_VERSION	0x20140901
#define APP_IN_HLOS	BIT(5)

struct htc_smem {
	u32 version, struct_size, run_mode, flag, flag1, flag2;
	u32 log_magic, log_base, log_size;
	u8 rom_ver[16];
	u32 nv_backup;
	u8 rcms_name[64];
	u32 ril_fatal;
	u8 sku_name[128];
	u8 reserved[1796];
};

struct htc_secure_smem {
	u32 version, struct_size, secure_flag, pid;
	u8 cid[8], imei[16], imei2[16], meid[16], skuid[48];
	u8 reserved[8072];
};

static void *entry(struct device_node *np, int item, size_t want)
{
	size_t size = 0;
	void *p;
	int ret = qcom_smem_alloc(QCOM_SMEM_HOST_ANY, item, want);

	if (ret && ret != -EEXIST)
		return ERR_PTR(ret);
	p = qcom_smem_get(QCOM_SMEM_HOST_ANY, item, &size);
	if (!IS_ERR(p) && size < want)
		return ERR_PTR(-ENOSPC);
	return p;
}

static int __init htcsmem_init(void)
{
	struct device_node *np = of_find_node_by_path("/chosen/radio");
	struct htc_secure_smem *s;
	struct htc_smem *m;
	int bad = 0;

	/* The original's sizes; 2048 and 8192 by its comments, but sizeof() counts. */
	if (!of_machine_is_compatible("htc,pme") || !np) {
		of_node_put(np);
		return -ENODEV;
	}
	m = entry(np, VENDOR0, sizeof(*m));
	s = entry(np, VENDOR1, sizeof(*s));
	if (IS_ERR(m) || IS_ERR(s)) {
		pr_err("htcsmem: no shared memory: %ld %ld\n", IS_ERR(m) ? PTR_ERR(m) : 0, IS_ERR(s) ? PTR_ERR(s) : 0);
		of_node_put(np);
		return -ENOMEM;
	}
	memset(m, 0, sizeof(*m));
	memset(s, 0, sizeof(*s));

	bad += !!of_property_read_u32(np, "secure_flag", &s->secure_flag);
	bad += !!of_property_read_u32(np, "htc_smem_pid", &s->pid);
	bad += !!of_property_read_u8_array(np, "htc_smem_cid", s->cid, sizeof(s->cid));
	bad += !!of_property_read_u8_array(np, "htc_smem_imei", s->imei, sizeof(s->imei));
	bad += !!of_property_read_u8_array(np, "htc_smem_imei2", s->imei2, sizeof(s->imei2));
	bad += !!of_property_read_u8_array(np, "htc_smem_meid", s->meid, sizeof(s->meid));
	bad += !!of_property_read_u8_array(np, "sku_id", s->skuid, sizeof(s->skuid));
	of_node_put(np);
	s->version = HTC_VERSION;
	s->struct_size = sizeof(*s);

	m->struct_size = sizeof(*m);
	m->run_mode = APP_IN_HLOS;
	m->version = HTC_VERSION;
	wmb(); /* before the modem looks at it */
	pr_info("htcsmem: ready, sizes %zu and %zu, no log, %d of 7 values missing\n", sizeof(*m), sizeof(*s), bad);
	return 0;
}
module_init(htcsmem_init);

/* The entries stay: the modem may use them at any time. */
static void __exit htcsmem_exit(void) { }
module_exit(htcsmem_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("HTC 10: shared memory entries for the modem");
