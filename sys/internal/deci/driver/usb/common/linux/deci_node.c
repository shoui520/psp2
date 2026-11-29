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

#include <linux/version.h>
#include <linux/module.h>
#include <linux/slab.h> /* kmalloc() */
#include "deci_defs.h"
#include "deci_node.h"
#include "deci_msg.h"
#include "deci_cmsg.h"
#include "node_usb.h"
#include "node_cdev.h"

static int usbtest = 0;
static uint usbtestcount = 0;
static int usbtestsize = 4096;
#define USB_TEST_READ	((usbtest&1)==1)
#define USB_TEST_WRITE	((usbtest&2)==2)
#if defined(DECI_DRIVER_HOST_LINUX)
module_param(usbtest, int, 0);
MODULE_PARM_DESC(usbtest, "0=normal, 1=read, 2=write, 3=both");
module_param(usbtestcount, uint, 0);
MODULE_PARM_DESC(usbtestcount, "number of msgs to xfer (0=infinite)");
module_param(usbtestsize, int, 0);
MODULE_PARM_DESC(usbtestsize, "size of msgs to xfer");
#endif

static void	_test_event_work(void* data);
#if (LINUX_VERSION_CODE >= KERNEL_VERSION(2,6,20))
static void _test_event_work2(struct work_struct* work)
{
	deci_node* this = container_of(work, deci_node, test_work);
	_test_event_work(this);
}
#endif
static void	_test_start_read(deci_node* this);
static void	_test_start_write(deci_node* this);
static void	_test_read_done_i(deci_node* this);
static void	_test_write_done_i(deci_node* this);

/* -----
 * new()
 * ----- */
deci_node*	deci_node_new(deci_node_init_param* prm)
{
	deci_mpool_init_param mp_prm;
	deci_node* this = NULL;
	int i;

	SCE_DEBUG_PRINT("deci_node_new().\n");
	if(!prm->nu || !prm->nc) return NULL;

	this = kzalloc(sizeof(deci_node), GFP_KERNEL);
	if(!this) return NULL;

#if defined(DECI_DRIVER_HOST_LINUX)
	mp_prm.u_intf = prm->nu->u_intf;
#endif
	/*mp_prm.owner = this;*/
	this->mpool = deci_mpool_new(&mp_prm);
	if(!this->mpool)
	{
		kfree(this);
		return NULL;
	}

	this->usb = prm->nu;
	if(usbtest)
	{
		node_cdev_delete(prm->nc);
		this->cdev = NULL;
	}
	else
	{
		this->cdev = prm->nc;
		prm->nc->node = this;
	}

	this->local_state = DECI_NODE_STATE_UNINITED;	/* FIXME: it should be 'atomic' */
	this->remote_state= DECI_NODE_STATE_UNKNOWN;	/* FIXME: it should be 'atomic' */
	SCE_DEBUG_PRINT("Local State: %d\n", this->local_state);
	SCE_DEBUG_PRINT("Remote State: %d\n", this->remote_state);

	/* FIXME: tentative */
	/*
#if defined(DECI_DRIVER_HOST_LINUX)
	this->enttype = SCE_DECI_USB_DEV_NOTIFY_ENTTYPE_CP;
#endif
#if defined(DECI_DRIVER_CP_LINUX)
	this->enttype = SCE_DECI_USB_DEV_NOTIFY_ENTTYPE_HOST;
#endif
	*/
	this->entid = SCE_DECI_USB_DEV_NOTIFY_ENTID_UNKNOWN;
	/*
	for(i=0; i<DECI_CMSG_SERIAL_ID_LEN; ++i) this->serial_id[i]=0xff;
	*/
	this->enttype = prm->enttype;
	for(i=0; i<DECI_CMSG_SERIAL_ID_LEN; ++i) this->serial_id[i] = prm->serial_id[i];

	this->event_cb = prm->event_cb;
	this->event_prm= prm->event_prm;

	spin_lock_init(&this->wr_err_lk);
	this->wr_err = 0;

	/*for test*/
	this->test_rd_count = this->test_wr_count = 0;
	this->test_event = 0;
#if (LINUX_VERSION_CODE >= KERNEL_VERSION(2,6,20))
	INIT_WORK(&this->test_work, _test_event_work2);
#else
	INIT_WORK(&this->test_work, _test_event_work, this);
#endif

	return this;
}

