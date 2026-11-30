/*
 * dmac.c - the EMMA Mobile 1's DMA controller, polled: a logical channel's transfer set up
 * and started, its end waited for, and the channel stopped
 */
#include <sys/param.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "nbl_mach.h"
#include "dmac.h"

/* the controller's registers (the kernel's arch-mp200 dma.h) */
#define	MP200_DMAC_BASE		0x40090000

typedef struct {
	volatile u_int32_t start;	/* a logical channel's bit starts it */
	volatile u_int32_t status;	/* its bit while it runs */
	volatile u_int32_t stop;
} cntsts_t;

typedef struct {
	volatile u_int32_t stat;	/* four logical channels', a byte each */
	volatile u_int32_t raw_stat;
	volatile u_int32_t enable;
	volatile u_int32_t disable;
	volatile u_int32_t clear;
	volatile u_int32_t rsv[3];
} intparm_t;

typedef struct {
	volatile u_int32_t aadd;	/* the source */
	volatile u_int32_t aadp;
	volatile u_int32_t aoff;
	volatile u_int32_t asize;
	volatile u_int32_t asize_count;
	volatile u_int32_t rfu0[3];
	volatile u_int32_t badd;	/* the destination */
	volatile u_int32_t badp;
	volatile u_int32_t boff;
	volatile u_int32_t bsize;
	volatile u_int32_t bsize_count;
	volatile u_int32_t rfu3[3];
	volatile u_int32_t leng;	/* the length */
	volatile u_int32_t rcount;
	volatile u_int32_t wcount;
	volatile u_int32_t size;	/* the block size */
	volatile u_int32_t mode;
	volatile u_int32_t time;
	volatile u_int32_t time_count;
	volatile u_int32_t rfu6[64 - 23];
} dma_regs_t;

/* a physical channel's registers: its control, two interrupt blocks and logical channels */
#define	DMAC_NLCH		16

typedef struct {
	cntsts_t control;			/* 0x0000 */
	volatile u_int32_t rsv0[61];
	intparm_t intstat0[DMAC_NLCH / 4];	/* 0x0100 */
	volatile u_int32_t rsv1[160];
	intparm_t intstat1[DMAC_NLCH / 4];	/* 0x0400 */
	volatile u_int32_t rsv2[736];
	dma_regs_t par[DMAC_NLCH];		/* 0x1000 */
} dmac_pch_t;

#define	DMAC			((dmac_pch_t *)MP200_DMAC_BASE)
#define	DMAC_INTSTAT(pch, bank)	((intparm_t *)((u_int)&DMAC[pch] +			\
	((bank) ? offsetof(dmac_pch_t, intstat1) : offsetof(dmac_pch_t, intstat0))))

#define	MP200_DMAC_INT_LENG_WR	0x10	/* a logical channel's status: its length written */
#define	MP200_DMAC_INT_RD	0x03	/* its read statuses, not cleared */

#define	DMAC_LENG_MAX		0x00ffffff
#define	DMAC_SIZE_MAX		0x0000ffff
#define	DMAC_STOP_WAIT		10000	/* usec */

/* the transfer's parameters on the logical channel */
static int
em1_dmac_set_data(hndl, src, dst, len, mode)
	struct em1_dmac_hndl *hndl;
	u_long src, dst;
	u_int len;
	u_int32_t mode;
{
	dma_regs_t *regs;
	u_int size;

	if (len > DMAC_LENG_MAX) {
#line 145
		NBL_ERR("data length(0x%08x) > max length(0x%08x)\n", len, DMAC_LENG_MAX);
		return (-EINVAL);
	}
	size = MIN(len, DMAC_SIZE_MAX);
	switch (hndl->pch) {
	case EM1_DMAC_PCH_M2M:
		regs = &DMAC[EM1_DMAC_PCH_M2M].par[hndl->lch];
		regs->aadd = src;
		regs->aoff = 0;
		regs->badd = dst;
		regs->boff = 0;
		regs->asize_count = 0;
		regs->bsize_count = 0;
		regs->leng = len;
		regs->size = size;
		regs->mode = mode;
		break;
	case EM1_DMAC_PCH_M2P:
		regs = &DMAC[EM1_DMAC_PCH_M2P].par[hndl->lch];
		regs->aadd = src;
		regs->aoff = 0;
		regs->badd = dst;
		regs->asize = size;
		regs->asize_count = 0;
		regs->leng = len;
		regs->mode = mode;
		break;
	case EM1_DMAC_PCH_P2M:
		regs = &DMAC[EM1_DMAC_PCH_P2M].par[hndl->lch];
		regs->aadd = src;
		regs->badd = dst;
		regs->boff = 0;
		regs->bsize = size;
		regs->bsize_count = 0;
		regs->leng = len;
		regs->mode = mode;
		break;
	}
	return (0);
}

