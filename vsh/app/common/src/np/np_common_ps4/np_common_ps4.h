/*
 * SceNpCommonPs4's internal exports (vs0:sys/external/np_common_ps4.suprx) other modules call. The
 * library is not converted yet, and no Sony name is known for them: what each takes is read from
 * its callers.
 */
#ifndef NP_COMMON_PS4_NP_COMMON_PS4_H
#define NP_COMMON_PS4_NP_COMMON_PS4_H

#include <scetypes.h>
#include <rtc.h>

#define NP_ASM_ERROR_ABORTED			-2141872825	/* 0x80559D47 */

/* an allocator: three functions and the context they take as their last argument */
struct NpCommonPs4Allocator {
	void *(*allocate)(SceSize size, void *context);
	void *(*reallocate)(void *pointer, SceSize size, void *context);
	void (*deallocate)(void *pointer, void *context);
	void *context;
};

#ifdef __cplusplus
extern "C" {
#endif

/* a time the library keeps, UTC: *isSet is nonzero when it has one (SceMsgDialogPlugin shows it
   with its message for 0x80552A09) */
int SceNpCommonPs4_3C570D94(SceUInt8 *isSet, SceRtcTick *tick);

/* a request: made, aborted and released */
int SceNpCommonPs4_A525742F(const struct NpCommonPs4Allocator *pAllocator);
int SceNpCommonPs4_602C6A9A(int handleId);
int SceNpCommonPs4_09C98408(int handleId);
/* the related title ids of a title for a service: how many, the ids (16 bytes each), and how many
   seconds the answer holds */
int SceNpCommonPs4_337328A1(int handleId, const char *serviceName, const char *id, unsigned int *pCount);
int SceNpCommonPs4_CA8A4A5E(int handleId, void *buffer, unsigned int count);
int SceNpCommonPs4_9C1D3462(int handleId, int *pMaxAge);

#ifdef __cplusplus
}
#endif

#endif
