/*
 * SceBEAVCorePlayer's exports: the host's setup calls (allocators, log mask, thread affinity, the
 * LS stream's timeouts and HTTP plugin) and the player API.
 *
 * The exports carry their NID names. Placeholders remain for the exports not written yet.
 */

#include <skeleton.h>
#include <stdarg.h>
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

/* Primary player interface. Only the virtual destructor is needed by the release export. */
class BeCorePlayer {
public:
	virtual ~BeCorePlayer();
};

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
void SceBEAVCorePlayer_B7CB37ED(BeCorePlayer *player)
{
	delete player;
}
STUB(SceBEAVCorePlayer_CC146E6F)
STUB(SceBEAVCorePlayer_EC2E1931)

bool SceBEAVCorePlayer_F71D6812(int index, ...)
{
	va_list args;
	int value;

	va_start(args, index);
	switch (index) {
	case 0: case 2: case 4: case 5: case 6: case 8: case 10: case 12:
	case 14: case 15: case 16: case 17: case 21: case 22: case 24:
		value = va_arg(args, SceUInt32);
		break;
	case 1: case 3: case 7: case 9: case 11: case 13: case 23: case 25:
	case 26: case 27: case 28: case 29: case 30: case 31:
		value = va_arg(args, int);
		break;
	case 18: case 19: case 20: case 32:
		value = static_cast<SceUInt8>(va_arg(args, int));
		break;
	default:
		va_end(args);
		return true;
	}
	va_end(args);
	return beParamSet(index, value);
}

/* The firmware clears its local argument slot and reports whether the index is valid.
 * It does not write through a caller-supplied pointer. */
bool SceBEAVCorePlayer_F4436962(int index, BeParam value, ...)
{
	BeParam *param = beParamGet(index);

	g_beClibMemset(&value, 0, sizeof(value));
	if (param == 0)
		return false;
	switch (index) {
	case 0: case 1: case 2: case 3: case 4: case 5: case 6: case 7:
	case 8: case 9: case 10: case 11: case 12: case 13: case 14: case 15:
	case 16: case 17: case 18: case 19: case 20: case 21: case 22: case 23:
	case 24: case 25: case 26: case 27: case 28: case 29: case 30: case 31:
	case 32:
		return true;
	default:
		return false;
	}
}

}
