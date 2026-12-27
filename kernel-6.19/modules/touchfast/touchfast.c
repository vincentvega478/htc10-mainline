// SPDX-License-Identifier: GPL-2.0
/* HTC 10: read only the finger positions for each touch, not the sensor's whole data block. Changes one length in memory; writes nothing to the sensor. */
#include <linux/device.h>
#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/rmi.h>
#include "rmi_driver.h"
#include "rmi_2d_sensor.h"

/* The same as in rmi_f12.c */
struct f12_data {
	struct rmi_2d_sensor sensor;
	struct rmi_2d_sensor_platform_data sensor_pdata;
	bool has_dribble;

	u16 data_addr;

	struct rmi_register_descriptor query_reg_desc;
	struct rmi_register_descriptor control_reg_desc;
	struct rmi_register_descriptor data_reg_desc;

	/* F12 Data1 describes sensed objects */
	const struct rmi_register_desc_item *data1;
	u16 data1_offset;

	/* F12 Data5 describes finger ACM */
	const struct rmi_register_desc_item *data5;
	u16 data5_offset;

	/* F12 Data5 describes Pen */
	const struct rmi_register_desc_item *data6;
	u16 data6_offset;


	/* F12 Data9 reports relative data */
	const struct rmi_register_desc_item *data9;
	u16 data9_offset;

	const struct rmi_register_desc_item *data15;
	u16 data15_offset;

	unsigned long *abs_mask;
	unsigned long *rel_mask;
};


static int is_named(struct device *d, const void *n) { return !strcmp(dev_name(d), n); }

static int __init tf_init(void)
{
	struct device *i2c, *rmi = NULL, *fn = NULL;
	struct f12_data *f;
	int want, ret = -ENODEV;

	i2c = bus_find_device_by_name(&i2c_bus_type, NULL, "0-0020");
	if (i2c)
		rmi = device_find_child(i2c, "rmi4-00", is_named);
	if (rmi)
		fn = device_find_child(rmi, "rmi4-00.fn12", is_named);
	if (!fn || !(f = dev_get_drvdata(fn))) {
		pr_info("touchfast: no touch sensor found\n");
		goto out;
	}
	ret = -EINVAL;
	if (!f->sensor.fn || &f->sensor.fn->dev != fn || !f->data1 || f->sensor.nbr_fingers != 10 ||
	    f->data1->reg_size != 80 || f->data1_offset > 32 || f->sensor.pkt_size < 80 || f->sensor.pkt_size > 8192) {
		pr_info("touchfast: values are not as expected, nothing changed\n");
		goto out;
	}
	want = f->data1_offset + f->data1->reg_size;
	pr_info("touchfast: reading %d instead of %d bytes per touch (positions start at %d)\n", want, f->sensor.pkt_size, f->data1_offset);
	if (want < f->sensor.pkt_size)
		WRITE_ONCE(f->sensor.pkt_size, want);
	ret = 0;
out:
	put_device(fn);
	put_device(rmi);
	put_device(i2c);
	return ret;
}
module_init(tf_init);
MODULE_DESCRIPTION("HTC 10 faster touch reading");
MODULE_LICENSE("GPL");
