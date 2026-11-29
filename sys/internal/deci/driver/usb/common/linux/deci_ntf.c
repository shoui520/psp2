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
#include <linux/fs.h>
#include <linux/cdev.h> /* character device */
#include <asm/uaccess.h>	/* copy_to_user() etc */
#include <linux/poll.h>		/* poll_wait() etc */
#include <linux/slab.h> 	/* kzmalloc() etc */
#include "deci_defs.h"
#include "deci_ntf.h"
#include "deci_node.h"


static int textnotify = 0;
module_param(textnotify, int, 0);
static int debug_dontmakepair = 0;
module_param(debug_dontmakepair, int, 0);

/* -------------------
 * function prototypes
 * ------------------- */
static int			deci_ntf_open(struct inode* inode, struct file* fp);
static int			deci_ntf_release(struct inode* inode, struct file* fp);
static ssize_t		deci_ntf_read(struct file* fp, char __user* buf, size_t cnt, loff_t* fpos);
static unsigned int	deci_ntf_poll(struct file* fp, struct poll_table_struct* tbl);
static void			deci_ntf_event_deci_node(void* event_prm, deci_node* node,
												deci_node_ev_type ev_type);

/* fops of deci_ntf */
static const struct file_operations c_deci_ntf_fops =
{
	.owner	= THIS_MODULE,
	.open	= deci_ntf_open,
	.release= deci_ntf_release,
	.read	= deci_ntf_read,
	.poll	= deci_ntf_poll,
	.llseek	= no_llseek, /* explicitly unsupported */
};


