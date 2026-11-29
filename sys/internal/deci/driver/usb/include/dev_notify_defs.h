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

#if !defined(___SCE_DECI_USB_DEV_NOTIFY_DEFS___H___)
#define ___SCE_DECI_USB_DEV_NOTIFY_DEFS___H___

/*
 * format of notification msg when reading /dev/sce_deci
 *
 * header for uint32_t is intentionally unincluded
 *
 * all fields is 'little endian' unless specified explicitly
 */

typedef uint8_t	dev_notify_enttype;
#define SCE_DECI_USB_DEV_NOTIFY_ENTTYPE_NOENTRY	((dev_notify_enttype)0)
#define SCE_DECI_USB_DEV_NOTIFY_ENTTYPE_HOST	((dev_notify_enttype)0x68) /* 'h' */
#define SCE_DECI_USB_DEV_NOTIFY_ENTTYPE_CP		((dev_notify_enttype)0x63) /* 'c' */
#define SCE_DECI_USB_DEV_NOTIFY_ENTTYPE_TARGET	((dev_notify_enttype)0x74) /* 't' */

typedef uint8_t dev_notify_entid;
#define SCE_DECI_USB_DEV_NOTIFY_ENTID_UNKNOWN	((dev_notify_entid)0xff)

typedef struct _dev_notify_header
{
	uint32_t	n_entries;
	uint32_t	ent_size;
	uint8_t		reserved[8];
} dev_notify_header;

#define SCE_DECI_USB_DEV_NOTIFY_HEADER_SIZE	((sizeof(dev_notify_header)))

#define SCE_DECI_USB_DEV_NOTIFY_ENTRY_PATH_SIZE	(60)
/*
 * two entries with the same id makes pair of cp and target.
 * if type = cp and id = 2, path should be "/dev/sce_deci_c02"
 */
typedef struct _dev_notify_entry
{
	dev_notify_enttype	type;		/* host, cp or target */
	dev_notify_entid	id;			/* 0, 1, 2, ... */
	uint8_t				reserved[2];
	char				path[SCE_DECI_USB_DEV_NOTIFY_ENTRY_PATH_SIZE];	/* zero-terminated */
} dev_notify_entry;

#define SCE_DECI_USB_DEV_NOTIFY_ENTRY_SIZE	((sizeof(dev_notify_entry)))


#endif /* ___SCE_DECI_USB_DEV_NOTIFY_DEFS___H___ */
