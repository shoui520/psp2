/*
 *  gpio driver
 *
 *  Copyright (C) 2013 Sony Computer Entertainment Inc.
 *  Copyright 2013 Sony Corp.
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
#include <linux/fs.h>
#include <linux/delay.h>
#include <linux/device.h>
#include <linux/io.h>
#include <linux/irq.h>
#include <linux/proc_fs.h>
#include <linux/interrupt.h>
#include <linux/miscdevice.h>

#include <asm/arch/gpio.h>
#include <asm/arch/spi.h>
#include <asm/arch/smu.h>
#include <asm/arch/pmu.h>

#include "gpio_grover.h"
#include "gpio_read_handler.h"
#include "gpio_write_handler.h"
#include "gpio_pin.h"
#include "spi.h"

#define SCE_GPIO_DRIVER_AUTHOR    "SCEI"
#define SCE_GPIO_DRIVER_DESC    "GPIO Driver"
#define SCE_GPIO_DRIVER_LICENSE    "GPL"

#define SCE_GPIO_DRIVER_PROC_SUBDIR "sce_gpio"
#define SCE_GPIO_DRIVER_IRQ_NAME    "sce_gpio"

#define SCE_GPIO_DRIVER_VERSION      0x00000100U

#define SCE_GPIO_MISCDEV_MINOR 251

#define GROVER_BOARD_ID_MAX 16

#define SCE_SPI_READ_MAX  16
#define SCE_SPI_WRITE_MAX 16

struct gpio_irq_t {
    int func;
    int type;
};

static struct gpio_irq_t gpio_irq[] = {
#ifdef F0025_F0026_IRQ
    { GPIO_F0025, IRQ_TYPE_EDGE_RISING },
    { GPIO_F0026, IRQ_TYPE_EDGE_RISING },
#endif /* F0025_F0026_IRQ */
    { GPIO_F0006, IRQ_TYPE_EDGE_BOTH   },
    { -1,         0                    }
};

#ifdef SPI_STATE_LOG
#define printk_spi_state printk
#else  /* SPI_STATE_LOG */
#define printk_spi_state(x, ...)
#endif /* SPI_STATE_LOG */

#ifdef SPI_READ_LOG
#define printk_spi_read printk
#else  /* SPI_READ_LOG */
#define printk_spi_read(x, ...)
#endif /* SPI_READ_LOG */

#ifdef SPI_WRITE_LOG
#define printk_spi_write printk
#else  /* SPI_WRITE_LOG */
#define printk_spi_write(x, ...)
#endif /* SPI_WRITE_LOG */

#ifdef SHOW_GPIO_PINSEL_VALUE
#define printk_chg_pinsel printk
#else  /* SHOW_GPIO_PINSEL_VALUE */
#define printk_chg_pinsel(x, ...)
#endif /* SHOW_GPIO_PINSEL_VALUE */


int g_board_id = -1;
int g_initialized;

static struct proc_dir_entry *s_gpio_proc_subdir_entry;
static struct fasync_struct  *s_gpio_fasync;

static unsigned char s_spi_read_data[SCE_SPI_READ_MAX];
static unsigned int  s_spi_read_size;

static int gpio_misc_open(struct inode *a_inode, struct file *a_file);
static int gpio_misc_release(struct inode *a_inode, struct file *a_file);
static int gpio_misc_ioctl(struct inode *a_inode,
			   struct file  *a_file,
			   unsigned int  a_cmd,
			   unsigned long a_arg);
static int gpio_misc_fasync(int a_fd, struct file *a_file, int a_on);
static void gpio_tasklet(unsigned long a_arg);

static irqreturn_t gpio_irq_handler(int a_irq, void *a_dev_id);

static DECLARE_TASKLET(gpio_tasklet_data,
		       gpio_tasklet,
		       (unsigned long)&s_gpio_fasync);

static struct file_operations s_gpio_fops = {
owner:   THIS_MODULE,
open:    gpio_misc_open,
release: gpio_misc_release,
ioctl:   gpio_misc_ioctl,
fasync:  gpio_misc_fasync
};

