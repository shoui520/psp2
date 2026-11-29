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

#if !defined(___DECI_NTF___H___)
#define ___DECI_NTF___H___

#include <linux/types.h>
#include <linux/fs.h>
#include <linux/cdev.h>
#if defined(DECI_DRIVER_HOST_LINUX)
#include <linux/usb.h>
#endif
#include "deci_defs.h"
#include "deci_node_list.h"
#include "dev_notify_defs.h"
#include "deci_cmsg.h"

#define DECI_NTF_BUF_SIZE	(SCE_DECI_USB_DEV_NOTIFY_HEADER_SIZE \
	+ SCE_DECI_USB_DEV_NOTIFY_ENTRY_SIZE * (SCE_DECI_NUM_CHAR_DEVICES-1))

struct	_node_usb;
#if defined(DECI_DRIVER_CP_LINUX)
struct	_deci_function_info;
#endif

/* --------------------------
 * struct deci_ntf_init_param
 * -------------------------- */
typedef struct _deci_ntf_init_param
{
	int						major_no;
} deci_ntf_init_param;

/* --------------------------
 * struct deci_ntf_node_param
 * -------------------------- */
typedef struct _deci_ntf_node_param
{
#if defined(DECI_DRIVER_HOST_LINUX)
	struct usb_interface*	u_intf;
#endif
#if defined(DECI_DRIVER_CP_LINUX)
	struct _deci_function_info*	f_info;
#endif
	dev_notify_enttype		enttype;
	deci_cmsg_serial_id		serial_id;
} deci_ntf_node_param;


/* ---------------
 * struct deci_ntf
 * --------------- */
typedef struct
{
	deci_node_list*		node_list;
	spinlock_t			nl_lk;  /* for accessing node_list */

	int					major_no;

	struct cdev			cdev;		/* Character Device */
	volatile int		cdev_added:1;	/* init state of cdev; used for cleanup */

	atomic_t			rd_mtx; /* for single-open */
	wait_queue_head_t	rd_wq;  /* for poll */
	unsigned long		rd_updated;
	unsigned char		buf[DECI_NTF_BUF_SIZE];
	int					buf_len;
	int					rd_len;
} deci_ntf;

extern void			deci_ntf_debugprint(deci_ntf* this);

extern deci_ntf*	deci_ntf_new(deci_ntf_init_param* param);
extern void			deci_ntf_delete(deci_ntf* this);
extern int			deci_ntf_add_node(deci_ntf* this, deci_ntf_node_param* param);
extern void			deci_ntf_remove_node(deci_ntf* this, struct _node_usb* usb);


#endif /* ___DECI_NTF___H___ */
