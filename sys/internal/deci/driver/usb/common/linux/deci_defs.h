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

#if !defined(___DECI_DEFS___H___)
#define ___DECI_DEFS___H___

#define sce_printk(level, mark, fmt, arg...) \
	printk(level "[" SCE_DECI_DRIVER_NAME "] " mark " " fmt, ## arg)
#define SCE_DEBUG_PRINT(fmt, arg...)    do{ if(verbose) sce_printk(KERN_DEBUG, " ", fmt, ## arg); } while(0)
#define SCE_INFO_PRINT(fmt, arg...)     sce_printk(KERN_INFO, "I", fmt, ## arg)
#define SCE_ERR_PRINT(fmt, arg...)      sce_printk(KERN_ERR, "E", fmt, ## arg)

extern int verbose;

#define DECI_DEBUG_NO_CTRL

#define SCE_DECI_USB_GADGET_VID	(0x054c) /* SONY */
#define SCE_DECI_USB_GADGET_PID	(0x0432) /* for CP */
#define SCE_DECI_USB_TARGET_PID	(0x04cd) /* for Target */

#if defined(DECI_DRIVER_CP_LINUX)
#define SCE_DECI_MAJOR_NO_DEFAULT	251
#else
#define SCE_DECI_MAJOR_NO_DEFAULT	0
#endif

/* if you modify NUM_DEVICES, also modify dd_load/dd_unload script */
/*
 * /dev/sce_deci     : minor=0 (major=dynamic)
 * /dev/sce_deci_c00 : minor=1-16
 * /dev/sce_deci_t00 : minor=17-32
 */
#if defined(DECI_DRIVER_HOST_LINUX)
#define SCE_DECI_NUM_DEVICES		16
#define SCE_DECI_MINOR_NO_MGR		0	/* /dev/sce_deci */
#define SCE_DECI_MINOR_NO_CP_00		1	/* /dev/sce_deci_c00 */
#define SCE_DECI_MINOR_NO_TRG_00	(SCE_DECI_MINOR_NO_CP_00+SCE_DECI_NUM_DEVICES)
#define SCE_DECI_NUM_CHAR_DEVICES	(1+SCE_DECI_NUM_DEVICES*2)
#endif
#if defined(DECI_DRIVER_CP_LINUX)
#define SCE_DECI_NUM_DEVICES		1
#define SCE_DECI_MINOR_NO_MGR		0	/* /dev/sce_deci */
#define SCE_DECI_MINOR_NO_HOST		1	/* /dev/sce_deci_h00 */
#define SCE_DECI_NUM_CHAR_DEVICES	(2)
#endif

#define SCE_DECI_MAX_PACKET_SIZE	(1024*68)

#endif /* ___DECI_DEFS___H___ */
