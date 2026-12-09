// SPDX-License-Identifier: GPL-2.0-only
/*
 * LAN9645x die temperature, from the CHIP_TOP PVT sensor.
 *
 * The sensor is off after reset. Setting PVT_SENSOR_CFG.SAMPLE_ENA starts
 * it with the reset-default PVT_CLK_CFG (138, for the 165.625 MHz core
 * clock), TRIM_VAL and sampling mode; the first sample is valid about
 * 16 ms later (DS00006065, section 4.23.3.5).
 */

#include <linux/bitfield.h>
#include <linux/hwmon.h>
#include <linux/polynomial.h>
#include <linux/regmap.h>

#include "lan9645x_main.h"

/*
 * Temperature in millidegrees Celsius from the 10-bit sensor code N. This
 * is the same PVT sensor and data sheet formula as LAN966x; the
 * coefficients are those of drivers/hwmon/lan966x-hwmon.c:
 *
 * T = -3.4627e-11*(N^4) + 1.1023e-7*(N^3) + -1.9165e-4*(N^2) +
 *     3.0604e-1*(N^1) + -5.6197e1
 */
static const struct polynomial lan9645x_pvt_poly_N_to_temp = {
	.terms = {
		{4,  -34627, 1000, 1},
		{3,  110230, 1000, 1},
		{2, -191650, 1000, 1},
		{1,  306040, 1000, 1},
		{0,  -56197,    1, 1}
	}
};

static int lan9645x_hwmon_read(struct device *dev,
			       enum hwmon_sensor_types type, u32 attr,
			       int channel, long *val)
{
	struct lan9645x *lan9645x = dev_get_drvdata(dev);
	u32 data;
	int ret;

	if (type != hwmon_temp || attr != hwmon_temp_input)
		return -EOPNOTSUPP;

	ret = regmap_read(lan_rmap(lan9645x, CHIP_TOP_PVT_SENSOR_STAT),
			  lan_rel_addr(CHIP_TOP_PVT_SENSOR_STAT), &data);
	if (ret)
		return ret;

	if (!CHIP_TOP_PVT_SENSOR_STAT_DATA_VALID_GET(data))
		return -ENODATA;

	*val = polynomial_calc(&lan9645x_pvt_poly_N_to_temp,
			       CHIP_TOP_PVT_SENSOR_STAT_DATA_GET(data));
	return 0;
}

static umode_t lan9645x_hwmon_is_visible(const void *data,
					 enum hwmon_sensor_types type,
					 u32 attr, int channel)
{
	if (type == hwmon_temp && attr == hwmon_temp_input)
		return 0444;
	return 0;
}

static const struct hwmon_channel_info * const lan9645x_hwmon_info[] = {
	HWMON_CHANNEL_INFO(temp, HWMON_T_INPUT),
	NULL
};

static const struct hwmon_ops lan9645x_hwmon_ops = {
	.is_visible = lan9645x_hwmon_is_visible,
	.read = lan9645x_hwmon_read,
};

static const struct hwmon_chip_info lan9645x_hwmon_chip_info = {
	.ops = &lan9645x_hwmon_ops,
	.info = lan9645x_hwmon_info,
};

static void lan9645x_hwmon_disable(void *data)
{
	struct lan9645x *lan9645x = data;

	regmap_update_bits(lan_rmap(lan9645x, CHIP_TOP_PVT_SENSOR_CFG),
			   lan_rel_addr(CHIP_TOP_PVT_SENSOR_CFG),
			   CHIP_TOP_PVT_SENSOR_CFG_SAMPLE_ENA, 0);
}

/* Enable the PVT sensor and register the "lan9645x" hwmon device, both
 * devm-managed on the switch device.
 */
int lan9645x_hwmon_init(struct lan9645x *lan9645x)
{
	struct device *dev = lan9645x->dev;
	struct device *hwmon_dev;
	int ret;

	ret = regmap_update_bits(lan_rmap(lan9645x, CHIP_TOP_PVT_SENSOR_CFG),
				 lan_rel_addr(CHIP_TOP_PVT_SENSOR_CFG),
				 CHIP_TOP_PVT_SENSOR_CFG_SAMPLE_ENA,
				 CHIP_TOP_PVT_SENSOR_CFG_SAMPLE_ENA);
	if (ret)
		return ret;

	ret = devm_add_action_or_reset(dev, lan9645x_hwmon_disable, lan9645x);
	if (ret)
		return ret;

	hwmon_dev = devm_hwmon_device_register_with_info(dev, "lan9645x",
							 lan9645x,
							 &lan9645x_hwmon_chip_info,
							 NULL);
	return PTR_ERR_OR_ZERO(hwmon_dev);
}