/* ------------------------
 * _deci_node_delete_cmpl() : refered by _node_cdev_delete_cmpl()
 * ------------------------ */
void	_deci_node_delete_cmpl(deci_node* this)
{
	SCE_DEBUG_PRINT("%s\n", __func__);

	if(this)
	{
		this->cdev = NULL;
		node_usb_delete(this->usb);
		this->usb = NULL;
		deci_mpool_delete(this->mpool);
		this->mpool = NULL;
		if(this->event_cb)
		{
			(*this->event_cb)(this->event_prm, this, DECI_NODE_EV_TYPE_DELETE_COMPLETED);
		}
		kfree(this);
	}
}

/* --------
 * delete()
 * -------- */
void	deci_node_delete(deci_node* this)
{
	SCE_DEBUG_PRINT("deci_node_delete().\n");

	if(this)
	{
		set_bit(DECI_NODE_TEST_WORK_EV_STOP, &this->test_event);
		flush_scheduled_work();

		node_usb_stop(this->usb);
		if(this->cdev)
		{
			node_cdev_delete(this->cdev);
		}
		else
		{
			_deci_node_delete_cmpl(this);
		}
	}
}


/* -------
 * start()
 * ------- */
void	deci_node_start(deci_node* this)
{
#if !defined(DECI_DEBUG_NO_CTRL)
#if defined(DECI_DRIVER_HOST_LINUX)
#if 0
	deci_msg* msg = NULL;
#endif
	deci_cmsg cmsg;
	__u16 cur_state = deci_node_get_local_state_i(this);
#endif
#endif

	SCE_DEBUG_PRINT("deci_node_start().\n");

	/* FIXME: check return value */
	node_usb_start(this->usb);

#if defined(DECI_DEBUG_NO_CTRL)
	/* fake */
	deci_node_set_remote_state_i(this, DECI_NODE_STATE_OPENED);
	if(this->event_cb)
	{
		(*this->event_cb)(this->event_prm, this, DECI_NODE_EV_TYPE_SERIAL_ID_RECEIVED);
	}
	if(usbtest)
	{
		if(USB_TEST_WRITE) _test_start_write(this);
		if(USB_TEST_READ) _test_start_read(this);
	}
	else node_cdev_event_i(this->cdev, NODE_CDEV_EV_TYPE_REQ_RESET);

#else
#if defined(DECI_DRIVER_HOST_LINUX)

	cmsg.id = DECI_CMSG_ID_NTF_STATE;
	cmsg.len= 2;
	cmsg.buf[0] = (unsigned char)(cur_state>>8);
	cmsg.buf[1] = (unsigned char)(cur_state);
	if(node_usb_set_cmsg(this->usb, &cmsg))
	{
		SCE_ERR_PRINT("%s: NTF_STATE error.\n", __func__);
	}
	cmsg.id = DECI_CMSG_ID_REQ_INITDATA;
	cmsg.len= 0;
	cmsg.buf[0]=cmsg.buf[1]=0;
	if(node_usb_set_cmsg(this->usb, &cmsg))
	{
		SCE_ERR_PRINT("%s: REQ_INITDATA error.\n", __func__);
	}
#endif
#endif /* !DECI_DEBUG_NO_CTRL */
}


deci_node_state	deci_node_get_local_state_impl(deci_node* this, unsigned char in_intr)
{
	return this->local_state;
}

deci_node_state	deci_node_get_remote_state_i(deci_node* this)
{
	return this->remote_state;
}


/* -----------------
 * set_local_state()
 * ----------------- */
