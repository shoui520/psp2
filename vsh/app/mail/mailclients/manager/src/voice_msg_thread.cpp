/*
 * SceVoiceMsg engine: the controller thread (0x810C0FD0..0x810C1114).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <std/stdlib.h>
#include "manager/include/voice_msg_engine.h"

namespace mail {

int32_t VoiceMsgController::StartThread()
{
	if (m_thread == -1) {
		m_thread = sceKernelCreateThread("SceVoiceMsgTaskThr", ThreadEntry,
						 VOICE_MSG_THREAD_PRIORITY, 0x4000, 0, 0, NULL);

		VoiceMsgController *self = this;
		int32_t ret = sceKernelStartThread(m_thread, sizeof(self), &self);

		if (ret != 0) {
			sce_paf_printf_dummy();
			sceKernelDeleteThread(m_thread);
			m_thread = -1;
			return ret;
		}
		m_task = NULL;
		m_quit = false;
		m_callbacks[0].func = NULL;
		m_callbacks[1].func = NULL;
	}
	return 0;
}

int32_t VoiceMsgController::StopThread()
{
	if (m_thread != -1) {
		int32_t status = 0;

		RequestQuit();
		sceKernelWaitThreadEnd(m_thread, &status, NULL);
		sceKernelDeleteThread(m_thread);
		m_thread = -1;
	}
	return 0;
}

void VoiceMsgController::SetLevel(int32_t peak)
{
	int32_t level = 0;

	if (peak >= 4096)
		level = 100;
	else if (peak >= 2560)
		level = 75;
	else if (peak >= 1280)
		level = 50;
	else if (peak >= 256)
		level = 25;

	VoiceScopedLock lock(m_cbLock);

	if (level != m_level)
		m_level = level;
}

int32_t VoiceSleep(SceUInt32 usec)
{
	return sceKernelDelayThread(usec);
}

SceInt32 VoiceMsgController::ThreadEntry(SceSize argSize, void *argp)
{
	if (argp != NULL)
		(*static_cast<VoiceMsgController **>(argp))->ThreadMain();
	return 0;
}

} /* namespace mail */
