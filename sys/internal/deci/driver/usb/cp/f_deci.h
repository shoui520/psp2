/*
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

#if !defined(___F_DECI___H___)
#define ___F_DECI___H___
/* deci_function */

#include <linux/spinlock.h>
#include <linux/device.h>
#include <linux/usb/composite.h>

typedef unsigned int deci_func_ev_type;
/* number of events must be less than 32 */
#define DECI_FUNC_EV_TYPE_START_NODE	((deci_func_ev_type)(0x0000))
#define DECI_FUNC_EV_TYPE_STOP_NODE		((deci_func_ev_type)(0x0001))

struct _node_usb;

/* -------------------------
 * struct deci_function_info
 * ------------------------- */
typedef struct _deci_function_info
{
	struct usb_ep*	in_ep;
	struct usb_ep*	out_ep;

	spinlock_t		lk;
	unsigned int	ep_enable:1;
	unsigned int	node_enable:1;

	struct work_struct	ev_work;
	unsigned long		ev_bits;

	struct _node_usb*	usb;
} deci_function_info;


#endif
