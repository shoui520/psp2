#include "snd_sys.h"

#include <stddef.h>
#include <string.h>

#include "sh_heap.h"
#include "sh_log.h"

#define SND_SYS_SOURCE_FILE "d:/sce_prj/psp2/wp/prog/sound/src/snd_sys.cpp"

static char s_resourceName[260];

int wpCharaMainServiceEntry();

unsigned long long SndSys::update()
{
	unsigned long long now = sceKernelGetProcessTimeWide();
	unsigned char wasInitialized = m_initialized;
	unsigned long long prev = m_prevTime;
	m_currentTime = now;
	if (wasInitialized != 0) {
		m_prevTime = now;
		m_initialized = 0;
		prev = now;
	}
	float dt = (float)((double)(now - prev) * 30.0 * 1e-6);
	int result = sceSndxUpdate(0x358637BD, dt);
	if (result < 0)
		wpHeapLog("0", SND_SYS_SOURCE_FILE, 277, "Error: sceSndxUpdate() %X\n", result);
	unsigned long long current = m_currentTime;
	m_prevTime = current;
	return current;
}

int SndSys::initialize(const char *param)
{
	int fileResult = wpSndxsFileInit(0);
	if (fileResult < 0)
		wpHeapLog("0", SND_SYS_SOURCE_FILE, 35, "Error: sceSndxsFileInit (%X)\n", fileResult);
	int initResult = sceSndxInit(param);
	int savedResult = initResult;
	if (initResult < 0)
		initResult = (int)(uintptr_t)wpHeapLog("0", SND_SYS_SOURCE_FILE, 40,
						       "Error: sceSndxInit (%X)\n", initResult);
	unsigned int *stream = wpSndxGetStream(initResult);
	if (sceSndxStreamSetHandlers(stream) < 0)
		wpHeapLog("0", SND_SYS_SOURCE_FILE, 48,
			  "Error: sceSndxStreamBufferRegister (%X)\n", savedResult);
	void *buffer = g_wpHeaps[0].mHeap.allocateAligned(4, 0x40000);
	if (buffer == NULL)
		wpHeapLog("0", SND_SYS_SOURCE_FILE, 54, "Error: malloc (%d[byte])\n", 0x40000);
	int registerResult = sceSndxStreamBufferRegister(0, buffer, 0x40000, 4, 0);
	m_streamBufferId = registerResult;
	if (registerResult < 0)
		wpHeapLog("0", SND_SYS_SOURCE_FILE, 65,
			  "Error: sceSndxStreamBufferRegister (%X)\n", savedResult);
	m_muted = 0;
	m_initialized = 1;
	m_resourceIds[0] = -1;
	m_resourceIds[1] = -1;
	m_resourceIds[2] = -1;
	m_resourceIds[3] = -1;
	m_resourceIds[4] = -1;
	m_bussFxHandle = -1;
	return -1;
}

int SndSys::loadResource(const char *path, int index)
{
	void *data = wpLoadResourceFile(path, 2);
	if (data == NULL)
		wpHeapLog("0", SND_SYS_SOURCE_FILE, 110, "Error: Failed to load file (%s)\n", path);
	int result = wpSndxRegisterResource(data, s_resourceName, 0, 0, 0);
	m_resourceIds[index] = result;
	if (result < 0)
		return (int)(uintptr_t)wpHeapLog("0", SND_SYS_SOURCE_FILE, 116,
						  "Error: Failed to register resource (%s,%X)\n",
						  path, result);
	return result;
}

int SndSys::loadResourceFromDir(const char *path, int index)
{
	void *data = wpLoadResourceFile(path, 2);
	if (data == NULL)
		wpHeapLog("0", SND_SYS_SOURCE_FILE, 127,
			  "Error: Failed to load file (%s)\n", path);
	char pathBuffer[260];
	strcpy(pathBuffer, (const char *)(uintptr_t)wpCharaMainServiceEntry());
	if (path[0] == '/')
		strcat(pathBuffer, path + 1);
	else
		strcat(pathBuffer, path);
	pathBuffer[strlen(pathBuffer) + 7] = '2';
	int result = wpSndxRegisterResource(data, pathBuffer, 0, 0, 0);
	m_resourceIds[index] = result;
	if (result < 0)
		return (int)(uintptr_t)wpHeapLog("0", SND_SYS_SOURCE_FILE, 147,
						  "Error: Failed to register resource (%s,%X)\n",
						  path, result);
	return result;
}

