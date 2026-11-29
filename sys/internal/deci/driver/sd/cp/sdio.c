/*
 *  sdio driver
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

#include <linux/init.h>
#include <linux/module.h>
#include <linux/kernel.h>

#include <linux/delay.h>
#include <linux/interrupt.h>
#include <linux/ioctl.h>
#include <linux/poll.h>
#include <linux/fs.h>
#include <linux/io.h>
#include <linux/proc_fs.h>
#include <asm/byteorder.h>
#include <linux/uaccess.h>

#include <linux/mmc/core.h>
#include <linux/mmc/card.h>
#include <linux/mmc/sdio_func.h>
#include <linux/mmc/sdio_ids.h>

#define SCE_SDIO_DECI_MAJOR                       153

#define err_msg(port, fmt, args...)					\
	printk(KERN_ERR "[sce_sdio] %d port[%d][%d]:" fmt, __LINE__,	\
	       port->psn, port->ch, ## args)

#define info_msg(port, fmt, args...)					\
	printk(KERN_INFO "[sce_sdio] %d port[%d][%d]:" fmt, __LINE__,	\
	       port->psn, port->ch, ## args)

#if 0
#define dbg_msg(port, fmt, args...)					\
	printk(KERN_INFO "[sce_sdio] %d port[%d][%d]:" fmt, __LINE__, \
	       port->psn, port->ch, ## args)
#else
#define dbg_msg(port, fmt, args...)
#endif

#define SCE_DBG_SDIO_MAX_USER_NUM     2

/*#define DISABLE_MULTI_BLOCK_RW*/
/*#define DISABLE_MULTI_BLOCK_RW_FIFO*/

#define SCE_DBG_SDIO_MY_DRIVER_VERSION         0x00000103U
#define SCE_DBG_SDIO_TARGET_DRIVER_VERSION_100 0x0100U
#define SCE_DBG_SDIO_TARGET_DRIVER_VERSION_101 0x0101U

#define SCE_DBG_SDIO_PORT_NUM       2
#define SCE_DBG_SDIO_MAX_SERIAL_NUMBER    1
#define SCE_DBG_SDIO_SD_VPORT_NUM    4

#define SCE_DBG_SDIO_TX_BUFF_SIZE  0x00011000U  /* 68K bytes */
#define SCE_DBG_SDIO_RX_BUFF_SIZE  0x00011000U  /* 68K bytes */

#define SCE_DBG_SDIO_TX_BUFF_NUM 8
#define SCE_DBG_SDIO_RX_BUFF_NUM 16
#define SCE_DBG_SDIO_TOTAL_TX_BUFF_SIZE			\
	(SCE_DBG_SDIO_TX_BUFF_SIZE * SCE_DBG_SDIO_TX_BUFF_NUM)
#define SCE_DBG_SDIO_TOTAL_RX_BUFF_SIZE			\
	(SCE_DBG_SDIO_RX_BUFF_SIZE * SCE_DBG_SDIO_RX_BUFF_NUM)

#define SCE_DBG_SDIO_TX_BUFF_W_INIT_PTR 0
#define SCE_DBG_SDIO_TX_BUFF_R_INIT_PTR SCE_DBG_SDIO_TX_BUFF_NUM
#define SCE_DBG_SDIO_RX_BUFF_W_INIT_PTR 0
#define SCE_DBG_SDIO_RX_BUFF_R_INIT_PTR SCE_DBG_SDIO_RX_BUFF_NUM

#define SCE_DBG_SDIO_FIFO                    0x00000000U
#define SCE_DBG_SDIO_MAILBOX_BASE            0x00000100U
#define SCE_DBG_SDIO_MAILBOX_REGS_SIZE       0x10U
#define SCE_DBG_SDIO_MDEV2HOST_READ_OFFSET   0x00U
#define SCE_DBG_SDIO_MDEV2HOST_CLEAR_OFFSET  0x00U
#define SCE_DBG_SDIO_MHOST2DEV_WRITE_OFFSET  0x08U
#define SCE_DBG_SDIO_MHOST2DEV_READ_OFFSET   0x08U
#define SCE_DBG_SDIO_MHOST2DEV_CLEAR_OFFSET  0x0CU

#define SCE_DBG_SDIO_FIFO_ACCESS_ALIGNMENT_SIZE 0x40U
#define SCE_DBG_SDIO_FIFO_ACCESS_ALIGNMENT_MASK \
	(SCE_DBG_SDIO_FIFO_ACCESS_ALIGNMENT_SIZE - 1)

#define SCE_DBG_SDIO_WORK_MEMORY_ACCESS_ALIGNMENT_SIZE 0x4U
#define SCE_DBG_SDIO_WORK_MEMORY_ACCESS_ALIGNMENT_MASK	\
	(SCE_DBG_SDIO_WORK_MEMORY_ACCESS_ALIGNMENT_SIZE - 1)

#define SCE_DBG_SDIO_TX_FLAG_USE_WORK_MEMORY    0x00000000U
#define SCE_DBG_SDIO_TX_FLAG_USE_FIFO           0x00000001U
#define SCE_DBG_SDIO_TX_FLAG_WITH_DATA          0x00000002U
#define SCE_DBG_SDIO_RX_FLAG_USE_WORK_MEMORY    0x00000000U
#define SCE_DBG_SDIO_RX_FLAG_USE_FIFO           0x00000001U
#define SCE_DBG_SDIO_RX_FLAG_WITH_DATA          0x00000002U

#define SCE_DBG_SDIO_TX_MAIL_FIRST       0x00000001U
#define SCE_DBG_SDIO_TX_MAIL_SETUP       0x00000002U
#define SCE_DBG_SDIO_TX_MAIL_DATA_READY  0x00000004U
#define SCE_DBG_SDIO_TX_INTR_READY       0x00020000U
#define SCE_DBG_SDIO_TX_INTR_DONE        0x00040000U
#define SCE_DBG_SDIO_TX_INTR_ERROR       0x01000000U
#define SCE_DBG_SDIO_TX_INTR_MASK        0xFFFF0000U

#define SCE_DBG_SDIO_RX_MAIL_READY       0x00020000U
#define SCE_DBG_SDIO_RX_MAIL_DONE        0x00040000U
#define SCE_DBG_SDIO_RX_INTR_SETUP       0x00000002U
#define SCE_DBG_SDIO_RX_INTR_DATA_READY  0x00000004U
#define SCE_DBG_SDIO_RX_INTR_ERROR       0x00000100U
#define SCE_DBG_SDIO_RX_INTR_MASK        0x0000FFFFU

#define SCE_DBG_SDIO_TX_PORT_STATE_IDLE  0
#define SCE_DBG_SDIO_TX_PORT_STATE_SETUP 1
#define SCE_DBG_SDIO_TX_PORT_STATE_TRANS 2

#define SCE_DBG_SDIO_WAKE_FLAG_NEW_DATA   0x00000001U
#define SCE_DBG_SDIO_WAKE_FLAG_BUFF_FULL  0x00000002U
#define SCE_DBG_SDIO_WAKE_FLAG_NO_DEVICE  0x00010000U
#define SCE_DBG_SDIO_WAKE_FLAG_TX_DONE    0x00000100U
#define SCE_DBG_SDIO_WAKE_FLAG_TX_ERROR   0x02000000U
#define SCE_DBG_SDIO_WAKE_FLAG_RX_ERROR   0x00020000U
#define SCE_DBG_SDIO_WAKE_FLAG_ERROR      0x02030000U

#define SCE_DBG_SDIO_SD_WORK_MEMORY_TX_BASE 0x00000800U
#define SCE_DBG_SDIO_SD_WORK_MEMORY_RX_BASE 0x00000C00U
#define SCE_DBG_SDIO_SD_WORK_MEMORY_TX_SIZE 0x100U
#define SCE_DBG_SDIO_SD_WORK_MEMORY_RX_SIZE 0x100U

#define SCE_DBG_SDIO_ALIGNMENT 32

#define SCE_DBG_SDIO_START_NEXT_TX_NO_DATA 0
#define SCE_DBG_SDIO_START_NEXT_TX_SUCCESS 1

struct sdio_deci_tx_req {
	u32 size;
	u32 flags;
	u32 reserved[2];
};

struct sdio_deci_tx_req_ack {
	u32 addr;
	u32 size;
	u32 flags;
	u32 size_limit;
};

struct sdio_deci_rx_req {
	u32 addr;
	u32 size;
	u32 flags;
	u32 size_limit;
};

struct sdio_deci_rx_req_ack {
	u32 buff_size;
	u32 flags;
	u32 reserved[2];
};

struct sdio_deci_port {
	unsigned int      psn;
	unsigned int      ch;
	struct kref       kref;
	int               index;
	struct sdio_func  *func;
	int               num_of_users;
	struct mutex      func_lock; /* used for func pointer */

	wait_queue_head_t w_wq;
	u32               w_wake_flag;
	int               w_waiting;
	wait_queue_head_t r_wq;
	u32               r_wake_flag;

	u32   intr_mailbox_addr;

