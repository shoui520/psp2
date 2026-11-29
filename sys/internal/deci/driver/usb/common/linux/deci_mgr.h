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

#if !defined(___DECI_MGR___H___)
#define ___DECI_MGR___H___

#include <linux/types.h>
#include <linux/fs.h>
#include <linux/cdev.h>
#include "dev_notify_defs.h"

extern void	deci_mgr_get_cdev_param(dev_notify_enttype enttype, dev_notify_entid entid, dev_t* devno);

#if defined(DECI_DRIVER_CP_LINUX)
struct _deci_node;
extern struct _deci_node*	deci_mgr_get_primary_node(void);
#endif

#endif /* ___DECI_MGR___H___ */
