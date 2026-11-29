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

#if !defined(___NODE_CDEV____H___)
#define ___NODE_CDEV____H___

#include <linux/types.h>
#include <linux/fs.h>
#include <linux/cdev.h>

extern int	node_cdev_assign_region(dev_t* dev_no, int count);
extern void	node_cdev_unassign_region(dev_t dev_no, int count);

struct	_deci_node;

typedef unsigned int	node_cdev_ev_type;
#define NODE_CDEV_NUM_EV_TYPE	5	/* it must be less than 32 */
#define NODE_CDEV_EV_TYPE_REQ_INIT			(0x0000)
#define NODE_CDEV_EV_TYPE_REQ_RESET			(0x0001)
#define NODE_CDEV_EV_TYPE_RD_MSG_AVAILABLE	(0x0002)
#define NODE_CDEV_EV_TYPE_WR_MSG_AVAILABLE	(0x0003)
#define NODE_CDEV_EV_TYPE_STOP				(0x0004)

#define CDEV_SINGLE_OPEN

/* ----------------
 * struct node_cdev
 * ---------------- */
typedef struct _node_cdev
{
	struct _deci_node*	node;
	struct kref			kref; /* reference counter */

	struct semaphore	sem;
	wait_queue_head_t	inq, outq;

	struct work_struct	ev_work;
	unsigned long		event_bits;

	struct cdev			cdev;
	volatile int		cdev_added:1;
#if defined(CDEV_SINGLE_OPEN)
	atomic_t			mtx; /* for single-open */
#endif
} node_cdev;

extern node_cdev*	node_cdev_new(void);
extern void			node_cdev_delete(node_cdev* this);

extern void			node_cdev_event_impl(node_cdev* this, node_cdev_ev_type ev_type);
#define node_cdev_event(this, ev_type)   node_cdev_event_impl(this, ev_type)
#define node_cdev_event_i(this, ev_type) node_cdev_event_impl(this, ev_type)

#endif /* ___NODE_CDEV____H___ */