	/*
	 * TX buffer variables
	 */
	int   tx_state;
	u32   tx_mailbox_addr;
	u32   tx_req_addr;
	u32   tx_req_ack_addr;
	u32   tx_req_with_data_addr;
	u32   tx_req_with_data_size;
	u8    tx_cache[SCE_DBG_SDIO_SD_WORK_MEMORY_TX_SIZE] __attribute__(
		(aligned(SCE_DBG_SDIO_ALIGNMENT)));
	u8    *tx_buff;
	u32   tx_w_ptr;
	u32   tx_r_ptr;

	/* This spinlock is used for w_wake_flag, w_waiting and tx_data_size */
	spinlock_t        tx_lock;
	u32   tx_data_size[SCE_DBG_SDIO_TX_BUFF_NUM];
	u32   tx_r_size;
	u8    *tx_r_data;

	/*
	 * RX buffer variables
	 */
	u32   rx_pending_intr;
	u32   rx_mailbox_addr;
	u32   rx_req_addr;
	u32   rx_req_ack_addr;
	u8    rx_cache[SCE_DBG_SDIO_SD_WORK_MEMORY_RX_SIZE] __attribute__(
		(aligned(SCE_DBG_SDIO_ALIGNMENT)));
	u8    *rx_buff;
	u32   rx_w_ptr;
	u32   rx_r_ptr;
	spinlock_t        rx_lock; /* used for rw pointers and rx buffers */
	u32   rx_data_size[SCE_DBG_SDIO_RX_BUFF_NUM];

	loff_t            pos;
	loff_t            r_data_size;

	struct sdio_deci_tx_req     tx_req __attribute__(
		(aligned(SCE_DBG_SDIO_ALIGNMENT)));
	struct sdio_deci_tx_req_ack tx_req_ack __attribute__(
		(aligned(SCE_DBG_SDIO_ALIGNMENT)));
	struct sdio_deci_rx_req     rx_req __attribute__(
		(aligned(SCE_DBG_SDIO_ALIGNMENT)));
	struct sdio_deci_rx_req_ack rx_req_ack __attribute__(
		(aligned(SCE_DBG_SDIO_ALIGNMENT)));

	u16               version;
};

struct sdio_deci_context {
	u8                    *rx_buff;
	struct sdio_deci_port *port;
};

static int init_port(struct sdio_deci_port *port, struct sdio_func *func);

static u32 sdio_deci_read_intr(struct sdio_deci_port *port);
static int sdio_deci_clear_intr(struct sdio_deci_port *port, u32 clear_bits);

static int sdio_deci_send_tx_mail(struct sdio_deci_port *port, u32 mail);
static int sdio_deci_send_tx_request(struct sdio_deci_port *port, u8 *data,
				     u32 size, u32 flags);
static int sdio_deci_get_next_tx(struct sdio_deci_port *port,
				 u8 **data, u32 *size);
static int sdio_deci_send_tx_data(struct sdio_deci_port *port, u8 *ptr);
static int sdio_deci_start_next_tx(struct sdio_deci_port *port, u32 flags);
static int sdio_deci_complete_tx(struct sdio_deci_port *port);
static int sdio_deci_handle_tx_irq(struct sdio_deci_port *port, u32 intr);
static int sdio_deci_start_tx(struct sdio_deci_port *port, u32 count);

static int sdio_deci_send_rx_mail(struct sdio_deci_port *port, u32 mail);
static int sdio_deci_receive_rx_request(struct sdio_deci_port *port,
					u8 *pBuff, u32 *remain);
static int sdio_deci_receive_rx_data(struct sdio_deci_port *port, u8 *ptr);
static void sdio_deci_complete_rx(struct sdio_deci_port *port);
static int sdio_deci_handle_rx_irq(struct sdio_deci_port *port, u32 intr);
static int sdio_deci_handle_pending_rx_irq(struct sdio_deci_port *port);

static struct sdio_deci_port *sdio_deci_table[2][SCE_DBG_SDIO_SD_VPORT_NUM];
static spinlock_t sdio_deci_table_lock[2]; /* used for port table */

static inline u32 get_fifo_access_size(u32 l)
{
	u32 ret;

	ret = l;
	if (l & SCE_DBG_SDIO_FIFO_ACCESS_ALIGNMENT_MASK)
		ret = l +
			(SCE_DBG_SDIO_FIFO_ACCESS_ALIGNMENT_SIZE -
			 (l & SCE_DBG_SDIO_FIFO_ACCESS_ALIGNMENT_MASK));

	return ret;
}

static inline u32 get_work_memory_access_size(u32 l)
{
	u32 ret;

	ret = l;
	if (l & SCE_DBG_SDIO_WORK_MEMORY_ACCESS_ALIGNMENT_MASK)
		ret = l +
			(SCE_DBG_SDIO_WORK_MEMORY_ACCESS_ALIGNMENT_SIZE -
			 (l & SCE_DBG_SDIO_WORK_MEMORY_ACCESS_ALIGNMENT_MASK));

	return ret;
}

static int init_port(struct sdio_deci_port *port, struct sdio_func *func)
{
	unsigned int ch;
	u8 *tx_buff;
	u8 *rx_buff;
	int i;

	tx_buff = (u8 *)kmalloc(SCE_DBG_SDIO_TOTAL_TX_BUFF_SIZE,
				GFP_KERNEL | __GFP_DMA);
	if (tx_buff == NULL) {
		err_msg(port, "init_port() memory shortage\n");
		return -ENOMEM;
	}

	rx_buff = (u8 *)kmalloc(SCE_DBG_SDIO_TOTAL_RX_BUFF_SIZE,
				GFP_KERNEL | __GFP_DMA);
	if (rx_buff == NULL) {
		err_msg(port, "init_port() memory shortage\n");
		kfree(tx_buff);
		return -ENOMEM;
	}

	ch = port->ch;
	kref_init(&port->kref);
	mutex_init(&port->func_lock);
	init_waitqueue_head(&port->w_wq);
	init_waitqueue_head(&port->r_wq);
	spin_lock_init(&port->tx_lock);
	spin_lock_init(&port->rx_lock);

	port->func = func;
	port->psn = func->psn;

	port->intr_mailbox_addr = SCE_DBG_SDIO_MAILBOX_BASE
		+ (SCE_DBG_SDIO_MAILBOX_REGS_SIZE * ch)
		+ SCE_DBG_SDIO_MDEV2HOST_READ_OFFSET;

	/*
	 * init tx members
	 */
	port->tx_state = SCE_DBG_SDIO_TX_PORT_STATE_IDLE;
	port->tx_mailbox_addr = SCE_DBG_SDIO_MAILBOX_BASE
		+ (SCE_DBG_SDIO_MAILBOX_REGS_SIZE * ch)
		+ SCE_DBG_SDIO_MHOST2DEV_WRITE_OFFSET;

	port->tx_req_addr = SCE_DBG_SDIO_SD_WORK_MEMORY_TX_BASE
		+ (SCE_DBG_SDIO_SD_WORK_MEMORY_TX_SIZE * ch);
	port->tx_req_ack_addr = port->tx_req_addr
		+ sizeof(struct sdio_deci_tx_req);
	port->tx_req_with_data_addr = port->tx_req_ack_addr
		+ sizeof(struct sdio_deci_tx_req_ack);
	port->tx_req_with_data_size = SCE_DBG_SDIO_SD_WORK_MEMORY_TX_SIZE
		- sizeof(struct sdio_deci_tx_req)
		- sizeof(struct sdio_deci_tx_req_ack);

	port->tx_buff = tx_buff;
	/* port->tx_buff_size = SCE_DBG_SDIO_TOTAL_TX_BUFF_SIZE,; */
	port->tx_w_ptr = SCE_DBG_SDIO_TX_BUFF_W_INIT_PTR;
	port->tx_r_ptr = SCE_DBG_SDIO_TX_BUFF_R_INIT_PTR;
	port->tx_r_size = 0;
	port->tx_r_data = NULL;
	for (i = 0; i < SCE_DBG_SDIO_TX_BUFF_NUM; i++)
		port->tx_data_size[i] = 0;

	port->w_waiting = 0;
	port->w_wake_flag = 0;

	/*
	 * init rx members
	 */
	port->rx_mailbox_addr = port->tx_mailbox_addr;
	port->rx_req_addr = SCE_DBG_SDIO_SD_WORK_MEMORY_RX_BASE
		+ (SCE_DBG_SDIO_SD_WORK_MEMORY_RX_SIZE * ch);
	port->rx_req_ack_addr = port->rx_req_addr
		+ sizeof(struct sdio_deci_rx_req);
	port->rx_buff = rx_buff;
	/* port->rx_buff_size = SCE_DBG_SDIO_TOTAL_TX_BUFF_SIZE,;*/
	port->rx_w_ptr = SCE_DBG_SDIO_RX_BUFF_W_INIT_PTR;
	port->rx_r_ptr = SCE_DBG_SDIO_RX_BUFF_R_INIT_PTR;

	for (i = 0; i < SCE_DBG_SDIO_RX_BUFF_NUM; i++)
		port->rx_data_size[i] = 0;

	port->r_wake_flag = 0;

	return 0;
}

