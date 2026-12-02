/*
 * unwinder_static.c: static-linked variant of the ARM EHABI unwinder (unwinder.c) for
 * modules that statically link SceLibc (liblocation_dolce_provider, liblocation_provider).
 * Uses the module's own __exidx_start..__exidx_end table (with a sorted-order diagnostic
 * and optional secondary table) and terminates unwinding at main / _fini.
 */
#include <stdio.h>
#include <stdlib.h>
#include "unwinder.h"

#define R_SP	13
#define R_LR	14
#define R_PC	15

#define EXIDX_CANTUNWIND	1

struct core_s {
	unsigned int r[16];
};

struct vfp_s {
	unsigned long long d[32];
};

typedef struct phase2_virtual_register_set_s {
	unsigned char demand_save_vfp_low;
	unsigned char demand_save_vfp_high;
	struct core_s core;
} phase2_virtual_register_set;

typedef struct phase1_virtual_register_set_s {
	unsigned char demand_save_vfp_low;
	unsigned char demand_save_vfp_high;
	struct core_s core;
	struct vfp_s vfp;
} phase1_virtual_register_set;

typedef _Unwind_Reason_Code (*personality_routine)(_Unwind_State state,
	_Unwind_Control_Block *ucbp, _Unwind_Context *context);

typedef struct __EIT_entry {
	unsigned int fnoffset;
	unsigned int content;
} __EIT_entry;

extern const __EIT_entry __exidx_start[];
extern const __EIT_entry __exidx_end[];

extern int main(void);
extern void _fini(void);
extern void __cxa_call_terminate(_Unwind_Control_Block *ucbp);

static const __EIT_entry *secondary_eit_base = NULL;
static const __EIT_entry *secondary_eit_limit = NULL;
static void *main_addr = (void *)main;
static void *fini_addr = (void *)_fini;
static int eit_checked = 0;
static int eit_unsorted = 0;

static int EIT_comparator(const void *ck, const void *ce);

void __ARM_Unwind_VRS_VFPpreserve_low(void *vfpp);
void __ARM_Unwind_VRS_VFPpreserve_high(void *vfpp);
void __ARM_Unwind_VRS_VFPrestore_low(void *vfpp);
void __ARM_Unwind_VRS_VFPrestore_high(void *vfpp);
void __ARM_Unwind_VRS_corerestore(void *corep);

_Unwind_Reason_Code __aeabi_unwind_cpp_pr0(_Unwind_State state,
	_Unwind_Control_Block *ucbp, _Unwind_Context *context);
_Unwind_Reason_Code __aeabi_unwind_cpp_pr1(_Unwind_State state,
	_Unwind_Control_Block *ucbp, _Unwind_Context *context);
_Unwind_Reason_Code __aeabi_unwind_cpp_pr2(_Unwind_State state,
	_Unwind_Control_Block *ucbp, _Unwind_Context *context);

static __inline unsigned int __ARM_resolve_prel31(const void *p)
{
	return (unsigned int)((*(const int *)p << 1) >> 1) + (unsigned int)p;
}

_Unwind_VRS_Result _Unwind_VRS_Set(_Unwind_Context *context, _Unwind_VRS_RegClass regclass,
	unsigned int regno, _Unwind_VRS_DataRepresentation representation, void *valuep)
{
	phase1_virtual_register_set *vrsp = (phase1_virtual_register_set *)context;

	switch (regclass) {
	case _UVRSC_CORE:
		if (representation != _UVRSD_UINT32 || regno > 15)
			return _UVRSR_FAILED;
		vrsp->core.r[regno] = *(unsigned int *)valuep;
		return _UVRSR_OK;
	case _UVRSC_VFP:
	case _UVRSC_WMMXD:
	case _UVRSC_WMMXC:
		return _UVRSR_NOT_IMPLEMENTED;
	default:
		break;
	}
	return _UVRSR_FAILED;
}

_Unwind_VRS_Result _Unwind_VRS_Get(_Unwind_Context *context, _Unwind_VRS_RegClass regclass,
	unsigned int regno, _Unwind_VRS_DataRepresentation representation, void *valuep)
{
	phase1_virtual_register_set *vrsp = (phase1_virtual_register_set *)context;

	switch (regclass) {
	case _UVRSC_CORE:
		if (representation != _UVRSD_UINT32 || regno > 15)
			return _UVRSR_FAILED;
		*(unsigned int *)valuep = vrsp->core.r[regno];
		return _UVRSR_OK;
	case _UVRSC_VFP:
	case _UVRSC_WMMXD:
	case _UVRSC_WMMXC:
		return _UVRSR_NOT_IMPLEMENTED;
	default:
		break;
	}
	return _UVRSR_FAILED;
}

