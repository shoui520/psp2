/*
 *  gpio driver
 *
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

#ifndef _SCE_DECI_GPIO_WRITE_HANDLER_H
#define _SCE_DECI_GPIO_WRITE_HANDLER_H

int gpio_write_handler_F0014(struct file       *a_file,
			     const char __user *a_buffer,
			     unsigned long      a_count,
			     void           *a_data);

int gpio_write_handler_F0015(struct file       *a_file,
			     const char __user *a_buffer,
			     unsigned long      a_count,
			     void           *a_data);

int gpio_write_handler_F0016(struct file       *a_file,
			     const char __user *a_buffer,
			     unsigned long      a_count,
			     void           *a_data);

int gpio_write_handler_F0017(struct file       *a_file,
			     const char __user *a_buffer,
			     unsigned long      a_count,
			     void           *a_data);

int gpio_write_handler_F001a(struct file       *a_file,
			     const char __user *a_buffer,
			     unsigned long      a_count,
			     void           *a_data);

int gpio_write_handler_F001b(struct file       *a_file,
			     const char __user *a_buffer,
			     unsigned long      a_count,
			     void           *a_data);

int gpio_write_handler_F001c(struct file       *a_file,
			     const char __user *a_buffer,
			     unsigned long      a_count,
			     void           *a_data);

int gpio_write_handler_F001d(struct file       *a_file,
			     const char __user *a_buffer,
			     unsigned long      a_count,
			     void           *a_data);

int gpio_write_handler_F001e(struct file       *a_file,
			     const char __user *a_buffer,
			     unsigned long      a_count,
			     void           *a_data);

int gpio_write_handler_F001f(struct file       *a_file,
			     const char __user *a_buffer,
			     unsigned long      a_count,
			     void           *a_data);

int gpio_write_handler_F0019(struct file       *a_file,
			     const char __user *a_buffer,
			     unsigned long      a_count,
			     void           *a_data);

int gpio_write_handler_F0020(struct file       *a_file,
			     const char __user *a_buffer,
			     unsigned long      a_count,
			     void           *a_data);

int gpio_write_handler_F0021(struct file       *a_file,
			     const char __user *a_buffer,
			     unsigned long      a_count,
			     void           *a_data);

int gpio_write_handler_F0022(struct file       *a_file,
			     const char __user *a_buffer,
			     unsigned long      a_count,
			     void           *a_data);

int gpio_write_handler_F0023(struct file       *a_file,
			     const char __user *a_buffer,
			     unsigned long      a_count,
			     void           *a_data);

int gpio_write_handler_F0024(struct file       *a_file,
			     const char __user *a_buffer,
			     unsigned long      a_count,
			     void           *a_data);

int gpio_write_handler_F0042(struct file       *a_file,
			     const char __user *a_buffer,
			     unsigned long      a_count,
			     void           *a_data);

int gpio_write_handler_F0043(struct file       *a_file,
			     const char __user *a_buffer,
			     unsigned long      a_count,
			     void           *a_data);

int gpio_write_handler_F0044(struct file       *a_file,
			     const char __user *a_buffer,
			     unsigned long      a_count,
			     void           *a_data);

int gpio_write_handler_F0045(struct file       *a_file,
			     const char __user *a_buffer,
			     unsigned long      a_count,
			     void           *a_data);

int gpio_write_handler_F0046(struct file       *a_file,
			     const char __user *a_buffer,
			     unsigned long      a_count,
			     void           *a_data);

#endif /* _SCE_DECI_GPIO_WRITE_HANDLER_H */

/*
 * Local variables:
 * mode: c
 * tab-width: 8
 * c-basic-offset: 4
 * coding: utf-8
 * End:
 */
/* vi: set tabstop=8: set shiftwidth=4 */