void	deci_ntf_debugprint(deci_ntf* mgr)
{
/*#define PTR_TYPE	(uint32_t)(unsigned long)
#define PTR_STR		"%08x"*/
#define PTR_TYPE	(unsigned long)
#define PTR_STR		"%08lx"

	if(!(verbose>=2)) return;
	if(mgr)
	{
		int i = 0;
		deci_node_list* list = mgr->node_list;
		SCE_DEBUG_PRINT("mgr : this = " PTR_STR ", node_list = " PTR_STR "\n",
			PTR_TYPE mgr, PTR_TYPE mgr->node_list);

		while(list)
		{
			SCE_DEBUG_PRINT("  list[%d] : this = " PTR_STR ", next = " PTR_STR ", node = " PTR_STR "\n",
				i,  PTR_TYPE list, PTR_TYPE (list->next), PTR_TYPE (list->node));

			if(list->node)
			{
				deci_node* node = list->node;
				SCE_DEBUG_PRINT("    node : this = " PTR_STR ", usb = " PTR_STR ", cdev = " PTR_STR "\n",
					PTR_TYPE node, PTR_TYPE node->usb, PTR_TYPE node->cdev);

				if(node->usb)
				{
					/*int msg_cnt;*/
					node_usb* usb = node->usb;
					(void)usb;
					SCE_DEBUG_PRINT("      usb : this = " PTR_STR "\n",
						PTR_TYPE usb);
					/*
					SCE_DEBUG_PRINT("      usb : this = " PTR_STR ", node = " PTR_STR "\n",
						PTR_TYPE usb, PTR_TYPE usb->node);
					*/
#if defined(DECI_DRIVER_HOST_LINUX)
					SCE_DEBUG_PRINT("            ep_bin = %02x\n", usb->ep_bin);
					SCE_DEBUG_PRINT("            ep_bout= %02x\n", usb->ep_bout);
					/*
					SCE_DEBUG_PRINT("            buf_bin.usb      = " PTR_STR "\n", PTR_TYPE usb->buf_bin.usb);
					SCE_DEBUG_PRINT("            buf_bin.buf_len  = %d\n", usb->buf_bin.buf_len);
					SCE_DEBUG_PRINT("            buf_bin.buf      = " PTR_STR "\n", PTR_TYPE usb->buf_bin.buf);
					SCE_DEBUG_PRINT("            buf_bin.dma_addr = " PTR_STR "\n", PTR_TYPE usb->buf_bin.dma_addr);
					SCE_DEBUG_PRINT("            buf_bout.usb     = " PTR_STR "\n", PTR_TYPE usb->buf_bout.usb);
					SCE_DEBUG_PRINT("            buf_bout.buf_len = %d\n", usb->buf_bout.buf_len);
					SCE_DEBUG_PRINT("            buf_bout.buf     = " PTR_STR "\n", PTR_TYPE usb->buf_bout.buf);
					SCE_DEBUG_PRINT("            buf_bout.dma_addr= " PTR_STR "\n", PTR_TYPE usb->buf_bout.dma_addr);
					*/
#endif

#if 0
					SCE_DEBUG_PRINT("            rd_rpos = %02d, rd_ppos = %02d, rd_cpos = %02d\n",
						usb->rd_rpos, usb->rd_ppos, usb->rd_cpos);
					SCE_DEBUG_PRINT("                          wr_ppos = %02d, wr_cpos = %02d\n",
						usb->wr_ppos, usb->wr_cpos);
					for(msg_cnt=0; msg_cnt<DECI_MSG_N_RD_BUF; ++msg_cnt)
					{
						deci_msg* msg = usb->rd_msg[msg_cnt];
						SCE_DEBUG_PRINT("            rd_msg[%02d] : this = " PTR_STR ", owner = " PTR_STR "\n",
							msg_cnt, PTR_TYPE msg, PTR_TYPE msg->owner);
						SCE_DEBUG_PRINT("                         msg_buf_len = %d, msg_buf = " PTR_STR "\n",
							msg->msg_buf_len, PTR_TYPE msg->msg_buf);
#if defined(DECI_DRIVER_HOST_LINUX)
						SCE_DEBUG_PRINT("                         msg_no = %d, dma_addr = " PTR_STR "\n",
							msg->msg_no, PTR_TYPE msg->dma_addr);
#endif
#if defined(DECI_DRIVER_CP_LINUX)
						SCE_DEBUG_PRINT("                         msg_no = %d\n", msg->msg_no);
#endif
					}
					for(msg_cnt=0; msg_cnt<DECI_MSG_N_WR_BUF; ++msg_cnt)
					{
						deci_msg* msg = usb->wr_msg[msg_cnt];
						SCE_DEBUG_PRINT("            wr_msg[%02d] : this = " PTR_STR ", owner = " PTR_STR "\n",
							msg_cnt, PTR_TYPE msg, PTR_TYPE msg->owner);
						SCE_DEBUG_PRINT("                         msg_buf_len = %d, msg_buf = " PTR_STR "\n",
							msg->msg_buf_len, PTR_TYPE msg->msg_buf);
#if defined(DECI_DRIVER_HOST_LINUX)
						SCE_DEBUG_PRINT("                         msg_no = %d, dma_addr = " PTR_STR "\n",
							msg->msg_no, PTR_TYPE msg->dma_addr);
#endif
#if defined(DECI_DRIVER_CP_LINUX)
						SCE_DEBUG_PRINT("                         msg_no = %d\n", msg->msg_no);
#endif
					}
#endif
				}

				if(node->cdev)
				{
					node_cdev* cdev = node->cdev;
					(void)cdev;
					SCE_DEBUG_PRINT("      cdev: this = " PTR_STR ", node = " PTR_STR "\n",
						PTR_TYPE cdev, PTR_TYPE cdev->node);
				}
			}

			list = list->next;
			++i;
		}
	}
	else
	{
		SCE_DEBUG_PRINT("mgr : this = " PTR_STR "\n",  PTR_TYPE mgr);
	}
}


/* -----
 * new()
 * ----- */