static struct miscdevice s_gpio_miscdev = {
    SCE_GPIO_MISCDEV_MINOR,
    "gpio",
    &s_gpio_fops
};

static int gpio_misc_open(struct inode *a_inode, struct file *a_file)
{
    return 0;
}

static int gpio_misc_release(struct inode *a_inode, struct file *a_file)
{
    if (a_file->f_flags & FASYNC) gpio_misc_fasync(-1, a_file, 0);
    return 0;
}

static int gpio_misc_ioctl(struct inode *a_inode,
			   struct file  *a_file,
			   unsigned int  a_cmd,
			   unsigned long a_arg)
{
    return 0;
}

static int gpio_misc_fasync(int fd, struct file *a_file, int a_on)
{
    return fasync_helper(fd, a_file, a_on, &s_gpio_fasync);
}

static void gpio_tasklet(unsigned long a_arg)
{
    kill_fasync(&s_gpio_fasync, SIGIO, POLL_IN);
}

static irqreturn_t gpio_irq_handler(int a_irq, void *a_dev_id)
{
    tasklet_schedule(&gpio_tasklet_data);
    return IRQ_HANDLED;
}

static inline struct proc_dir_entry *
create_proc_write_entry(const char	    *name,
			mode_t		 mode,
			struct proc_dir_entry *base,
			write_proc_t	  *write_proc,
			void		  *data)
{
    struct proc_dir_entry *res = create_proc_entry(name, mode, base);
    if (res) {
	res->write_proc = write_proc;
	res->data = data;
    }
    return res;
}

static inline struct proc_dir_entry *
create_proc_readwrite_entry(const char	    *name,
			    mode_t		 mode,
			    struct proc_dir_entry *base,
			    read_proc_t	   *read_proc,
			    write_proc_t	  *write_proc,
			    void		  *data)
{
    struct proc_dir_entry *res = create_proc_entry(name, mode, base);
    if (res) {
	res->read_proc  = read_proc;
	res->write_proc = write_proc;
	res->data = data;
    }
    return res;
}

static void gpio_misc_deregister(void)
{
    misc_deregister(&s_gpio_miscdev);
}

static int gpio_request_irq(int a_gpio_pin, int a_gpio_type)
{
    int result = 0;
    set_irq_type(gpio_to_irq(a_gpio_pin), a_gpio_type);
    result = request_irq(gpio_to_irq(a_gpio_pin),
			 gpio_irq_handler,
			 0,
			 SCE_GPIO_DRIVER_IRQ_NAME,
			 NULL);
    return result;
}

static void gpio_free_irq(void)
{
    struct gpio_irq_t *p = &gpio_irq[0];

    while (p->func != -1) {
	free_irq(gpio_to_irq(gpio_pin(p->func)), NULL);
	++p;
    }
}

void spi0_init(void)
{
    mp200_pmu_clkctrl_off(MP200_CLKCTRL_SP0SCLK);
    mp200_pmu_clkctrl_off(MP200_CLKCTRL_SP0PCLK);

    mp200_pmu_open_clockgate(MP200_CLOCKGATE_SP0_PCLK);
    mp200_pmu_open_clockgate(MP200_CLOCKGATE_SP0_SCLK);

    mp200_pmu_unreset_device(MP200_RESETDEVICE_SP0);
    mp200_pmu_clkctrl_on(MP200_CLKCTRL_SP0PCLK);
    mp200_pmu_clkctrl_on(MP200_CLKCTRL_SP0SCLK);
}

void spi0_final(void)
{
    mp200_pmu_clkctrl_off(MP200_CLKCTRL_SP0SCLK);
    mp200_pmu_clkctrl_off(MP200_CLKCTRL_SP0PCLK);

    mp200_pmu_reset_device(MP200_RESETDEVICE_SP0);

    mp200_pmu_close_clockgate(MP200_CLOCKGATE_SP0_SCLK);
    mp200_pmu_close_clockgate(MP200_CLOCKGATE_SP0_PCLK);
}

