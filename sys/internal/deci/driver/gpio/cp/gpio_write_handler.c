/*
 *  gpio driver
 *
 *  Copyright (C) 2010 Sony Computer Entertainment Inc.
 *  Copyright 2010 Sony Corp.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; version 2 of the License.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */

#include <linux/init.h>
#include <linux/delay.h>
#include <linux/module.h>
#include <linux/fs.h>
#include <linux/device.h>
#include <linux/proc_fs.h>

#include <asm/arch/gpio.h>

#include "gpio_grover.h"
#include "gpio_write_handler.h"
#include "gpio_pin.h"

static int gpio_write_handler(int		a_gpio_pin,
			      struct file       *a_file,
			      const char __user *a_buffer,
			      unsigned long      a_count,
			      void              *a_data)
{
    if (unlikely(a_gpio_pin < 0)) {
	printk(KERN_DEBUG
	       "[sce_gpio] write: GPIO %d does not exist.\n",
	       a_gpio_pin);
	return a_count;
    }
    switch (*a_buffer) {
    case '0':
    case '1':
	if ((a_count >= 2) && (unlikely(*(a_buffer + 1) > ' '))) break;
	sce_gpio_set_value(a_gpio_pin, *(a_buffer) - '0');
	break;
    }
    return a_count;
}

#define SIMPLE_GPIO_WRITE_HANDLER(name, port) \
int gpio_write_handler_##name(struct file       *a_file, \
			      const char __user *a_buffer, \
			      unsigned long      a_count, \
			      void              *a_data) \
{ \
    return gpio_write_handler(gpio_pin(port), \
			      a_file, \
			      a_buffer, \
			      a_count, \
			      a_data); \
}

SIMPLE_GPIO_WRITE_HANDLER(F0014, GPIO_F0014);
SIMPLE_GPIO_WRITE_HANDLER(F0015, GPIO_F0015);
SIMPLE_GPIO_WRITE_HANDLER(F0016, GPIO_F0016);
SIMPLE_GPIO_WRITE_HANDLER(F0017, GPIO_F0017);

SIMPLE_GPIO_WRITE_HANDLER(F0018, GPIO_F0018);
SIMPLE_GPIO_WRITE_HANDLER(F001a, GPIO_F001a);

SIMPLE_GPIO_WRITE_HANDLER(F001b, GPIO_F001b);
SIMPLE_GPIO_WRITE_HANDLER(F001c, GPIO_F001c);
SIMPLE_GPIO_WRITE_HANDLER(F001d, GPIO_F001d);

SIMPLE_GPIO_WRITE_HANDLER(F001e, GPIO_F001e);
SIMPLE_GPIO_WRITE_HANDLER(F001f, GPIO_F001f);

SIMPLE_GPIO_WRITE_HANDLER(F0019, GPIO_F0019);

SIMPLE_GPIO_WRITE_HANDLER(F0020, GPIO_F0020);
SIMPLE_GPIO_WRITE_HANDLER(F0021, GPIO_F0021);
SIMPLE_GPIO_WRITE_HANDLER(F0022, GPIO_F0022);
SIMPLE_GPIO_WRITE_HANDLER(F0023, GPIO_F0023);
SIMPLE_GPIO_WRITE_HANDLER(F0024, GPIO_F0024);

SIMPLE_GPIO_WRITE_HANDLER(F0042, GPIO_F0042);
SIMPLE_GPIO_WRITE_HANDLER(F0043, GPIO_F0043);

int gpio_write_handler_F0044(struct file       *a_file,
			     const char __user *a_buffer,
			     unsigned long      a_count,
			     void              *a_data)
{
    switch (*a_buffer) {
    case '0':
    case '1':
	if ((a_count >= 2) && (unlikely(*(a_buffer + 1) > ' '))) break;
	sce_gpio_set_value(gpio_pin(GPIO_F0042), *(a_buffer) - '0');
	udelay(1);
	sce_gpio_set_value(gpio_pin(GPIO_F0043), *(a_buffer) - '0');
	break;
    }
    return a_count;
}

int gpio_write_handler_F0045(struct file       *a_file,
			     const char __user *a_buffer,
			     unsigned long      a_count,
			     void              *a_data)
{
    enum {
	chg_pinsel_g80_addr = 0xc0140214,
	chg_pull_g80_addr   = 0xc0140328
    };
    u_int32_t reg;
    static u_int32_t chg_pinsel_g80;
    static u_int32_t chg_pull_g80;

    switch (*a_buffer) {
    case '1':
	chg_pinsel_g80 = inl(IO_ADDRESS(chg_pinsel_g80_addr));
	reg  = chg_pinsel_g80;
	reg &= ~0x000003c0;
	reg |=  0x00000140;
	outl(reg, IO_ADDRESS(chg_pinsel_g80_addr));

	chg_pull_g80 = inl(IO_ADDRESS(chg_pull_g80_addr));
	reg  = chg_pull_g80;
	reg &= ~0x000ff000;
	reg |=  0x00011000;
	outl(reg, IO_ADDRESS(chg_pull_g80_addr));
	break;

    case '0':
	if ((chg_pinsel_g80 == 0) || (chg_pull_g80   == 0)) break;
	outl(chg_pull_g80,   IO_ADDRESS(chg_pull_g80_addr));
	outl(chg_pinsel_g80, IO_ADDRESS(chg_pinsel_g80_addr));
	break;

    default:
	break;
    }
    return a_count;
}

int gpio_write_handler_F0046(struct file       *a_file,
			     const char __user *a_buffer,
			     unsigned long      a_count,
			     void              *a_data)
{
    switch (g_board_id) {
    case board_01:
    case board_02:
    case board_03:
	sce_gpio_set_value(gpio_pin(GPIO_F0042), 0);
	udelay(1);
	sce_gpio_set_value(gpio_pin(GPIO_F0042), 1);
	break;
    case board_04:
    case board_05:
    default:
	sce_gpio_set_value(gpio_pin(GPIO_F0042), 1);
	udelay(1);
	sce_gpio_set_value(gpio_pin(GPIO_F0042), 0);
	break;
    }
    udelay(1);
    sce_gpio_set_value(gpio_pin(GPIO_F0043), 1);
    return a_count;
}

/*
 * Local variables:
 * mode: c
 * tab-width: 8
 * c-basic-offset: 4
 * coding: utf-8
 * End:
 */
/* vi: set tabstop=8: set shiftwidth=4 */