int
em1_dmac_enable_dma(hndl, src, dst, len, mode)
	struct em1_dmac_hndl *hndl;
	u_long src, dst;
	u_int len;
	u_int32_t mode;
{
	int ret;

	if (hndl == NULL) {
#line 280
		NBL_ERR("hndl is NULL\n");
		return (-EINVAL);
	}
	if ((ret = em1_dmac_set_data(hndl, src, dst, len, mode)) != 0)
		return (ret);
	switch (hndl->pch) {
	case EM1_DMAC_PCH_M2M:
		DMAC[EM1_DMAC_PCH_M2M].control.start = 1 << hndl->lch;
		break;
	case EM1_DMAC_PCH_M2P:
		DMAC[EM1_DMAC_PCH_M2P].control.start = 1 << hndl->lch;
		break;
	case EM1_DMAC_PCH_P2M:
		DMAC[EM1_DMAC_PCH_P2M].control.start = 1 << hndl->lch;
		break;
	default:
#line 305
		NBL_ERR("invalid pch(%d)\n", hndl->pch);
		return (-EINVAL);
	}
	return (0);
}

int
em1_dmac_disable_dma(hndl)
	struct em1_dmac_hndl *hndl;
{
	u_int pch;
	u_int32_t bit;
	int i;

	if (hndl == NULL) {
#line 334
		NBL_ERR("hndl is NULL\n");
		return (-EINVAL);
	}
	bit = 1 << hndl->lch;
	pch = hndl->pch;
	DMAC[pch].control.stop = bit;
	for (i = 0; i < DMAC_STOP_WAIT; i++) {
		if ((DMAC[pch].control.status & bit) == 0)
			return (0);
		udelay(1);
	}
#line 356
	NBL_ERR("Can't stop dma\n");
	return (-ETIMEDOUT);
}

/* 1 when the logical channel's length is written (its statuses cleared), else 0 */
int
em1_dmac_is_complete(hndl)
	struct em1_dmac_hndl *hndl;
{
	intparm_t *intstat;
	u_int shift;

	if (hndl == NULL) {
#line 402
		NBL_ERR("hndl is NULL\n");
		return (-EINVAL);
	}
	intstat = &DMAC_INTSTAT(hndl->pch, hndl->intbank)[hndl->lch / 4];
	shift = (hndl->lch % 4) * 8;
	if ((intstat->raw_stat & MP200_DMAC_INT_LENG_WR << shift) == 0)
		return (0);
	intstat->clear = (0xff & ~MP200_DMAC_INT_RD) << shift;
	return (1);
}

int
em1_dmac_wait_complete(hndl, usec)
	struct em1_dmac_hndl *hndl;
	int usec;
{
	int i;

	for (i = 0; i != usec; i++) {
		if (em1_dmac_is_complete(hndl))
			return (0);
		udelay(1);
	}
	return (-ETIMEDOUT);
}

int
em1_dmac_init_hndl(hndl, pch, lch, intbank)
	struct em1_dmac_hndl *hndl;
	u_int pch, lch;
	int intbank;
{

	if (hndl == NULL)
		return (-EINVAL);
	hndl->pch = pch;
	hndl->lch = lch;
	hndl->intbank = intbank;
	return (0);
}