void spi0_device_init(void)
{
    unsigned int sp0_pol;

    enum {
	sp0_clk_div_256 = 0x000000f4
    };
    enum {
	sp0_nb_a    = 7,
	sp0_cs_sela = 1
    };
    enum {
	sp0_cs1_pol = 0x3
    };
    enum {
	sp0_rst_delay_usec = 5
    };

    outl(sp0_clk_div_256, SMU_DIVSP0SCLK);

    outl((sp0_nb_a << SPx_MODE_NB_A_BIT) |
	 (sp0_cs_sela << SPx_MODE_CS_SELA_BIT),
	 IO_ADDRESS(SP0_BASE | SPx_MODE));
    outl(0x00000000, IO_ADDRESS(SP0_BASE | SPx_TIECS));

    sp0_pol = inl(IO_ADDRESS(SP0_BASE | SPx_POL));
    outl((sp0_pol & ~((unsigned int)0xf << sp0_cs1_pol)) |
	 (sp0_cs1_pol << SPx_POL_CS1_BIT),
	 IO_ADDRESS(SP0_BASE | SPx_POL));
    {
	unsigned int spx_control = inl(IO_ADDRESS(SP0_BASE | SPx_CONTROL));
	outl(spx_control | SPx_CONTROL_RST,
	     IO_ADDRESS(SP0_BASE | SPx_CONTROL));

	udelay(sp0_rst_delay_usec);

	spx_control = inl(IO_ADDRESS(SP0_BASE | SPx_CONTROL));
	outl(spx_control & ~SPx_CONTROL_RST,
	     IO_ADDRESS(SP0_BASE | SPx_CONTROL));
    }
}

void spi0_write(unsigned char *a_data, int a_size)
{
    int i;
    unsigned int data = 0;

    udelay(120);

    spi0_device_init();

    for (i = 0; i < a_size - 1; ++i) {
	data = (i != a_size - 1) ? *(a_data + i) : 0;

	outl(data, IO_ADDRESS(SP0_BASE | SPx_TX_DATA));
	printk_spi_state("%08x\n",
			 inl(IO_ADDRESS(SP0_BASE | SPx_CONTROL)));
	printk_spi_state("data: %08x\n", data);
	    outl(SPx_CONTROL_WRT | SPx_CONTROL_START,
	     IO_ADDRESS(SP0_BASE | SPx_CONTROL));
	printk_spi_state("%08x\n",
			 inl(IO_ADDRESS(SP0_BASE | SPx_CONTROL)));
	while ((inl(IO_ADDRESS(SP0_BASE | SPx_CONTROL)) & SPx_CONTROL_START)
	       != 0) {
	    printk_spi_state("%x ",
			     inl(IO_ADDRESS(SP0_BASE | SPx_CONTROL)));
	    udelay(1);
	}
	printk_spi_state("%08x\n",
			 inl(IO_ADDRESS(SP0_BASE | SPx_CONTROL)));
	udelay(20);
    }

    outl(SPx_CONTROL_RD | SPx_CONTROL_START,
	 IO_ADDRESS(SP0_BASE | SPx_CONTROL));

    while ((inl(IO_ADDRESS(SP0_BASE | SPx_CONTROL)) & SPx_CONTROL_RX_EMP)
	   != 0) udelay(10);
    udelay(4);
}

int spi0_read(unsigned char *a_data,
	      unsigned int   a_write_size,
	      unsigned int   a_read_size)
{
    int i;
    unsigned int data = 0;

    udelay(120);
    spi0_device_init();

    for (i = 0; i < a_write_size; ++i) {
	data = a_data[i];
	outl(data, IO_ADDRESS(SP0_BASE | SPx_TX_DATA));

	outl((1 << 3) | (1 << 0), IO_ADDRESS(SP0_BASE | SPx_CONTROL));
	while ((inl(IO_ADDRESS(SP0_BASE | SPx_CONTROL)) & 1) != 0) udelay(1);
	udelay(20);
    }

    for (i = a_write_size; i < a_write_size + a_read_size; ++i) {
	 outl((1 << 2) | (1 << 0), IO_ADDRESS(SP0_BASE | SPx_CONTROL));
	while ((inl(IO_ADDRESS(SP0_BASE | SPx_CONTROL)) &
		((1 << 6)|(1 << 0))) != 0) udelay(10);
	*(a_data + i) = inl(IO_ADDRESS(SP0_BASE | SPx_RX_DATA));
    }
    udelay(4);
    return (a_write_size + a_read_size);
}

