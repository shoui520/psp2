/*
 * unwind_pr_static.c: direct ARM EHABI personality routine forwarders for modules that
 * statically link SceLibc (always paired with unwind_pr.cpp, no weak check).
 */
#include "unwinder.h"

extern _Unwind_Reason_Code __ARM_unwind_cpp_prcommon(_Unwind_State state,
	_Unwind_Control_Block *ucbp, _Unwind_Context *context, unsigned int idx);

_Unwind_Reason_Code __aeabi_unwind_cpp_pr0(_Unwind_State state,
	_Unwind_Control_Block *ucbp, _Unwind_Context *context)
{
	return __ARM_unwind_cpp_prcommon(state, ucbp, context, 0);
}

_Unwind_Reason_Code __aeabi_unwind_cpp_pr1(_Unwind_State state,
	_Unwind_Control_Block *ucbp, _Unwind_Context *context)
{
	return __ARM_unwind_cpp_prcommon(state, ucbp, context, 1);
}

_Unwind_Reason_Code __aeabi_unwind_cpp_pr2(_Unwind_State state,
	_Unwind_Control_Block *ucbp, _Unwind_Context *context)
{
	return __ARM_unwind_cpp_prcommon(state, ucbp, context, 2);
}
