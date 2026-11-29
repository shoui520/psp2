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

#if !defined(___DECI_CMSG___H___)
#define ___DECI_CMSG___H___

/*
#if defined(DECI_DRIVER_HOST_LINUX)
#include <linux/usb.h>
#endif

struct	_deci_msg;
*/

/* request code (vendor specific) */
/*
#define DECI_MSG_CTRL_REQ_DECI_REQ_STATE	((unsigned char)0x60)
#define DECI_MSG_CTRL_REQ_DECI_NOTIF_STATE	((unsigned char)0x61)
#define DECI_MSG_CTRL_REQ_DECI_REQ_INITDATA	((unsigned char)0x62)
*/

typedef unsigned char deci_cmsg_id;
#define DECI_CMSG_ID_REQ_INITDATA	((deci_cmsg_id)0x70)
#define DECI_CMSG_ID_RES_INITDATA	((deci_cmsg_id)0x71)
#define DECI_CMSG_ID_NTF_STATE		((deci_cmsg_id)0x72)
#define DECI_CMSG_ID_RECV_LIST		((deci_cmsg_id)0x80)

#define DECI_CMSG_SERIAL_ID_LEN		(20)
typedef unsigned char	deci_cmsg_serial_id[DECI_CMSG_SERIAL_ID_LEN];

/* ----------------
 * struct deci_cmsg
 * ---------------- */
typedef struct _deci_cmsg
{
	unsigned char	id;
	unsigned char	len;
	unsigned char	buf[2];	// it can be longer than 2
} deci_cmsg;


#endif /* ___DECI_CMGS___H___ */