static int sdio_deci_add_port(struct sdio_deci_port *port,
			      struct sdio_func *func)
{
	int i;
	int ret = -EBUSY;
	unsigned psn;

	ret = init_port(port, func);
	if (ret)
		return ret;

	ret = -EBUSY;
	psn = func->psn;

	spin_lock(&sdio_deci_table_lock[psn]);

	for (i = 0; i < SCE_DBG_SDIO_SD_VPORT_NUM; i++)
		if (!sdio_deci_table[psn][i]) {
			port->index = i;
			sdio_deci_table[psn][i] = port;
			ret = 0;
			break;
		}

	spin_unlock(&sdio_deci_table_lock[psn]);

	return ret;
}

static struct sdio_deci_port *sdio_deci_port_get(unsigned psn,
						 unsigned index)
{
	struct sdio_deci_port *port;

	BUG_ON(psn > SCE_DBG_SDIO_MAX_SERIAL_NUMBER);
	BUG_ON(index >= SCE_DBG_SDIO_SD_VPORT_NUM);

	spin_lock(&sdio_deci_table_lock[psn]);
	port = sdio_deci_table[psn][index];
	if (port)
		kref_get(&port->kref);
	spin_unlock(&sdio_deci_table_lock[psn]);

	return port;
}

static void sdio_deci_port_destroy(struct kref *kref)
{
	struct sdio_deci_port *port =
		container_of(kref, struct sdio_deci_port, kref);

	info_msg(port, "%s\n", __FUNCTION__);
	kfree(port->rx_buff);
	kfree(port->tx_buff);
	kfree(port);
}

static void sdio_deci_port_put(struct sdio_deci_port *port)
{
	kref_put(&port->kref, sdio_deci_port_destroy);
}

static void sdio_deci_port_remove(struct sdio_deci_port *port)
{
	struct sdio_func *func = port->func;
	unsigned psn;

	psn = port->psn;

	BUG_ON(sdio_deci_table[psn][port->index] != port);
	BUG_ON(func == NULL);

	spin_lock(&sdio_deci_table_lock[psn]);
	sdio_deci_table[psn][port->index] = NULL;
	spin_unlock(&sdio_deci_table_lock[psn]);

	mutex_lock(&port->func_lock);
	sdio_claim_host(func);

	port->func = NULL;

	port->w_wake_flag |= SCE_DBG_SDIO_WAKE_FLAG_NO_DEVICE;
	wake_up_interruptible(&port->w_wq);

	port->r_wake_flag |= SCE_DBG_SDIO_WAKE_FLAG_NO_DEVICE;
	wake_up(&port->r_wq);

	sdio_release_host(func);
	mutex_unlock(&port->func_lock);

	sdio_deci_port_put(port);
}

static int sdio_deci_send_tx_mail(struct sdio_deci_port *port, u32 mail)
{
	int ret;

	sdio_writel(port->func, mail, port->tx_mailbox_addr, &ret);

	return ret;
}

static u32 sdio_deci_read_intr(struct sdio_deci_port *port)
{
	int ret;
	u32 intr;

	intr = sdio_readl(port->func, port->intr_mailbox_addr, &ret);
	if (ret < 0) {
		err_msg(port, "read_intr error: %d\n", ret);
		intr = 0;
	}

	return intr;
}

static int sdio_deci_clear_intr(struct sdio_deci_port *port, u32 clear_bits)
{
	int ret;

	sdio_writel(port->func, clear_bits, port->intr_mailbox_addr, &ret);

	return ret;
}

static int sdio_deci_get_next_tx(struct sdio_deci_port *port,
				 u8 **data, u32 *size)
{

	if (port->tx_state != SCE_DBG_SDIO_TX_PORT_STATE_IDLE)
		return -1;

	if (port->tx_r_ptr == SCE_DBG_SDIO_TX_BUFF_R_INIT_PTR)
		port->tx_r_ptr = 0;

	spin_lock(&port->tx_lock);

	if (port->tx_data_size[port->tx_r_ptr] == 0) {
		dbg_msg(port, "no tx data. w_ptr:%d, r_ptr:%d\n",
			port->tx_w_ptr, port->tx_r_ptr);
		spin_unlock(&port->tx_lock);
		return -1;
	}

	*size = port->tx_data_size[port->tx_r_ptr] - port->tx_r_size;
	BUG_ON(*size == 0);

	spin_unlock(&port->tx_lock);

	*data = port->tx_buff;
	*data += (port->tx_r_ptr * SCE_DBG_SDIO_TX_BUFF_SIZE + port->tx_r_size);

	return 0;
}

/*
 *
 * This function sets tx transaction up.
 *
 */
static int sdio_deci_send_tx_request(struct sdio_deci_port *port, u8 *data,
				     u32 size, u32 flags)
{
	int ret;
	u32 tx_mail = SCE_DBG_SDIO_TX_MAIL_SETUP;
	struct sdio_deci_tx_req *req;

	req = (struct sdio_deci_tx_req *)port->tx_cache;
	memset(&port->tx_req_ack, 0, sizeof(port->tx_req_ack));

	if (flags & SCE_DBG_SDIO_TX_MAIL_FIRST)
		tx_mail |= SCE_DBG_SDIO_TX_MAIL_FIRST;

	/*
	 * Decide whether the data(payload) is sent with the request.
	 *
	 * If the data is attached to the request,
	 * SCE_DBG_SDIO_TX_FLAG_WITH_DATA flag is added to the flags variable
	 * to show that to the card.
	 *
	 */
	if (size <= port->tx_req_with_data_size) {

		memcpy(port->tx_cache + (sizeof(*req)
					 + sizeof(struct sdio_deci_tx_req_ack)),
		       data, size);
		flags |= SCE_DBG_SDIO_TX_FLAG_WITH_DATA;
		tx_mail |= SCE_DBG_SDIO_TX_MAIL_DATA_READY;
	}

	/*
	 * Set request parameters.
	 */
	port->tx_req.size = size;
	port->tx_req.flags = flags;
	dbg_msg(port, "tx req.size  0x%x(%d)\n",
		port->tx_req.size, port->tx_req.size);
	dbg_msg(port, "tx req.flags 0x%x\n", port->tx_req.flags);

	/*
	 * Write the request to WorkMemory on the card.
	 */
	if (flags & SCE_DBG_SDIO_TX_FLAG_WITH_DATA) {
		int w_len;

		memcpy(req, &port->tx_req, sizeof(port->tx_req));

		w_len = get_work_memory_access_size(
			sizeof(*req) + sizeof(struct sdio_deci_tx_req_ack)
			+ size);

		ret = sdio_memcpy_toio(port->func, port->tx_req_addr,
				       port->tx_cache, w_len);
	} else {
		ret = sdio_memcpy_toio(port->func, port->tx_req_addr,
				       &port->tx_req, sizeof(port->tx_req));
	}

	if (ret) {
		err_msg(port, "tx request error:%d\n", ret);
		return ret;
	}

	/*
	 * Send the setup mail to the card.
	 */
	ret = sdio_deci_send_tx_mail(port, tx_mail);
	if (ret) {
		err_msg(port, "tx setup mail error:%d\n", ret);
		return ret;
	}

	return ret;
}

/*
 *
 * This function transfers tx data(payload) from Host to the card
 *
 */
