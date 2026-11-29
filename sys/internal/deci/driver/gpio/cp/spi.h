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

#ifndef _SCE_DECI_SPI_H
#define _SCE_DECI_SPI_H

#define SP0_BASE (0xc0120000)

enum {
    SPx_MODE       = 0x00,
    SPx_POL	= 0x04,
    SPx_CONTROL    = 0x08,
    SPx_TX_DATA    = 0x10,
    SPx_RX_DATA    = 0x14,
    SPx_STATUS     = 0x18,
    SPx_RAW_STATUS = 0x1c,
    SPx_ENSET      = 0x20,
    SPx_ENCLR      = 0x24,
    SPx_FFCLR      = 0x28,
    SPx_CONTROL2   = 0x34,
    SPx_TIECS      = 0x38,
};

enum {
    SPx_MODE_NB_A_BIT = 8,
    SPx_MODE_CS_SELA_BIT = 4,

    SPx_POL_CS1_BIT = 3,
};

enum {
    SPx_CONTROL_START  = (1 << 0),
    SPx_CONTROL_RD     = (1 << 2),
    SPx_CONTROL_WRT    = (1 << 3),
    SPx_CONTROL_RX_EMP = (1 << 6),
    SPx_CONTROL_RST    = (1 << 8)
};

#endif /* _SCE_DECI_SPI_H */

/*
 * Local variables:
 * mode: c
 * tab-width: 8
 * c-basic-offset: 4
 * coding: utf-8
 * End:
 */
/* vi: set tabstop=8: set shiftwidth=4 */