int gpio_write_handler_F0030(struct file       *a_file,
			     const char __user *a_buffer,
			     unsigned long      a_count,
			     void	      *a_data)
{
    int i;
    int size = a_count;

    if (a_count < 3) return -1;
    if (a_count > SCE_SPI_READ_MAX) size = SCE_SPI_READ_MAX;
    memcpy(s_spi_read_data, a_buffer, a_count);

    sce_gpio_set_value(gpio_pin(GPIO_F0019), 0);
    {
	while (sce_gpio_get_value(gpio_pin(GPIO_F0018) == 1)) udelay(1);
	s_spi_read_size = spi0_read(s_spi_read_data, size, a_buffer[2] + 1);
    }
    sce_gpio_set_value(gpio_pin(GPIO_F0019), 1);

    for (i = 0; i < size; ++i) printk_spi_read
				   (KERN_DEBUG "%02x ", s_spi_read_data[i]);
    printk_spi_read(KERN_DEBUG "\n");
    return a_count;
}
int gpio_read_handler_F0030(char  *a_buf,
			    char **a_start,
			    off_t  a_offset,
			    int    a_count,
			    int   *a_eof,
			    void  *a_data)
{
    int size = (a_count > s_spi_read_size) ? s_spi_read_size : a_count;
    memcpy(a_buf, s_spi_read_data, size);
    s_spi_read_size = 0;
    return size;
}
int gpio_write_handler_F0031(struct file       *a_file,
			     const char __user *a_buffer,
			     unsigned long      a_count,
			     void	      *a_data)
{
    enum {
	max_write_size = 32
    };
    int i;
    int size = a_count;
    unsigned char buf[32];

    if (a_count > SCE_SPI_WRITE_MAX) size = SCE_SPI_WRITE_MAX;
    memcpy(buf, a_buffer, a_count);

    printk_spi_write("%s(%d): ", __FUNCTION__, __LINE__);
    for (i = 0; i < size; ++i) printk_spi_write("%02x ", buf[i]);
    printk_spi_write("\n");

#ifdef F0017_F0019
    sce_gpio_set_value(gpio_pin(GPIO_F0017), 1);
#endif /* F0017_F0019 */
    sce_gpio_set_value(gpio_pin(GPIO_F0019), 0);
    {
	while (sce_gpio_get_value(gpio_pin(GPIO_F0018) == 1)) udelay(1);
	spi0_write(buf, size);
    }
    sce_gpio_set_value(gpio_pin(GPIO_F0019), 1);
#ifdef F0017_F0019
    sce_gpio_set_value(gpio_pin(GPIO_F0017), 0);
#endif /* F0017_F0019 */

    printk_spi_write("%s(%d): ", __FUNCTION__, __LINE__);
    for (i = 0; i < size; ++i) printk_spi_write("%02x ", buf[i]);
    printk_spi_write("\n");

    return a_count;
}
#ifdef ENABLE_CHG_DRIVE

enum {
    chg_drive0_addr = 0xc0140400,
    chg_drive1_addr = 0xc0140404,
    chg_drive2_addr = 0xc0140408,
};

inline unsigned int get_hex_value(const char *a_buffer, int a_count)
{
    int i;
    char c;
    unsigned int result = 0;
    for (i = 0; i < a_count; ++i) {
	result = result << 4;
	c = *(a_buffer + i);
	if (('0' <= c) && (c <= '9')) {
	    result |= c - '0';
	} else if (('a' <= c) && (c <= 'f')) {
	    result |= c - 'a' + 0x0a;
	} else if (('A' <= c) && (c <= 'F')) {
	    result |= c - 'A' + 0x0a;
	}
    }
    return result;
}

