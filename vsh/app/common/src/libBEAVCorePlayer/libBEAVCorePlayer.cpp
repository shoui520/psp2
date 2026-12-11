/*
 * SceBEAVCorePlayer's exports: the host's setup calls (allocators, log mask, thread affinity, the
 * LS stream's timeouts and HTTP plugin) and the player API.
 *
 * The exports carry their NID names. Placeholders remain for the exports not written yet.
 */

#include <skeleton.h>
#include <kernel/modulemgr.h>
#include "be_log.h"
#include "be_mem.h"
#include "be_param.h"
#include "be_os.h"
#include "be_ls_stream.h"
#include "ls_plugin.h"
#include "be_stream_info.h"
#include "be_isobmf.h"

/* the host's memalign, behind the buffer allocator (name ours) */
static BeMemalignFunc s_hostMemalign;

/* the buffer allocator's (size, alignment) order turned into memalign's (name ours) */
static void *beHostBufferAlloc(SceSize size, SceSize alignment)
{
	return s_hostMemalign(alignment, size);
}

extern "C" {

int module_start(SceSize arglen, const void *argp)
{
	return SCE_KERNEL_START_SUCCESS;
}

int module_stop(SceSize arglen, const void *argp)
{
	return SCE_KERNEL_STOP_SUCCESS;
}

/* the host's allocator, for the player and the two parser libraries */
void SceBEAVCorePlayer_2201FF87(BeAllocFunc allocFunc, BeMemalignFunc memalignFunc, BeFreeFunc freeFunc)
{
	s_hostMemalign = memalignFunc;
	beSetBufferAllocator(beHostBufferAlloc, freeFunc);
	beSetAllocator(allocFunc, memalignFunc, freeFunc);
	SceBemp2sys_491AD648(allocFunc, memalignFunc, freeFunc);
	SceBeisobmf_958E4F24(allocFunc, memalignFunc, freeFunc);
}

void SceBEAVCorePlayer_10A4E69E(void)
{
}

void SceBEAVCorePlayer_D59E69D5(BeMemAvailableFunc func)
{
	beSetMemAvailableFunc(func);
}

int SceBEAVCorePlayer_7B93DCA9(const LsHttpPlugin *plugin)
{
	return lsHttpSetCustomPlugin(plugin);
}

void SceBEAVCorePlayer_9F1D83E5(SceUInt32 openTimeoutMs, SceUInt32 readTimeoutMs)
{
	beLsSetInputTimeout(openTimeoutMs, readTimeoutMs);
}

void SceBEAVCorePlayer_1CBC999E(SceUInt32 timeoutMs, SceUInt32 retry)
{
	lsHttpSetResolveConfig(timeoutMs, retry);
}

void SceBEAVCorePlayer_F7CE073B(int mask)
{
	g_beLogMask = mask;
}

void SceBEAVCorePlayer_14FF6F85(int affinity)
{
	beOsSetThreadAffinity(affinity);
}

STUB(SceBEAVCorePlayer_1D8CF5C8)
STUB(SceBEAVCorePlayer_55D39AE7)
STUB(SceBEAVCorePlayer_B7CB37ED)
STUB(SceBEAVCorePlayer_CC146E6F)
STUB(SceBEAVCorePlayer_EC2E1931)
STUB(SceBEAVCorePlayer_F4436962)
STUB(SceBEAVCorePlayer_F71D6812)

}