static void	deci_node_set_local_state_impl(deci_node* this, unsigned char in_intr, deci_node_state state)
{
#if defined(DECI_DRIVER_HOST_LINUX)
#if 0
	deci_msg* msg = NULL;
#endif
#if !defined(DECI_DEBUG_NO_CTRL)
	deci_cmsg cmsg;
#endif
#endif

	if(this->local_state == state) return;
	this->local_state = state;
	SCE_DEBUG_PRINT("Local State: %d\n", state);

#if defined(DECI_DRIVER_HOST_LINUX)

#if !defined(DECI_DEBUG_NO_CTRL)
	cmsg.id = DECI_CMSG_ID_NTF_STATE;
	cmsg.len= 2;
	cmsg.buf[0] = (unsigned char)(state>>8);
	cmsg.buf[1] = (unsigned char)(state);
	if(node_usb_set_cmsg_impl(this->usb, in_intr, &cmsg))
	{
		SCE_ERR_PRINT("%s: NTF_STATE error.\n", __func__);
	}
#endif

#endif
}
#define deci_node_set_local_state(this, state) deci_node_set_local_state_impl(this, 0, state)
#define deci_node_set_local_state_i(this, state) deci_node_set_local_state_impl(this, 1, state)


/* ------------------
 * set_remote_state()
 * ------------------ */
void	deci_node_set_remote_state_i(deci_node* this, deci_node_state state)
{
	deci_node_state prev = this->remote_state;
	if(prev == state) return;
	this->remote_state = state;
	SCE_DEBUG_PRINT("Remote State: %d\n", state);

	if(prev == DECI_NODE_STATE_OPENED)
	{
		if(!usbtest && this->cdev) node_cdev_event_i(this->cdev, NODE_CDEV_EV_TYPE_REQ_RESET);
	}
}


/* ---------------
 * set_serial_id() HOST only
 * --------------- */
#if 0
#if defined(DECI_DRIVER_HOST_LINUX)
void	deci_node_set_serial_id_i(deci_node* this, __u32 serial_id)
{
	this->serial_id = serial_id;
	if(DECI_NODE_STATE_UNINITED != deci_node_get_local_state_i(this))
	{
		SCE_ERR_PRINT("deci_node_set_serial_id_i(): MUTEX must be used.\n");
		deci_node_set_local_state_i(this, DECI_NODE_STATE_UNINITED);
	}
	if(!usbtest && this->cdev) node_cdev_event_i(this->cdev, NODE_CDEV_EV_TYPE_REQ_RESET);
}
#endif
#endif

#if defined(DECI_DRIVER_CP_LINUX)
/* ------------
 * ep_enabled() Gadget only
 * ------------ */
void	deci_node_ep_enabled_i(deci_node* this)
{
	if(DECI_NODE_STATE_UNINITED != deci_node_get_local_state_i(this))
	{
		SCE_ERR_PRINT("deci_node_ep_enabled_i(): MUTEX must be used.\n");
		deci_node_set_local_state_i(this, DECI_NODE_STATE_UNINITED);
	}
	if(!usbtest && this->cdev) node_cdev_event_i(this->cdev, NODE_CDEV_EV_TYPE_REQ_RESET);
}
#endif


/* ----------------
 * cdev_init_done()
 * ---------------- */
void	deci_node_cdev_init_done(deci_node* this)
{
	deci_node_set_local_state(this, DECI_NODE_STATE_INITED);
}

static void	_reserve_rd_msgs(deci_node* this);

/* -----------
 * cdev_open()
 * ----------- */
int		deci_node_cdev_open(deci_node* this)
{
	if(DECI_NODE_STATE_INITED != deci_node_get_local_state(this))
	{
		SCE_ERR_PRINT("deci_node_cdev_open(): MUTEX must be used.\n");
	}
	deci_node_set_local_state(this, DECI_NODE_STATE_OPENED);

	_reserve_rd_msgs(this);
	if(!usbtest && this->cdev) node_cdev_event_i(this->cdev, NODE_CDEV_EV_TYPE_WR_MSG_AVAILABLE);

	return 0;
}

/* --------------
 * cdev_release()
 * -------------- */
int		deci_node_cdev_release(deci_node* this)
{
	deci_node_set_local_state(this, DECI_NODE_STATE_INITED);
	return 0;
}


/* -------------------
 * deci_node_get_msg()
 * ------------------- */
deci_msg*	deci_node_get_msg(deci_node* this, unsigned char is_rd)
{
	if(!this) return NULL;
	if(is_rd) return deci_mpool_get_bulkrd_filled_msg(this->mpool);
	else return deci_mpool_get_bulkwr_blank_msg(this->mpool);
}

