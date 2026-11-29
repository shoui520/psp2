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

#if !defined(___DECI_NODE_LIST__H___)
#define ___DECI_NODE_LIST__H___

struct	_deci_node;

/* ---------------------
 * struct deci_node_list
 * --------------------- */
typedef struct _deci_node_list
{
	struct _deci_node_list*	next;
	struct _deci_node*		node;
	volatile int			deleting:1;
} deci_node_list;

/* deci_node_list */
extern deci_node_list*	deci_node_list_new(void);
extern void				deci_node_list_delete(deci_node_list* this);
extern void				deci_node_list_set_node(deci_node_list* this, struct _deci_node* node);


#endif /* ___DECI_NODE_LIST__H___ */
