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

#ifndef _SCE_DECI_GPIO_READ_HANDLER_H
#define _SCE_DECI_GPIO_READ_HANDLER_H


int gpio_read_handler_F0001(char  *a_buf,
			    char **a_start,
			    off_t  a_offset,
			    int    a_count,
			    int   *a_eof,
			    void  *a_data);

int gpio_read_handler_F0002(char  *a_buf,
			    char **a_start,
			    off_t  a_offset,
			    int    a_count,
			    int   *a_eof,
			    void  *a_data);

int gpio_read_handler_F0003(char  *a_buf,
			    char **a_start,
			    off_t  a_offset,
			    int    a_count,
			    int   *a_eof,
			    void  *a_data);

int gpio_read_handler_F0004(char  *a_buf,
			    char **a_start,
			    off_t  a_offset,
			    int    a_count,
			    int   *a_eof,
			    void  *a_data);

int gpio_read_handler_F0005(char  *a_buf,
			    char **a_start,
			    off_t  a_offset,
			    int    a_count,
			    int   *a_eof,
			    void  *a_data);

int gpio_read_handler_F0018(char  *a_buf,
			    char **a_start,
			    off_t  a_offset,
			    int    a_count,
			    int   *a_eof,
			    void  *a_data);

int gpio_read_handler_F0006(char  *a_buf,
			    char **a_start,
			    off_t  a_offset,
			    int    a_count,
			    int   *a_eof,
			    void  *a_data);

int gpio_read_handler_F0007(char  *a_buf,
			    char **a_start,
			    off_t  a_offset,
			    int    a_count,
			    int   *a_eof,
			    void  *a_data);

int gpio_read_handler_F0028(char  *a_buf,
			    char **a_start,
			    off_t  a_offset,
			    int    a_count,
			    int   *a_eof,
			    void  *a_data);

int gpio_read_handler_F0029(char  *a_buf,
			    char **a_start,
			    off_t  a_offset,
			    int    a_count,
			    int   *a_eof,
			    void  *a_data);

int gpio_read_handler_F002a(char  *a_buf,
			    char **a_start,
			    off_t  a_offset,
			    int    a_count,
			    int   *a_eof,
			    void  *a_data);

int gpio_read_handler_F0040(char  *a_buf,
			    char **a_start,
			    off_t  a_offset,
			    int    a_count,
			    int   *a_eof,
			    void  *a_data);

int gpio_read_handler_F0041(char  *a_buf,
			    char **a_start,
			    off_t  a_offset,
			    int    a_count,
			    int   *a_eof,
			    void  *a_data);
#if 1
int gpio_read_handler_F0025(char  *a_buf,
			    char **a_start,
			    off_t  a_offset,
			    int    a_count,
			    int   *a_eof,
			    void  *a_data);
#endif

#endif /* _SCE_DECI_GPIO_READ_HANDLER_H */

/*
 * Local variables:
 * mode: c
 * tab-width: 8
 * c-basic-offset: 4
 * coding: utf-8
 * End:
 */
/* vi: set tabstop=8: set shiftwidth=4 */
