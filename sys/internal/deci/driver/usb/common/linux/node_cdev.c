/*
 *  Copyright (C) 2012 Sony Computer Entertainment Inc.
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
#include <linux/fs.h>
#include <asm/uaccess.h>	/* copy_to_user() etc */
#include <linux/poll.h>		/* poll_wait() etc */
#include <linux/slab.h> 	/* kzmalloc() etc */
#include "deci_defs.h"
#include "deci_node.h"
#include "node_cdev.h"
#include "deci_mgr.h"

/* -------------------------
 * node_cdev_assign_region()
 * ------------------------- */
int	node_cdev_assign_region(dev_t* dev_no, int count)
{
	int major = MAJOR(*dev_no);
	int minor = MINOR(*dev_no);
	int ret = 0;

	if(major)
	{
		ret = register_chrdev_region(*dev_no, count, SCE_DECI_DRIVER_NAME);
	}
	else
	{
		*dev_no = 0;
		ret = alloc_chrdev_region(dev_no, minor, count, SCE_DECI_DRIVER_NAME);
	}

	SCE_DEBUG_PRINT("node_cdev_assign_region() ret=%d. dev=(%d,%d).\n",
		ret, MAJOR(*dev_no), MINOR(*dev_no));

	return ret;
}

/* ---------------------------
 * node_cdev_unassign_region()
 * --------------------------- */
void	node_cdev_unassign_region(dev_t dev_no, int count)
{
	unregister_chrdev_region(dev_no, count);
}


static int			node_cdev_open(struct inode* inode, struct file* fp);
static int			node_cdev_release(struct inode* inode, struct file* fp);
static ssize_t		node_cdev_read(struct file* fp, char __user* buf, size_t cnt, loff_t* fpos);
static ssize_t		node_cdev_write(struct file* fp, const char __user* buf, size_t cnt, loff_t* fpos);
static unsigned int	node_cdev_poll(struct file* fp, struct poll_table_struct* tbl);
/* fops */
static const struct file_operations c_node_cdev_fops =
{
	.owner	= THIS_MODULE,
	.open	= node_cdev_open,
	.release= node_cdev_release,
	.read	= node_cdev_read,
	.write	= node_cdev_write,
	.poll	= node_cdev_poll,
	.llseek	= no_llseek,	/* explicitly unsupported */
};


static void	node_cdev_func_ev_work(void* data);
#if (LINUX_VERSION_CODE >= KERNEL_VERSION(2,6,20))
static void node_cdev_func_ev_work2(struct work_struct* work)
{
	node_cdev* this = container_of(work, node_cdev, ev_work);
	node_cdev_func_ev_work(this);
}
#endif

/* -----
 * new()
 * ----- */
node_cdev*	node_cdev_new(void)
{
	node_cdev* this = NULL;

	SCE_DEBUG_PRINT("node_cdev_new().\n");

	this = kzalloc(sizeof(node_cdev), GFP_KERNEL);
	if(!this) return NULL;

	this->node = NULL;
	kref_init(&this->kref);

#if (LINUX_VERSION_CODE >= KERNEL_VERSION(2,6,37))
	sema_init(&this->sem, 1);
#else
	init_MUTEX(&this->sem);
#endif
	init_waitqueue_head(&this->inq);
	init_waitqueue_head(&this->outq);

	this->event_bits = 0;
#if (LINUX_VERSION_CODE >= KERNEL_VERSION(2,6,20))
	INIT_WORK(&this->ev_work, node_cdev_func_ev_work2);
#else
	INIT_WORK(&this->ev_work, node_cdev_func_ev_work, this);
#endif

	this->cdev_added = 0;
#if defined(CDEV_SINGLE_OPEN)
	atomic_set(&this->mtx, 1);
#endif
	return this;
}

/* ------------------------
 * _node_cdev_delete_cmpl() called when all references are removed
 * ------------------------ */
