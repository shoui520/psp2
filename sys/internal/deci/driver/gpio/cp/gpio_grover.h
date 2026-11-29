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

#ifndef _SCE_DECI_GPIO_GROVER_H
#define _SCE_DECI_GPIO_GROVER_H

enum {
    board_01 = 0,
    board_02 = 1,
    board_03 = 2,
    board_04 = 3,
    board_05 = 4,
};

extern int g_board_id;

static inline int sce_gpio_get_value(unsigned gpio)
{
    if (gpio <= GPIO_GPIO_LAST) {
	return __gpio_get_value(gpio);
    } else {
	return -EINVAL;
    }
}

static inline void sce_gpio_set_value(unsigned gpio, int value)
{
    if (gpio <= GPIO_GPIO_LAST) __gpio_set_value(gpio, value);
}

static inline int sce_gpio_set_direction(unsigned gpio, int is_input)
{
    return __gpio_set_direction(gpio, is_input);
}

static inline int sce_gpio_get_direction(unsigned gpio)
{
    return __gpio_get_direction(gpio);
}

#endif /* _SCE_DECI_GPIO_GROVER_H */

/*
 * Local variables:
 * mode: c
 * tab-width: 8
 * c-basic-offset: 4
 * coding: utf-8
 * End:
 */
/* vi: set tabstop=8: set shiftwidth=4 */

