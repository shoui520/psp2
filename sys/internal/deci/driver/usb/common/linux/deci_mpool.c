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
#if defined(DECI_DRIVER_HOST_LINUX)
#include <linux/usb.h>
#include <linux/version.h>
#endif
#include "deci_defs.h"
#include "deci_mpool.h"

#if defined(DECI_DRIVER_HOST_LINUX)
#if LINUX_VERSION_CODE >= KERNEL_VERSION(2,6,35)
#define USB_BUFFER_ALLOC(udev, len, flg, dma_addr)	usb_alloc_coherent(udev, len, flg, dma_addr)
#define USB_BUFFER_FREE(udev, len, buf, dma_addr)	usb_free_coherent(udev, len, buf, dma_addr)
#else	/* LINUX_VERSION_CODE >= KERNEL_VERSION(2,6,35) */
#define USB_BUFFER_ALLOC(udev, len, flg, dma_addr)	usb_buffer_alloc(udev, len, flg, dma_addr)
#define USB_BUFFER_FREE(udev, len, buf, dma_addr)	usb_buffer_free(udev, len, buf, dma_addr)
#endif	/* LINUX_VERSION_CODE >= KERNEL_VERSION(2,6,35) */
#endif
#if defined(DECI_DRIVER_CP_LINUX)
#define USB_BUFFER_ALLOC(udev, len, flg, dma_addr)	kmalloc(len, flg)
#define USB_BUFFER_FREE(udev, len, buf, dma_addr)	kfree(buf)
#endif


/* -----
 * new()
 * ----- */
deci_mpool*	deci_mpool_new(const deci_mpool_init_param* param)
{
	deci_mpool* this = NULL;
	deci_msg* msg;
	int i;

	this = kzalloc(sizeof(deci_mpool), GFP_KERNEL);
	if(!this) return NULL;
#if defined(DECI_DRIVER_HOST_LINUX)
	this->u_dev = interface_to_usbdev(param->u_intf);
#endif
	spin_lock_init(&this->lk);

	this->rd_rpos = this->rd_ppos = this->rd_cpos = 0;
	this->wr_ppos = this->wr_cpos = 0;
	/* alloc read buffer */
	for(i=0; i<DECI_MSG_N_RD_BUF; ++i)
	{
		msg = kzalloc(sizeof(deci_msg), GFP_KERNEL);
		if(!msg) goto error;

		this->rd_msg[i] = msg;
		/*msg->owner = param->owner;*/
		msg->msg_buf_len = DECI_MSG_BUF_SIZE;
		msg->msg_buf = USB_BUFFER_ALLOC(this->u_dev, msg->msg_buf_len, GFP_KERNEL, &msg->dma_addr);
		if(!msg->msg_buf)
		{
			SCE_ERR_PRINT("node_usb_new() : Buffer allocation failed(RD).\n");
			goto error;
		}
		msg->msg_no = i;
	}
	/* alloc write buffer */
	for(i=0; i<DECI_MSG_N_WR_BUF; ++i)
	{
		msg = kzalloc(sizeof(deci_msg), GFP_KERNEL);
		if(!msg) goto error;

		this->wr_msg[i] = msg;
		/*msg->owner = param->owner;*/
		msg->msg_buf_len = DECI_MSG_BUF_SIZE;
		msg->msg_buf = USB_BUFFER_ALLOC(this->u_dev, msg->msg_buf_len, GFP_KERNEL, &msg->dma_addr);
		if(!msg->msg_buf)
		{
			SCE_ERR_PRINT("node_usb_new() : Buffer allocation failed(WR).\n");
			goto error;
		}
		msg->msg_no = i;
	}

#if defined(DECI_DRIVER_HOST_LINUX)
	usb_get_dev(this->u_dev);
#endif
	return this;

error:
	for(i=0; i<DECI_MSG_N_RD_BUF; ++i)
	{
		msg = this->rd_msg[i];
		if(!msg) continue;
		if(msg->msg_buf)
		{
			USB_BUFFER_FREE(this->u_dev, msg->msg_buf_len, msg->msg_buf, msg->dma_addr);
			msg->msg_buf = NULL;
		}
		kfree(msg);
		this->rd_msg[i] = NULL;
	}
	for(i=0; i<DECI_MSG_N_WR_BUF; ++i)
	{
		msg = this->wr_msg[i];
		if(!msg) continue;
		if(msg->msg_buf)
		{
			USB_BUFFER_FREE(this->u_dev, msg->msg_buf_len, msg->msg_buf, msg->dma_addr);
			msg->msg_buf = NULL;
		}
		kfree(msg);
		this->wr_msg[i] = NULL;
	}
	kfree(this);
	return NULL;
}


