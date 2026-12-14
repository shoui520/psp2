/*
 * cpufunc.h - the CPU's calls: NetBSD 4.0's cpufunc_asm.S, cpufunc_asm_arm11.S and
 * cpufunc_asm_armv5.S (their prototypes as in NetBSD's <arm/cpufunc.h>), and the caches'
 * geometry, which cpufunc_cp15.c reads from the CP15 cache type register
 */
#ifndef _NBL_CPUFUNC_H_
#define _NBL_CPUFUNC_H_

/* cpufunc_asm.S */
void	cpufunc_nullop __P((void));
u_int	cpufunc_id __P((void));
u_int	cpu_get_control __P((void));
u_int	cpu_read_cache_config __P((void));
u_int	cpufunc_faultstatus __P((void));
u_int	cpufunc_faultaddress __P((void));
void	cpufunc_domains __P((u_int));
u_int	cpufunc_control __P((u_int, u_int));
int	get_pc_str_offset __P((void));

/* cpufunc_asm_arm11.S */
void	arm11_setttb __P((u_int));
void	arm11_tlb_flushID_SE __P((u_int));
void	arm11_tlb_flushI_SE __P((u_int));
void	arm11_context_switch __P((void));
void	arm11_tlb_flushID __P((void));
void	arm11_tlb_flushI __P((void));
void	arm11_tlb_flushD __P((void));
void	arm11_tlb_flushD_SE __P((u_int));
void	arm11_drain_writebuf __P((void));

/* cpufunc_asm_armv5.S, which walks the data cache by set and way with its variables */
void	armv5_setttb __P((u_int));
void	armv5_icache_sync_all __P((void));
void	armv5_icache_sync_range __P((vaddr_t, vsize_t));
void	armv5_dcache_wb_range __P((vaddr_t, vsize_t));
void	armv5_dcache_wbinv_all __P((void));
void	armv5_dcache_wbinv_range __P((vaddr_t, vsize_t));
void	armv5_dcache_inv_range __P((vaddr_t, vsize_t));
void	armv5_idcache_wbinv_all __P((void));
void	armv5_idcache_wbinv_range __P((vaddr_t, vsize_t));

extern unsigned armv5_dcache_sets_max;
extern unsigned armv5_dcache_sets_inc;
extern unsigned armv5_dcache_index_max;
extern unsigned armv5_dcache_index_inc;

/* cpufunc_cp15.c */
extern int	arm_picache_size;
extern int	arm_picache_line_size;
extern int	arm_picache_ways;

extern int	arm_pdcache_size;
extern int	arm_pdcache_line_size;
extern int	arm_pdcache_ways;

extern int	arm_pcache_type;
extern int	arm_pcache_unified;

extern int	arm_dcache_align;
extern int	arm_dcache_align_mask;

void	get_cachetype_cp15 __P((void));

#endif /* _NBL_CPUFUNC_H_ */
