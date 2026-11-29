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

#if !defined(___DECI_NODE___H___)
#define ___DECI_NODE___H___

#if defined(DECI_DRIVER_HOST_LINUX)
#include <linux/timer.h>
#endif
#include "deci_msg.h"
#include "deci_cmsg.h"
#include "node_usb.h"
#include "node_cdev.h"
#include "deci_mpool.h"
#include "dev_notify_defs.h"

struct	_deci_node;
/*struct	_deci_node_list;*/

typedef	unsigned int	deci_node_state;
#define DECI_NODE_STATE_UNKNOWN		((deci_node_state)1)
#define DECI_NODE_STATE_UNINITED	((deci_node_state)2) /* uninitialized */
#define DECI_NODE_STATE_INITED		((deci_node_state)3)
#define DECI_NODE_STATE_OPENED		((deci_node_state)4)

typedef unsigned int	deci_node_ev_type;
#define DECI_NODE_EV_TYPE_SERIAL_ID_RECEIVED	(0x0001)
#define DECI_NODE_EV_TYPE_STATE_CHANGED			(0x0002)
#define DECI_NODE_EV_TYPE_DELETE_COMPLETED		(0x0003)

typedef void	(*deci_node_event_cb)(void* event_prm, struct _deci_node* node, deci_node_ev_type ev_type);

/* ---------------------------
 * struct deci_node_init_param
 * --------------------------- */
typedef struct _deci_node_init_param
{
	node_usb*			nu;
	node_cdev*			nc;
	deci_node_event_cb	event_cb;
	void*				event_prm;
	dev_notify_enttype		enttype;
	deci_cmsg_serial_id		serial_id;
} deci_node_init_param;

#define DECI_NODE_TEST_WORK_EV_RD	(1)
#define DECI_NODE_TEST_WORK_EV_WR	(2)
#define DECI_NODE_TEST_WORK_EV_STOP	(3)

/* ----------------
 * struct deci_node
 * ---------------- */
typedef struct _deci_node
{
	struct _node_usb*	usb;
	struct _node_cdev*	cdev;
	deci_mpool*			mpool;

	/* FIXME: it must be locked while accessing */
	deci_node_state	local_state;
	deci_node_state	remote_state;

	dev_notify_enttype	enttype;
	dev_notify_entid	entid;
	deci_cmsg_serial_id	serial_id;

	deci_node_event_cb	event_cb;
	void*				event_prm;

	/*for wr err*/
	spinlock_t			wr_err_lk;
	int					wr_err;

	/*for test*/
	uint				test_rd_count, test_wr_count;
	struct work_struct	test_work;
	unsigned long		test_event;
} deci_node;


extern deci_node*	deci_node_new(deci_node_init_param* prm);
extern void			deci_node_delete(deci_node* this);
extern void			deci_node_start(deci_node* this);


/* -------------------------
 * APIs called from node_usb
 * ------------------------- */
extern deci_node_state	deci_node_get_local_state_impl(deci_node* this, unsigned char in_intr);
#define deci_node_get_local_state(this)   deci_node_get_local_state_impl(this, 0)
#define deci_node_get_local_state_i(this) deci_node_get_local_state_impl(this, 1)

extern deci_node_state	deci_node_get_remote_state_i(deci_node* this);
/* must be static
extern void				deci_node_set_local_state_i(deci_node* this, deci_node_state state);
*/
extern void				deci_node_set_remote_state_i(deci_node* this, deci_node_state state);
#if 0
#if defined(DECI_DRIVER_CP_LINUX)
static inline __u32		deci_node_get_serial_id_i(deci_node* this) { return this->serial_id; }
#endif
#if defined(DECI_DRIVER_HOST_LINUX)
extern void				deci_node_set_serial_id_i(deci_node* this, __u32 serial_id);
#endif
#endif
#if defined(DECI_DRIVER_CP_LINUX)
extern void				deci_node_ep_enabled_i(deci_node* this);
#endif

/* --------------------------
 * APIs called from node_cdev
 * -------------------------- */
extern void			deci_node_cdev_init_done(deci_node* this);
extern int			deci_node_cdev_open(deci_node* this);
extern int			deci_node_cdev_release(deci_node* this);

extern deci_msg*	deci_node_get_msg(deci_node* this, unsigned char is_rd);
#define deci_node_get_rd_msg(this)	deci_node_get_msg(this, 1)
#define deci_node_get_wr_msg(this)	deci_node_get_msg(this, 0)
extern void			deci_node_put_rd_msg(deci_node* this, deci_msg* msg, unsigned char dont_reserve);
extern int			deci_node_put_wr_msg(deci_node* this, deci_msg* msg);

extern int			deci_node_get_last_wr_err(deci_node* this);

extern int			deci_node_has_msgs(deci_node* this, unsigned char is_rd);
#define deci_node_has_rd_msgs(this)	deci_node_has_msgs(this, 1)
#define deci_node_has_wr_msgs(this)	deci_node_has_msgs(this, 0)

/*
extern int			deci_node_num_wr_msgs(deci_node* this);
*/

extern void			deci_node_event_usb_cmpl_i(void* prm, deci_msg* buf);
/*
extern void			deci_node_timer_usb_i(deci_node* this);
*/

#endif /* ___DECI_NODE___H___ */