/* --------
 * delete()
 * -------- */
void	deci_mpool_delete(deci_mpool* this)
{
	deci_msg* msg;
	int i;

	if(this)
	{
		for(i=0; i<DECI_MSG_N_RD_BUF; ++i)
		{
			msg = this->rd_msg[i];
			if(!msg) continue;
			if(msg->msg_buf)
			{
				USB_BUFFER_FREE(this->u_dev, msg->msg_buf_len, msg->msg_buf, msg->dma_addr);
				msg->msg_buf = NULL;
			}
			kfree(msg);
			this->rd_msg[i] = NULL;
		}
		for(i=0; i<DECI_MSG_N_WR_BUF; ++i)
		{
			msg = this->wr_msg[i];
			if(!msg) continue;
			if(msg->msg_buf)
			{
				USB_BUFFER_FREE(this->u_dev, msg->msg_buf_len, msg->msg_buf, msg->dma_addr);
				msg->msg_buf = NULL;
			}
			kfree(msg);
			this->wr_msg[i] = NULL;
		}

#if defined(DECI_DRIVER_HOST_LINUX)
		usb_put_dev(this->u_dev);
#endif
		kfree(this);
		this = NULL;
	}
}


deci_msg*	deci_mpool_get_msg(deci_mpool* this, deci_mpool_msg_type mtype)
{
	if(deci_mpool_num_msgs(this, mtype)<=0) return NULL;

	switch(mtype)
	{
	case DECI_MPOOL_MSG_TYPE_BULK_RD_BLANK:
		return this->rd_msg[this->rd_rpos];
		break;
	case DECI_MPOOL_MSG_TYPE_BULK_RD_XFERING:
		return this->rd_msg[this->rd_ppos];
		break;
	case DECI_MPOOL_MSG_TYPE_BULK_RD_FILLED:
		return this->rd_msg[this->rd_cpos];
		break;
	case DECI_MPOOL_MSG_TYPE_BULK_WR_BLANK:
		return this->wr_msg[this->wr_ppos];
		break;
	case DECI_MPOOL_MSG_TYPE_BULK_WR_XFERING:
		return this->wr_msg[this->wr_cpos];
		break;

	default:
		SCE_ERR_PRINT("%s: UNKNOWN mtype %d.\n", __func__, mtype);
		return NULL;
	}
}


int	deci_mpool_num_msgs(deci_mpool* this, deci_mpool_msg_type mtype)
{
	int ret = -1;
	unsigned long lk_flg;

	switch(mtype)
	{
	case DECI_MPOOL_MSG_TYPE_BULK_RD_BLANK:
		deci_mpool_lock(this, lk_flg);
		ret = this->rd_cpos - 1 - this->rd_rpos;
		deci_mpool_unlock(this, lk_flg);
		if(ret<0) ret += DECI_MSG_N_RD_BUF;
		break;
	case DECI_MPOOL_MSG_TYPE_BULK_RD_XFERING:
		deci_mpool_lock(this, lk_flg);
		ret = this->rd_rpos - this->rd_ppos;
		deci_mpool_unlock(this, lk_flg);
		if(ret<0) ret += DECI_MSG_N_RD_BUF;
		break;
	case DECI_MPOOL_MSG_TYPE_BULK_RD_FILLED:
		deci_mpool_lock(this, lk_flg);
		ret = this->rd_ppos - this->rd_cpos;
		deci_mpool_unlock(this, lk_flg);
		if(ret<0) ret += DECI_MSG_N_RD_BUF;
		break;
	case DECI_MPOOL_MSG_TYPE_BULK_WR_BLANK:
		deci_mpool_lock(this, lk_flg);
		ret = this->wr_cpos - 1 - this->wr_ppos;
		deci_mpool_unlock(this, lk_flg);
		if(ret<0) ret += DECI_MSG_N_WR_BUF;
		break;
	case DECI_MPOOL_MSG_TYPE_BULK_WR_XFERING:
		deci_mpool_lock(this, lk_flg);
		ret = this->wr_ppos - this->wr_cpos;
		deci_mpool_unlock(this, lk_flg);
		if(ret<0) ret += DECI_MSG_N_WR_BUF;
		break;

	default:
		SCE_ERR_PRINT("%s: UNKNOWN mtype %d.\n", __func__, mtype);
		break;
	}
	return ret;
}


