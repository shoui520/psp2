/*
 * f_deci.c - based on f_sourcesink.c
 * f_sourcesink.c - USB peripheral source/sink configuration driver
 *
 * Copyright (C) 2003-2008 David Brownell
 * Copyright (C) 2008 by Nokia Corporation
 * Copyright (C) 2010 Sony Computer Entertainment Inc.
 * Copyright 2010 Sony Corp.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */

/* #define VERBOSE_DEBUG */

#include <linux/kernel.h>
#include <linux/utsname.h>
#include <linux/device.h>

#include "g_deci.h"
#include "gadget_chips.h"
#include "deci_defs.h"
#include "deci_cmsg.h"
#include "deci_mgr.h"
#include "deci_node.h"
#include "deci_ntf.h"
#include "node_usb.h"
#include "f_deci.h"

/* --------------------
 * struct deci_function
 * -------------------- */
typedef struct
{
	struct usb_function	function;

	deci_function_info	f_info;

	deci_ntf*			ntf;

	/*struct timer_list	resume;*/
} deci_function;


static inline deci_function* func_to_deci(struct usb_function *f)
{
	return container_of(f, deci_function, function);
}

static unsigned autoresume;
module_param(autoresume, uint, 0);
MODULE_PARM_DESC(autoresume, "zero, or seconds before remote wakeup");

static int deci_major_no = SCE_DECI_MAJOR_NO_DEFAULT;
module_param(deci_major_no, int, 0);

int verbose = 0;
module_param(verbose, int, S_IRUGO|S_IWUSR);

/*-------------------------------------------------------------------------*/

static struct usb_interface_descriptor deci_intf = {
	.bLength =		sizeof deci_intf,
	.bDescriptorType =	USB_DT_INTERFACE,

	.bNumEndpoints =	2,
	.bInterfaceClass =	USB_CLASS_VENDOR_SPEC,
	/* .iInterface = DYNAMIC */
};

/* full speed support: */

static struct usb_endpoint_descriptor fs_deci_in_desc = {
	.bLength =		USB_DT_ENDPOINT_SIZE,
	.bDescriptorType =	USB_DT_ENDPOINT,

	.bEndpointAddress =	USB_DIR_IN,
	.bmAttributes =		USB_ENDPOINT_XFER_BULK,
};

static struct usb_endpoint_descriptor fs_deci_out_desc = {
	.bLength =		USB_DT_ENDPOINT_SIZE,
	.bDescriptorType =	USB_DT_ENDPOINT,

	.bEndpointAddress =	USB_DIR_OUT,
	.bmAttributes =		USB_ENDPOINT_XFER_BULK,
};

static struct usb_descriptor_header *fs_deci_descs[] = {
	(struct usb_descriptor_header *) &deci_intf,
	(struct usb_descriptor_header *) &fs_deci_out_desc,
	(struct usb_descriptor_header *) &fs_deci_in_desc,
	NULL,
};

/* high speed support: */

static struct usb_endpoint_descriptor hs_deci_in_desc = {
	.bLength =		USB_DT_ENDPOINT_SIZE,
	.bDescriptorType =	USB_DT_ENDPOINT,

	.bmAttributes =		USB_ENDPOINT_XFER_BULK,
	.wMaxPacketSize =	__constant_cpu_to_le16(512),
};

static struct usb_endpoint_descriptor hs_deci_out_desc = {
	.bLength =		USB_DT_ENDPOINT_SIZE,
	.bDescriptorType =	USB_DT_ENDPOINT,

	.bmAttributes =		USB_ENDPOINT_XFER_BULK,
	.wMaxPacketSize =	__constant_cpu_to_le16(512),
};

static struct usb_descriptor_header *hs_deci_descs[] = {
	(struct usb_descriptor_header *) &deci_intf,
	(struct usb_descriptor_header *) &hs_deci_in_desc,
	(struct usb_descriptor_header *) &hs_deci_out_desc,
	NULL,
};

/* function-specific strings: */

static struct usb_string strings_deci[] = {
	[0].s = "deci",
	{  }			/* end of list */
};

static struct usb_gadget_strings stringtab_deci = {
	.language	= 0x0409,	/* en-us */
	.strings	= strings_deci,
};