_Unwind_VRS_Result _Unwind_VRS_Pop(_Unwind_Context *context, _Unwind_VRS_RegClass regclass,
	unsigned int discriminator, _Unwind_VRS_DataRepresentation representation)
{
	phase1_virtual_register_set *vrsp = (phase1_virtual_register_set *)context;

	switch (regclass) {
	case _UVRSC_CORE: {
		unsigned int mask, *vsp, *rp, sp_loaded;

		if (representation != _UVRSD_UINT32)
			return _UVRSR_FAILED;
		mask = discriminator & 0xffff;
		vsp = (unsigned int *)vrsp->core.r[R_SP];
		rp = vrsp->core.r;
		sp_loaded = discriminator & (1 << R_SP);
		for (; mask != 0; mask >>= 1, rp++)
			if (mask & 1)
				*rp = *vsp++;
		if (!sp_loaded)
			vrsp->core.r[R_SP] = (unsigned int)vsp;
		return _UVRSR_OK;
	}
	case _UVRSC_VFP: {
		unsigned int start = discriminator >> 16;
		unsigned int count = discriminator & 0xffff;
		int some_low = start < 16;
		int some_high = start + count > 16;
		struct vfp_s temp_vfp;
		unsigned int *vsp;

		if ((representation != _UVRSD_VFPX && representation != _UVRSD_DOUBLE)
			|| (representation == _UVRSD_VFPX && some_high))
			return _UVRSR_FAILED;
		if (representation == _UVRSD_DOUBLE && start + count > 32)
			return _UVRSR_FAILED;
		if (some_low && vrsp->demand_save_vfp_low == 1) {
			vrsp->demand_save_vfp_low = 0;
			__ARM_Unwind_VRS_VFPpreserve_low(&vrsp->vfp.d[0]);
		}
		if (some_high && vrsp->demand_save_vfp_high == 1) {
			vrsp->demand_save_vfp_high = 0;
			__ARM_Unwind_VRS_VFPpreserve_high(&vrsp->vfp.d[16]);
		}
		if (some_low)
			__ARM_Unwind_VRS_VFPpreserve_low(&temp_vfp.d[0]);
		if (some_high)
			__ARM_Unwind_VRS_VFPpreserve_high(&temp_vfp.d[16]);
		vsp = (unsigned int *)vrsp->core.r[R_SP];
		while (count--) {
			unsigned int *dp = (unsigned int *)&temp_vfp.d[start++];
			const unsigned int *wp = vsp;

			vsp += 2;
			dp[0] = wp[0];
			dp[1] = wp[1];
		}
		vrsp->core.r[R_SP] = (unsigned int)(vsp + (representation == _UVRSD_VFPX));
		if (some_low)
			__ARM_Unwind_VRS_VFPrestore_low(&temp_vfp.d[0]);
		if (some_high)
			__ARM_Unwind_VRS_VFPrestore_high(&temp_vfp.d[16]);
		return _UVRSR_OK;
	}
	case _UVRSC_WMMXD:
	case _UVRSC_WMMXC:
		return _UVRSR_NOT_IMPLEMENTED;
	default:
		break;
	}
	return _UVRSR_FAILED;
}

void _Unwind_DebugHook(void)
{
}

void _Unwind_Activity(_Unwind_Control_Block *ucbp, unsigned int reason, unsigned int arg)
{
}