int gpio_write_handler_F1000(struct file       *a_file,
			     const char __user *a_buffer,
			     unsigned long      a_count,
			     void	      *a_data)
{
    if (a_count < 8) return -1;
    outl(get_hex_value(a_buffer, 8), IO_ADDRESS(chg_drive0_addr));
    return a_count;
}
int gpio_read_handler_F1000(char  *a_buf,
			    char **a_start,
			    off_t  a_offset,
			    int    a_count,
			    int   *a_eof,
			    void  *a_data)
{
    int size;
    /* if (a_count < 9) return -1; */
    size = snprintf(a_buf, a_count, "%08x\n",
		    inl(IO_ADDRESS(chg_drive0_addr)));
    *a_eof = 1;
    return size;
}

int gpio_write_handler_F1001(struct file       *a_file,
			     const char __user *a_buffer,
			     unsigned long      a_count,
			     void	      *a_data)
{
    if (a_count < 8) return -1;
    outl(get_hex_value(a_buffer, 8), IO_ADDRESS(chg_drive1_addr));
    return a_count;
}
int gpio_read_handler_F1001(char  *a_buf,
			    char **a_start,
			    off_t  a_offset,
			    int    a_count,
			    int   *a_eof,
			    void  *a_data)
{
    int size;
    if (a_count < 9) return -1;
    size = snprintf(a_buf, a_count, "%08x\n",
		    inl(IO_ADDRESS(chg_drive1_addr)));
    *a_eof = 1;
    return size;
}
int gpio_write_handler_F1002(struct file       *a_file,
			     const char __user *a_buffer,
			     unsigned long      a_count,
			     void	      *a_data)
{
    if (a_count < 8) return -1;
    outl(get_hex_value(a_buffer, 8), IO_ADDRESS(chg_drive2_addr));
    return a_count;
}
int gpio_read_handler_F1002(char  *a_buf,
			    char **a_start,
			    off_t  a_offset,
			    int    a_count,
			    int   *a_eof,
			    void  *a_data)
{
    int size;
    if (a_count < 9) return -1;
    size = snprintf(a_buf, a_count, "%08x\n",
		    inl(IO_ADDRESS(chg_drive2_addr)));
    *a_eof = 1;
    return size;
}
#endif /* ENABLE_CHG_DRIVE */

