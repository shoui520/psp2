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

#if !defined(___DECI_MSG_DEFS___H___)
#define ___DECI_MSG_DEFS___H___

#if defined(DECI_DRIVER_HOST_LINUX)
#define DECI_MSG_BUF_SIZE	(1024*4) /* 5.0-GROVER_20090417 restriction */
#define DECI_MSG_N_RD_BUF	(25)
#define DECI_MSG_N_WR_BUF	(20)
/*#define DECI_MSG_QUE_DEPTH	(20)*/
#define DECI_MSG_N_BUFS_PER_PACKET	(17)	/* 68kB / 4kB */
#endif
#if defined(DECI_DRIVER_CP_LINUX)
#define DECI_MSG_BUF_SIZE	(1024*4)
#define DECI_MSG_N_RD_BUF	(40)
#define DECI_MSG_N_WR_BUF	(20)
/*#define DECI_MSG_QUE_DEPTH	(20)*/
#define DECI_MSG_N_BUFS_PER_PACKET	(17)	/* 68kB / 4kB */
#endif

#endif /* ___DECI_MSG_DEFS___H___ */
