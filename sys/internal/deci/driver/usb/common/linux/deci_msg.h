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

#if !defined(___DECI_MSG___H___)
#define ___DECI_MSG___H___

#if defined(DECI_DRIVER_HOST_LINUX)
#include <linux/usb.h>
#endif
#include "deci_msg_defs.h"

struct	_deci_msg;

/* request code (vendor specific) */
#define DECI_MSG_CTRL_REQ_DECI_REQ_STATE	((unsigned char)0x60)
#define DECI_MSG_CTRL_REQ_DECI_NOTIF_STATE	((unsigned char)0x61)
#define DECI_MSG_CTRL_REQ_DECI_REQ_INITDATA	((unsigned char)0x62)

typedef unsigned int	deci_msg_type;
#define DECI_MSG_TYPE_MASK_EP		(0x03) /* 000000xx */
#define DECI_MSG_TYPE_MASK_DIR		(0x04) /* 00000x00 */
/*#define DECI_MSG_TYPE_MASK_IN_INTR	(0x08)  0000x000 */
#define DECI_MSG_TYPE_MASK_TAIL		(0x10) /* 000x0000 */
#define	DECI_MSG_TYPE_EP_CTRL		0
/*#define	DECI_MSG_TYPE_EP_INT		1*/
#define	DECI_MSG_TYPE_EP_BULK		2
/*#define	DECI_MSG_TYPE_EP_ISO		3*/
#define DECI_MSG_TYPE_DIR_IN		(0x04)
#define DECI_MSG_TYPE_DIR_OUT		(0x00)
/*#define DECI_MSG_TYPE_IN_INTERRUPT	(0x08)*/
#define DECI_MSG_TYPE_TAIL			(0x10)

typedef void	(*deci_msg_xfer_cb)(void* xfer_cb_prm, struct _deci_msg* msg);

/* ---------------
 * struct deci_msg
 * --------------- */
typedef struct _deci_msg
{
	/* filled when initialized */
	int					msg_buf_len;
	unsigned char*		msg_buf;
#if defined(DECI_DRIVER_HOST_LINUX)
	dma_addr_t			dma_addr;	/* zero if not dma */
#endif
	int					msg_no;	/* for debug */

	/* filled when starting xfer */
	deci_msg_type			msg_type;
#if 0
#if defined(DECI_DRIVER_HOST_LINUX)
	struct usb_ctrlrequest	ctrl_setup_pkt;	/* for ctrl only */
#endif
#endif
	int						xfer_buf_len;

	deci_msg_xfer_cb		xfer_cb;
	void*					xfer_cb_prm;

	/* filled when xfer is completed */
	int						actual_len;
	int						retval;

	/* used when part of msg is read in cdev_read */
	int						read_len;
} deci_msg;

#if defined(DECI_DRIVER_HOST_LINUX)
#if 0
deci_msg*	deci_msg_alloc_ctrl_msg_impl(deci_msg_owner owner, unsigned char in_intr,
										unsigned char req_type, unsigned char req_code,
										unsigned short w_value, unsigned short w_index,
										const unsigned char* buf, unsigned short buf_len);
#define deci_msg_alloc_ctrl_msg(owner, req_type, req_code, val, idx, buf, buf_len) \
	deci_msg_alloc_ctrl_msg_impl(owner, 0, req_type, req_code, val, idx, buf, buf_len)
#define deci_msg_alloc_ctrl_msg_i(owner, req_type, req_code, val, idx, buf, buf_len) \
	deci_msg_alloc_ctrl_msg_impl(owner, 1, req_type, req_code, val, idx, buf, buf_len)
void	deci_msg_free_ctrl_msg(deci_msg* msg);

/* bulk zero msg */
deci_msg*	deci_msg_alloc_bz_msg_impl(deci_msg_owner owner, unsigned char in_intr);
void	deci_msg_free_bz_msg(deci_msg* msg);
#endif
#endif

#endif /* ___DECI_MGS___H___ */
