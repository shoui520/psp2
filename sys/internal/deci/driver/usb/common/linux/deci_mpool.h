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

#if !defined(___DECI_MPOOL_H___)
#define ___DECI_MPOOL_H___
/* MPOOL = message pool */

#include <linux/spinlock.h>
#include "deci_msg.h"
#include "deci_msg_defs.h"

/* ----------------------------
 * struct deci_mpool_init_param
 * ---------------------------- */
typedef struct _deci_mpool_init_param
{
#if defined(DECI_DRIVER_HOST_LINUX)
	struct usb_interface*	u_intf;
#endif
	/*deci_msg_owner			owner;*/
} deci_mpool_init_param;

/* -----------------
 * struct deci_mpool
 * ----------------- */
typedef struct
{
#if defined(DECI_DRIVER_HOST_LINUX)
	struct usb_device*	u_dev;
#endif
	spinlock_t		lk;

	/* for bulk msgs */
	int			rd_rpos, rd_ppos, rd_cpos;
	int			wr_ppos, wr_cpos;
	deci_msg*	rd_msg[DECI_MSG_N_RD_BUF];
	deci_msg*	wr_msg[DECI_MSG_N_WR_BUF];

} deci_mpool;

extern deci_mpool*	deci_mpool_new(const deci_mpool_init_param* param);
extern void			deci_mpool_delete(deci_mpool* this);

#define deci_mpool_lock(this, lk_flg)	spin_lock_irqsave(&this->lk, lk_flg)
#define deci_mpool_unlock(this, lk_flg)	spin_unlock_irqrestore(&this->lk, lk_flg)

/*
extern deci_msg*	deci_mpool_alloc_msg(deci_mpool* this);
extern deci_msg*	deci_mpool_alloc_msg_i(deci_mpool* this);
extern void			deci_mpool_free_msg(deci_mpool* this, deci_msg* msg);
*/

typedef unsigned int	deci_mpool_msg_type;
#define	DECI_MPOOL_MSG_TYPE_BULK_RD_BLANK	((deci_mpool_msg_type)0x100)
#define	DECI_MPOOL_MSG_TYPE_BULK_RD_XFERING	((deci_mpool_msg_type)0x101)
#define	DECI_MPOOL_MSG_TYPE_BULK_RD_FILLED	((deci_mpool_msg_type)0x102)
#define	DECI_MPOOL_MSG_TYPE_BULK_WR_BLANK	((deci_mpool_msg_type)0x200)
#define	DECI_MPOOL_MSG_TYPE_BULK_WR_XFERING	((deci_mpool_msg_type)0x201)

/* all of these methods must be available for in_interrupt and in_process */
extern deci_msg*	deci_mpool_get_msg(deci_mpool* this, deci_mpool_msg_type mtype);
extern int			deci_mpool_num_msgs(deci_mpool* this, deci_mpool_msg_type mtype);
extern void			deci_mpool_incr_msg(deci_mpool* this, deci_mpool_msg_type mtype, deci_msg* msg);
extern void			deci_mpool_decr_msg(deci_mpool* this, deci_mpool_msg_type mtype, deci_msg* msg);
#define	deci_mpool_get_bulkrd_blank_msg(this)	deci_mpool_get_msg(this, DECI_MPOOL_MSG_TYPE_BULK_RD_BLANK)
#define	deci_mpool_get_bulkrd_xfering_msg(this)	deci_mpool_get_msg(this, DECI_MPOOL_MSG_TYPE_BULK_RD_XFERING)
#define	deci_mpool_get_bulkrd_filled_msg(this)	deci_mpool_get_msg(this, DECI_MPOOL_MSG_TYPE_BULK_RD_FILLED)
#define	deci_mpool_get_bulkwr_blank_msg(this)	deci_mpool_get_msg(this, DECI_MPOOL_MSG_TYPE_BULK_WR_BLANK)
#define	deci_mpool_get_bulkwr_xfering_msg(this)	deci_mpool_get_msg(this, DECI_MPOOL_MSG_TYPE_BULK_WR_XFERING)
#define	deci_mpool_num_bulkrd_blank_msgs(this)		deci_mpool_num_msgs(this, DECI_MPOOL_MSG_TYPE_BULK_RD_BLANK)
#define	deci_mpool_num_bulkrd_xfering_msgs(this)	deci_mpool_num_msgs(this, DECI_MPOOL_MSG_TYPE_BULK_RD_XFERING)
#define	deci_mpool_num_bulkrd_filled_msgs(this)		deci_mpool_num_msgs(this, DECI_MPOOL_MSG_TYPE_BULK_RD_FILLED)
#define	deci_mpool_num_bulkwr_blank_msgs(this)		deci_mpool_num_msgs(this, DECI_MPOOL_MSG_TYPE_BULK_WR_BLANK)
#define	deci_mpool_num_bulkwr_xfering_msgs(this)	deci_mpool_num_msgs(this, DECI_MPOOL_MSG_TYPE_BULK_WR_XFERING)
#define	deci_mpool_incr_bulkrd_blank_msg(this, msg)		deci_mpool_incr_msg(this, DECI_MPOOL_MSG_TYPE_BULK_RD_BLANK, msg)
#define	deci_mpool_incr_bulkrd_xfering_msg(this, msg)	deci_mpool_incr_msg(this, DECI_MPOOL_MSG_TYPE_BULK_RD_XFERING, msg)
#define	deci_mpool_incr_bulkrd_filled_msg(this, msg)	deci_mpool_incr_msg(this, DECI_MPOOL_MSG_TYPE_BULK_RD_FILLED, msg)
#define	deci_mpool_incr_bulkwr_blank_msg(this, msg)		deci_mpool_incr_msg(this, DECI_MPOOL_MSG_TYPE_BULK_WR_BLANK, msg)
#define	deci_mpool_incr_bulkwr_xfering_msg(this, msg)	deci_mpool_incr_msg(this, DECI_MPOOL_MSG_TYPE_BULK_WR_XFERING, msg)
#define	deci_mpool_decr_bulkrd_blank_msg(this, msg)		deci_mpool_decr_msg(this, DECI_MPOOL_MSG_TYPE_BULK_RD_BLANK, msg)
#define	deci_mpool_decr_bulkrd_xfering_msg(this, msg)	deci_mpool_decr_msg(this, DECI_MPOOL_MSG_TYPE_BULK_RD_XFERING, msg)
#define	deci_mpool_decr_bulkrd_filled_msg(this, msg)	deci_mpool_decr_msg(this, DECI_MPOOL_MSG_TYPE_BULK_RD_FILLED, msg)
#define	deci_mpool_decr_bulkwr_blank_msg(this, msg)		deci_mpool_decr_msg(this, DECI_MPOOL_MSG_TYPE_BULK_WR_BLANK, msg)
#define	deci_mpool_decr_bulkwr_xfering_msg(this, msg)	deci_mpool_decr_msg(this, DECI_MPOOL_MSG_TYPE_BULK_WR_XFERING, msg)

#endif /* ___DECI_MPOOL_H___ */