deci_ntf*	deci_ntf_new(deci_ntf_init_param* param)
{
	deci_ntf* this = NULL;
	int	ret;

	SCE_DEBUG_PRINT("%s\n", __func__);

	this = kzalloc(sizeof(deci_ntf), GFP_KERNEL);
	if(!this) return NULL;

	this->node_list = NULL;
	spin_lock_init(&this->nl_lk);
	this->major_no = param->major_no;
	this->cdev_added = 0;
	atomic_set(&this->rd_mtx, 1);
	init_waitqueue_head(&this->rd_wq);
	this->rd_updated = 0;
	this->buf_len = 0;
	this->rd_len = 0;

	/* init cdev */
	cdev_init(&this->cdev, &c_deci_ntf_fops);
	this->cdev.owner = THIS_MODULE;
	ret = cdev_add(&this->cdev, MKDEV(param->major_no, SCE_DECI_MINOR_NO_MGR), 1);
	if(ret < 0)
	{
		SCE_ERR_PRINT("%s: cdev_add() failed %d.\n", __func__, ret);
	}
	else
	{
		this->cdev_added = 1;
	}

	return this;
}


/* --------
 * delete()
 * -------- */
void	deci_ntf_delete(deci_ntf* this)
{
	SCE_DEBUG_PRINT("%s\n", __func__);

	if(this)
	{
		if(this->cdev_added)
		{
			cdev_del(&this->cdev);
		}

		deci_node_list_delete(this->node_list);
		this->node_list = NULL;

		kfree(this);
		this = NULL;
	}
}


/* ------
 * open()
 * ------ */
static int	deci_ntf_open(struct inode* inode, struct file* fp)
{
	deci_ntf* this = container_of(inode->i_cdev, deci_ntf, cdev);
	fp->private_data = this;

	/* single-open */
	if(!atomic_dec_and_test(&this->rd_mtx))
	{
		atomic_inc(&this->rd_mtx);
		return -EBUSY;
	}

	SCE_DEBUG_PRINT("%s\n", __func__);

	/* initialize read status */
	this->buf_len = 0;
	this->rd_len = 0;
	set_bit(0, &this->rd_updated);

	return nonseekable_open(inode, fp); /* set fp as "non-seekable" */
}

/* ---------
 * release()
 * --------- */
static int	deci_ntf_release(struct inode* inode, struct file* fp)
{
	deci_ntf* this = (deci_ntf*)fp->private_data;
	SCE_DEBUG_PRINT("%s\n", __func__);

	atomic_inc(&this->rd_mtx);
	return 0;
}


static int _make_ent_path(dev_notify_enttype type, uint8_t id, char* path)
{
	return sprintf(path, "/dev/%s_%c%02d", SCE_DECI_DRIVER_NAME, (char)type, id);
}

/* ----------------
 * _make_read_buf() FIXME: tentative implementation
 * ---------------- */
static int	_make_read_buf(const deci_node_list* nl_root, unsigned char* buf, int buf_len)
{
	int len = 0;
	int i, n_ent;
	const deci_node_list* nl;

	for(n_ent=0, nl=nl_root; nl!=NULL; nl=nl->next) { if(!nl->deleting) ++n_ent; }

	if(textnotify)
	{
		len += sprintf(buf+len, "n_ent=%d\n", n_ent);
		for(i=0, nl=nl_root; nl!=NULL; nl=nl->next)
		{
			if(nl->deleting) continue;
			len += sprintf(buf+len, "%02d ", i++);
			len += _make_ent_path(nl->node->enttype, nl->node->entid, buf+len);
			len += sprintf(buf+len, "\n");
		}
	}
	else
	{
		dev_notify_header* hdr = (dev_notify_header*)buf;
		dev_notify_entry* ent = (dev_notify_entry*)(buf+SCE_DECI_USB_DEV_NOTIFY_HEADER_SIZE);

		len = SCE_DECI_USB_DEV_NOTIFY_HEADER_SIZE + n_ent*SCE_DECI_USB_DEV_NOTIFY_ENTRY_SIZE;
		if(len>buf_len) return 0; /*logical error*/

		memset(buf, 0, len);
		hdr->n_entries = cpu_to_le32(n_ent);
		hdr->ent_size = cpu_to_le32(SCE_DECI_USB_DEV_NOTIFY_ENTRY_SIZE);

		for(i=0, nl=nl_root; nl!=NULL; nl=nl->next)
		{
			if(nl->deleting) continue;
			ent->type = nl->node->enttype;
			ent->id = nl->node->entid;
			_make_ent_path(ent->type, ent->id, ent->path);
			++ent;
		}
	}
	return len;
}

