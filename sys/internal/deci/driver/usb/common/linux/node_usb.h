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

#if !defined(___NODE_USB____H___)
#define ___NODE_USB____H___

#if defined(DECI_DRIVER_HOST_LINUX)
#include <linux/usb.h>
#endif

struct	_deci_msg;
struct	_deci_cmsg;
#if defined(DECI_DRIVER_CP_LINUX)
struct	_deci_function_info;
#endif


typedef void	(*deci_cmsg_event_cb)(void* cmsg_event_prm, struct _deci_cmsg* cmsg);

/* ---------------------------
 * struct node_usb_init_param
 * --------------------------- */
typedef struct _node_usb_init_param
{
#if defined(DECI_DRIVER_HOST_LINUX)
	struct usb_interface*	u_intf;
#endif
#if defined(DECI_DRIVER_CP_LINUX)
	struct _deci_function_info*	f_info;
#endif
#if !defined(DECI_DEBUG_NO_CTRL)
	deci_cmsg_event_cb	cmsg_event_cb;
	void*				cmsg_event_prm;
#endif
} node_usb_init_param;


/* ---------------
 * struct node_usb
 * --------------- */
typedef struct _node_usb
{
	/*struct _deci_node*		node;*/

#if defined(DECI_DRIVER_HOST_LINUX)
	struct usb_device*		u_dev;
	struct usb_interface*	u_intf;
	__u8					ep_bin;	/* bulk in */
	__u8					ep_bout;/* bulk out */
#endif

#if defined(DECI_DRIVER_CP_LINUX)
	struct _deci_function_info*	f_info;
#endif


#if !defined(DECI_DEBUG_NO_CTRL)
#if defined(DECI_DRIVER_HOST_LINUX)
	struct timer_list	cmsg_timer;
#endif
	deci_cmsg_event_cb	cmsg_event_cb;
	void*				cmsg_event_prm;
#endif
} node_usb;


extern node_usb*	node_usb_new(const node_usb_init_param* param);
extern void			node_usb_delete(node_usb* this);
extern int			node_usb_start(node_usb* this);
extern void			node_usb_stop(node_usb* this);

#if !defined(DECI_DEBUG_NO_CTRL)
extern int			node_usb_set_cmsg_impl(node_usb* this,
									unsigned char in_intr,
									struct _deci_cmsg* cmsg);
#define node_usb_set_cmsg(this, cmsg)	node_usb_set_cmsg_impl(this, 0, cmsg)
#define node_usb_set_cmsg_i(this, cmsg)	node_usb_set_cmsg_impl(this, 1, cmsg)
#endif

extern int			node_usb_xfer_impl(node_usb* this,
									unsigned char in_intr,
									struct _deci_msg* msg);
#define node_usb_xfer(this, msg)	node_usb_xfer_impl(this, 0, msg)
#define node_usb_xfer_i(this, msg)	node_usb_xfer_impl(this, 1, msg)

#if defined(DECI_DRIVER_CP_LINUX)
#if !defined(DECI_DEBUG_NO_CTRL)
extern int	node_usb_event_recv_ctrl_i(node_usb* this,
										const struct usb_ctrlrequest* ctrl,
										unsigned char* buf, int buf_len);
#endif
#endif

#endif /* ___NODE_USB____H___ */