static _Unwind_Reason_Code find_and_expand_eit_entry(_Unwind_Control_Block *ucbp,
	unsigned int return_address)
{
	const __EIT_entry *eitp;
	unsigned int *ehtp, additional;
	unsigned int count = (unsigned int)(__exidx_end - __exidx_start);

	if (eit_checked++ == 0) {
		unsigned int last = 0;
		unsigned int i;

		for (i = 0; i < count; i++) {
			unsigned int fn = __ARM_resolve_prel31(&__exidx_start[i].fnoffset);

			if (last >= fn) {
				printf("ERROR AT EIT_ENTRY[%d] = @%x %x : %x. Last=%x\n",
				       i, &__exidx_start[i], __exidx_start[i].fnoffset,
				       fn, last);
				eit_unsorted = 1;
			}
			last = fn;
		}
	}

	return_address -= 2;
	if (eit_unsorted != 0) {
		unsigned int best_diff = 0x7ffffff;
		int best_idx = -1;
		unsigned int i;

		eitp = NULL;
		for (i = 0; i < count; i++) {
			unsigned int fn = __ARM_resolve_prel31(&__exidx_start[i].fnoffset);

			if (fn < return_address) {
				unsigned int diff = return_address - fn;

				if (diff < best_diff) {
					best_idx = (int)i;
					best_diff = diff;
				}
			}
		}
		if (best_idx >= 0)
			eitp = &__exidx_start[best_idx];
	} else {
		eitp = (const __EIT_entry *)bsearch(&return_address, __exidx_start,
						    (size_t)(__exidx_end - __exidx_start),
						    sizeof(__EIT_entry), EIT_comparator);
	}

	if (eitp == NULL) {
		if (secondary_eit_base != NULL)
			eitp = (const __EIT_entry *)bsearch(&return_address, secondary_eit_base,
							    (size_t)(secondary_eit_limit - secondary_eit_base),
							    sizeof(__EIT_entry), EIT_comparator);
		if (eitp == NULL) {
			ucbp->unwinder_cache.reserved3 = 0;
			_Unwind_Activity(ucbp, _UAACT_ENDING, _UAARG_ENDING_UNWINDER_LOOKUPFAILED);
			return _URC_FAILURE;
		}
	}

	ucbp->pr_cache.fnstart = __ARM_resolve_prel31(&eitp->fnoffset);
	if (eitp->content == EXIDX_CANTUNWIND) {
		ucbp->unwinder_cache.reserved3 = 0;
		_Unwind_Activity(ucbp, _UAACT_ENDING, _UAARG_ENDING_NOUNWIND);
		return _URC_FAILURE;
	}

	ehtp = (unsigned int *)&eitp->content;
	additional = 1;
	if (!(eitp->content & 0x80000000)) {
		ehtp = (unsigned int *)__ARM_resolve_prel31(&eitp->content);
		additional = 0;
	}
	ucbp->pr_cache.additional = additional;
	ucbp->pr_cache.ehtp = ehtp;
	if (*ehtp & 0x80000000) {
		unsigned int idx = (*ehtp >> 24) & 0xf;

		if (idx == 0)
			ucbp->unwinder_cache.reserved3 = (unsigned int)&__aeabi_unwind_cpp_pr0;
		else if (idx == 1)
			ucbp->unwinder_cache.reserved3 = (unsigned int)&__aeabi_unwind_cpp_pr1;
		else if (idx == 2)
			ucbp->unwinder_cache.reserved3 = (unsigned int)&__aeabi_unwind_cpp_pr2;
		else {
			ucbp->unwinder_cache.reserved3 = 0;
			_Unwind_Activity(ucbp, _UAACT_ENDING, _UAARG_ENDING_TABLECORRUPT);
			return _URC_FAILURE;
		}
	} else {
		ucbp->unwinder_cache.reserved3 = __ARM_resolve_prel31(ehtp);
	}
	return _URC_OK;
}

static void unwind_phase2(_Unwind_Control_Block *ucbp, phase2_virtual_register_set *vrsp)
{
	_Unwind_Reason_Code pr_result;

	for (;;) {
		if (find_and_expand_eit_entry(ucbp, vrsp->core.r[R_PC]) != _URC_OK)
			abort();
		ucbp->unwinder_cache.reserved2 = vrsp->core.r[R_PC];
		pr_result = ((personality_routine)ucbp->unwinder_cache.reserved3)(
			_US_UNWIND_FRAME_STARTING, ucbp, (_Unwind_Context *)vrsp);
		if (pr_result == _URC_INSTALL_CONTEXT)
			__ARM_Unwind_VRS_corerestore(&vrsp->core);
		else if (pr_result != _URC_CONTINUE_UNWIND)
			abort();
	}
}

static void restore_non_core_regs(phase1_virtual_register_set *vrsp)
{
	if (vrsp->demand_save_vfp_low == 0)
		__ARM_Unwind_VRS_VFPrestore_low(&vrsp->vfp.d[0]);
	if (vrsp->demand_save_vfp_high == 0)
		__ARM_Unwind_VRS_VFPrestore_high(&vrsp->vfp.d[16]);
}

