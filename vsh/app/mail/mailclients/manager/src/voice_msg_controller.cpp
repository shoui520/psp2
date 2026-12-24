/*
 * SceVoiceMsg engine: the voice heap, the controller and the engine's entry
 * points (0x810C04EE..0x810C0FD0).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <sceerror.h>
#include <kernel/threadmgr.h>
#include <std/stdlib.h>
#include <std/string.h>
#include "manager/include/voice_msg_engine.h"

using namespace paf;

namespace mail {

static VoiceMsgController *s_controller;
static memory::HeapAllocator *s_voiceHeap;
VoiceSemaLock g_voiceHeapLock;

static bool CreateVoiceHeap()
{
	if (s_voiceHeap == NULL) {
		s_voiceHeap = new memory::HeapAllocator(NULL, 0x96000, "SceVoiceMsgHeap");
		if (s_voiceHeap == NULL)
			return false;
	}
	return true;
}

static void DestroyVoiceHeap()
{
	VoiceScopedLock lock(g_voiceHeapLock);

	if (s_voiceHeap != NULL) {
		delete s_voiceHeap;
		s_voiceHeap = NULL;
	}
}

void *VoiceHeapAlloc(size_t size)
{
	VoiceScopedLock lock(g_voiceHeapLock);

	if (!CreateVoiceHeap())
		return NULL;

	void *ptr = s_voiceHeap->sce_paf_malloc(size);

	if (ptr != NULL)
		sce_paf_memset(ptr, 0, size);
	return ptr;
}

VoiceMsgController::VoiceMsgController()
{
	m_quit = false;
	m_callbacks[0].func = NULL;
	m_callbacks[1].func = NULL;
	m_task = NULL;
	m_taskLock.Create("SceVoiceMsgTaskSema");
	m_cbLock.Create("SceVoiceMsgCbSema");
	m_thread = -1;
	m_eventFlag = sceKernelCreateEventFlag("SceVoiceMsgTaskEvf", SCE_KERNEL_EVF_ATTR_MULTI, 0,
					       NULL);
}

VoiceMsgController::~VoiceMsgController()
{
	{
		VoiceScopedLock lock(m_taskLock);

		if (m_task != NULL)
			delete m_task;
	}
	sceKernelDeleteEventFlag(m_eventFlag);
}

int32_t VoiceMsgController::Start(int32_t taskType, const char *path)
{
	{
		VoiceScopedLock lock(m_taskLock);

		if (m_task != NULL)
			return VOICE_MSG_ERROR_BUSY;
	}

	if (m_thread == -1)
		return VOICE_MSG_ERROR_INTERNAL;
	if (path == NULL || sce_paf_strlen(path) > 0x104 || sce_paf_strlen(path) == 0)
		return VOICE_MSG_ERROR_INVALID_ARG;

	VoiceScopedLock lock(m_taskLock);

	{
		VoiceScopedLock heapLock(g_voiceHeapLock);

		if (!CreateVoiceHeap())
			return VOICE_MSG_ERROR_INTERNAL;
	}

	if (taskType == VOICE_TASK_PLAY) {
		m_task = new VoicePlayTask(path);
	} else if (taskType == VOICE_TASK_RECORD) {
		m_task = new VoiceRecordTask(path);
	} else {
		DestroyVoiceHeap();
		return VOICE_MSG_ERROR_BAD_TASK_TYPE;
	}

	if (m_task == NULL) {
		DestroyVoiceHeap();
		return VOICE_MSG_ERROR_INTERNAL;
	}

	int32_t ret = m_task->Prepare();

	if (ret < 0) {
		m_task->Close();
		delete m_task;
		m_task = NULL;
		DestroyVoiceHeap();
		return ret;
	}

	m_level = 0;

	int32_t durationMs = m_task->m_file.GetDurationMs();

	sceKernelSetEventFlag(m_eventFlag, 1);
	return durationMs;
}

int32_t VoiceMsgController::ThreadMain()
{
	while (!m_quit) {
		if (m_task != NULL) {
			int32_t taskType = m_task->m_taskType;
			int32_t result = m_task->Run();
			float position = m_task->GetPosition();

			m_task->Close();

			{
				VoiceScopedLock lock(m_taskLock);

				delete m_task;
				m_task = NULL;
				DestroyVoiceHeap();
			}

			VoiceScopedLock lock(m_cbLock);
			Callback *cb = &m_callbacks[taskType];

			if (cb->func != NULL) {
				int32_t positionMs = (int32_t)(position * 1000.0f);

				if (cb->kind == 0) {
					cb->func(result, taskType, positionMs);
				} else if (cb->kind == 1) {
					VoiceMsgMimeCallback mimeFunc = (VoiceMsgMimeCallback)cb->func;

					mimeFunc(result, taskType, positionMs, "audio/3gpp");
				}
			}
		}
		sceKernelWaitEventFlag(m_eventFlag, 1, SCE_KERNEL_EVF_WAITMODE_CLEAR_ALL, NULL, NULL);
	}
	return 0;
}

float VoiceMsgController::GetPosition()
{
	VoiceScopedLock lock(m_taskLock);
	VoiceTask *task = m_task;

	if (task == NULL)
		return (float)(uint32_t)VOICE_MSG_ERROR_IO;
	return task->GetPosition();
}

int32_t VoiceMsgController::ConsumeLevel()
{
	VoiceScopedLock lock(m_taskLock);

	if (m_task == NULL)
		return VOICE_MSG_ERROR_IO;

	VoiceScopedLock cbLock(m_cbLock);
	int32_t level = m_level;

	m_level = VOICE_MSG_ERROR_BUSY;
	return level;
}

void VoiceMsgController::RequestQuit()
{
	if (m_thread != -1) {
		m_quit = true;
		sceKernelSetEventFlag(m_eventFlag, 1);
	}
}

void *VoiceHeapAllocAligned(size_t alignment, size_t size)
{
	VoiceScopedLock lock(g_voiceHeapLock);

	if (!CreateVoiceHeap())
		return NULL;

	void *ptr = s_voiceHeap->sce_paf_memalign(alignment, size);

	if (ptr != NULL)
		sce_paf_memset(ptr, 0, size);
	return ptr;
}

void VoiceHeapFree(void *ptr)
{
	VoiceScopedLock lock(g_voiceHeapLock);

	if (ptr != NULL && s_voiceHeap != NULL)
		s_voiceHeap->sce_paf_free(ptr);
}

void *VoiceSysAlloc(size_t size)
{
	VoiceScopedLock lock(g_voiceHeapLock);
	void *ptr = sce_paf_malloc(size);

	if (ptr != NULL)
		sce_paf_memset(ptr, 0, size);
	return ptr;
}

void VoiceSysFree(void *ptr)
{
	VoiceScopedLock lock(g_voiceHeapLock);

	if (ptr != NULL)
		sce_paf_free(ptr);
}

void VoiceEngineSetLevel(int32_t peak)
{
	if (s_controller != NULL)
		s_controller->SetLevel(peak);
}

int32_t VoiceEngineStartPlay(const char *path)
{
	if (path == NULL)
		return VOICE_MSG_ERROR_INVALID_ARG;
	if (s_controller != NULL)
		return s_controller->Start(VOICE_TASK_PLAY, path);
	return VOICE_MSG_ERROR_INTERNAL;
}

int32_t VoiceEngineStartRecord(const char *path)
{
	if (path == NULL)
		return VOICE_MSG_ERROR_INVALID_ARG;
	if (s_controller != NULL)
		return s_controller->Start(VOICE_TASK_RECORD, path);
	return VOICE_MSG_ERROR_INTERNAL;
}

int32_t VoiceEngineGetDuration(const char *path)
{
	if (path == NULL)
		return VOICE_MSG_ERROR_INVALID_ARG;
	if (s_controller == NULL)
		return VOICE_MSG_ERROR_INTERNAL;
	if (sce_paf_strlen(path) > 0x104 || sce_paf_strlen(path) == 0)
		return VOICE_MSG_ERROR_INVALID_ARG;

	VoiceMp4File file;
	int32_t ret = file.Open(path, VoiceMp4File::MODE_READ, true);

	if (ret >= 0) {
		ret = file.GetDurationMs();
		if (ret <= 0)
			ret = VOICE_MSG_ERROR_IO;
	}
	file.Close();
	return ret;
}

int32_t VoiceEngineCancel()
{
	VoiceMsgController *controller = s_controller;

	if (controller != NULL)
		controller->CancelTask();
	return 0;
}

int32_t VoiceEngineStop()
{
	VoiceMsgController *controller = s_controller;

	if (controller == NULL)
		return VOICE_MSG_ERROR_INTERNAL;
	controller->StopTask();
	return 0;
}

int32_t VoiceEngineSetCallback(VoiceMsgCallback cb, int32_t taskType)
{
	if (taskType >= 2 || taskType < 0)
		return VOICE_MSG_ERROR_INVALID_ARG;

	VoiceMsgController *controller = s_controller;

	if (controller == NULL)
		return VOICE_MSG_ERROR_INTERNAL;
	controller->SetCallbackEntry(taskType, cb, 0);
	return 0;
}

int32_t VoiceEngineGetPosition()
{
	float position = (float)(uint32_t)VOICE_MSG_ERROR_IO;

	if (s_controller != NULL)
		position = s_controller->GetPosition();
	if (position == (float)(uint32_t)VOICE_MSG_ERROR_IO)
		return VOICE_MSG_ERROR_IO;
	return (int32_t)((double)position * 1000.0);
}

int32_t VoiceEngineGetLevel()
{
	if (s_controller == NULL)
		return VOICE_MSG_ERROR_IO;

	int32_t level = s_controller->ConsumeLevel();

	if (level == VOICE_MSG_ERROR_IO)
		return VOICE_MSG_ERROR_IO;
	return level;
}

int32_t VoiceEngineInitialize()
{
	g_voiceHeapLock.Create("SceVoiceMsgHeapSema");
	VoiceMp4File::InitializeLibrary();
	s_controller = new VoiceMsgController();
	if (s_controller == NULL)
		return SCE_ERROR_ERRNO_ENOMEM;
	return s_controller->StartThread();
}

int32_t VoiceEngineFinalize()
{
	if (s_controller != NULL) {
		s_controller->SetCallbackEntry(VOICE_TASK_RECORD, NULL, 1);
		s_controller->SetCallbackEntry(VOICE_TASK_PLAY, NULL, 1);
		s_controller->StopTask();
		s_controller->StopThread();
		delete s_controller;
		s_controller = NULL;
	}
	VoiceMp4File::FinalizeLibrary();
	g_voiceHeapLock.Delete();
	return 0;
}

} /* namespace mail */