static struct usb_gadget_strings *deci_strings[] = {
	&stringtab_deci,
	NULL,
};


static deci_function*	deci_function_new(void);
static void				deci_function_delete(deci_function* this);
static int				deci_function_start(deci_function* this);
static void				deci_function_stop(deci_function* this);
static int				deci_function_is_started(deci_function* this);
static int				deci_function_start_work(deci_function* this);
static void				deci_function_stop_work(deci_function* this);
static void				deci_function_ev_work(struct work_struct* work);
static void				deci_function_event(deci_function* this, deci_func_ev_type ev_type);

/*-------------------------------------------------------------------------*/

#if 0
static void deci_autoresume(unsigned long _c)
{
	struct usb_composite_dev *cdev = (void *)_c;
	struct usb_gadget	*g = cdev->gadget;

	/* Normally the host would be woken up for something
	 * more significant than just a timer firing; likely
	 * because of some direct user request.
	 */
	if (g->speed != USB_SPEED_UNKNOWN) {
		int status = usb_gadget_wakeup(g);
		DBG(cdev, "%s --> %d\n", __func__, status);
	}
}
#endif

static int __init	deci_function_bind(struct usb_configuration *c, struct usb_function *f)
{
	deci_function* this = func_to_deci(f);
	int	id;
	SCE_DEBUG_PRINT("%s\n", __func__);

	if(0 > (id = usb_interface_id(c,f))) return id;
	deci_intf.bInterfaceNumber = id;

	if(0 == (this->f_info.in_ep = usb_ep_autoconfig(c->cdev->gadget, &fs_deci_in_desc)))
	{
		SCE_ERR_PRINT("autoconfig failed. %s\n", f->name);
		return -ENODEV;
	}
	this->f_info.in_ep->driver_data = c->cdev;
	if(0 == (this->f_info.out_ep = usb_ep_autoconfig(c->cdev->gadget, &fs_deci_out_desc)))
	{
		SCE_ERR_PRINT("autoconfig failed. %s\n", f->name);
		return -ENODEV;
	}
	this->f_info.out_ep->driver_data = c->cdev;

	/*
	setup_timer(&this->resume, deci_autoresume,
			(unsigned long) c->cdev);
	*/

	if(gadget_is_dualspeed(c->cdev->gadget))
	{
		hs_deci_in_desc.bEndpointAddress = fs_deci_in_desc.bEndpointAddress;
		hs_deci_out_desc.bEndpointAddress = fs_deci_out_desc.bEndpointAddress;
		f->hs_descriptors = hs_deci_descs;
	}
	return 0;
}

static void	deci_function_unbind(struct usb_configuration *c, struct usb_function *f)
{
	SCE_DEBUG_PRINT("%s\n", __func__);
	deci_function_delete(func_to_deci(f));
}

#if 0
static void disable_deci(deci_function *this)
{
	struct usb_composite_dev	*cdev;

	SCE_DEBUG_PRINT("%s\n", __func__);

	cdev = this->function.config->cdev;
	disable_endpoints(cdev, this->in_ep, this->out_ep);
	del_timer(&this->resume);
	VDBG(cdev, "%s disabled\n", this->function.name);
}
#endif

#if 0
static int
enable_deci(struct usb_composite_dev *cdev, deci_function *this)
{
	int					result = 0;
	const struct usb_endpoint_descriptor	*deci_in, *deci_out;
	struct usb_ep				*ep;

	SCE_DEBUG_PRINT("%s\n", __func__);

	deci_in = ep_choose(cdev->gadget, &hs_deci_in_desc, &fs_deci_in_desc);
	deci_out = ep_choose(cdev->gadget, &hs_deci_out_desc, &fs_deci_out_desc);

	/* one endpoint writes (sources) zeroes IN (to the host) */
	ep = this->in_ep;
	result = usb_ep_enable(ep, deci_in);
	if (result < 0)
		return result;
	ep->driver_data = this;

	/*result = deci_start_ep(ss, true);*/
	if (result < 0) {
fail:
		ep = this->in_ep;
		usb_ep_disable(ep);
		ep->driver_data = NULL;
		return result;
	}

	/* one endpoint reads (sinks) anything OUT (from the host) */
	ep = this->out_ep;
	result = usb_ep_enable(ep, deci_out);
	if (result < 0)
		goto fail;
	ep->driver_data = this;

	/*result = deci_start_ep(ss, false);*/
	if (result < 0) {
		usb_ep_disable(ep);
		ep->driver_data = NULL;
		goto fail;
	}

	DBG(cdev, "%s enabled\n", this->function.name);
	return result;
}
#endif