/* ---------------------- 
 * deci_node_put_rd_msg()
 * ---------------------- */
void	deci_node_put_rd_msg(deci_node* this, deci_msg* msg, unsigned char dont_reserve)
{
	if(!this) return;
	deci_mpool_incr_bulkrd_filled_msg(this->mpool, msg);

	if(!dont_reserve) _reserve_rd_msgs(this);
}

/* ----------------------
 * deci_node_put_wr_msg()
 * ---------------------- */
int	deci_node_put_wr_msg(deci_node* this, deci_msg* msg/*, unsigned char is_ok*/)
{
	int ret;
	if(!this) return -ENODEV;
	deci_mpool_incr_bulkwr_blank_msg(this->mpool, msg);

	ret = node_usb_xfer(this->usb, msg);
	if(ret) deci_mpool_decr_bulkwr_blank_msg(this->mpool, msg);
	return ret;
}

/*
int	deci_node_num_wr_msgs(deci_node* this)
{
	return deci_mpool_num_bulkwr_blank_msgs(this->mpool);
}
*/

/* ---------------------------
 * deci_node_get_last_wr_err()
 * --------------------------- */
int	deci_node_get_last_wr_err(deci_node* this)
{
	unsigned long lk_flg;
	int ret;
	if(!this) return -ENODEV;
	spin_lock_irqsave(&this->wr_err_lk, lk_flg);
	ret = this->wr_err;
	this->wr_err = 0;
	spin_unlock_irqrestore(&this->wr_err_lk, lk_flg);
	return ret;
}

/* ------------------
 * _reserve_rd_msgs()
 * ------------------ */
static void	_reserve_rd_msgs(deci_node* this)
{
	int ret;
	while(1)
	{
		deci_msg* msg = deci_mpool_get_bulkrd_blank_msg(this->mpool);
		if(!msg) break;

		msg->msg_type = DECI_MSG_TYPE_EP_BULK | DECI_MSG_TYPE_DIR_IN;
		msg->xfer_buf_len = msg->msg_buf_len;
		msg->xfer_cb = deci_node_event_usb_cmpl_i;
		msg->xfer_cb_prm = this;

		deci_mpool_incr_bulkrd_blank_msg(this->mpool, msg);
		if(0 != (ret = node_usb_xfer(this->usb, msg)))
		{
			deci_mpool_decr_bulkrd_blank_msg(this->mpool, msg);
			if(!((ret==-ENODEV && !verbose)
				/*|| ()*/ ))
			{
				SCE_ERR_PRINT("%s: xfer failed. no=%d, ret=%d\n", __func__, msg->msg_no, ret);
			}
			break;
		}
	}
}


static __u32	ptr_to_u32(const unsigned char* p)
{
	return (((__u32)p[3])<<24) | (((__u32)p[2])<<16) | (((__u32)p[1])<<8) | p[0];
}

/* ----------
 * has_msgs() whether or not cdev can read/write msgs
 * ---------- */
int deci_node_has_msgs(deci_node* this, unsigned char is_rd)
{
	if(is_rd)
	{
		int pos;
		unsigned long lk_flg;
		deci_msg* msg=0;
		int ret=0;
		int deci_len = 0;
		int rd_avail_len;

		deci_mpool_lock(this->mpool, lk_flg);

		pos = this->mpool->rd_cpos;
		while(pos != this->mpool->rd_ppos)
		{
			msg = this->mpool->rd_msg[pos];
			if(msg->retval) { ret=1; goto rd_loop_end; }
			if(msg->actual_len - msg->read_len > 0) break; /* the first msg found */
			++pos;
			if(pos == DECI_MSG_N_RD_BUF) pos=0;
		}
		if(pos == this->mpool->rd_ppos) { ret=0; goto rd_loop_end; }

		/* any non-deci packet must be regarded as read_available */
		deci_len = ptr_to_u32(msg->msg_buf) & 0x00fffffful;
		if(msg->msg_buf[3] != 0x40 || deci_len > SCE_DECI_MAX_PACKET_SIZE)
		{
			ret=1; goto rd_loop_end;
		}
		deci_len -= msg->read_len;

		rd_avail_len=0;
		while(pos != this->mpool->rd_ppos)
		{
			msg = this->mpool->rd_msg[pos];
			if(msg->retval) { ret=1; goto rd_loop_end; }
			rd_avail_len += msg->actual_len - msg->read_len;
			++pos;
			if(pos == DECI_MSG_N_RD_BUF) pos=0;
		}
		ret = (rd_avail_len >= deci_len) ? 1 : 0;

rd_loop_end:
		deci_mpool_unlock(this->mpool, lk_flg);
		return ret;
	}
	else
	{
		return deci_mpool_num_bulkwr_blank_msgs(this->mpool) >= DECI_MSG_N_BUFS_PER_PACKET;
	}
}


