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

#ifndef _SCE_DECI_GPIO_PIN_H
#define _SCE_DECI_GPIO_PIN_H

#include "gpio_grover.h"

enum {
    GPIO_F0000 = 0,
    GPIO_F0001,
    GPIO_F0002,
    GPIO_F0003,
    GPIO_F0004,
    GPIO_F0005,
    GPIO_F0006,
    GPIO_F0007,
    GPIO_F0008,
    GPIO_F0009,
    GPIO_F000a,
    GPIO_F000b,
    GPIO_F000c,
    GPIO_F000d,
    GPIO_F000e,
    GPIO_F000f,
    GPIO_F0010,
    GPIO_F0011,
    GPIO_F0012,
    GPIO_F0013,

    GPIO_F0014,
    GPIO_F0015,
    GPIO_F0016,
    GPIO_F0017,
    GPIO_F0018,
    GPIO_F0019,
    GPIO_F001a,
    GPIO_F001b,
    GPIO_F001c,
    GPIO_F001d,
    GPIO_F001e,
    GPIO_F001f,
    GPIO_F0020,
    GPIO_F0021,
    GPIO_F0022,
    GPIO_F0023,
    GPIO_F0024,

    GPIO_F0025,
    GPIO_F0026,

    GPIO_F0040,
    GPIO_F0041,
    GPIO_F0042,
    GPIO_F0043,
};

static inline int gpio_pin_board_01(int a_index);
static inline int gpio_pin_board_02(int a_index);
static inline int gpio_pin_board_03(int a_index);

static inline int gpio_pin_board_01(int a_index)
{
    switch (a_index) {
    /* IN */
    case GPIO_F0000: return GPIO_P0;
    case GPIO_F0010: return GPIO_P2;
    case GPIO_F0011: return GPIO_P3;
    case GPIO_F0012: return GPIO_P4;
    case GPIO_F0013: return GPIO_P5;
    case GPIO_F0002: return GPIO_P81;
    case GPIO_F0003: return GPIO_P72;
    case GPIO_F0004: return GPIO_P82;
    case GPIO_F0005: return GPIO_P74;
    case GPIO_F0007: return GPIO_P95;
    case GPIO_F0018: return GPIO_P0;
    /* OUT */
    case GPIO_F0014: return GPIO_P6;
    case GPIO_F0015: return GPIO_P7;
    case GPIO_F0016: return GPIO_P8;
    case GPIO_F0017: return GPIO_P9;
    case GPIO_F001a: return GPIO_P73;
    case GPIO_F0019: return GPIO_P1;
    /* INT, for testing */
    case GPIO_F0025: return GPIO_P2; /* GPIO_F0010 */
    case GPIO_F0026: return GPIO_P3; /* GPIO_F0011 */
    }
    return -1;
}

static inline int gpio_pin_board_02_03(int a_index)
{
    switch (a_index) {
    /* IN */
    case GPIO_F0000: return GPIO_P0;
    case GPIO_F0010: return GPIO_P2;
    case GPIO_F0011: return GPIO_P3;
    case GPIO_F0012: return GPIO_P4;
    case GPIO_F0013: return GPIO_P5;
    case GPIO_F0008: return GPIO_P63;
    case GPIO_F0009: return GPIO_P64;
    case GPIO_F000a: return GPIO_P65;
    case GPIO_F000b: return GPIO_P67;
    case GPIO_F000c: return GPIO_P68;
    case GPIO_F000d: return GPIO_P59;
    case GPIO_F000e: return GPIO_P61;
    case GPIO_F000f: return GPIO_P62;
    case GPIO_F0001: return GPIO_P51;
    case GPIO_F0002: return GPIO_P71;
    case GPIO_F0003: return GPIO_P72;
    case GPIO_F0004: return GPIO_P82;
    case GPIO_F0005: return GPIO_P74;
    case GPIO_F0006: return GPIO_P50;
    case GPIO_F0007: return GPIO_P95;
    case GPIO_F0018: return GPIO_P0;
    /* OUT */
    case GPIO_F0014: return GPIO_P6;
    case GPIO_F0015: return GPIO_P7;
    case GPIO_F0016: return GPIO_P8;
    case GPIO_F0017: return GPIO_P9;
    case GPIO_F001a: return GPIO_P73;
    case GPIO_F001b: return GPIO_P70;
    case GPIO_F001c: return GPIO_P10;
    case GPIO_F001d: return GPIO_P76;
    case GPIO_F001e: return GPIO_P57;
    case GPIO_F001f: return GPIO_P66;
    case GPIO_F0020: return GPIO_P87;
    case GPIO_F0021: return GPIO_P49;
    case GPIO_F0022: return GPIO_P60;
    case GPIO_F0023: return GPIO_P75;
    case GPIO_F0024: return GPIO_P94;
    case GPIO_F0019: return GPIO_P1;
    /* INT */
    case GPIO_F0025: return GPIO_P58;
    case GPIO_F0026: return GPIO_P69;
    }
    return -1;
}

static inline int gpio_pin_board_02(int a_index)
{
    switch (a_index) {
    /* IN */
    case GPIO_F0041: return GPIO_P84;
    /* OUT */
    case GPIO_F0042: return GPIO_P80;
    case GPIO_F0043: return GPIO_P83;
    }
    return gpio_pin_board_02_03(a_index);
}

static inline int gpio_pin_board_03(int a_index)
{
    switch (a_index) {
    /* IN */
    case GPIO_F0040: return GPIO_P78;
    case GPIO_F0041: return GPIO_P84;
    /* OUT */
    case GPIO_F0042: return GPIO_P80;
    case GPIO_F0043: return GPIO_P83;
    }
    return gpio_pin_board_02_03(a_index);
}

static inline int gpio_pin_board_04(int a_index)
{
    return gpio_pin_board_03(a_index);
}

static inline int gpio_pin_board_05(int a_index)
{
    return gpio_pin_board_03(a_index);
}

static inline int gpio_pin(int a_index)
{
    switch (g_board_id) {
    case board_01:
	return gpio_pin_board_01(a_index);
    case board_02:
	return gpio_pin_board_02(a_index);
    case board_03:
	return gpio_pin_board_03(a_index);
    case board_04:
	return gpio_pin_board_04(a_index);
    case board_05:
    default:
	return gpio_pin_board_05(a_index);
    }
    return -1;
}

#endif /* _SCE_DECI_GPIO_PIN_H */

/*
 * Local variables:
 * mode: c
 * tab-width: 8
 * c-basic-offset: 4
 * coding: utf-8
 * End:
 */
/* vi: set tabstop=8: set shiftwidth=4 */