/* ------
 * read()
 * ------ */
static ssize_t	deci_ntf_read(struct file* fp, char __user* buf, size_t cnt, loff_t* fpos)
{
	deci_ntf* this = (deci_ntf*)fp->private_data;
	int cp_len;
	unsigned long lk_flg;

	/*SCE_DEBUG_PRINT("%s\n", __func__);*/
	if(cnt==0) return 0;

	while(1)
	{
		/* if buf is available, consume it. */
		if(this->rd_len < this->buf_len)
		{
			cp_len = ((this->buf_len-this->rd_len) > cnt) ? cnt : (this->buf_len-this->rd_len);
			if(copy_to_user(buf, this->buf+this->rd_len, cp_len)) return -EFAULT;
			this->rd_len += cp_len;
			return cp_len;
		}

		/* otherwise if update flag is set, fill new info to buf. */
		if(test_bit(0, &this->rd_updated))
		{
			spin_lock_irqsave(&this->nl_lk, lk_flg);

			this->buf_len = _make_read_buf(this->node_list, this->buf, DECI_NTF_BUF_SIZE);
			this->rd_len = 0;

			clear_bit(0, &this->rd_updated);
			spin_unlock_irqrestore(&this->nl_lk, lk_flg);
			continue;
		}

		if(fp->f_flags & O_NONBLOCK) return -EAGAIN;

		if(wait_event_interruptible(this->rd_wq, test_bit(0, &this->rd_updated)))
		{
			return -ERESTARTSYS;
		}
	}

}

/* ------
 * poll()
 * ------ */
static unsigned int	deci_ntf_poll(struct file* fp, struct poll_table_struct* tbl)
{
	deci_ntf* this = (deci_ntf*)fp->private_data;
	unsigned int mask = 0;

	poll_wait(fp, &this->rd_wq, tbl);
	if(test_bit(0, &this->rd_updated) || this->rd_len < this->buf_len)
	{
		mask |= POLLIN | POLLRDNORM;
	}

	return mask;
}


/* ----------
 * add_node()
 * ---------- */
int	deci_ntf_add_node(deci_ntf* this, deci_ntf_node_param* nparam)
{
	node_usb_init_param prm;
	deci_node_init_param np;
	deci_node* node = NULL;
	deci_node_list* node_list = NULL;
	unsigned long lk_flg;
	int busy=0, i;

	SCE_DEBUG_PRINT("%s\n", __func__);

	/* check if busy (being-deleted-node exists or not) */
	spin_lock_irqsave(&this->nl_lk, lk_flg);
	for(node_list = this->node_list; node_list!=NULL; node_list=node_list->next)
	{
		if(node_list->deleting) { busy=1; break; }
	}
	spin_unlock_irqrestore(&this->nl_lk, lk_flg);
	if(busy) return -ENOMEM;

#if defined(DECI_DRIVER_HOST_LINUX)
	prm.u_intf = nparam->u_intf;
#endif
#if defined(DECI_DRIVER_CP_LINUX)
	prm.f_info = nparam->f_info;
#endif
	np.nu = NULL;
	np.nc = NULL;
	np.event_cb = deci_ntf_event_deci_node;
	np.event_prm= this;
	np.enttype = nparam->enttype;
	for(i=0; i<DECI_CMSG_SERIAL_ID_LEN; ++i) np.serial_id[i] = nparam->serial_id[i];

	np.nu = node_usb_new(&prm);
	np.nc = node_cdev_new();
	node = deci_node_new(&np);
	if(!node)
	{
		SCE_ERR_PRINT("deci_node_new() failed.\n");
		if(np.nc) node_cdev_delete(np.nc);
		if(np.nu) node_usb_delete(np.nu);
		return -ENOMEM;
	}

	/* create node_list */
	node_list = deci_node_list_new();
	if(!node_list)
	{
		SCE_ERR_PRINT("deci_node_list_new() failed.\n");
		deci_node_delete(node);
		return -ENOMEM;
	}
	deci_node_list_set_node(node_list, node);

	/* add to deci_ntf */
	spin_lock_irqsave(&this->nl_lk, lk_flg);
	{
		node_list->next = NULL;
		if(this->node_list)
		{
			deci_node_list* tail = this->node_list;
			while(tail->next) tail = tail->next;
			tail->next = node_list;
		}
		else
		{
			this->node_list = node_list;
		}
	}
	/*set_bit(0, &this->rd_updated);*/
	spin_unlock_irqrestore(&this->nl_lk, lk_flg);
	/*wake_up_interruptible(&this->rd_wq);*/

	/* debug */
	SCE_DEBUG_PRINT("after add_list():\n");
	deci_ntf_debugprint(this);

	/* start */
	deci_node_start(node);

	return 0;
}