static int deci_function_set_alt(struct usb_function *f, unsigned intf, unsigned alt)
{
	deci_function* this = func_to_deci(f);
	SCE_DEBUG_PRINT("%s\n", __func__);

	if(deci_function_is_started(this)) deci_function_stop(this);
	return deci_function_start(this);
}

static void deci_function_disable(struct usb_function *f)
{
	deci_function* this = func_to_deci(f);
	SCE_DEBUG_PRINT("%s\n", __func__);

	if(deci_function_is_started(this)) deci_function_stop(this);
}

static void deci_function_suspend(struct usb_function *f)
{
	deci_function* this = func_to_deci(f);
	SCE_DEBUG_PRINT("%s\n", __func__);

	if(deci_function_is_started(this)) deci_function_stop(this);
}

static void deci_function_resume(struct usb_function *f)
{
	deci_function* this = func_to_deci(f);
	SCE_DEBUG_PRINT("%s\n", __func__);

	if (!deci_function_is_started(this))
		deci_function_start(this);
}

/*-------------------------------------------------------------------------*/

static deci_function*	s_deci_function = NULL;

/* -------------------------
 * deci_mgr_get_cdev_param()
 * ------------------------- */
void	deci_mgr_get_cdev_param(dev_notify_enttype enttype, dev_notify_entid entid, dev_t* devno)
{
	*devno = 0;
	if(!s_deci_function) return;
	if(entid==0)
	{
		if(enttype == SCE_DECI_USB_DEV_NOTIFY_ENTTYPE_HOST)
		{
			*devno = MKDEV(s_deci_function->ntf->major_no, SCE_DECI_MINOR_NO_HOST);
		}
	}
}


/* -------------------
 * deci_function_new()
 * ------------------- */
static deci_function*	deci_function_new(void)
{
	deci_function* this = NULL;
	SCE_DEBUG_PRINT("%s\n", __func__);

	/* alloc deci_function */
	this = kzalloc(sizeof(deci_function), GFP_KERNEL);
	if(!this) return NULL;

	/* setup this->function */
	this->function.name = "DECI";
	this->function.descriptors= fs_deci_descs;
	this->function.bind   = deci_function_bind;
	this->function.unbind = deci_function_unbind;
	this->function.set_alt= deci_function_set_alt;
	this->function.disable= deci_function_disable;
	this->function.suspend= deci_function_suspend;
	this->function.resume = deci_function_resume;

	/* setup this->f_info */
	spin_lock_init(&this->f_info.lk);
	INIT_WORK(&this->f_info.ev_work, deci_function_ev_work);

	/* setup this->ntf */
	{
		deci_ntf_init_param	param;
		/* assign major/minor number */
		dev_t dev_no = MKDEV(deci_major_no, SCE_DECI_MINOR_NO_MGR);
		int ret = node_cdev_assign_region(&dev_no, SCE_DECI_NUM_CHAR_DEVICES);
		if(ret<0)
		{
			SCE_ERR_PRINT("node_cdev_assign_region() failed. ret=%d.\n", ret);
			goto err_0;
		}
		if(!deci_major_no) deci_major_no = MAJOR(dev_no);

		/* alloc deci_ntf */
		param.major_no = deci_major_no;
		this->ntf = deci_ntf_new(&param);
		if(!this->ntf)
		{
			SCE_ERR_PRINT("deci_ntf_new() failed.\n");
			goto err_1;
		}
	}

	return this;

err_1:
	node_cdev_unassign_region(MKDEV(deci_major_no, SCE_DECI_MINOR_NO_MGR),
		SCE_DECI_NUM_CHAR_DEVICES);
err_0:
	deci_function_delete(this);
	return NULL;
}