static int sdio_deci_send_tx_data(struct sdio_deci_port *port, u8 *pBuff)
{
	struct sdio_deci_tx_req_ack *ack;
	u32 w_len;
	int ret;

	ack = &port->tx_req_ack;

	/*
	 * Get tx req ack from WorkMemory on the card
	 */
	ret = sdio_memcpy_fromio(port->func, ack, port->tx_req_ack_addr,
				 sizeof(*ack));
	if (ret) {
		err_msg(port, "tx read ack error:%d\n", ret);
		return ret;
	}

	/*
	 * Check ack
	 */
	dbg_msg(port, "tx ack.addr  0x%x\n", ack->addr);
	dbg_msg(port, "tx ack.size  0x%x(%d)\n", ack->size, ack->size);
	dbg_msg(port, "tx ack.flags 0x%x\n", ack->flags);
	dbg_msg(port, "tx ack.limit 0x%x(%d)\n", ack->size_limit,
		ack->size_limit);

	/*
	 * Write the data(payload) to the card.
	 */
	w_len = ack->size;
	if (ack->flags & SCE_DBG_SDIO_TX_FLAG_USE_FIFO) {
		u32 limit = 512;
		u32 remain = 0;
		u8 *src = pBuff;
		u32 len;

		w_len = get_fifo_access_size(w_len);
		remain = w_len;

#ifndef DISABLE_MULTI_BLOCK_RW_FIFO
		limit = w_len;
#endif

		/*
		 * Send the data ready mail.
		 */
		ret = sdio_deci_send_tx_mail(
			port, SCE_DBG_SDIO_TX_MAIL_DATA_READY);
		if (ret) {
			err_msg(port, "ret:%d\n", ret);
			return ret;
		}

		/*
		 * Write the data to FIFO on the card.
		 */
		while (remain) {
			len = remain;
			if (len > limit)
				len = limit;

			ret = sdio_writesb(port->func, ack->addr, src, len);
			if (ret < 0) {
				err_msg(port,
					"write to fifo error:%d len:%d"
					"remain:%d src:0x%p w_len:%d\n",
					ret, len, remain, src, w_len);

				return ret;
			}

			src += len;
			remain -= len;
		}

	} else {
		u32 limit = 512;
		int remain = 0;
		u8  *src = pBuff;
		int len;
		u32 intr;
		int first = 1;

		w_len = get_work_memory_access_size(w_len);
		remain = w_len;

#ifndef DISABLE_MULTI_BLOCK_RW
		limit = w_len;
#endif

		if (limit > ack->size_limit)
			limit = ack->size_limit;

		while (remain) {
			len = remain;
			if (len > limit)
				len = limit;

			/*
			 * Confirm that the card has completed to read
			 * WorkMemory.
			 *
			 * poll the Tx done interrupt which is set by the
			 * card.
			 *
			 */
			if (!first) {
				while (1) {
					intr = sdio_readl(
						port->func,
						port->intr_mailbox_addr, &ret);
					if (ret) {
						err_msg(port, "ret:%d\n", ret);
						return ret;
					}
					if (intr & SCE_DBG_SDIO_TX_INTR_DONE)
						break;
				}

				/*
				 * Clear the tx done interrupt
				 */
				ret = sdio_deci_clear_intr(
					port, SCE_DBG_SDIO_TX_INTR_DONE);
				if (ret) {
					err_msg(port, "ret:%d\n", ret);
					return ret;
				}
			}
			first = 0;

			/*
			 * Write data to WorkMemory on the card
			 */
			ret = sdio_memcpy_toio(port->func, ack->addr, src, len);
			if (ret) {
				err_msg(port,
					"write to work memory error:%d len:%d"
					"remain:%d src:0x%p w_len:%d\n",
					ret, len, remain, src, w_len);
				return ret;
			}

			/*
			 * Send the data ready mail
			 */
			ret = sdio_deci_send_tx_mail(
				port, SCE_DBG_SDIO_TX_MAIL_DATA_READY);
			if (ret) {
				err_msg(port, "ret:%d\n", ret);
				return ret;
			}

			src += len;
			remain -= len;
		}
	}

	return ack->size;
}

/*
 *
 * This function start next tx.
 *
 * return value
 *   < 0 : setup tx error
 *   0   : no tx data
 *   > 0 : success
 *
 */
static int sdio_deci_start_next_tx(struct sdio_deci_port *port, u32 flags)
{
	int ret;
	u8 *data;
	u32 size;

	ret = sdio_deci_get_next_tx(port, &data, &size);
	if (ret)
		return SCE_DBG_SDIO_START_NEXT_TX_NO_DATA;


	/*
	 * Start the next tx.
	 */
	ret = sdio_deci_send_tx_request(port, data, size, flags);
	if (ret == 0) {

		/*
		 * If the data(payload) is sent with the request,
		 * the card will set DONE(SCE_DBG_SDIO_TX_INTR_DONE)
		 * interrupt and we should go to the Tx completion step.
		 * So, we change the state to TRANSFER to skip
		 * the next normal TRANSFER step(sdio_deci_send_tx_data())
		 * and update the tx read size here.
		 */
		if (port->tx_req.flags & SCE_DBG_SDIO_TX_FLAG_WITH_DATA) {
			port->tx_state = SCE_DBG_SDIO_TX_PORT_STATE_TRANS;
			port->tx_r_size += size;
			port->tx_r_data = data;
			port->tx_r_data += size;
		} else {
			port->tx_state = SCE_DBG_SDIO_TX_PORT_STATE_SETUP;
			port->tx_r_data = data;
		}

		ret = SCE_DBG_SDIO_START_NEXT_TX_SUCCESS;

	} else {
		err_msg(port, "setup tx error:%d\n", ret);
		spin_lock(&port->tx_lock);
		port->w_wake_flag = SCE_DBG_SDIO_WAKE_FLAG_TX_ERROR;
		spin_unlock(&port->tx_lock);
	}

	return ret;
}

/*
 *
 * This function completes the tx and starts next tx.
 *
 */
static int sdio_deci_complete_tx(struct sdio_deci_port *port)
{
	int ret = 0;
	u32 flags = 0;
	u32 remain;

	port->tx_state = SCE_DBG_SDIO_TX_PORT_STATE_IDLE;

	remain = port->tx_data_size[port->tx_r_ptr] - port->tx_r_size;
	if (remain == 0) {

		spin_lock(&port->tx_lock);
		port->tx_data_size[port->tx_r_ptr] = 0;
		spin_unlock(&port->tx_lock);

		port->tx_r_size = 0;
		port->tx_r_ptr++;
		if (port->tx_r_ptr >= SCE_DBG_SDIO_TX_BUFF_NUM)
			port->tx_r_ptr = 0;

		/*
		 * Notify the tx completion to the user.
		 */
		port->w_waiting = 0;
		port->w_wake_flag = SCE_DBG_SDIO_WAKE_FLAG_TX_DONE;
		dbg_msg(port, "tx notify w_ptr:%d, r_ptr:%d\n",
			port->tx_w_ptr, port->tx_r_ptr);

		wake_up_interruptible(&port->w_wq);
		flags = SCE_DBG_SDIO_TX_MAIL_FIRST;

	} else {
		dbg_msg(port, "tx remain w_ptr:%d, r_ptr:%d %d\n",
			port->tx_w_ptr, port->tx_r_ptr, remain);
	}

	ret = sdio_deci_start_next_tx(port, flags);
	if (ret >= 0) {
		/*
		 * This function handles
		 * SCE_DBG_SDIO_START_NEXT_TX_SUCCESS and
		 * SCE_DBG_SDIO_START_NEXT_TX_NO_DATA as SUCCESS.
		 */
		ret = 0;
	}

	return ret;
}

/*
 *
 * This function handles tx interrupts from the card
 *
 */
static int sdio_deci_handle_tx_irq(struct sdio_deci_port *port, u32 intr)
{
	u32 tx_intr;
	int ret = 0;

	tx_intr = intr & SCE_DBG_SDIO_TX_INTR_MASK;

	dbg_msg(port, "tx_intr:0x%x\n", tx_intr);

	/*
	 * Clear tx interrupt bits
	 */
	ret = sdio_deci_clear_intr(port, tx_intr);
	if (ret) {
		err_msg(port, "clear tx intr error:%d\n", ret);
		port->w_wake_flag = SCE_DBG_SDIO_WAKE_FLAG_TX_ERROR;
		return ret;
	}

	/*
	 * Handle tx interrupts
	 */
	if (tx_intr == SCE_DBG_SDIO_TX_INTR_READY) {

		/*
		 * Tx Transfer(normal) Step
		 *   write the data(payload) the card.
		 *
		 */

		BUG_ON(port->tx_state != SCE_DBG_SDIO_TX_PORT_STATE_SETUP);

		ret = sdio_deci_send_tx_data(port, port->tx_r_data);
		if (ret >= 0) {
			port->tx_state = SCE_DBG_SDIO_TX_PORT_STATE_TRANS;
			port->tx_r_size += port->tx_req_ack.size;
			port->tx_r_data += port->tx_req_ack.size;

			/*
			 * After FIFO communication, we can skip the
			 * synchronization with the card by TX DONE mail and
			 * we can do the tx completion step here.
			 */
			if (port->tx_req_ack.flags &
			    SCE_DBG_SDIO_TX_FLAG_USE_FIFO)
				ret = sdio_deci_complete_tx(port);

		} else {
			err_msg(port, "send_tx_data error:%d\n", ret);
			port->tx_state = SCE_DBG_SDIO_TX_PORT_STATE_IDLE;

			spin_lock(&port->tx_lock);

			port->w_wake_flag = SCE_DBG_SDIO_WAKE_FLAG_TX_ERROR;

			spin_unlock(&port->tx_lock);
			return ret;
		}

	} else if (tx_intr == SCE_DBG_SDIO_TX_INTR_DONE) {

		if (port->tx_state != SCE_DBG_SDIO_TX_PORT_STATE_TRANS)
			err_msg(port, "tx_intr:0x%x tx_state:0x%x\n",
					tx_intr, port->tx_state);

		BUG_ON(port->tx_state != SCE_DBG_SDIO_TX_PORT_STATE_TRANS);

		/*
		 * Tx Completion Step
		 *   complete the current tx transaction and start the next one.
		 *
		 */
		ret = sdio_deci_complete_tx(port);

	} else {

		err_msg(port, "invalid tx interrupt intr:0x%x\n", intr);
		spin_lock(&port->tx_lock);
		port->w_wake_flag = SCE_DBG_SDIO_WAKE_FLAG_TX_ERROR;
		spin_unlock(&port->tx_lock);
		ret = -1;
		err_msg(port, "invalid tx_intr : 0x%x\n", tx_intr);
	}

	return ret;
}

static int sdio_deci_send_rx_mail(struct sdio_deci_port *port,
				  u32 mail)
{
	int ret;

	sdio_writel(port->func, mail, port->rx_mailbox_addr, &ret);

	return ret;
}