static void	_node_cdev_delete_cmpl(struct kref* k)
{
	extern void	_deci_node_delete_cmpl(deci_node* this);

	node_cdev* this = container_of(k, node_cdev, kref);
	SCE_DEBUG_PRINT("%s\n", __func__);

	set_bit(NODE_CDEV_EV_TYPE_STOP, &this->event_bits);
	flush_scheduled_work();

	if(this->node) _deci_node_delete_cmpl(this->node);
	this->node = NULL;

	if(this->cdev_added)
	{
		cdev_del(&this->cdev);
		this->cdev_added = 0;
	}
	kfree(this);
}

/* --------
 * delete()
 * -------- */
void	node_cdev_delete(node_cdev* this)
{
	SCE_DEBUG_PRINT("%s\n", __func__);

	if(this)
	{
		kref_put(&this->kref, _node_cdev_delete_cmpl);
	}
}


/* ------
 * init() called from scheduled work
 * ------ */
static void	node_cdev_init(node_cdev* this)
{
	dev_t dev_no;
	int ret;
	SCE_DEBUG_PRINT("%s\n", __func__);

	if(this->cdev_added)
	{
		SCE_ERR_PRINT("%s: LOGICAL ERROR(called twice).\n", __func__);
		return;
	}

	deci_mgr_get_cdev_param(this->node->enttype, this->node->entid, &dev_no);
	if(dev_no == 0)
	{
		SCE_ERR_PRINT("%s: LOGICAL ERROR(invalid dev_no). enttyp=%d, entid=%d\n",
			__func__, this->node->enttype, this->node->entid);
		return;
	}

	/* init cdev */
	cdev_init(&this->cdev, &c_node_cdev_fops);
	this->cdev.owner = THIS_MODULE;

	ret = cdev_add(&this->cdev, dev_no, 1);
	if(ret < 0)
	{
		SCE_ERR_PRINT("node_cdev_init() : cdev_add() failed %d.\n", ret);
	}
	else
	{
		this->cdev_added = 1;
		deci_node_cdev_init_done(this->node);
	}
}

/* -------
 * reset() called from scheduled work
 * ------- */
static void	node_cdev_reset(node_cdev* this)
{
	SCE_DEBUG_PRINT("node_cdev_reset().\n");

	if(0!=this->cdev_added)
	{
		/*SCE_DEBUG_PRINT("node_cdev_reset(): LOGICAL ERROR(cdev uninitialized).\n");*/
		/*return;*/

		/* delete */
		cdev_del(&this->cdev);
		this->cdev_added = 0;
	}

	node_cdev_event(this, NODE_CDEV_EV_TYPE_REQ_INIT);
}


/* ------
 * open()
 * ------ */
int	node_cdev_open(struct inode* inode, struct file* fp)
{
	int ret = 0;
	node_cdev* this;
	SCE_DEBUG_PRINT("%s: fp=%lx.\n", __func__, (unsigned long)fp);

	this = container_of(inode->i_cdev, node_cdev, cdev);
	fp->private_data = this;

#if defined(CDEV_SINGLE_OPEN)
	/* single-open */
	if(!atomic_dec_and_test(&this->mtx))
	{
		atomic_inc(&this->mtx);
		return -EBUSY;
	}
#endif

	kref_get(&this->kref);

	ret = deci_node_cdev_open(this->node);
	if(ret) goto exit;

	ret = nonseekable_open(inode, fp); /* set fp as "non-seekable" */

exit:
	if(ret) kref_put(&this->kref, _node_cdev_delete_cmpl);
	return ret;
}

/* ---------
 * release()
 * --------- */
int	node_cdev_release(struct inode* inode, struct file* fp)
{
	node_cdev* this = (node_cdev*)fp->private_data;
	int ret = 0;

	SCE_DEBUG_PRINT("%s: fp=%lx.\n", __func__, (unsigned long)fp);

	if(!this) return -ENODEV;

	if(this->node) ret = deci_node_cdev_release(this->node);
#if defined(CDEV_SINGLE_OPEN)
	atomic_inc(&this->mtx);
#endif
	kref_put(&this->kref, _node_cdev_delete_cmpl);
	return ret;
}

#define read_msg_available(this)	(0 != test_bit(NODE_CDEV_EV_TYPE_RD_MSG_AVAILABLE, &this->event_bits))
#define write_msg_available(this)	(0 != test_bit(NODE_CDEV_EV_TYPE_WR_MSG_AVAILABLE, &this->event_bits))