/* ----------------------
 * deci_function_delete()
 * ---------------------- */
static void	deci_function_delete(deci_function* this)
{
	SCE_DEBUG_PRINT("%s\n", __func__);
	if(this)
	{
		/* flush_scheduled_work(); */

		if(this->ntf)
		{
			deci_ntf_delete(this->ntf);
			this->ntf = NULL;
		}

		node_cdev_unassign_region(MKDEV(deci_major_no, SCE_DECI_MINOR_NO_MGR),
			SCE_DECI_NUM_CHAR_DEVICES);

		kfree(this);
	}
}


/* ---------------------
 * deci_function_start()
 * --------------------- */
static int	deci_function_start(deci_function* this)
{
	const struct usb_endpoint_descriptor	*deci_in, *deci_out;
	int ret;
	unsigned long lk_flg;
	SCE_DEBUG_PRINT("%s\n", __func__);

	deci_in = ep_choose(this->function.config->cdev->gadget, &hs_deci_in_desc, &fs_deci_in_desc);
	deci_out = ep_choose(this->function.config->cdev->gadget, &hs_deci_out_desc, &fs_deci_out_desc);

	if(0 > (ret = usb_ep_enable(this->f_info.in_ep, deci_in))) return ret;
	this->f_info.in_ep->driver_data = this;
	if(0 > (ret = usb_ep_enable(this->f_info.out_ep, deci_out)))
	{
		usb_ep_disable(this->f_info.in_ep);
		this->f_info.in_ep->driver_data = NULL;
		return ret;
	}
	this->f_info.out_ep->driver_data = this;

	spin_lock_irqsave(&this->f_info.lk, lk_flg);
	this->f_info.ep_enable = 1;
	spin_unlock_irqrestore(&this->f_info.lk, lk_flg);

	deci_function_event(this, DECI_FUNC_EV_TYPE_START_NODE);

	return 0;
}

/* --------------------
 * deci_function_stop()
 * -------------------- */
static void	deci_function_stop(deci_function* this)
{
	unsigned long lk_flg;

	SCE_DEBUG_PRINT("%s\n", __func__);

	spin_lock_irqsave(&this->f_info.lk, lk_flg);
	this->f_info.ep_enable = 0;
	spin_unlock_irqrestore(&this->f_info.lk, lk_flg);

	if(this->f_info.out_ep->driver_data)
	{
		usb_ep_disable(this->f_info.out_ep);
		this->f_info.out_ep->driver_data = NULL;
	}
	if(this->f_info.in_ep->driver_data)
	{
		usb_ep_disable(this->f_info.in_ep);
		this->f_info.in_ep->driver_data = NULL;
	}

	deci_function_event(this, DECI_FUNC_EV_TYPE_STOP_NODE);
}

static int	deci_function_is_started(deci_function* this)
{
	return (this->f_info.out_ep->driver_data) ? 1 : 0;
}

/* --------------------------
 * deci_function_start_work()
 * -------------------------- */
static int	deci_function_start_work(deci_function* this)
{
	deci_ntf_node_param param;
	int ret, i;
	SCE_DEBUG_PRINT("%s\n", __func__);

	param.f_info = &this->f_info;
	param.enttype = SCE_DECI_USB_DEV_NOTIFY_ENTTYPE_HOST;
	for(i=0; i<DECI_CMSG_SERIAL_ID_LEN; ++i) param.serial_id[i] = 0xff;
	ret = deci_ntf_add_node(this->ntf, &param);
	if(ret)
	{
		SCE_ERR_PRINT("%s: deci_ntf_add_node() failed. ret=%d.\n", __func__, ret);
		return ret;
	}

	return 0;
}

/* -------------------------
 * deci_function_stop_work()
 * ------------------------- */
static void	deci_function_stop_work(deci_function* this)
{
	SCE_DEBUG_PRINT("%s\n", __func__);

	deci_ntf_remove_node(this->ntf, this->f_info.usb);
}