/*
 *
 * This function sets rx transaction up.
 *
 */
static int sdio_deci_receive_rx_request(struct sdio_deci_port *port,
					u8 *pBuff, u32 *remain)
{
	struct sdio_deci_rx_req *req;
	struct sdio_deci_rx_req_ack *ack;
	int req_read_size;
	int ret;
	int payload_size;
	int header_size;

	header_size = sizeof(*req) + sizeof(*ack);
	req = (struct sdio_deci_rx_req *)port->rx_cache;
	ack = &port->rx_req_ack;
	req_read_size = SCE_DBG_SDIO_SD_WORK_MEMORY_RX_SIZE;

	/*
	 * Get rx req from WorkMemoy on the card.
	 */
	ret = sdio_memcpy_fromio(port->func, req,
				 port->rx_req_addr, req_read_size);
	if (ret)
		return ret;

	memcpy(&port->rx_req, req, sizeof(*req));

	dbg_msg(port, "rx req.addr  0x%x\n", req->addr);
	dbg_msg(port, "rx req.size  0x%x(%d)\n", req->size, req->size);
	dbg_msg(port, "rx req.flags 0x%x\n", req->flags);
	dbg_msg(port, "rx req.limit 0x%x(%d)\n", req->size_limit,
		req->size_limit);

	/*
	 * Write rx req ack to WorkMemory on the card
	 */
	ack->buff_size = SCE_DBG_SDIO_RX_BUFF_SIZE;
	ack->flags = 0;
	ret = sdio_memcpy_toio(port->func, port->rx_req_ack_addr,
			       ack, sizeof(*ack));
	if (ret)
		return ret;

	dbg_msg(port, "rx ack.buff_size 0x%x(%d)\n", ack->buff_size,
		ack->buff_size);
	dbg_msg(port, "rx ack.flags     0x%x\n", ack->flags);

	if (req->flags & SCE_DBG_SDIO_RX_FLAG_WITH_DATA) {

		payload_size = SCE_DBG_SDIO_SD_WORK_MEMORY_RX_SIZE
			- header_size;

		memcpy(pBuff, &port->rx_cache[header_size], payload_size);

		/*
		 * Send rx done mail
		 */
		ret = sdio_deci_send_rx_mail(port, SCE_DBG_SDIO_RX_MAIL_DONE);
		if (ret)
			return ret;

		*remain = 0;

	} else {

		/*
		 * Send rx ready mail
		 */
		ret = sdio_deci_send_rx_mail(port, SCE_DBG_SDIO_RX_MAIL_READY);
		if (ret)
			return ret;

		*remain = 0;
	}

	return 0;
}

/*
 *
 * This function transfers rx data(payload) from the card to host.
 *
 */
static int sdio_deci_receive_rx_data(struct sdio_deci_port *port, u8 *pBuff)
{
	struct sdio_deci_rx_req *req;
	struct sdio_deci_rx_req_ack *ack;
	int r_len;
	int ret;

	req = &port->rx_req;
	ack = &port->rx_req_ack;
	r_len = req->size;

	if (req->flags & SCE_DBG_SDIO_RX_FLAG_USE_FIFO) {

		/*
		 * Read data from FIFO on the card
		 */

		u32 limit = 512;
		u32 remain = 0;
		u8 *dest = pBuff;
		u32 len;

		BUG_ON(req->addr != SCE_DBG_SDIO_FIFO);

		r_len = get_fifo_access_size(r_len);
		remain = r_len;

#ifndef DISABLE_MULTI_BLOCK_RW_FIFO
		limit = r_len;
#endif

		/*
		 * Read data from FIFO
		 */
		while (remain) {
			len = remain;
			if (len > limit)
				len = limit;

			ret = sdio_readsb(port->func, dest, req->addr, len);
			if (ret < 0) {
				err_msg(port,
					"read fifo error:%d len:%d remain:%d"
					"dest:0x%p r_len:%d\n",
					ret, len, remain, dest, r_len);
				return ret;
			}

			dest += len;
			remain -= len;
		}

		/*
		 * After FIFO communication, we can skip the synchronization
		 * with the card by RX DONE mail.
		 *
		 * Do nothing here.
		 */

	} else {

		/*
		 * Read data from WorkMemory on the card
		 */

		u32 limit = 512;
		int remain = 0;
		u8 *dest = pBuff;
		int len;
		u32 intr;
		int first = 1;

		r_len = get_work_memory_access_size(r_len);
		remain = r_len;

#ifndef DISABLE_MULTI_BLOCK_RW
		limit = r_len;
#endif

		if (limit > req->size_limit)
			limit = req->size_limit;


		while (remain) {
			len = remain;
			if (len > limit)
				len = limit;


			/*
			 *  Wait data ready mail from the card
			 */
			if (!first) {
				while (1) {
					intr = sdio_readl(
						port->func,
						port->intr_mailbox_addr, &ret);
					if (ret)
						return ret;

					if (intr &
					    SCE_DBG_SDIO_RX_INTR_DATA_READY)
						break;

				}
				ret = sdio_deci_clear_intr(
					port, SCE_DBG_SDIO_RX_INTR_DATA_READY);
				if (ret)
					return ret;

			}
			first = 0;

			/*
			 * Read data from WorkMemory
			 */
			ret = sdio_memcpy_fromio(port->func, dest,
						 req->addr, len);
			if (ret) {
				err_msg(port,
					"read work memory error:%d len:%d"
					"remain:%d dest:0x%p r_len:%d\n",
					ret, len, remain, dest, r_len);
				return ret;
			}

			/*
			 * Send rx done mail
			 * We can't skip the synchronization with the card
			 * after WorkMemory communication.
			 */
			ret = sdio_deci_send_rx_mail(
				port, SCE_DBG_SDIO_RX_MAIL_DONE);
			if (ret)
				return ret;

			dest += len;
			remain -= len;
		}
	}

	dbg_msg(port, "rx done. size:0x%x(%d)\n", req->size, req->size);
	return req->size;
}

/*
 *
 * This function completes the rx.
 *
 */
static void sdio_deci_complete_rx(struct sdio_deci_port *port)
{

	spin_lock(&port->rx_lock);

	port->rx_data_size[port->rx_w_ptr] = port->rx_req.size;
	port->rx_w_ptr++;
	if (port->rx_w_ptr >= SCE_DBG_SDIO_RX_BUFF_NUM)
		port->rx_w_ptr = 0;

	port->r_wake_flag |= SCE_DBG_SDIO_WAKE_FLAG_NEW_DATA;

	spin_unlock(&port->rx_lock);

	dbg_msg(port, "rx wake up\n");
	wake_up(&port->r_wq);

	return ;
}

/*
 *
 * This function handles rx interrupts from the card
 *
 */
static int sdio_deci_handle_rx_irq(struct sdio_deci_port *port, u32 intr)
{
	u32 rx_intr;
	int ret = 0;
	u8 *buff;

	rx_intr = intr & SCE_DBG_SDIO_RX_INTR_MASK;
	dbg_msg(port, "rx_intr:0x%x\n", rx_intr);

	/*
	 * Search free buffer
	 */
	if (rx_intr == SCE_DBG_SDIO_RX_INTR_SETUP ||
	    rx_intr == SCE_DBG_SDIO_RX_INTR_DATA_READY) {

		spin_lock(&port->rx_lock);
		if (port->rx_data_size[port->rx_w_ptr] != 0) {

			dbg_msg(port, "rx buff full! w_ptr:%d r_ptr:%d\n",
				port->rx_w_ptr, port->rx_r_ptr);

			port->rx_pending_intr = rx_intr;
			port->r_wake_flag |= SCE_DBG_SDIO_WAKE_FLAG_BUFF_FULL;
			spin_unlock(&port->rx_lock);
			wake_up(&port->r_wq);
			ret = sdio_deci_clear_intr(port, rx_intr);
			return ret;
		} else
			port->r_wake_flag &= ~SCE_DBG_SDIO_WAKE_FLAG_BUFF_FULL;

		buff = port->rx_buff;
		buff += port->rx_w_ptr * SCE_DBG_SDIO_RX_BUFF_SIZE;
		spin_unlock(&port->rx_lock);

	} else {

		ret = -1;
		spin_lock(&port->rx_lock);
		port->r_wake_flag |= SCE_DBG_SDIO_WAKE_FLAG_RX_ERROR;
		spin_unlock(&port->rx_lock);

		err_msg(port, "invalid rx_intr : 0x%x\n", rx_intr);
		return ret;
	}

	/*
	 * Clear rx interrupt bits
	 */
	ret = sdio_deci_clear_intr(port, rx_intr);
	if (ret) {
		spin_lock(&port->rx_lock);
		port->r_wake_flag |= SCE_DBG_SDIO_WAKE_FLAG_RX_ERROR;
		spin_unlock(&port->rx_lock);

		err_msg(port, "clear tx intr error:%d\n", ret);
		return ret;
	}

	/*
	 * Handle rx interrupts
	 */
	if (rx_intr == SCE_DBG_SDIO_RX_INTR_SETUP) {
		u32 remain;

		/*
		 * Rx Setup Step
		 *   Starts rx transaction.
		 *
		 */

		/*
		 * Start rx transaction.
		 */
		ret = sdio_deci_receive_rx_request(port, buff, &remain);
		if (ret) {
			err_msg(port, "rx setup error:%d\n", ret);
			port->r_wake_flag |= SCE_DBG_SDIO_WAKE_FLAG_RX_ERROR;

		} else {

			/*
			 * If the WITH_DATA is set,
			 * we complete the current rx transaction here.
			 * Because the data have been read in
			 * sdio_deci_receive_rx_request().
			 *
			 */
			if (port->rx_req.flags & SCE_DBG_SDIO_RX_FLAG_WITH_DATA
			    && remain == 0)
				sdio_deci_complete_rx(port);

		}

	} else if (rx_intr == SCE_DBG_SDIO_RX_INTR_DATA_READY) {

		/*
		 * Rx Transfer Step
		 *   read data from the card;
		 *
		 */

		/*
		 * Read data from the card.
		 */
		ret = sdio_deci_receive_rx_data(port, buff);
		if (ret >= 0) {

			/*
			 * Complete the current rx transaction here.
			 *
			 */
			sdio_deci_complete_rx(port);

		} else {

			spin_lock(&port->rx_lock);
			port->r_wake_flag = SCE_DBG_SDIO_WAKE_FLAG_RX_ERROR;
			err_msg(port, "rx error! w_ptr:%d r_ptr:%d ret:%d\n",
				port->rx_w_ptr, port->rx_r_ptr, ret);
			spin_unlock(&port->rx_lock);
		}
	}

	return ret;
}