/* ------------------
 * event_usb_cmpl_i()
 * ------------------ */
void	deci_node_event_usb_cmpl_i(void* prm, deci_msg* msg)
{
	deci_node* this = (deci_node*)prm;

	if((msg->msg_type&DECI_MSG_TYPE_MASK_EP) != DECI_MSG_TYPE_EP_BULK) goto error;

	/* even if it contains error, msg must be reused. */
	if(msg->retval != 0)
	{
		if(!(msg->retval == -ENOENT
			|| msg->retval == -ECONNRESET
			|| msg->retval == -ESHUTDOWN
			|| (msg->retval == -EILSEQ && !verbose)
			|| (msg->retval == -EPROTO && !verbose)))
		{
			SCE_ERR_PRINT("%s: ERROR. msg_type=%02x, ret=%d, len=%d\n",
				((msg->msg_type&DECI_MSG_TYPE_MASK_DIR)==DECI_MSG_TYPE_DIR_IN) ? "[BIN] " : "[BOUT]",
				msg->msg_type,
				msg->retval, msg->actual_len);
		}

		if((msg->msg_type&DECI_MSG_TYPE_MASK_DIR)!=DECI_MSG_TYPE_DIR_IN)
		{
			unsigned long lk_flg;
			spin_lock_irqsave(&this->wr_err_lk, lk_flg);
			this->wr_err = msg->retval;
			spin_unlock_irqrestore(&this->wr_err_lk, lk_flg);
		}

		msg->actual_len = 0; /* for bulk in */
		msg->read_len = 0;
	}

	if((msg->msg_type&DECI_MSG_TYPE_MASK_DIR)==DECI_MSG_TYPE_DIR_IN)
	{
		/*bulk in*/
		deci_mpool_incr_bulkrd_xfering_msg(this->mpool, msg);

		if(usbtest) _test_read_done_i(this);
		else if(this->cdev)
		{
			if(deci_node_has_rd_msgs(this))
			{
				node_cdev_event_i(this->cdev, NODE_CDEV_EV_TYPE_RD_MSG_AVAILABLE);
			}
		}
	}
	else
	{
		/*bulk out*/
		deci_mpool_incr_bulkwr_xfering_msg(this->mpool, msg);

		if(usbtest) _test_write_done_i(this);
		else if(this->cdev)
		{
			if(deci_node_has_wr_msgs(this))
			{
				node_cdev_event_i(this->cdev, NODE_CDEV_EV_TYPE_WR_MSG_AVAILABLE);
			}
		}
	}
	return;

error:
	SCE_ERR_PRINT("%s: LOGICAL ERROR. msg_type=%02x, ret=%d, len=%d\n",
		((msg->msg_type&DECI_MSG_TYPE_MASK_DIR)==DECI_MSG_TYPE_DIR_IN) ? "[BIN] " : "[BOUT]",
		msg->msg_type,
		msg->retval, msg->actual_len);
}


/* ---------------
 * test procedures
 * --------------- */