/* ------
 * read()
 * ------ */
ssize_t	node_cdev_read(struct file* fp, char __user* buf, size_t cnt, loff_t* fpos)
{
	node_cdev* this = (node_cdev*)fp->private_data;
	deci_msg* msg = NULL;
	int n_read, cp_len/*, n_exp_read*/;

	if(verbose>=2) SCE_DEBUG_PRINT("%s: fp=%p cnt=%u\n", __func__, fp, (unsigned int)cnt);
	if(cnt==0) return 0;
	if(!this || !this->node) return -ENODEV;

	if(down_interruptible(&this->sem)) return -ERESTARTSYS;

	while(!read_msg_available(this))
	{
		up(&this->sem);

		if(fp->f_flags & O_NONBLOCK) return -EAGAIN; /* non-block mode */

		SCE_DEBUG_PRINT("%s: blocked!\n", __func__);

		if(wait_event_interruptible(this->inq, read_msg_available(this))) return -ERESTARTSYS;

		if(down_interruptible(&this->sem)) return -ERESTARTSYS;
	}

	n_read = 0;
	/*n_exp_read = -1;*/
	while(1)
	{
		msg = deci_node_get_rd_msg(this->node);
		if(!msg)
		{
		        // SCE_ERR_PRINT("%s: No msg available!\n", __func__);
			break;
		}
		if(msg->retval)
		{
			deci_node_put_rd_msg(this->node, msg, 1); /* consume */
			n_read = (msg->retval == -EPIPE) ? -EPIPE : -EIO;
			break;
		}
		if(msg->actual_len <= 0 || msg->read_len>=msg->actual_len)
		{
			deci_node_put_rd_msg(this->node, msg, 0); /* consume */
			continue;
		}

		cp_len = ((msg->actual_len - msg->read_len) > cnt) ? cnt : (msg->actual_len - msg->read_len);

		if(copy_to_user(buf, msg->msg_buf+msg->read_len, cp_len))
		{
			up(&this->sem);
			return -EFAULT;
		}

		msg->read_len += cp_len;
		if(msg->read_len >= msg->actual_len) deci_node_put_rd_msg(this->node, msg, 0);

		buf += cp_len;
		n_read += cp_len;
		if(n_read == cnt) break;
	}

	clear_bit(NODE_CDEV_EV_TYPE_RD_MSG_AVAILABLE, &this->event_bits);

	if(this->node && deci_node_has_rd_msgs(this->node))
	{
		node_cdev_event(this, NODE_CDEV_EV_TYPE_RD_MSG_AVAILABLE);
	}
	up(&this->sem);
	return n_read;
}

/* -------
 * write()
 * ------- */