static void gpio_remove_handler(void)
{
#define GPIO_PROC_REMOVE_HANDLER(name) \
    remove_proc_entry(#name, s_gpio_proc_subdir_entry)

    GPIO_PROC_REMOVE_HANDLER(F0001);
    GPIO_PROC_REMOVE_HANDLER(F0002);
    GPIO_PROC_REMOVE_HANDLER(F0003);
    GPIO_PROC_REMOVE_HANDLER(F0004);
    GPIO_PROC_REMOVE_HANDLER(F0005);
    GPIO_PROC_REMOVE_HANDLER(F0019);
    GPIO_PROC_REMOVE_HANDLER(F0029);
    GPIO_PROC_REMOVE_HANDLER(F002a);
    GPIO_PROC_REMOVE_HANDLER(F0028);
    GPIO_PROC_REMOVE_HANDLER(F0006);
    GPIO_PROC_REMOVE_HANDLER(F0007);

    GPIO_PROC_REMOVE_HANDLER(F0014);
    GPIO_PROC_REMOVE_HANDLER(F0015);
    GPIO_PROC_REMOVE_HANDLER(F0016);
    GPIO_PROC_REMOVE_HANDLER(F0017);
    GPIO_PROC_REMOVE_HANDLER(F001a);
    GPIO_PROC_REMOVE_HANDLER(F0018);
    GPIO_PROC_REMOVE_HANDLER(F001b);
    GPIO_PROC_REMOVE_HANDLER(F001c);
    GPIO_PROC_REMOVE_HANDLER(F001d);
    GPIO_PROC_REMOVE_HANDLER(F001e);
    GPIO_PROC_REMOVE_HANDLER(F001f);
    GPIO_PROC_REMOVE_HANDLER(F0020);
    GPIO_PROC_REMOVE_HANDLER(F0021);
    GPIO_PROC_REMOVE_HANDLER(F0022);
    GPIO_PROC_REMOVE_HANDLER(F0023);
    GPIO_PROC_REMOVE_HANDLER(F0024);

#if 1
    GPIO_PROC_REMOVE_HANDLER(F0025);
#endif

#ifdef ENABLE_CHG_DRIVE
    GPIO_PROC_REMOVE_HANDLER(F1000);
    GPIO_PROC_REMOVE_HANDLER(F1001);
    GPIO_PROC_REMOVE_HANDLER(F1002);
#endif /* ENABLE_CHG_DRIVE */

    GPIO_PROC_REMOVE_HANDLER(F0030);
    GPIO_PROC_REMOVE_HANDLER(F0031);

    GPIO_PROC_REMOVE_HANDLER(F0040);
    GPIO_PROC_REMOVE_HANDLER(F0041);
    GPIO_PROC_REMOVE_HANDLER(F0042);
    GPIO_PROC_REMOVE_HANDLER(F0043);
    GPIO_PROC_REMOVE_HANDLER(F0044);
    GPIO_PROC_REMOVE_HANDLER(F0045);
    GPIO_PROC_REMOVE_HANDLER(F0046);
}

static void __init gpio_cdev_setup(void)
{
    int result;
    int bid0, bid1, bid2, bid3;
    struct gpio_irq_t* p = &gpio_irq[0];

    bid0 = sce_gpio_get_value(GPIO_P52);
    bid1 = sce_gpio_get_value(GPIO_P53);
    bid2 = sce_gpio_get_value(GPIO_P55);
    bid3 = sce_gpio_get_value(GPIO_P56);

    g_board_id = (bid0 | (bid1 << 1) | (bid2 << 2) | (bid3 << 3));

    printk(KERN_INFO "[sce_gpio] board ID: %d\n", g_board_id);

    if ((unlikely(g_board_id < 0)) ||
	(unlikely(GROVER_BOARD_ID_MAX <= g_board_id))) return;

    s_gpio_proc_subdir_entry =
	proc_mkdir(SCE_GPIO_DRIVER_PROC_SUBDIR, NULL);

#define GPIO_PROC_REGISTER_READ_HANDLER(name) \
    create_proc_read_entry(#name, 0, s_gpio_proc_subdir_entry, \
			   gpio_read_handler_##name, NULL)

    GPIO_PROC_REGISTER_READ_HANDLER(F0001);
    GPIO_PROC_REGISTER_READ_HANDLER(F0002);
    GPIO_PROC_REGISTER_READ_HANDLER(F0003);
    GPIO_PROC_REGISTER_READ_HANDLER(F0004);
    GPIO_PROC_REGISTER_READ_HANDLER(F0005);
    GPIO_PROC_REGISTER_READ_HANDLER(F0029);
    GPIO_PROC_REGISTER_READ_HANDLER(F002a);
    GPIO_PROC_REGISTER_READ_HANDLER(F0028);
    GPIO_PROC_REGISTER_READ_HANDLER(F0018);
    GPIO_PROC_REGISTER_READ_HANDLER(F0025);
    GPIO_PROC_REGISTER_READ_HANDLER(F0006);
    GPIO_PROC_REGISTER_READ_HANDLER(F0007);

    GPIO_PROC_REGISTER_READ_HANDLER(F0040);
    GPIO_PROC_REGISTER_READ_HANDLER(F0041);

#define GPIO_PROC_REGISTER_WRITE_HANDLER(name) \
    create_proc_write_entry(#name, 0, s_gpio_proc_subdir_entry, \
			    gpio_write_handler_##name, NULL)

    GPIO_PROC_REGISTER_WRITE_HANDLER(F0014);
    GPIO_PROC_REGISTER_WRITE_HANDLER(F0015);
    GPIO_PROC_REGISTER_WRITE_HANDLER(F0016);
    GPIO_PROC_REGISTER_WRITE_HANDLER(F0017);
    GPIO_PROC_REGISTER_WRITE_HANDLER(F0019);
    GPIO_PROC_REGISTER_WRITE_HANDLER(F001a);
    GPIO_PROC_REGISTER_WRITE_HANDLER(F001b);
    GPIO_PROC_REGISTER_WRITE_HANDLER(F001c);
    GPIO_PROC_REGISTER_WRITE_HANDLER(F001d);
    GPIO_PROC_REGISTER_WRITE_HANDLER(F001e);
    GPIO_PROC_REGISTER_WRITE_HANDLER(F001f);
    GPIO_PROC_REGISTER_WRITE_HANDLER(F0020);
    GPIO_PROC_REGISTER_WRITE_HANDLER(F0021);
    GPIO_PROC_REGISTER_WRITE_HANDLER(F0022);
    GPIO_PROC_REGISTER_WRITE_HANDLER(F0023);
    GPIO_PROC_REGISTER_WRITE_HANDLER(F0024);

    GPIO_PROC_REGISTER_WRITE_HANDLER(F0031);

    GPIO_PROC_REGISTER_WRITE_HANDLER(F0042);
    GPIO_PROC_REGISTER_WRITE_HANDLER(F0043);
    GPIO_PROC_REGISTER_WRITE_HANDLER(F0044);
    GPIO_PROC_REGISTER_WRITE_HANDLER(F0045);

    GPIO_PROC_REGISTER_WRITE_HANDLER(F0046);

#define GPIO_PROC_REGISTER_READWRITE_HANDLER(name) \
    create_proc_readwrite_entry(#name, 0, s_gpio_proc_subdir_entry, \
			    gpio_read_handler_##name, \
			    gpio_write_handler_##name, NULL)

    GPIO_PROC_REGISTER_READWRITE_HANDLER(F0030);

#ifdef ENABLE_CHG_DRIVE
    GPIO_PROC_REGISTER_READWRITE_HANDLER(F1000);
    GPIO_PROC_REGISTER_READWRITE_HANDLER(F1001);
    GPIO_PROC_REGISTER_READWRITE_HANDLER(F1002);
#endif /* ENABLE_CHG_DRIVE */

    result = misc_register(&s_gpio_miscdev);
    if (result != 0) {
	printk(KERN_ERR "[sce_gpio] misc_register failed %d\n", result);
	gpio_remove_handler();
	return;
    }

    while (p->func != -1) {
	if (gpio_request_irq(gpio_pin(p->func), p->type) != 0) {
	    gpio_free_irq();
	    gpio_misc_deregister();
	    gpio_remove_handler();
	    return;
	}
	++p;
    }

    spi0_init();
    if ((g_board_id == board_02) || (g_board_id == board_03)) {
	enum {
	    chg_pinsel_g64_addr = 0xc0140210,
	    chg_pinsel_g80_addr = 0xc0140214,
	    gio_e1_hh_addr      = 0xc0050080,
	    gio_e0_hh_addr      = 0xc0050084,
	};
	enum {
	    gio_pinsel_g80_value = 0x05552800
	};

	unsigned int chg_pinsel_g64;
	unsigned int chg_pinsel_g80;

	chg_pinsel_g64 = inl(IO_ADDRESS(chg_pinsel_g64_addr));
	printk_chg_pinsel("CHG_PINSEL_G64: %08x\n",
			  inl(IO_ADDRESS(chg_pinsel_g64_addr)));
	chg_pinsel_g80 = inl(IO_ADDRESS(chg_pinsel_g80_addr));
	printk_chg_pinsel("CHG_PINSEL_G80: %08x\n",
			  inl(IO_ADDRESS(chg_pinsel_g80_addr)));
	printk_chg_pinsel("GIO_E0_HH: %08x\n",
			  inl(IO_ADDRESS(gio_e0_hh_addr)));

	outl(gio_pinsel_g80_value, IO_ADDRESS(chg_pinsel_g80_addr));

	sce_gpio_set_direction(GPIO_P78, 1);
	sce_gpio_set_direction(GPIO_P80, 0);
	sce_gpio_set_direction(GPIO_P84, 1);
	sce_gpio_set_direction(GPIO_P83, 0);

	printk_chg_pinsel("CHG_PINSEL_G64: %08x\n",
			  inl(IO_ADDRESS(chg_pinsel_g64_addr)));
	printk_chg_pinsel("CHG_PINSEL_G80: %08x\n",
			  inl(IO_ADDRESS(chg_pinsel_g80_addr)));
	printk_chg_pinsel("GIO_E0_HH: %08x\n",
			  inl(IO_ADDRESS(gio_e0_hh_addr)));

#ifdef SET_SD0_DRIVE_4MA
	{
	    enum {
		chg_drive1_addr = 0xc0140404,
	    };
	    unsigned int chg_drive1;

	    printk_chg_pinsel("CHG_DRIVE1: %08x\n",
			      inl(IO_ADDRESS(chg_drive1_addr)));
	    chg_drive1 = inl(IO_ADDRESS(chg_drive1_addr));
	    outl(chg_drive1 | (0x5 << 16), IO_ADDRESS(chg_drive1_addr));
	    printk_chg_pinsel("CHG_DRIVE1: %08x\n",
			      inl(IO_ADDRESS(chg_drive1_addr)));
	}
#endif /* SET_SD0_DRIVE_4MA */
    } else if (g_board_id >= board_04) {
	sce_gpio_set_direction(GPIO_P83, 1);
	sce_gpio_set_direction(GPIO_P94, 1);
    }

    if (g_board_id >= board_05) {
	unsigned int chg_pull0;
	enum {
	    chg_pull0_addr = 0xc0140380
	};
	chg_pull0 = inl(IO_ADDRESS(chg_pull0_addr));
	outl(chg_pull0 | (0x5 << 24), IO_ADDRESS(chg_pull0_addr));
    }

#ifdef SHOW_REGISTERS
    {
	unsigned int register_list[] = {
	    0xffffffff,
	};
	int i;
	for (i = 0; register_list[i] != 0xffffffff; ++i)
	    printk(KERN_DEBUG "%08x = %08x\n",
		   register_list[i],
		   inl(IO_ADDRESS(register_list[i])));
    }
#endif /* SHOW_REGISTERS */

    g_initialized = 1;
}

static void __exit gpio_cdev_remove(void)
{
    if (g_initialized) {
	sce_gpio_set_value(gpio_pin(GPIO_F0019), 1);
	spi0_final();
	gpio_free_irq();
	gpio_misc_deregister();
	gpio_remove_handler();
    }
    g_initialized = 0;
}

static int __init init(void)
{
#ifdef SVN_REVISION
    printk(KERN_INFO
	   "[sce_gpio] driver version:0x%x revision: %d\n",
	   SCE_GPIO_DRIVER_VERSION,
	   SVN_REVISION);
#else  /* SVN_REVISION */
    printk(KERN_INFO
	   "[sce_gpio] driver version:0x%x revision:unknown\n",
	   SCE_GPIO_DRIVER_VERSION);
#endif /* SVN_REVISION */
    gpio_cdev_setup();
    return 0;
}
module_init(init);

static void __exit cleanup(void)
{
    gpio_cdev_remove();
}
module_exit(cleanup);


MODULE_AUTHOR(SCE_GPIO_DRIVER_AUTHOR);
MODULE_DESCRIPTION(SCE_GPIO_DRIVER_DESC);
MODULE_LICENSE(SCE_GPIO_DRIVER_LICENSE);

/*
 * Local variables:
 * mode: c
 * tab-width: 8
 * c-basic-offset: 4
 * coding: utf-8
 * End:
 */
/* vi: set tabstop=8: set shiftwidth=4 */
