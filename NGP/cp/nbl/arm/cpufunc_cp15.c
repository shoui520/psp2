/*
 * cpufunc_cp15.c - the caches' geometry, from the CP15 cache type register, for the cache
 * calls (cpufunc_asm_armv5.S walks the data cache by set and way). After NetBSD's
 * cpufunc.c: its variables, and its get_cachetype_cp15() and set_cpufuncs() for the ARM1136
 * in one, the ways log2 of the associativity
 */
#include <sys/types.h>
#include <arm/armreg.h>

#include "cpufunc.h"

int	arm_picache_size;
int	arm_picache_line_size;
int	arm_picache_ways;

int	arm_pdcache_size;	/* and unified */
int	arm_pdcache_line_size;
int	arm_pdcache_ways;

int	arm_pcache_type;
int	arm_pcache_unified;

int	arm_dcache_align;
int	arm_dcache_align_mask;

void
get_cachetype_cp15(void)
{
	u_int ctype, isize, dsize;
	int l2_nsets, l2_assoc, l2_linesize;

	ctype = cpu_read_cache_config();

	arm_pcache_type = CPU_CT_CTYPE(ctype);
	arm_pcache_unified = (ctype & CPU_CT_S) == 0;

	isize = CPU_CT_ISIZE(ctype);
	if (isize & CPU_CT_xSIZE_M) {
		arm_picache_size = (3 << 8) << CPU_CT_xSIZE_SIZE(isize);
		if (CPU_CT_xSIZE_ASSOC(isize) != 0)
			arm_picache_ways = 3 << (CPU_CT_xSIZE_ASSOC(isize) - 1);
	} else {
		arm_picache_size = (2 << 8) << CPU_CT_xSIZE_SIZE(isize);
		arm_picache_ways = 1 << CPU_CT_xSIZE_ASSOC(isize);
	}
	arm_picache_line_size = 1U << (CPU_CT_xSIZE_LEN(isize) + 3);

	dsize = CPU_CT_DSIZE(ctype);
	if (dsize & CPU_CT_xSIZE_M) {
		arm_pdcache_size = (3 << 8) << CPU_CT_xSIZE_SIZE(dsize);
		if (CPU_CT_xSIZE_ASSOC(dsize) != 0)
			arm_pdcache_ways = 3 << (CPU_CT_xSIZE_ASSOC(dsize) - 1);
	} else {
		arm_pdcache_size = (2 << 8) << CPU_CT_xSIZE_SIZE(dsize);
		arm_pdcache_ways = 1 << CPU_CT_xSIZE_ASSOC(dsize);
	}
	arm_pdcache_line_size = 1U << (CPU_CT_xSIZE_LEN(dsize) + 3);

	arm_dcache_align = arm_pdcache_line_size;
	arm_dcache_align_mask = ~(arm_dcache_align - 1);

	l2_assoc = CPU_CT_xSIZE_ASSOC(dsize);
	l2_linesize = CPU_CT_xSIZE_LEN(dsize) + 3;
	l2_nsets = 6 + CPU_CT_xSIZE_SIZE(dsize) - CPU_CT_xSIZE_ASSOC(dsize) -
	    CPU_CT_xSIZE_LEN(dsize);

	armv5_dcache_sets_inc = 1U << l2_linesize;
	armv5_dcache_sets_max = (1U << (l2_linesize + l2_nsets)) - armv5_dcache_sets_inc;
	armv5_dcache_index_inc = 1U << (32 - l2_assoc);
	armv5_dcache_index_max = 0U - armv5_dcache_index_inc;
}