ssize_t		node_cdev_write(struct file* fp, const char __user* buf, size_t cnt, loff_t* fpos)
{
	node_cdev* this = (node_cdev*)fp->private_data;
	deci_msg* msg = NULL;
	int n_written, cp_len, ret;

	if(verbose>=2) SCE_DEBUG_PRINT("%s: fp=%p cnt=%u\n", __func__, fp, (unsigned int)cnt);
	if(!this || !this->node) return -ENODEV;

	if(down_interruptible(&this->sem)) return -ERESTARTSYS;

	if(0 != (n_written = deci_node_get_last_wr_err(this->node)))
	{
		up(&this->sem);
		return (n_written==-EPIPE) ? -EPIPE : -EIO;
	}

	while(!write_msg_available(this))
	{
		up(&this->sem);

		if(fp->f_flags & O_NONBLOCK) return -EAGAIN; /* non-block mode */

		SCE_DEBUG_PRINT("%s: blocked!\n", __func__);

		if(wait_event_interruptible(this->outq, write_msg_available(this))) return -ERESTARTSYS;

		if(down_interruptible(&this->sem)) return -ERESTARTSYS;
	}

	n_written = 0;
	while(cnt>0)
	{
		msg = deci_node_get_wr_msg(this->node);
		if(!msg)
		{
			SCE_ERR_PRINT("%s: No msg available!\n", __func__);
			break;
		}

		cp_len = (cnt > msg->msg_buf_len) ? msg->msg_buf_len : cnt;

		if(copy_from_user(msg->msg_buf, buf, cp_len))
		{
			up(&this->sem);
			return -EFAULT;
		}

		msg->msg_type = DECI_MSG_TYPE_EP_BULK | DECI_MSG_TYPE_DIR_OUT;
		if (cp_len == cnt)
			msg->msg_type |= DECI_MSG_TYPE_TAIL;
		msg->xfer_buf_len = cp_len;
		msg->xfer_cb = deci_node_event_usb_cmpl_i;
		msg->xfer_cb_prm = this->node;
		if(0 != (ret=deci_node_put_wr_msg(this->node, msg)))
		{
			SCE_ERR_PRINT("%s: Submit failed! ret=%d\n", __func__, ret);
			up(&this->sem);
			return ret;
		}

		buf += cp_len;
		n_written += cp_len;
		cnt -= cp_len;
	}

	clear_bit(NODE_CDEV_EV_TYPE_WR_MSG_AVAILABLE, &this->event_bits);

	/*if(deci_node_num_wr_msgs(this->node) >= DECI_MSG_N_BUFS_PER_PACKET)*/
	if(this->node && deci_node_has_wr_msgs(this->node))
	{
		node_cdev_event(this, NODE_CDEV_EV_TYPE_WR_MSG_AVAILABLE);
	}
	up(&this->sem);
	return n_written;
}


/* ------
 * poll()
 * ------ */
unsigned int	node_cdev_poll(struct file* fp, struct poll_table_struct* tbl)
{
	node_cdev* this = (node_cdev*)fp->private_data;
	unsigned int mask = 0;

	/*SCE_DEBUG_PRINT("node_cdev_poll() called.\n");*/
	if(!this || !this->node) return POLLHUP;

	down(&this->sem);
	poll_wait(fp, &this->inq, tbl);
	poll_wait(fp, &this->outq, tbl);
	if(read_msg_available(this)) mask |= POLLIN | POLLRDNORM;
	if(write_msg_available(this)) mask |= POLLOUT | POLLWRNORM;
	up(&this->sem);

	return mask;
/*	return deci_node_event_cdev_poll(((node_cdev*)fp->private_data)->node, tbl);*/
}


/* ------------------------
 * node_cdev_func_ev_work()
 * ------------------------ */
static void	node_cdev_func_ev_work(void* data)
{
	node_cdev* this = (node_cdev*)data;

	if(test_bit(NODE_CDEV_EV_TYPE_STOP, &this->event_bits)) return;

	if(test_and_clear_bit(NODE_CDEV_EV_TYPE_REQ_INIT, &this->event_bits) != 0)
	{
		node_cdev_init(this);
	}
	if(test_and_clear_bit(NODE_CDEV_EV_TYPE_REQ_RESET, &this->event_bits) != 0)
	{
		node_cdev_reset(this);
	}
	/* NODE_CDEV_EV_TYPE_RD_MSG_AVAILABLE: do nothing */
	/* NODE_CDEV_EV_TYPE_WR_MSG_AVAILABLE: do nothing */
}


/* -------
 * event() for in interrupt and in process
 * ------- */
void	node_cdev_event_impl(node_cdev* this, node_cdev_ev_type ev_type)
{
	switch(ev_type)
	{
	case NODE_CDEV_EV_TYPE_REQ_INIT:
	case NODE_CDEV_EV_TYPE_REQ_RESET:
		set_bit(ev_type, &this->event_bits);
		schedule_work(&this->ev_work);
		break;
	case NODE_CDEV_EV_TYPE_RD_MSG_AVAILABLE:
		set_bit(ev_type, &this->event_bits);
		wake_up_interruptible(&this->inq);
		break;
	case NODE_CDEV_EV_TYPE_WR_MSG_AVAILABLE:
		set_bit(ev_type, &this->event_bits);
		wake_up_interruptible(&this->outq);
		break;
	default:
		SCE_ERR_PRINT("node_cdev_event_i() : LOGICAL ERROR. %d\n", ev_type);
		break;
	}
}