static int	_remove_from_list(deci_ntf* this, deci_node_list* list);
/* -------------
 * remove_node()
 * ------------- */
void	deci_ntf_remove_node(deci_ntf* this, node_usb* usb)
{
	deci_node_list* node_list = NULL;
	int remove_done = 0;
	unsigned long lk_flg;

	SCE_DEBUG_PRINT("%s\n", __func__);

	if(usb)
	{
		spin_lock_irqsave(&this->nl_lk, lk_flg);
		node_list = this->node_list;
		while(node_list)
		{
			if(node_list && node_list->node && node_list->node->usb == usb)
			{
				/*int ret = _remove_from_list(this, node_list);*/
				node_list->deleting = 1;
				set_bit(0, &this->rd_updated);

				spin_unlock_irqrestore(&this->nl_lk, lk_flg);
				wake_up_interruptible(&this->rd_wq);
				/*if(ret) SCE_ERR_PRINT("%s: remove failed!!\n", __func__);*/

				deci_node_delete(node_list->node); /* the node is still in list */
				/*deci_node_list_delete(node_list);*/
				remove_done = 1;
				goto loop_end;
			}
			node_list = node_list->next;
		}
		spin_unlock_irqrestore(&this->nl_lk, lk_flg);
loop_end:
		;
	}

	if(!remove_done)
	{
		SCE_ERR_PRINT("%s: failed.\n", __func__);
	}
}

static int	_remove_from_list(deci_ntf* this, deci_node_list* list)
{
	/*unsigned long lk_flg;*/
	int ret = 0;
	if(!list) return ret;

	/*spin_lock_irqsave(&this->nl_lk, lk_flg);*/

	if(this->node_list == list)
	{
		this->node_list = list->next;
		list->next = NULL;
		goto end;
	}
	else if(this->node_list)
	{
		deci_node_list* list_ = this->node_list;

		while(list_->next)
		{
			if(list_->next == list)
			{
				list_->next = list->next;
				list->next = NULL;
				goto end;
			}
			list_ = list_->next;
		}
		/* not found : fall through */
	}

	/* not found (logical error) */
	list->next = NULL;
	ret = -1;

end:
	return ret;
	/*
	spin_unlock_irqrestore(&this->nl_lk, lk_flg);
	wake_up_interruptible(&this->rd_wq);
	if(logical_err) SCE_ERR_PRINT("%s: remove failed!!\n", __func__);
	return;
	*/
}

static int _is_same_serial_id(const deci_cmsg_serial_id id1, const deci_cmsg_serial_id id2)
{
	int i;
	if(debug_dontmakepair) return 0;
	for(i=0; i<DECI_CMSG_SERIAL_ID_LEN; ++i) if(id1[i]!=id2[i]) return 0;
	return 1;
}

