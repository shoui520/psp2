#pragma once

#include <stdint.h>

extern "C" unsigned long long sceKernelGetProcessTimeWide();

// SndX library entry points (sndx_systems TU range 0x81085xxx+); names coined
// from snd_sys.cpp assert strings until the sndx TUs land.
extern "C" {
int sceSndxUpdate(float dt);
int wpSndxsFileInit(int param);
int sceSndxInit(const char *param);
unsigned int *wpSndxGetStream(int initResult);
int sceSndxStreamSetHandlers(unsigned int *handlers);
int sceSndxStreamBufferRegister(int param, void *buffer, unsigned int size, int mode, int modeEx);
int wpSndxRegisterResource(void *data, const char *name, int firstZero, int secondZero, int thirdZero);
int sceSndxResourceUnregister(int resourceId, void **outData, void **outSecondaryData);
int sceSndxBussFxGetNeededBufferSize(int handle, unsigned int *size);
int sceSndxBussFxSetup(int handle, void *buffer, unsigned int size);
int sceSndxBussFxPatchByName(const char *name);
int sceSndxInstancePlay(int resourceId, int voice, int priority);
int sceSndxInstancePlayByName(int resourceId, const char *name, int priority);
int wpSndxStopSound(int voice, float fade);
int wpSndxGetStatus(int voice);
int sceSndxInstanceSetMasterVolume(float volume);
}

// Sound file helpers (TU after snd_sys.cpp); declared here until it lands.
void *wpLoadSoundFile(const char *path, int mode);
void *wpCharaLoadResource(const char *path, int mode);
const char *wpGetSoundFilePath(void *data);

class SndSys {
public:
	unsigned long long update();
	int initialize(const char *param);
	int loadResource(const char *path, int index);
	int loadResourceFromDir(const char *path, int index);
	int releaseResource(int index);
	int setupBussFx(const char *patchName);
	int play(int voice, int slot);
	int play(int voice, int priority, int slot);
	int playByName(const char *name, int slot);
	int playByName(const char *name, int priority, int slot);
	int stopSound(int voice, float fade = 0.0f);
	int isSoundPlaying(int voice);
	int getVolume(float volume);

private:
	uint8_t m_initialized;
	uint8_t m_enabledAlign[3];
	unsigned int m_flags;
	unsigned long long m_prevTime;
	unsigned long long m_currentTime;
	int m_streamBufferId;
	int m_resourceIds[5];
	int m_bussFxHandle;
	uint8_t m_midState[4];
	uint8_t m_muted;
};
