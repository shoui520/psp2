/*
 * mmu.c - the first page tables, filled from the start code's maps, and the MMU's start
 */
#include <sys/param.h>
#include <arm/armreg.h>

#include "mmu.h"

#define	CP15_READ(reg) __extension__ ({						\
	u_int cp15_value;							\
	__asm __volatile("mrc p15, 0, %0, " reg : "=r" (cp15_value));		\
	cp15_value;								\
})
#define	CP15_WRITE(reg, value)							\
	__asm __volatile("mcr p15, 0, %0, " reg : : "r" (value))

/* the map's megabytes as sections of the first level table */
void
mmu_map_sections(first_level, map)
	u_int32_t *first_level;
	const struct mmu_map *map;
{
	u_int32_t desc;
	int first, last, i;

	for (; map->size != 0; map++) {
		desc = (map->pa >> L1_S_SHIFT << L1_S_SHIFT) |
		    (map->flags | L1_S_DOM(MMU_DOMAIN) | L1_TYPE_S);
		first = map->va >> L1_S_SHIFT;
		last = (map->va + map->size) >> L1_S_SHIFT;
		for (i = first; i <= last; i++) {
			first_level[i] = desc;
			desc += L1_S_SIZE;
		}
	}
}

/* the map's pages, all in its first entry's megabyte, in the second level table */
void
mmu_map_pages(first_level, second_level, map)
	u_int32_t *first_level, *second_level;
	const struct mmu_map *map;
{
	u_int32_t desc;
	int first, last, i;

	first_level[map->va >> L1_S_SHIFT] =
	    ((u_int32_t)second_level & ~0x3ff) | L1_C_DOM(MMU_DOMAIN) | L1_TYPE_C;
	for (; map->size != 0; map++) {
		desc = (map->pa & ~(L2_S_SIZE - 1)) | (map->flags | L2_TYPE_S);
		first = (map->va & (L1_S_SIZE - L2_S_SIZE)) >> L2_S_SHIFT;
		last = ((map->va + map->size) & (L1_S_SIZE - L2_S_SIZE)) >> L2_S_SHIFT;
		for (i = first; i <= last; i++) {
			second_level[i] = desc;
			desc += L2_S_SIZE;
		}
	}
}

/*
 * The MMU on with the first level table: the instruction cache off meanwhile, the TLBs and
 * the instruction cache flushed, and the control register's `set' bits set and `clear' bits
 * cleared with it.
 */
void
mmu_enable(first_level, set, clear)
	u_int32_t *first_level;
	u_int set, clear;
{
	u_int old, control;

	CP15_WRITE("c3, c0, 0", MMU_DACR);
	CP15_WRITE("c2, c0, 0", first_level);
	old = CP15_READ("c1, c0, 0");
	CP15_WRITE("c1, c0, 0", old & ~CPU_CONTROL_IC_ENABLE);
	control = CP15_READ("c1, c0, 0");
	control = (old & CPU_CONTROL_IC_ENABLE) | (control | CPU_CONTROL_XP_ENABLE |
	    CPU_CONTROL_AFLT_ENABLE | CPU_CONTROL_MMU_ENABLE);
	control &= ~(CPU_CONTROL_SYST_ENABLE | CPU_CONTROL_ROM_ENABLE);
	control |= set;
	control &= ~clear;
	CP15_WRITE("c8, c7, 0", 0);		/* flush the TLBs */
	CP15_WRITE("c7, c5, 0", 0);		/* flush the instruction cache */
	CP15_WRITE("c7, c10, 4", 0);		/* drain the write buffer */
	CP15_WRITE("c1, c0, 0", control);
}
