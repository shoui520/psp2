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
#include <linux/module.h>
#include <linux/fs.h>
#include <linux/device.h>
#include <linux/proc_fs.h>

#include <asm/arch/gpio.h>

#include "gpio_grover.h"
#include "gpio_read_handler.h"
#include "gpio_pin.h"

static int gpio_read_handler(int    a_gpio_pin,
			     char  *a_buf,
			     char **a_start,
			     off_t  a_offset,
			     int    a_count,
			     int   *a_eof,
			     void  *a_data)
{
    int gpio_value;
    int size;

    if (unlikely(a_gpio_pin < 0)) {
	printk(KERN_DEBUG
	       "[sce_gpio] read: GPIO %d does not exist.\n",
	       a_gpio_pin);
	return a_count;
    }

    if (likely(a_gpio_pin >= 0)) {
	gpio_value = sce_gpio_get_value(a_gpio_pin);
    } else {
	gpio_value = 0;
    }
    size = snprintf(a_buf, a_count, "%d\n", gpio_value);
    *a_eof = 1;
    return size;
}

#define SIMPLE_GPIO_READ_HANDLER(name, port) \
int gpio_read_handler_##name(char  *a_buf, \
			     char **a_start, \
			     off_t  a_offset, \
			     int    a_count, \
			     int   *a_eof, \
			     void  *a_data) \
{ \
    return gpio_read_handler(gpio_pin(port), \
			     a_buf, \
			     a_start, \
			     a_offset, \
			     a_count, \
			     a_eof, \
			     a_data); \
}

SIMPLE_GPIO_READ_HANDLER(F0001, GPIO_F0001);
SIMPLE_GPIO_READ_HANDLER(F0002, GPIO_F0002);
SIMPLE_GPIO_READ_HANDLER(F0003, GPIO_F0003);
SIMPLE_GPIO_READ_HANDLER(F0004, GPIO_F0004);
SIMPLE_GPIO_READ_HANDLER(F0005, GPIO_F0005);
SIMPLE_GPIO_READ_HANDLER(F0018, GPIO_F0018);

SIMPLE_GPIO_READ_HANDLER(F0006, GPIO_F0006);
SIMPLE_GPIO_READ_HANDLER(F0007, GPIO_F0007);

#if 1
SIMPLE_GPIO_READ_HANDLER(F0025, GPIO_F0025);
#endif

SIMPLE_GPIO_READ_HANDLER(F0040, GPIO_F0040);
SIMPLE_GPIO_READ_HANDLER(F0041, GPIO_F0041);

int gpio_read_handler_F0028(char  *a_buf,
			    char **a_start,
			    off_t  a_offset,
			    int    a_count,
			    int   *a_eof,
			    void  *a_data)
{
    int f0028;
    int size;

    if (likely(gpio_pin(GPIO_F0008) >= 0)) {
	f0028 = ((sce_gpio_get_value(gpio_pin(GPIO_F0008)) |
		  (sce_gpio_get_value(gpio_pin(GPIO_F0009)) << 1) |
		  (sce_gpio_get_value(gpio_pin(GPIO_F000a)) << 2) |
		  (sce_gpio_get_value(gpio_pin(GPIO_F000b)) << 3) |
		  (sce_gpio_get_value(gpio_pin(GPIO_F000c)) << 4) |
		  (sce_gpio_get_value(gpio_pin(GPIO_F000d)) << 5) |
		  (sce_gpio_get_value(gpio_pin(GPIO_F000e)) << 6) |
		  (sce_gpio_get_value(gpio_pin(GPIO_F000f)) << 7))) ^ 0xff;
    } else {
	f0028 = 0;
    }
    size = snprintf(a_buf, a_count, "%02x\n", f0028);
    *a_eof = 1;
    return size;
}

int gpio_read_handler_F0029(char  *a_buf,
			    char **a_start,
			    off_t  a_offset,
			    int    a_count,
			    int   *a_eof,
			    void  *a_data)
{
    int f0029;
    int size;

    if (likely(gpio_pin(GPIO_F0010) >= 0)) {
	f0029 = ((sce_gpio_get_value(gpio_pin(GPIO_F0010)) |
		 (sce_gpio_get_value(gpio_pin(GPIO_F0011)) << 1) |
		 (sce_gpio_get_value(gpio_pin(GPIO_F0012)) << 2) |
		 (sce_gpio_get_value(gpio_pin(GPIO_F0013)) << 3))) ^ 0xf;
    } else {
	f0029 = 0;
    }
    size = snprintf(a_buf, a_count, "%1x\n", f0029);
    *a_eof = 1;
    return size;
}

int gpio_read_handler_F002a(char  *a_buf,
			    char **a_start,
			    off_t  a_offset,
			    int    a_count,
			    int   *a_eof,
			    void  *a_data)
{
    int size;
    size = snprintf(a_buf, a_count, "%1x\n", g_board_id);
    *a_eof = 1;
    return size;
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