static void	_test_start_read(deci_node* this)
{
	set_bit(DECI_NODE_TEST_WORK_EV_RD, &this->test_event);
	schedule_work(&this->test_work);
}
static void	_test_start_write(deci_node* this)
{
	set_bit(DECI_NODE_TEST_WORK_EV_WR, &this->test_event);
	schedule_work(&this->test_work);
}
static void	_test_read_done_i(deci_node* this)
{
	deci_msg* msg;
	int i;

	if(!USB_TEST_READ) goto inval;
	msg = deci_node_get_rd_msg(this);
	if(!msg) goto inval;

	if(msg->actual_len > 0)
	{
		if(usbtestcount!=0 && this->test_rd_count == usbtestcount)
		{
			SCE_ERR_PRINT("[BIN] : Too many test msgs(%d).\n", this->test_rd_count);
		}
		this->test_rd_count++;

		if(msg->actual_len != usbtestsize || msg->actual_len<4)
		{
			SCE_ERR_PRINT("[BIN] : unexpected test size(%d).\n", msg->actual_len);
		}
		else if((ptr_to_u32(msg->msg_buf)&0x00fffffful) != msg->actual_len
			|| msg->msg_buf[3] != 0x40)
		{
			SCE_ERR_PRINT("[BIN] : invalid test deci header.\n");
		}
		else
		{
			for(i=4; i<msg->actual_len; ++i)
			{
				if(msg->msg_buf[i] != (unsigned char)(i%63))
				{
					SCE_ERR_PRINT("[BIN] : invalid test msg_buf[%d](%d).\n", i, msg->msg_buf[i]);
					break;
				}
			}
		}
	}

	/* instead of calling deci_node_put_rd_msg(), call this only */
	deci_mpool_incr_bulkrd_filled_msg(this->mpool, msg);

	set_bit(DECI_NODE_TEST_WORK_EV_RD, &this->test_event);
	schedule_work(&this->test_work);
	return;

inval:
	SCE_ERR_PRINT("%s: LOGICAL ERROR.\n", __func__);
}
static void	_test_write_done_i(deci_node* this)
{
	if(!USB_TEST_WRITE) SCE_ERR_PRINT("%s: LOGICAL ERROR.\n", __func__);

	set_bit(DECI_NODE_TEST_WORK_EV_WR, &this->test_event);
	schedule_work(&this->test_work);
}

/* ------------------
 * _test_event_work()
 * ------------------ */
static void	_test_event_work(void* data)
{
	deci_node* this = (deci_node*)data;

	if(test_bit(DECI_NODE_TEST_WORK_EV_STOP, &this->test_event)) return;

	// read
	if(test_and_clear_bit(DECI_NODE_TEST_WORK_EV_RD, &this->test_event))
	{
		if(!USB_TEST_READ) SCE_ERR_PRINT("%s: LOGICAL ERROR.\n", __func__);

		_reserve_rd_msgs(this);
	}

	// write
	if(test_and_clear_bit(DECI_NODE_TEST_WORK_EV_WR, &this->test_event))
	{
		if(!USB_TEST_WRITE) SCE_ERR_PRINT("%s: LOGICAL ERROR.\n", __func__);

		while(usbtestcount==0 || this->test_wr_count < usbtestcount)
		{
			unsigned char* buf;
			int buf_len, i, ret;
			deci_msg* msg = deci_node_get_wr_msg(this);
			if(!msg) break;

			buf_len = usbtestsize;
			if(buf_len <= 0) buf_len = 4;
			if(buf_len > DECI_MSG_BUF_SIZE) buf_len = DECI_MSG_BUF_SIZE;
			msg->msg_type = DECI_MSG_TYPE_EP_BULK | DECI_MSG_TYPE_DIR_OUT;
			msg->xfer_buf_len = buf_len;
			msg->xfer_cb = deci_node_event_usb_cmpl_i;
			msg->xfer_cb_prm = this;

			buf = msg->msg_buf;
			*buf++ = (unsigned char)(buf_len & 0xff); buf_len>>=8;
			*buf++ = (unsigned char)(buf_len & 0xff); buf_len>>=8;
			*buf++ = (unsigned char)(buf_len & 0xff); buf_len>>=8;
			*buf++ = 0x40;
			for(i=4; i<msg->xfer_buf_len; ++i) *buf++ = (unsigned char)(i%63);

			if(0 != (ret = deci_node_put_wr_msg(this, msg)))
			{
				SCE_ERR_PRINT("%s: Submit BOUT failed. ret=%d\n", __func__, ret);
				break;
			}

			this->test_wr_count++;
		}
	}
}


