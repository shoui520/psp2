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

#include <linux/init.h>
#include <linux/module.h>
#include <linux/fs.h>
#include <linux/cdev.h> /* character device */
#include <linux/device.h>
#include <linux/usb/composite.h>
#include "deci_defs.h"
#include "deci_mgr.h"
#include "deci_ntf.h"
#include "deci_node.h"

#define SCE_DECI_DRIVER_AUTHOR	"SCEI"
#define SCE_DECI_DRIVER_DESC	"USB DECI4p Gadget Driver"
#define SCE_DECI_DRIVER_LICENSE	"GPL"

/* reducing size ... */
#include "g_deci.c"
#include "node_usb_gadget.c"
#include "../common/linux/node_cdev.c"
#include "../common/linux/deci_mpool.c"
#include "../common/linux/deci_node.c"
#include "../common/linux/deci_node_list.c"
#include "../common/linux/deci_ntf.c"


MODULE_AUTHOR(SCE_DECI_DRIVER_AUTHOR);
MODULE_DESCRIPTION(SCE_DECI_DRIVER_DESC);
MODULE_LICENSE(SCE_DECI_DRIVER_LICENSE);
