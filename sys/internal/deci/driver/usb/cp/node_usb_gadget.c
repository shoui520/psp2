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

#include <linux/module.h>
#include <linux/slab.h> /* kmalloc() */
#include "deci_defs.h"
#include "node_usb.h"
#include "deci_msg.h"
#include "deci_cmsg.h"
#include "f_deci.h"

#define MAX_CMSG_BUF_SIZE	32

/* -----
 * new()
 * ----- */
node_usb*	node_usb_new(const node_usb_init_param* param)
{
	node_usb* this = NULL;

	SCE_DEBUG_PRINT("node_usb_new().\n");

	this = kzalloc(sizeof(node_usb), GFP_KERNEL);
	if(!this) return NULL;

	this->f_info = param->f_info;
	this->f_info->usb = this;

#if !defined(DECI_DEBUG_NO_CTRL)
	this->cmsg_event_cb = param->cmsg_event_cb;
	this->cmsg_event_prm= param->cmsg_event_prm;
#endif

	return this;
}


/* --------
 * delete()
 * -------- */
void	node_usb_delete(node_usb* this)
{
	SCE_DEBUG_PRINT("node_usb_delete().\n");

	if(this)
	{
		this->f_info->usb = NULL;

		kfree(this);
		this = NULL;
	}
}


/* -------
 * start()
 * ------- */
int	node_usb_start(node_usb* this)
{
	return 0;
}


/* ------
 * stop()
 * ------ */
void	node_usb_stop(node_usb* this)
{
	if(this)
	{
		this->f_info->usb = NULL;
	}
}


/* --------------
 * _complete_cb() called in interrupt
 * -------------- */
static void	_complete_cb(struct usb_ep* ep, struct usb_request* req)
{
	deci_msg* msg = (deci_msg*)req->context;

	if(!msg)
	{
		SCE_ERR_PRINT("%s: LOGICAL ERROR. msg=NULL.\n", __func__);
		return;
	}

	msg->actual_len = req->actual;
	msg->retval = req->status;
	msg->read_len = 0;
	usb_ep_free_request(ep, req);

	/* debug */
	if((msg->msg_type & DECI_MSG_TYPE_MASK_DIR) == DECI_MSG_TYPE_DIR_IN)
	{
		if(msg->actual_len <= 4)
		{
			if(verbose>=2)
			{
				SCE_DEBUG_PRINT("[BIN] : len=%04d, ret=%d, buf=..\n",
					msg->actual_len, msg->retval);
			}
		}
		else
		{
			if(verbose>=2)
			{
				SCE_DEBUG_PRINT("[BIN] : len=%04d, ret=%d, buf=%02x %02x %02x %02x..\n",
					msg->actual_len, msg->retval,
					msg->msg_buf[0], msg->msg_buf[1], msg->msg_buf[2], msg->msg_buf[3]);
			}
		}
	}

	if(msg->xfer_cb && msg->xfer_cb_prm)
	{
		(*msg->xfer_cb)(msg->xfer_cb_prm, msg);
	}
	else
	{
		SCE_ERR_PRINT("%s: LOGICAL ERROR. msg->xfer_cb=%lx, msg->xfer_cb_prm=%lx.\n", __func__,
			(unsigned long)msg->xfer_cb, (unsigned long)msg->xfer_cb_prm);
	}

#if 0
	/* debug */
	if((msg->msg_type & DECI_MSG_TYPE_MASK_DIR) == DECI_MSG_TYPE_DIR_IN)
	{
		SCE_DEBUG_PRINT("USB MSG[IN] : --/--, %02x %02x %02x %02x\n",
			msg->msg_buf[0], msg->msg_buf[1], msg->msg_buf[2], msg->msg_buf[3]);
	}

	if((msg->msg_type & DECI_MSG_TYPE_MASK_EP) != DECI_MSG_TYPE_EP_CTRL)
	{
		/* other(bulk) packet is handled in deci_node */
		deci_node_event_usb_cmpl_i(node, msg);
	}
	else
	{
		SCE_ERR_PRINT("_complete_cb() : LOGICAL ERROR.\n");
	}
#endif
}

#if 0
static void	_complete_cb_zero(struct usb_ep* ep, struct usb_request* req)
{
	if(req->status
		/*&& !(req->status == -ESHUTDOWN
		|| req->status == -E
		|| req->status == -E)*/)
	{
		SCE_ERR_PRINT("%s: err=%d\n", __func__, req->status);
	}
	usb_ep_free_request(ep, req);
}
#endif

/* ------
 * xfer()
 * ------ */
int	node_usb_xfer_impl(node_usb* this, unsigned char in_intr, deci_msg* msg)
{
	int mem_flags = in_intr ? GFP_ATOMIC : GFP_KERNEL;
	int is_out = ((msg->msg_type & DECI_MSG_TYPE_MASK_DIR) == DECI_MSG_TYPE_DIR_OUT) ? 1 : 0;
	struct usb_request* req = NULL;
	int	ret;
	/* NB in/out is reversed because in/out in f_sourcesink is viewed from host */
	struct usb_ep* ep = is_out ? this->f_info->in_ep : this->f_info->out_ep;

	if(this->f_info->usb != this) return -ENODEV;

	/* debug */
	if((msg->msg_type & DECI_MSG_TYPE_MASK_DIR) == DECI_MSG_TYPE_DIR_OUT)
	{
		if((msg->msg_type & DECI_MSG_TYPE_MASK_EP) != DECI_MSG_TYPE_EP_CTRL)
		{
			if(verbose>=2)
			{
				SCE_DEBUG_PRINT("[BOUT]: len=%04d, ret=-, buf=%02x %02x %02x %02x..\n",
					msg->xfer_buf_len,
					msg->msg_buf[0], msg->msg_buf[1], msg->msg_buf[2], msg->msg_buf[3]);
			}
		}
		else /* in ctrl OUT packet, value/index is used instead of msg_buf */
		{
			SCE_ERR_PRINT("%s: UNEXPECTED call .\n", __func__);
		}
	}

	/* alloc */
	req = usb_ep_alloc_request(ep, mem_flags);
	if(!req) return -ENOMEM;
	req->length = msg->xfer_buf_len;
	req->buf = msg->msg_buf;
	req->complete = _complete_cb;
	req->context = msg;
	req->zero = ((msg->msg_type & DECI_MSG_TYPE_MASK_TAIL)==DECI_MSG_TYPE_TAIL)
		? 1 : 0;

	/* queue */
	ret = usb_ep_queue(ep, req, mem_flags);
	if(ret)
	{
		SCE_ERR_PRINT("node_usb_xfer() ERROR. queue failed. %d\n", ret);
		usb_ep_free_request(ep, req);
		return ret;
	}

#if 0
	if(need_zero)
	{
		req = usb_ep_alloc_request(ep, mem_flags);
		if(!req) return -ENOMEM;
		req->length = 0;
		req->buf = msg->msg_buf; /* dummy: meaningful?? */
		req->complete = _complete_cb_zero;
		req->context = msg; /* dummy */
		ret = usb_ep_queue(ep, req, mem_flags);
		if(ret)
		{
			SCE_ERR_PRINT("node_usb_xfer() ERROR. queue failed(zero). %d\n", ret);
			usb_ep_free_request(ep, req);
			return ret;
		}
	}
#endif

	return ret;
}