/*
 *
 * This function handles pending rx interrupts.
 *
 */
static int sdio_deci_handle_pending_rx_irq(struct sdio_deci_port *port)
{
	u32 rx_intr;

	sdio_claim_host(port->func);

	if (port->rx_pending_intr) {
		rx_intr = port->rx_pending_intr;
		port->rx_pending_intr = 0;
		dbg_msg(port, "handle pending intr : 0x%x\n", rx_intr);
		sdio_deci_handle_rx_irq(port, rx_intr);
		dbg_msg(port, "handle pending intr : 0x%x end\n", rx_intr);
	}

	sdio_release_host(port->func);
	return 0;
}

static void sdio_deci_irq(struct sdio_func *func)
{
	struct sdio_deci_port *port[SCE_DBG_SDIO_SD_VPORT_NUM];
	u32 intr;
	int i;
	int ret;
	int num = 0;
	unsigned psn;
	struct sdio_deci_port *p;

	psn = func->psn;

	spin_lock(&sdio_deci_table_lock[psn]);
	for (i = 0; i < SCE_DBG_SDIO_SD_VPORT_NUM; i++) {

		if (sdio_deci_table[psn][i])
			port[num++] = sdio_deci_table[psn][i];
	}
	spin_unlock(&sdio_deci_table_lock[psn]);

	for (i = 0; i < num; i++) {

		p = port[i];
		BUG_ON(p->func != func);

		intr = sdio_deci_read_intr(p);
		if (intr) {

			while (intr & SCE_DBG_SDIO_RX_INTR_MASK) {

				spin_lock(&p->rx_lock);
				if (p->r_wake_flag &
				    SCE_DBG_SDIO_WAKE_FLAG_BUFF_FULL) {

					wake_up(&p->r_wq);
					spin_unlock(&p->rx_lock);
					break;
				}
				spin_unlock(&p->rx_lock);

				ret = sdio_deci_handle_rx_irq(p, intr);
				if (ret < 0) {
					err_msg(p, "handle rx intr error:%d\n",
						ret);
					wake_up(&p->r_wq);
					break;
				}
				intr = sdio_deci_read_intr(p);
			}

			while (intr & SCE_DBG_SDIO_TX_INTR_MASK) {

				ret = sdio_deci_handle_tx_irq(p, intr);
				if (ret < 0) {
					err_msg(p, "handle tx intr error:%d\n",
						ret);
					wake_up_interruptible(&p->w_wq);
					break;
				}
				intr = sdio_deci_read_intr(p);
			}
		}
	}
}

/*
 *
 * This function kicks a tx transaction.
 *
 * If the card responds to the transaction immediatly, this function
 * continues the transaction.
 *
 */
static int sdio_deci_start_tx(struct sdio_deci_port *port, u32 count)
{
	u32 tx_intr;
	int ret = 0;

	sdio_claim_host(port->func);

	ret = sdio_deci_start_next_tx(port, SCE_DBG_SDIO_TX_MAIL_FIRST);
	if (ret <= 0) {
		/*
		 * no data or error happened.
		 */

		sdio_release_host(port->func);
		return ret;
	}

	/*
	 * Check the response(tx interrupt) from the card
	 */
	tx_intr = sdio_deci_read_intr(port) & SCE_DBG_SDIO_TX_INTR_MASK;
	if (tx_intr == 0) {
		dbg_msg(port, "No tx ready or done\n");
		sdio_release_host(port->func);
		return 0;
	}

	/*
	 * Clear tx interrupt bits
	 */
	ret = sdio_deci_clear_intr(port, tx_intr);
	if (ret) {
		err_msg(port, "clear tx intr error:%d\n", ret);
		sdio_release_host(port->func);
		return ret;
	}

	/*
	 * If the tx transaction has completed in sdio_deci_send_tx_request(),
	 * this function return here.
	 */
	if (port->tx_state == SCE_DBG_SDIO_TX_PORT_STATE_TRANS &&
	    tx_intr == SCE_DBG_SDIO_TX_INTR_DONE) {
		BUG_ON((port->tx_req.flags & SCE_DBG_SDIO_TX_FLAG_WITH_DATA)
		       == 0);

		dbg_msg(port, "tx completes at start()\n");
		sdio_deci_complete_tx(port);

		sdio_release_host(port->func);
		return count;
	}

	BUG_ON(tx_intr != SCE_DBG_SDIO_TX_INTR_READY);
	BUG_ON(port->tx_state != SCE_DBG_SDIO_TX_PORT_STATE_SETUP);

	/*
	 * Tx Transfer(normal) Step
	 *   write the data(payload) to the card.
	 *
	 */
	ret = sdio_deci_send_tx_data(port, port->tx_r_data);
	if (ret >= 0) {

		port->tx_state = SCE_DBG_SDIO_TX_PORT_STATE_TRANS;
		port->tx_r_size += port->tx_req_ack.size;
		port->tx_r_data += port->tx_req_ack.size;

	} else {
		sdio_release_host(port->func);
		return ret;
	}


	if (port->tx_req_ack.flags & SCE_DBG_SDIO_TX_FLAG_USE_FIFO) {

		/*
		 * After FIFO communication, we can skip the
		 * synchronization with the card by TX DONE mail.
		 *
		 * Do noting here.
		 */

	} else {

		/*
		 * Check the response(tx interrupt) from the card
		 */
		tx_intr = sdio_deci_read_intr(port) & SCE_DBG_SDIO_TX_INTR_MASK;
		if (tx_intr == 0) {
			sdio_release_host(port->func);
			dbg_msg(port, "No tx done\n");
			return 0;
		}

		/*
		 * Clear tx interrupt bits
		 */
		ret = sdio_deci_clear_intr(port, tx_intr);
		if (ret) {
			err_msg(port, "clear tx intr error:%d\n", ret);
			sdio_release_host(port->func);
			return ret;
		}

		BUG_ON(tx_intr != SCE_DBG_SDIO_TX_INTR_DONE);
		BUG_ON(port->tx_state != SCE_DBG_SDIO_TX_PORT_STATE_TRANS);
	}

	/*
	 * Tx Completion Step
	 *   complete the current tx transaction and starts the next one.
	 *
	 */
	sdio_deci_complete_tx(port);

	sdio_release_host(port->func);

	return count;
}

static int sdio_deci_open(struct inode *inode, struct file *fp)
{
	struct sdio_deci_context *ctx;
	struct sdio_deci_port *port = NULL;
	unsigned index;
	u32 minor;
	unsigned psn;
	unsigned ch;

	BUG_ON(MAJOR(inode->i_rdev) != SCE_SDIO_DECI_MAJOR);
	minor = MINOR(inode->i_rdev);

	psn = (minor >> 4) & 0xF;
	ch = minor & 0xF;

	for (index = 0; index < SCE_DBG_SDIO_SD_VPORT_NUM; index++) {

		port = sdio_deci_port_get(psn, index);
		if (port) {

			if (port->func) {
				if (port->psn == psn && port->ch == ch)
					break;
			}
			sdio_deci_port_put(port);
			port = NULL;
		}
	}
	if (!port)
		return -ENODEV;

	mutex_lock(&port->func_lock);
	if (!port->func) {
		mutex_unlock(&port->func_lock);
		sdio_deci_port_put(port);
		err_msg(port, "sdio_deci: open() no deci func\n");
		return -ENODEV;
	}

	if (port->num_of_users >= SCE_DBG_SDIO_MAX_USER_NUM) {
		err_msg(port, "sdio_deci : open() busy\n");
		mutex_unlock(&port->func_lock);
		sdio_deci_port_put(port);
		return -EBUSY;
	}

	if (fp->private_data == NULL) {
		ctx = (struct sdio_deci_context *)
			kzalloc(sizeof(struct sdio_deci_context), GFP_KERNEL);
		if (!ctx) {
			err_msg(port, "sdio_deci : open() memory shortage\n");
			mutex_unlock(&port->func_lock);
			sdio_deci_port_put(port);
			return -ENOMEM;
		}

	} else {
		err_msg(port, "sdio_deci: open() private_data is not NULL\n");
		mutex_unlock(&port->func_lock);
		sdio_deci_port_put(port);
		return -EBUSY;
	}

	port->num_of_users++;
	ctx->rx_buff = NULL;
	ctx->port = port;
	fp->private_data = ctx;

	dbg_msg(port, "open()\n");

	mutex_unlock(&port->func_lock);

	return 0;
}