int SndSys::releaseResource(int index)
{
	int resourceId = m_resourceIds[index];
	if (resourceId > 0) {
		void *outData;
		sceSndxResourceUnregister(resourceId, &outData, NULL);
		if (outData != NULL) {
			void *ptr = outData;
			ShHeap::getMyHeap(ptr)->free(ptr);
		}
		m_resourceIds[index] = -1;
		return -1;
	}
	return resourceId;
}

int SndSys::setupBussFx(const char *patchName)
{
	unsigned int bufferSize = 0;
	int result = sceSndxBussFxGetNeededBufferSize(m_bussFxHandle, &bufferSize);
	if (result < 0)
		wpHeapLog("0 <= result", SND_SYS_SOURCE_FILE, 171,
			  "Error: sceSndxBussFxGetNeededBufferSize() (%X)\n", result);
	void *buffer = g_wpHeaps[4].mHeap.allocate(bufferSize, false);
	if (buffer == NULL)
		wpHeapLog("buffer != NULL", SND_SYS_SOURCE_FILE, 175,
			  "Error: Couldn't allocate buffer (%d)\n", bufferSize);
	int setupResult = sceSndxBussFxSetup(m_bussFxHandle, buffer, bufferSize);
	if (setupResult < 0)
		wpHeapLog("0 <= result", SND_SYS_SOURCE_FILE, 179,
			  "Error: sceSndxBussFxSetup() (%X)\n", setupResult);
	int patchResult = sceSndxBussFxPatchByName(patchName);
	if (patchResult < 0)
		return (int)(uintptr_t)wpHeapLog("0 <= result", SND_SYS_SOURCE_FILE, 184,
						  "Error: sceSndxBussFxPatchByName() (%X)\n",
						  patchResult);
	return patchResult;
}

int SndSys::play(int voice, int slot)
{
	if (m_muted != 0)
		return -1;
	int result = sceSndxInstancePlay(m_resourceIds[slot], voice, 0);
	if (result < 0)
		wpHeapLog("0", SND_SYS_SOURCE_FILE, 209, "Error: sceSndxInstancePlay() (%X)\n", result);
	return result;
}

int SndSys::play(int voice, int priority, int slot)
{
	if (m_muted != 0)
		return -1;
	int result = sceSndxInstancePlay(m_resourceIds[slot], voice, priority);
	if (result < 0)
		wpHeapLog("0", SND_SYS_SOURCE_FILE, 243, "Error: sceSndxInstancePlay() (%X)\n", result);
	return result;
}

int SndSys::playByName(const char *name, int slot)
{
	if (m_muted != 0)
		return -1;
	int result = sceSndxInstancePlayByName(m_resourceIds[slot], name, 0);
	if (result < 0)
		wpHeapLog("0", SND_SYS_SOURCE_FILE, 229,
			  "Error: sceSndxInstancePlayByName() (%X) Name = %s\n", result, name);
	return result;
}

int SndSys::playByName(const char *name, int priority, int slot)
{
	if (m_muted != 0)
		return -1;
	int result = sceSndxInstancePlayByName(m_resourceIds[slot], name, priority);
	if (result < 0)
		wpHeapLog("0", SND_SYS_SOURCE_FILE, 229,
			  "Error: sceSndxInstancePlayByName() (%X) Name = %s\n", result, name);
	return result;
}

int SndSys::stopSound(int voice)
{
	return wpSndxStopSound(voice);
}

int SndSys::isSoundPlaying(int voice)
{
	int status = wpSndxGetStatus(voice);
	if ((status & 0x380) == 0)
		return status != 0 ? 1 : 0;
	return 0;
}

int SndSys::getVolume(float volume)
{
	return sceSndxInstanceSetMasterVolume(volume);
}