_Unwind_Reason_Code __ARM_Unwind_RaiseException(_Unwind_Control_Block *ucbp,
	phase2_virtual_register_set *entry_vrsp)
{
	phase1_virtual_register_set phase1_vrs;
	_Unwind_Reason_Code pr_result;

	main_addr = (void *)((unsigned int)main_addr & ~1u);
	fini_addr = (void *)((unsigned int)fini_addr & ~1u);
	if (ucbp->unwinder_cache.reserved1 != 0) {
		_Unwind_Control_Block *saved = (_Unwind_Control_Block *)malloc(sizeof(*saved));

		if (ucbp == NULL)
			return _URC_FAILURE;
		saved->unwinder_cache = ucbp->unwinder_cache;
		saved->barrier_cache = ucbp->barrier_cache;
		saved->cleanup_cache = ucbp->cleanup_cache;
		ucbp->unwinder_cache.reserved1 = (unsigned int)saved;
	} else {
		ucbp->unwinder_cache.reserved1 = 1;
	}
	entry_vrsp->core.r[R_PC] = entry_vrsp->core.r[R_LR];
	phase1_vrs.core = entry_vrsp->core;
	phase1_vrs.demand_save_vfp_low = 1;
	phase1_vrs.demand_save_vfp_high = 1;
	for (;;) {
		if (find_and_expand_eit_entry(ucbp, phase1_vrs.core.r[R_PC]) != _URC_OK) {
			restore_non_core_regs(&phase1_vrs);
			return _URC_FAILURE;
		}
		if ((void *)ucbp->pr_cache.fnstart == fini_addr)
			__cxa_call_terminate(ucbp);
		pr_result = ((personality_routine)ucbp->unwinder_cache.reserved3)(
			_US_VIRTUAL_UNWIND_FRAME, ucbp, (_Unwind_Context *)&phase1_vrs);
		if (pr_result == _URC_HANDLER_FOUND)
			break;
		if ((void *)ucbp->pr_cache.fnstart == main_addr)
			__cxa_call_terminate(ucbp);
		if (pr_result == _URC_CONTINUE_UNWIND)
			continue;
		restore_non_core_regs(&phase1_vrs);
		return _URC_FAILURE;
	}
	restore_non_core_regs(&phase1_vrs);
	unwind_phase2(ucbp, entry_vrsp);
}

void __ARM_Unwind_Resume(_Unwind_Control_Block *ucbp, phase2_virtual_register_set *entry_vrsp)
{
	entry_vrsp->demand_save_vfp_low = 0;
	entry_vrsp->demand_save_vfp_high = 0;
	entry_vrsp->core.r[R_PC] = entry_vrsp->core.r[R_LR];
	unwind_phase2(ucbp, entry_vrsp);
}

void __ARM_Unwind_Walk(void *unused, phase2_virtual_register_set *entry_vrsp)
{
	phase1_virtual_register_set phase1_vrs;
	_Unwind_Control_Block ucb;
	_Unwind_Reason_Code pr_result;

	entry_vrsp->core.r[R_PC] = entry_vrsp->core.r[R_LR];
	phase1_vrs.core = entry_vrsp->core;
	phase1_vrs.demand_save_vfp_low = 0;
	phase1_vrs.demand_save_vfp_high = 0;
	do {
		if (find_and_expand_eit_entry(&ucb, phase1_vrs.core.r[R_PC]) != _URC_OK)
			break;
		if ((void *)ucb.pr_cache.fnstart == main_addr)
			break;
		pr_result = ((personality_routine)ucb.unwinder_cache.reserved3)(
			_US_VIRTUAL_UNWIND_FRAME, &ucb, (_Unwind_Context *)&phase1_vrs);
		if ((int)phase1_vrs.core.r[R_PC] < 0)
			break;
	} while (pr_result == _URC_HANDLER_FOUND || pr_result == _URC_CONTINUE_UNWIND);
}

void _Unwind_Complete(_Unwind_Control_Block *ucbp)
{
	_Unwind_Control_Block *saved = (_Unwind_Control_Block *)ucbp->unwinder_cache.reserved1;

	if (saved == NULL)
		abort();
	if (saved == (_Unwind_Control_Block *)1) {
		ucbp->unwinder_cache.reserved1 = 0;
		return;
	}
	ucbp->unwinder_cache = saved->unwinder_cache;
	ucbp->barrier_cache = saved->barrier_cache;
	ucbp->cleanup_cache = saved->cleanup_cache;
	free(saved);
}

void _Unwind_DeleteException(_Unwind_Control_Block *ucbp)
{
	if (ucbp->exception_cleanup != NULL)
		ucbp->exception_cleanup(_URC_FOREIGN_EXCEPTION_CAUGHT, ucbp);
}

static int EIT_comparator(const void *ck, const void *ce)
{
	unsigned int return_address = *(const unsigned int *)ck;
	const __EIT_entry *eitp = (const __EIT_entry *)ce;
	const __EIT_entry *next_eitp = eitp + 1;
	unsigned int next_fn;

	if (next_eitp != __exidx_end)
		next_fn = __ARM_resolve_prel31(&next_eitp->fnoffset);
	else
		next_fn = 0xffffffff;
	if (return_address < __ARM_resolve_prel31(&eitp->fnoffset))
		return -1;
	if (return_address >= next_fn)
		return 1;
	return 0;
}
