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
#include "deci_node_list.h"
#include "deci_node.h"

/* -----
 * new()
 * ----- */
deci_node_list*	deci_node_list_new(void)
{
	deci_node_list* this = NULL;

	SCE_DEBUG_PRINT("deci_node_list_new().\n");

	this = kzalloc(sizeof(deci_node_list), GFP_KERNEL);
	if(!this) return NULL;

	this->next = NULL;
	this->node = NULL;

	return this;
}


/* --------
 * delete()
 * -------- */
void	deci_node_list_delete(deci_node_list* this)
{
	SCE_DEBUG_PRINT("deci_node_list_delete().\n");

	/* deletes all deci_nodes in the list */
	while(this)
	{
		deci_node_list* next = this->next;

		if(this->node) deci_node_delete(this->node);
		this->node = NULL;

		kfree(this);
		this = next;
	}
}

void	deci_node_list_set_node(deci_node_list* this, deci_node* node)
{
	this->node = node;
	/*node->list = this;*/
}
