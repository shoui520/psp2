/*
 * mmu.h - the first page tables (mmu.c): the start code's maps of sections and of the
 * pages of one megabyte, and the MMU's start
 */
#ifndef _NBL_ARM_MMU_H_
#define _NBL_ARM_MMU_H_

/* the descriptors' bits (NetBSD's <arm/arm32/pte.h> names) */
#define	L1_TYPE_C	0x01		/* a coarse second level table */
#define	L1_TYPE_S	0x02		/* a section */
#define	L1_S_B		0x00000004	/* bufferable */
#define	L1_S_C		0x00000008	/* cacheable */
#define	L1_S_AP(x)	((x) << 10)
#define	L1_S_DOM(x)	((x) << 5)
#define	L1_C_DOM(x)	((x) << 5)
#define	L1_S_SIZE	0x00100000
#define	L1_S_SHIFT	20
#define	L2_TYPE_S	0x02		/* a small page */
#define	L2_B		0x00000004
#define	L2_C		0x00000008
#define	L2_AP0(x)	((x) << 4)
#define	L2_S_SIZE	0x00001000
#define	L2_S_SHIFT	12
#define	AP_KRW		0x01		/* the kernel reads and writes */

/* the ARMv6 control register's XP bit, which later NetBSD's <arm/armreg.h> names */
#define	CPU_CONTROL_XP_ENABLE	0x00800000

#define	MMU_DOMAIN	1		/* the maps' domain, a client */
#define	MMU_DACR	0xc4		/* domain 1 a client, domain 3 a manager */

/* `size' + 1 bytes at `va' mapped to `pa' with the descriptor's `flags'; size 0 ends a map */
struct mmu_map {
	u_int32_t	va;
	u_int32_t	pa;
	u_int32_t	size;
	u_int32_t	flags;
};

void	mmu_map_sections __P((u_int32_t *, const struct mmu_map *));
void	mmu_map_pages __P((u_int32_t *, u_int32_t *, const struct mmu_map *));
void	mmu_enable __P((u_int32_t *, u_int, u_int));

#endif /* !_NBL_ARM_MMU_H_ */