static void	deci_function_ev_work(struct work_struct* work)
{
	deci_function_info* info = container_of(work, deci_function_info, ev_work);
	deci_function* this = container_of(info, deci_function, f_info);
	unsigned char ep_ena, node_ena, ev_start, ev_stop, warn;
	unsigned long lk_flg;

	/* ep_ena/node_ena/ev_start/ev_stop
	 * 0/0/0/0 : warn, do nothing
	 * 0/0/0/1 : warn, do nothing
	 * 0/0/1/0 : warn, START
	 * 0/0/1/1 :       START+STOP
	 * 0/1/0/0 : warn, do nothing
	 * 0/1/0/1 :       STOP
	 * 0/1/1/0 : warn, do nothing
	 * 0/1/1/1 :       STOP
	 * 1/0/0/0 : warn, do nothing
	 * 1/0/0/1 : warn, do nothing
	 * 1/0/1/0 :       START
	 * 1/0/1/1 :       START
	 * 1/1/0/0 : warn, do nothing
	 * 1/1/0/1 : warn, STOP
	 * 1/1/1/0 : warn, do nothing
	 * 1/1/1/1 :       STOP+START */
	spin_lock_irqsave(&info->lk, lk_flg);
	ev_start= test_and_clear_bit(DECI_FUNC_EV_TYPE_START_NODE, &info->ev_bits) ? 1 : 0;
	ev_stop = test_and_clear_bit(DECI_FUNC_EV_TYPE_STOP_NODE, &info->ev_bits) ? 1 : 0;
	ep_ena = info->ep_enable;
	node_ena = info->node_enable;
	warn = ((!ev_start && !ev_stop) /* xx00 */
		|| ((!ep_ena || node_ena) && ev_start && !ev_stop) /* 0x10 or x110 */
		|| ((ep_ena || !node_ena) && !ev_start && ev_stop)) /* 1x01 or x001 */
		? 1 : 0;
	spin_unlock_irqrestore(&info->lk, lk_flg);

	if(warn)
	{
		SCE_INFO_PRINT("%s: ep_ena/node_ena/ev_start/ev_stop=%d/%d/%d/%d\n",
			__func__, ep_ena, node_ena, ev_start, ev_stop);
	}
	if(!ev_start && !ev_stop) return; /* xx00 */

	if(!ep_ena && !node_ena && ev_start && ev_stop) /* 0011 */
	{
		if(0==deci_function_start_work(this))
		{
			deci_function_stop_work(this);
		}
	}
	else if(ep_ena && node_ena && ev_start && ev_stop) /* 1111 */
	{
		deci_function_stop_work(this);
		if(deci_function_start_work(this))
		{
			/* start failed */
			spin_lock_irqsave(&info->lk, lk_flg);
			info->node_enable = 0;
			spin_unlock_irqrestore(&info->lk, lk_flg);

			/* reschedule */
			deci_function_event(this, DECI_FUNC_EV_TYPE_START_NODE);
		}
	}
	else if(node_ena && ev_stop) /* x1x1 (except 1111) */
	{
		deci_function_stop_work(this);
		spin_lock_irqsave(&info->lk, lk_flg);
		info->node_enable = 0;
		spin_unlock_irqrestore(&info->lk, lk_flg);
	}
	else if(!node_ena && ev_start) /* x01x (except 0011) */
	{
		if(0==deci_function_start_work(this))
		{
			spin_lock_irqsave(&info->lk, lk_flg);
			info->node_enable = 1;
			spin_unlock_irqrestore(&info->lk, lk_flg);
		}
		else
		{
			/* reschedule */
			deci_function_event(this, DECI_FUNC_EV_TYPE_START_NODE);
		}
	}

}

static void	deci_function_event(deci_function* this, deci_func_ev_type ev_type)
{
	set_bit(ev_type, &this->f_info.ev_bits);
	schedule_work(&this->f_info.ev_work);
}

static int __init deci_config_bind(struct usb_configuration *c)
{
	int			status;

	deci_function* this = deci_function_new();
	if(!this) return -ENOMEM;

	status = usb_add_function(c, &this->function);
	if (status)
	{
		deci_function_delete(this);
	}

	s_deci_function = this;
	return status;
}