/* ----------
 * incr_msg()
 * ---------- */
void	deci_mpool_incr_msg(deci_mpool* this, deci_mpool_msg_type mtype, deci_msg* msg)
{
	unsigned long lk_flg;
	int* pos_ptr;
	int n_buf, cur_pos=-1, new_pos=-1;

	if(deci_mpool_num_msgs(this, mtype)<=0)
	{
		SCE_ERR_PRINT("%s: LOGICAL ERROR. mtype=%d.\n", __func__, mtype);
		return;
	}

	switch(mtype)
	{
	case DECI_MPOOL_MSG_TYPE_BULK_RD_BLANK:		pos_ptr = &this->rd_rpos;	n_buf = DECI_MSG_N_RD_BUF;	break;
	case DECI_MPOOL_MSG_TYPE_BULK_RD_XFERING:	pos_ptr = &this->rd_ppos;	n_buf = DECI_MSG_N_RD_BUF;	break;
	case DECI_MPOOL_MSG_TYPE_BULK_RD_FILLED:	pos_ptr = &this->rd_cpos;	n_buf = DECI_MSG_N_RD_BUF;	break;
	case DECI_MPOOL_MSG_TYPE_BULK_WR_BLANK:		pos_ptr = &this->wr_ppos;	n_buf = DECI_MSG_N_WR_BUF;	break;
	case DECI_MPOOL_MSG_TYPE_BULK_WR_XFERING:	pos_ptr = &this->wr_cpos;	n_buf = DECI_MSG_N_WR_BUF;	break;
	default:
		SCE_ERR_PRINT("%s: UNKNOWN mtype %d.\n", __func__, mtype);
		return;
	}

	deci_mpool_lock(this, lk_flg);
	cur_pos = *pos_ptr;
	new_pos = (cur_pos == n_buf-1) ? 0 : (cur_pos+1);
	*pos_ptr = new_pos;
	deci_mpool_unlock(this, lk_flg);

	if(cur_pos != msg->msg_no)
	{
		SCE_ERR_PRINT("%s: LOGICAL ERROR. exp=%d,act=%d.\n", __func__, cur_pos, msg->msg_no);
	}
}


/* ----------
 * decr_msg()
 * ---------- */
void	deci_mpool_decr_msg(deci_mpool* this, deci_mpool_msg_type mtype, deci_msg* msg)
{
	unsigned long lk_flg;
	int* pos_ptr;
	int n_buf, cur_pos=-1, new_pos=-1;

	SCE_DEBUG_PRINT("%s called. mtype=%x\n", __func__, mtype); /* decrement is not usual */

	switch(mtype)
	{
	case DECI_MPOOL_MSG_TYPE_BULK_RD_BLANK:		pos_ptr = &this->rd_rpos;	n_buf = DECI_MSG_N_RD_BUF;	break;
	case DECI_MPOOL_MSG_TYPE_BULK_RD_XFERING:	pos_ptr = &this->rd_ppos;	n_buf = DECI_MSG_N_RD_BUF;	break;
	case DECI_MPOOL_MSG_TYPE_BULK_RD_FILLED:	pos_ptr = &this->rd_cpos;	n_buf = DECI_MSG_N_RD_BUF;	break;
	case DECI_MPOOL_MSG_TYPE_BULK_WR_BLANK:		pos_ptr = &this->wr_ppos;	n_buf = DECI_MSG_N_WR_BUF;	break;
	case DECI_MPOOL_MSG_TYPE_BULK_WR_XFERING:	pos_ptr = &this->wr_cpos;	n_buf = DECI_MSG_N_WR_BUF;	break;
	default:
		SCE_ERR_PRINT("%s: UNKNOWN mtype %d.\n", __func__, mtype);
		return;
	}

	deci_mpool_lock(this, lk_flg);
	cur_pos = *pos_ptr;
	new_pos = (cur_pos == 0) ? (n_buf-1) : (cur_pos-1);
	*pos_ptr = new_pos;
	deci_mpool_unlock(this, lk_flg);

	if(new_pos != msg->msg_no)
	{
		SCE_ERR_PRINT("%s: LOGICAL ERROR. exp=%d,act=%d.\n", __func__, cur_pos, msg->msg_no);
	}
}


