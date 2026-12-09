/*
 * /etc/eeprom/usb-hub-config.img: the configuration the devkit's USB hub controller, an
 * SMSC USB2512, loads from its EEPROM when it leaves reset. /etc/eeprom/eeprom writes the
 * image to the EEPROM over /dev/i2c-0.
 *
 * The layout is the controller's register map, 256 bytes; the build compiles this object
 * and takes its data section as the image.
 */
#include <stdint.h>

/* config1 */
#define USB251X_SELF_POWERED		0x80
#define USB251X_HIGH_SPEED_DISABLE	0x20
#define USB251X_MULTI_TT		0x10
#define USB251X_EOP_DISABLE		0x08
#define USB251X_SENSE_PER_PORT		0x02	/* over-current sensing, port by port */
#define USB251X_SWITCH_PER_PORT		0x01	/* port power switching, port by port */

/* config2 */
#define USB251X_DYNAMIC_POWER		0x80	/* self or bus powered, as the supply is */
#define USB251X_OC_TIMER_2MS		0x10	/* over-current shutdown after 2 ms */
#define USB251X_COMPOUND_DEVICE		0x08

#define USB251X_PORT(port)		(1 << (port))
#define USB251X_MILLIAMPERES(current)	((current) / 2)
#define USB251X_MILLISECONDS(delay)	((delay) / 2)

struct usb251x_config {
	uint16_t vendor_id;
	uint16_t product_id;
	uint16_t device_id;
	uint8_t config1;
	uint8_t config2;
	uint8_t config3;
	uint8_t non_removable_devices;
	uint8_t port_disable_self_powered;
	uint8_t port_disable_bus_powered;
	uint8_t max_power_self_powered;
	uint8_t max_power_bus_powered;
	uint8_t hub_current_self_powered;
	uint8_t hub_current_bus_powered;
	uint8_t power_on_time;
	uint8_t language_id_high;
	uint8_t language_id_low;
	uint8_t manufacturer_string_length;
	uint8_t product_string_length;
	uint8_t serial_string_length;
	uint16_t manufacturer_string[31];
	uint16_t product_string[31];
	uint16_t serial_string[31];
	uint8_t battery_charging_enable;
	uint8_t reserved_registers[37];
	uint8_t boost_upstream;
	uint8_t reserved_boost;
	uint8_t boost_downstream;
	uint8_t reserved_swap;
	uint8_t port_swap;
	uint8_t port_remap_low;
	uint8_t port_remap_high;
	uint8_t reserved_command[2];
	uint8_t status_command;
} __attribute__((packed));

struct usb251x_config usb_hub_config = {
	.vendor_id = 0x0424,			/* SMSC */
	.product_id = 0x2512,
	.device_id = 0x0aa0,
	.config1 = USB251X_SELF_POWERED | USB251X_EOP_DISABLE | USB251X_SENSE_PER_PORT |
		   USB251X_SWITCH_PER_PORT,
	.config2 = USB251X_DYNAMIC_POWER | USB251X_OC_TIMER_2MS | USB251X_COMPOUND_DEVICE,
	.non_removable_devices = USB251X_PORT(1),
	.max_power_self_powered = USB251X_MILLIAMPERES(100),
	.max_power_bus_powered = USB251X_MILLIAMPERES(500),
	.hub_current_self_powered = USB251X_MILLIAMPERES(100),
	.hub_current_bus_powered = USB251X_MILLIAMPERES(500),
	.power_on_time = USB251X_MILLISECONDS(100),
};