static int deci_config_setup(struct usb_configuration *c,
		const struct usb_ctrlrequest *ctrl)
{
	struct usb_request	*req = c->cdev->req;
	int			value = -EOPNOTSUPP;
	u16			w_index = le16_to_cpu(ctrl->wIndex);
	u16			w_value = le16_to_cpu(ctrl->wValue);
	u16			w_length = le16_to_cpu(ctrl->wLength);

	/* composite driver infrastructure handles everything except
	 * the two control test requests.
	 */
	switch (ctrl->bRequest) {

	/*
	 * These are the same vendor-specific requests supported by
	 * Intel's USB 2.0 compliance test devices.  We exceed that
	 * device spec by allowing multiple-packet requests.
	 *
	 * NOTE:  the Control-OUT data stays in req->buf ... better
	 * would be copying it into a scratch buffer, so that other
	 * requests may safely intervene.
	 */
#if 0
	case 0x5b:	/* control WRITE test -- fill the buffer */
		if (ctrl->bRequestType != (USB_DIR_OUT|USB_TYPE_VENDOR))
			goto unknown;
		if (w_value || w_index)
			break;
		/* just read that many bytes into the buffer */
		if (w_length > req->length)
			break;
		value = w_length;
		break;
	case 0x5c:	/* control READ test -- return the buffer */
		if (ctrl->bRequestType != (USB_DIR_IN|USB_TYPE_VENDOR))
			goto unknown;
		if (w_value || w_index)
			break;
		/* expect those bytes are still in the buffer; send back */
		if (w_length > req->length)
			break;
		value = w_length;
		break;
#endif

#if !defined(DECI_DEBUG_NO_CTRL)
	case DECI_CMSG_ID_REQ_INITDATA:
	case DECI_CMSG_ID_NTF_STATE:
	case DECI_CMSG_ID_RECV_LIST:
		if((ctrl->bRequestType & USB_TYPE_MASK)==USB_TYPE_VENDOR)
		{
			/* FIXME: dirty hack.. */
			deci_node* node = deci_mgr_get_primary_node();
			if(node && node->usb)
			{
				value = node_usb_event_recv_ctrl_i(node->usb, ctrl, req->buf, req->length);
			}
			else goto unknown;
		}
		else goto unknown;
		break;
#endif

	default:
#if !defined(DECI_DEBUG_NO_CTRL)
unknown:
#endif
		VDBG(c->cdev,
			"unknown control req%02x.%02x v%04x i%04x l%d\n",
			ctrl->bRequestType, ctrl->bRequest,
			w_value, w_index, w_length);
	}

	/* respond with data transfer or status phase? */
	if (value >= 0) {
		VDBG(c->cdev, "deci req%02x.%02x v%04x i%04x l%d\n",
			ctrl->bRequestType, ctrl->bRequest,
			w_value, w_index, w_length);
		req->zero = 0;
		req->length = value;
		value = usb_ep_queue(c->cdev->gadget->ep0, req, GFP_ATOMIC);
		if (value < 0)
			ERROR(c->cdev, "deci response, err %d\n",
					value);
	}

	/* device either stalls (value < 0) or reports success */
	return value;
}

static struct usb_configuration deci_config = {
	.label		= "CP",
	.strings	= deci_strings,
	.bind		= deci_config_bind,
	.setup		= deci_config_setup,
	.bConfigurationValue = 1,
	.bmAttributes	= USB_CONFIG_ATT_SELFPOWER,
	/* .iConfiguration = DYNAMIC */
};


int __init deci_config_add(struct usb_composite_dev *cdev)
{
	int id;

	SCE_DEBUG_PRINT("%s\n", __func__);

	/* allocate string ID(s) */
	id = usb_string_id(cdev);
	if (id < 0)
		return id;
	strings_deci[0].id = id;

	deci_intf.iInterface = id;
	deci_config.iConfiguration = id;

	/* support autoresume for remote wakeup testing */
	if (autoresume)
		deci_config.bmAttributes |= USB_CONFIG_ATT_WAKEUP;

	/* support OTG systems */
	if (gadget_is_otg(cdev->gadget)) {
		deci_config.descriptors = otg_desc;
		deci_config.bmAttributes |= USB_CONFIG_ATT_WAKEUP;
	}

	return usb_add_config(cdev, &deci_config);
}