static dev_notify_entid	_assign_entid(deci_node_list* node_list, deci_node* node)
{
	int i;
	deci_node* n;
	deci_node_list* nl;
	unsigned char bmp[(SCE_DECI_NUM_DEVICES+7)>>3];
	unsigned char bmp_pri[(SCE_DECI_NUM_DEVICES+7)>>3];

	/* check */
	if(node->entid != SCE_DECI_USB_DEV_NOTIFY_ENTID_UNKNOWN)
	{
		return SCE_DECI_USB_DEV_NOTIFY_ENTID_UNKNOWN;
	}

	/* init */
	for(i=0; i<(SCE_DECI_NUM_DEVICES+7)>>3; ++i) bmp[i]=bmp_pri[i]=0;

	for(nl=node_list; nl!=NULL; nl=nl->next)
	{
		n = nl->node;
		if(n->entid == SCE_DECI_USB_DEV_NOTIFY_ENTID_UNKNOWN) continue;
		if(n->entid >= SCE_DECI_NUM_DEVICES)
		{
			SCE_ERR_PRINT("%s: LOGICAL ERROR.\n", __func__);
			continue;
		}
		if(n->enttype == node->enttype
			|| !_is_same_serial_id(n->serial_id, node->serial_id))
		{
			bmp[n->entid>>3] |= 1 << (n->entid%8);
			continue;
		}
		/* serial id matched */
		bmp_pri[n->entid>>3] |= 1 << (n->entid%8);
	}

	for(i=0; i<SCE_DECI_NUM_DEVICES; ++i)
	{
		if((bmp_pri[i>>3] & (1<<(i%8))) == 0) continue;
		if((bmp[i>>3] & (1<<(i%8))) == 0) return i;
	}
	for(i=0; i<SCE_DECI_NUM_DEVICES; ++i)
	{
		if((bmp[i>>3] & (1<<(i%8))) == 0) return i;
	}
	return SCE_DECI_USB_DEV_NOTIFY_ENTID_UNKNOWN;
}

/* --------------------------
 * deci_ntf_event_deci_node() event from deci_node
 * -------------------------- */
static void	deci_ntf_event_deci_node(void* event_prm, deci_node* node, deci_node_ev_type ev_type)
{
	deci_ntf* this = (deci_ntf*)event_prm;
	unsigned long lk_flg;

	switch(ev_type)
	{
	case DECI_NODE_EV_TYPE_STATE_CHANGED:
		break;

	case DECI_NODE_EV_TYPE_SERIAL_ID_RECEIVED:
		/* assign entid */
		{
			dev_notify_entid entid;

			spin_lock_irqsave(&this->nl_lk, lk_flg);

			entid = _assign_entid(this->node_list, node);

			if(entid != SCE_DECI_USB_DEV_NOTIFY_ENTID_UNKNOWN)
			{
				node->entid = entid;
				set_bit(0, &this->rd_updated);
				spin_unlock_irqrestore(&this->nl_lk, lk_flg);
				wake_up_interruptible(&this->rd_wq);
			}
			else
			{
				spin_unlock_irqrestore(&this->nl_lk, lk_flg);
				SCE_ERR_PRINT("%s: entid could not be assigned.\n", __func__);
			}
		}
		break;

	case DECI_NODE_EV_TYPE_DELETE_COMPLETED:
		{
			deci_node_list* node_list = NULL;
			int remove_done = 0;

			spin_lock_irqsave(&this->nl_lk, lk_flg);
			node_list = this->node_list;
			while(node_list)
			{
				if(node_list && node_list->node && node_list->node == node)
				{
					int ret = _remove_from_list(this, node_list);

					spin_unlock_irqrestore(&this->nl_lk, lk_flg);
					if(ret) SCE_ERR_PRINT("%s: remove node failed!!\n", __func__);

					node_list->node = NULL;
					deci_node_list_delete(node_list);
					remove_done = 1;
					goto loop_end;
				}
				node_list = node_list->next;
			}
			spin_unlock_irqrestore(&this->nl_lk, lk_flg);
loop_end:
			if(!remove_done) SCE_ERR_PRINT("%s: failed.\n", __func__);
		}
		break;
	}
}


