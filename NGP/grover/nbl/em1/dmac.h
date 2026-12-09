/*
 * dmac.h - the EMMA Mobile 1's DMA controller (dmac.c): a transfer on a logical channel of
 * one of its physical channels, through a handle
 */
#ifndef _NBL_EM1_DMAC_H_
#define _NBL_EM1_DMAC_H_

/* the physical channels: memory to memory, memory to peripheral, peripheral to memory */
#define	EM1_DMAC_PCH_M2M	0
#define	EM1_DMAC_PCH_M2P	2
#define	EM1_DMAC_PCH_P2M	3

/* a logical channel */
struct em1_dmac_hndl {
	u_int	pch;		/* EM1_DMAC_PCH_* */
	u_int	lch;		/* its logical channel */
	int	intbank;	/* its status in the second interrupt block (+0x400) */
};

#define	DMAC_LENG_MAX		0x00ffffff	/* a transfer's bytes */

/* the transfer modes (the kernel's arch-mp200 dma.h): the width and the byte lanes */
#define	MP200_DMAC_AMODE_BIT32	(0x0 << 4)
#define	MP200_DMAC_AMODE_BIT16	(0x1 << 4)
#define	MP200_DMAC_AMODE_BIT8	(0x2 << 4)
#define	MP200_DMAC_ENDI_R	16
#define	MP200_DMAC_ENDI_W	24
#define	MP200_DMAC_ENDI(HH, HL, LH, LL, RW)	\
	((((HH) << 6) | ((HL) << 4) | ((LH) << 2) | (LL)) << (RW))
#define	MP200_DMAC_ENDI_R3210	MP200_DMAC_ENDI(3, 2, 1, 0, MP200_DMAC_ENDI_R)
#define	MP200_DMAC_ENDI_W3210	MP200_DMAC_ENDI(3, 2, 1, 0, MP200_DMAC_ENDI_W)

int	em1_dmac_init_hndl __P((struct em1_dmac_hndl *, u_int, u_int, int));
int	em1_dmac_is_complete __P((struct em1_dmac_hndl *));	/* 1, 0, or an errno */
int	em1_dmac_wait_complete __P((struct em1_dmac_hndl *, int));	/* for usec */
int	em1_dmac_disable_dma __P((struct em1_dmac_hndl *));

/* `len' bytes from `src' to `dst' (bus addresses) in DMA mode `mode': 0, or an errno */
int	em1_dmac_enable_dma __P((struct em1_dmac_hndl *, u_long, u_long, u_int, u_int32_t));

#endif /* !_NBL_EM1_DMAC_H_ */