static int sdio_deci_close(struct inode *inode, struct file *fp)
{
	struct sdio_deci_context *ctx
		= (struct sdio_deci_context *)fp->private_data;
	struct sdio_deci_port *port = NULL;

	if (!ctx) {
		printk(KERN_ERR "[sce_sdio] close() no sdio_deci context\n");
		return -EFAULT;
	}

	dbg_msg(ctx->port, "close()\n");

	fp->private_data = NULL;

	port = ctx->port;

	mutex_lock(&port->func_lock);

	if (port->func)
		port->num_of_users--;

	port->r_wake_flag = 0;

	mutex_unlock(&port->func_lock);

	sdio_deci_port_put(port);
	kfree(ctx);

	return 0;
}


static int sdio_deci_read(struct file *fp, char __user *buf,
			  size_t count, loff_t *ppos)
{
	struct sdio_deci_context *ctx
		= (struct sdio_deci_context *)fp->private_data;
	struct sdio_deci_port *port = NULL;
	loff_t pos;
	int new_rx_space = 0;

	if (!ctx) {
		printk(KERN_ERR "[sce_sdio] read() no sdio_deci context\n");
		return -EFAULT;
	}

	if (count > SCE_DBG_SDIO_RX_BUFF_SIZE) {
		err_msg(ctx->port, "read(). size error. size:%d\n", count);
		return -EFAULT;
	}

	if (!ctx->port->func)
		return -ENODEV;

	port = ctx->port;

	if (port->pos > SCE_DBG_SDIO_RX_BUFF_SIZE)
		return -EFAULT;

	dbg_msg(port, "read count:%d pos:%lld r_data_size:%lld wake:0x%x\n",
		count, port->pos, port->r_data_size, port->r_wake_flag);

	spin_lock(&port->rx_lock);

	if (port->pos >= port->r_data_size) {

		dbg_msg(port, "2 read count:%d pos:%lld r_data_size:%lld"
			"wake:0x%x\n",
			count, port->pos, port->r_data_size, port->r_wake_flag);

		if (port->rx_r_ptr == SCE_DBG_SDIO_RX_BUFF_R_INIT_PTR) {
			if (port->rx_data_size[0] != 0)
				port->rx_r_ptr = 0;

		} else {

			if (port->r_data_size > 0) {

				port->rx_data_size[port->rx_r_ptr] = 0;
				port->rx_r_ptr++;
				if (port->rx_r_ptr >= SCE_DBG_SDIO_RX_BUFF_NUM)
					port->rx_r_ptr = 0;

				new_rx_space = 1;
			}

		}

		if (port->rx_r_ptr != SCE_DBG_SDIO_RX_BUFF_R_INIT_PTR &&
		    port->rx_data_size[port->rx_r_ptr] != 0) {

			port->r_data_size = port->rx_data_size[port->rx_r_ptr];
			ctx->rx_buff = port->rx_buff;
			ctx->rx_buff +=
				port->rx_r_ptr * SCE_DBG_SDIO_RX_BUFF_SIZE;
			dbg_msg(port, "#1 w:%d r %d w_size:%d r_size:%d\n",
				port->rx_w_ptr, port->rx_r_ptr,
				port->rx_data_size[port->rx_w_ptr],
				port->rx_data_size[port->rx_r_ptr]);

		} else {
			port->r_data_size = 0;
			port->r_wake_flag = 0;
			dbg_msg(port, "#2 w:%d r %d w_size:%d r_size:%d\n",
				port->rx_w_ptr, port->rx_r_ptr,
				port->rx_data_size[port->rx_w_ptr],
				port->rx_data_size[port->rx_r_ptr]);
		}

		port->pos = 0;
	}

	if (ctx->rx_buff == NULL || port->r_data_size == 0) {
		spin_unlock(&port->rx_lock);
		return 0;
	}

	if (count > (port->r_data_size - port->pos)) {
		count = (port->r_data_size - port->pos);
		dbg_msg(port, "read : count too big. %d\n", count);
	}

	pos = port->pos;
	port->pos += count;
	spin_unlock(&port->rx_lock);

	if (copy_to_user(buf, (ctx->rx_buff + pos), count)) {
		err_msg(ctx->port, "read(). copy to user error\n");
		port->r_data_size = 0;
		port->pos = 0;
		return -EFAULT;
	}

	if (new_rx_space) {
		mutex_lock(&port->func_lock);
		if (port->func)
			sdio_deci_handle_pending_rx_irq(port);
		mutex_unlock(&port->func_lock);
	}

	dbg_msg(port, "read done count:%d\n", count);
	return count;
}

static int sdio_deci_write(struct file *fp, const char __user *buf,
			   size_t count, loff_t *ppos)
{
	struct sdio_deci_context *ctx
		= (struct sdio_deci_context *)fp->private_data;
	struct sdio_deci_port *port = NULL;
	u8 *buff;
	int ret;

	if (!ctx) {
		printk(KERN_ERR "[sce_sdio] write() no sdio_deci context\n");
		return -EFAULT;
	}

	if (count > SCE_DBG_SDIO_TX_BUFF_SIZE) {
		err_msg(ctx->port, "write(). size error. size:%d\n", count);
		return -EFAULT;
	}

	port = ctx->port;

	mutex_lock(&port->func_lock);

	if (!port->func) {
		mutex_unlock(&port->func_lock);
		return -ENODEV;
	}

	spin_lock(&port->tx_lock);

	if (port->tx_data_size[port->tx_w_ptr] != 0) {
		/* tx buffer is full */
		dbg_msg(port, "tx buff full! w_ptr:%d r_ptr:%d\n",
			 port->tx_w_ptr, port->tx_r_ptr);

		if (fp->f_flags & O_NONBLOCK) {
			spin_unlock(&port->tx_lock);
			return -EAGAIN;
		}

		port->w_waiting = 1;
		spin_unlock(&port->tx_lock);

		/*
		 * wait here
		 */
		mutex_unlock(&port->func_lock);

		dbg_msg(port, "tx #### before write wait. flag:0x%x\n",
			port->w_wake_flag);

		wait_event_interruptible(port->w_wq, port->w_wake_flag);

		dbg_msg(port, "tx #### after write wait. flag:0x%x\n",
			port->w_wake_flag);

		mutex_lock(&port->func_lock);
		if (!port->func) {
			mutex_unlock(&port->func_lock);
			return -ENODEV;
		}

		spin_lock(&port->tx_lock);

		if (port->w_wake_flag != SCE_DBG_SDIO_WAKE_FLAG_TX_DONE) {
			spin_unlock(&port->tx_lock);
			mutex_unlock(&port->func_lock);
			return -ENODEV;
		}
	}
	port->w_wake_flag = 0;
	buff = port->tx_buff;
	buff += port->tx_w_ptr * SCE_DBG_SDIO_TX_BUFF_SIZE;

	spin_unlock(&port->tx_lock);

	if (copy_from_user(buff, buf, count)) {
		err_msg(port, "write(). copy from user error\n");
		mutex_unlock(&port->func_lock);
		return -EFAULT;
	}

	spin_lock(&port->tx_lock);

	port->tx_data_size[port->tx_w_ptr] = count;

	spin_unlock(&port->tx_lock);

	dbg_msg(port, "tx w:%d r:%d w_size:%d r_size:%d\n",
		port->tx_w_ptr, port->tx_r_ptr,
		port->tx_data_size[port->tx_w_ptr],
		port->tx_data_size[port->tx_r_ptr]);

	port->tx_w_ptr++;
	if (port->tx_w_ptr >= SCE_DBG_SDIO_TX_BUFF_NUM)
		port->tx_w_ptr = 0;

	ret = sdio_deci_start_tx(port, count);
	if (ret == 0) {
		/*
		 * ret == 0 is treated as SUCCESS, because the write request
		 * is queued successfully even if it has not been executed
		 * immediately.
		 */
		ret = count;
	}

	mutex_unlock(&port->func_lock);

	return ret;
}


static unsigned int sdio_deci_poll(struct file *fp,
				   struct poll_table_struct *tbl)
{
	struct sdio_deci_context *ctx
		= (struct sdio_deci_context *)fp->private_data;
	unsigned int mask = 0;
	struct sdio_deci_port *port = NULL;

	if (!ctx) {
		printk(KERN_ERR "[sce_sdio] poll() no sdio_deci context\n");
		return POLLERR;
	}

	if (!ctx->port->func)
		return POLLERR;

	port = ctx->port;

	dbg_msg(port, "poll\n");

	poll_wait(fp, &port->r_wq, tbl);
	poll_wait(fp, &port->w_wq, tbl);

	if ((port->r_wake_flag & SCE_DBG_SDIO_WAKE_FLAG_ERROR) ||
	    (port->w_wake_flag & SCE_DBG_SDIO_WAKE_FLAG_ERROR) ||
	    !port->func) {
		dbg_msg(port, "poll error\n");
		return POLLERR;
	}

	if ((port->pos < port->r_data_size) ||
	    (port->r_wake_flag & SCE_DBG_SDIO_WAKE_FLAG_NEW_DATA) ||
	    (port->r_wake_flag & SCE_DBG_SDIO_WAKE_FLAG_BUFF_FULL))
		mask |= (POLLIN | POLLRDNORM);

	if ((port->tx_data_size[port->tx_w_ptr] == 0) ||
	    (port->w_wake_flag & SCE_DBG_SDIO_WAKE_FLAG_TX_DONE))
		mask |= (POLLOUT | POLLWRNORM);

	dbg_msg(port, "poll\n");

	return mask;
}

static struct file_operations sdio_deci_fops = {
	.owner   = THIS_MODULE,
	.read    = sdio_deci_read,
	.write   = sdio_deci_write,
	.poll    = sdio_deci_poll,
	.open    = sdio_deci_open,
	.release = sdio_deci_close,
};

static int create_port(struct sdio_func *func, u16 version)
{
	struct sdio_deci_port *vport[SCE_DBG_SDIO_SD_VPORT_NUM];
	unsigned int i, j;
	int ret;

	BUG_ON(func->psn >= 2);

	for (i = 0; i < SCE_DBG_SDIO_SD_VPORT_NUM; i++) {

		vport[i] = kzalloc(sizeof(struct sdio_deci_port),
				   GFP_KERNEL);
		if (!vport[i]) {
			for (j = 0; j < i; j++)
				kfree(vport[j]);
			return -ENOMEM;
		}

		vport[i]->version = version;
		vport[i]->ch = i;
	}

	for (i = 0; i < SCE_DBG_SDIO_SD_VPORT_NUM; i++) {

		ret = sdio_deci_add_port(vport[i], func);
		if (ret) {
			printk(KERN_ERR "[sce_sdio] add_port error:0x%x\n",
			       ret);
			for (j = 0; j < i; j++)
				sdio_deci_port_remove(vport[j]);
			kfree(vport[i]);
			return ret;
		}

		info_msg(vport[i], "%s\n", __FUNCTION__);
	}

	sdio_claim_host(func);

	sdio_set_drvdata(func, vport[0]);

	sdio_enable_func(func);

	ret = sdio_claim_irq(func, sdio_deci_irq);
	if (ret) {
		printk(KERN_ERR "[sce_sdio] probe claim_irq error:%d\n", ret);
		sdio_disable_func(func);
		sdio_release_host(func);
		for (i = 0; i < SCE_DBG_SDIO_SD_VPORT_NUM; i++)
			sdio_deci_port_remove(vport[i]);

		return ret;
	}

	sdio_release_host(func);

	return ret;
}

static void delete_port(struct sdio_func *func)
{
	struct sdio_deci_port *vport[SCE_DBG_SDIO_SD_VPORT_NUM];
	int i, j;
	unsigned psn;

	sdio_claim_host(func);

	psn = func->psn;
	j = 0;
	spin_lock(&sdio_deci_table_lock[psn]);
	for (i = 0; i < SCE_DBG_SDIO_SD_VPORT_NUM; i++) {
		if (sdio_deci_table[psn][i]) {
			vport[j] = sdio_deci_table[psn][i];
			j++;
		}
	}
	spin_unlock(&sdio_deci_table_lock[psn]);

	sdio_release_host(func);

	for (j = 0; j < SCE_DBG_SDIO_SD_VPORT_NUM; j++)
		sdio_deci_port_remove(vport[j]);


	return;
}

#define SCE_DBG_SDIO_VERSION_TUPLE_ID 0x80
static u16 sdio_deci_get_version(struct sdio_func *func)
{
	struct sdio_func_tuple *tpl;
	u16 version = 0;

	sdio_claim_host(func);

	tpl = func->tuples;
	while (tpl) {
		if (tpl->code == SCE_DBG_SDIO_VERSION_TUPLE_ID) {
			version = tpl->data[1];
			version = (version << 8) + tpl->data[0];
			break;
		}
		tpl = tpl->next;
	}

	sdio_release_host(func);

	return version;
}

static int sdio_deci_probe(struct sdio_func *func,
			   const struct sdio_device_id *id)
{
	int ret;
	u16 version = 0;

	BUG_ON(func->psn > SCE_DBG_SDIO_MAX_SERIAL_NUMBER);

	version = sdio_deci_get_version(func);
	BUG_ON(version < SCE_DBG_SDIO_TARGET_DRIVER_VERSION_101);

	sdio_claim_host(func);

	printk(KERN_INFO "[sce_sdio] probe v:0x%x d:0x%x serial:%d ver:0x%x\n",
	       func->vendor, func->device, func->psn, version);

	if (func->psn >= SCE_DBG_SDIO_PORT_NUM) {
		printk(KERN_ERR "[sce_sdio] Invalid serial number:%d(0x%x)\n",
		       func->psn, func->psn);
		printk(KERN_ERR "[sce_sdio] Can't handle this sdio device\n");

		sdio_release_host(func);
		return -EINVAL;
	}

	sdio_enable_func(func);

	sdio_writel(func,
		    SCE_DBG_SDIO_MY_DRIVER_VERSION,
		    SCE_DBG_SDIO_SD_WORK_MEMORY_TX_BASE, &ret);
	if (ret < 0)
		printk(KERN_ERR "[sce_sdio] write sdio driver version err:%d\n",
		       ret);

	sdio_disable_func(func);
	sdio_release_host(func);

	ret = create_port(func, version);

	printk(KERN_DEBUG "[sce_sdio] %s %d end\n", __FUNCTION__, __LINE__);

	return ret;
}

static void sdio_deci_remove(struct sdio_func *func)
{
	u16 version = 0;

	BUG_ON(func->psn > SCE_DBG_SDIO_MAX_SERIAL_NUMBER);

	version = sdio_deci_get_version(func);
	BUG_ON(version < SCE_DBG_SDIO_TARGET_DRIVER_VERSION_101);

	sdio_claim_host(func);

	printk(KERN_INFO "[sce_sdio] remove v:0x%x d:0x%x serial:%d ver:0x%x\n",
	       func->vendor, func->device, func->psn, version);

	sdio_disable_func(func);
	sdio_release_irq(func);

	sdio_release_host(func);

	delete_port(func);

	printk(KERN_INFO "[sce_sdio] %s %d end\n", __FUNCTION__, __LINE__);

	return;
}

static const struct sdio_device_id sdio_deci_ids[] = {
	{ .vendor = SDIO_ANY_ID, .device = SDIO_ANY_ID, .class = SDIO_ANY_ID},
	{ /* end: all zeroes */			},
};

MODULE_DEVICE_TABLE(sdio, sdio_deci_ids);

static struct sdio_driver sdio_deci_driver = {
	.probe		= sdio_deci_probe,
	.remove		= sdio_deci_remove,
	.name		= "sdio_deci",
	.id_table	= sdio_deci_ids,
};

static int sdio_deci_init(void)
{
	int result = 0;
	int index;

	printk(KERN_INFO "[sce_sdio] driver version:0x%x\n",
	       SCE_DBG_SDIO_MY_DRIVER_VERSION);

	spin_lock_init(&sdio_deci_table_lock[0]);
	spin_lock_init(&sdio_deci_table_lock[1]);

	for (index = 0; index < SCE_DBG_SDIO_SD_VPORT_NUM; index++) {
		sdio_deci_table[0][index] = NULL;
		sdio_deci_table[1][index] = NULL;
	}

	result = register_chrdev(SCE_SDIO_DECI_MAJOR, "sce_sdio",
				 &sdio_deci_fops);
	if (result)
		printk(KERN_ERR "[sce_sdio] failed to register chrdev(%d)\n",
		       result);

	result = sdio_register_driver(&sdio_deci_driver);
	if (result)
		printk(KERN_ERR "[sce_sdio] failed to register driver(%d)\n",
		       result);

	return result;
}

static void sdio_deci_exit(void)
{
	sdio_unregister_driver(&sdio_deci_driver);

	unregister_chrdev(SCE_SDIO_DECI_MAJOR, "sdio_deci");

	printk(KERN_INFO "[sce_sdio] driver exit\n");
}

module_init(sdio_deci_init);
module_exit(sdio_deci_exit);

MODULE_LICENSE("GPL");
