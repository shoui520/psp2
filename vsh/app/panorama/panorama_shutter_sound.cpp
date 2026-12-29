/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): camera shutter sound playback job.
 */
#include <stddef.h>
#include <stdint.h>
#include <kernel/processmgr.h>
#include <framework.h>
#include <src/avout/sound.h>
#include <std/math.h>
#include <thread/thread.h>
#include <versatileparam/idparam.h>
#include "panorama_shutter_sound.h"

using namespace paf;

extern "C" {
int sceAppMgrAcquireSoundOutExclusive2(int priority, SceUInt32 displayEnabled,
					SceUInt32 displayMode, int displayRequest);
int sceAppMgrReleaseSoundOutExclusive3(void);
uint32_t sceAVConfigGetShutterVol(void);
}

#define RCO_SHUTTER_SOUND_ID			0x4CF751FFu
#define PANORAMA_SHUTTER_MIN_SLEEP_MS		100u
#define PANORAMA_SHUTTER_MAX_SLEEP_MS		16u
#define PANORAMA_SHUTTER_WAIT_MS		1000

bool PanoramaShutterSoundJob::CancelCheck(void *userdata)
{
	return ((PanoramaShutterSoundJob *)userdata)->IsCanceled();
}

PanoramaShutterSoundJob::~PanoramaShutterSoundJob()
{
}

int PanoramaShutterSoundJob::Run()
{
	Framework *fw = Framework::Instance();

	if (fw == NULL)
		return -1;

	sound::Output *snd = fw->GetSoundInstance();

	if (snd != NULL) {
		snd->EnableSound(false);
		snd->StopSoundAll();
		uint32_t sleepMs = PANORAMA_SHUTTER_MIN_SLEEP_MS;

		if (sleepMs < PANORAMA_SHUTTER_MAX_SLEEP_MS)
			sleepMs = PANORAMA_SHUTTER_MAX_SLEEP_MS;
		if (sleepMs != 0)
			thread::Sleep((int)sleepMs);
		sceAppMgrAcquireSoundOutExclusive2(0, 0, 1, 1);
	}

	float volume = 1.0f;
	uint32_t shutterVol = sceAVConfigGetShutterVol();

	if (shutterVol < 30) {
		float db = (float)(31 - (int)shutterVol) / 20.0f;

		volume = 1.0f / sce_paf_powf(10.0f, db);
	}

	IDParam soundId("", RCO_SHUTTER_SOUND_ID);
	const char *primaryBuf = NULL;
	uint32_t size1 = 0;
	const char *secondaryBuf = NULL;
	uint32_t size2 = 0;
	int32_t samplerate = 0;
	uint32_t type = 0;

	int ret = ScePafToplevel_CA3E606F(m_plugin, soundId, &primaryBuf, &size1,
					  &secondaryBuf, &size2, &samplerate, &type);

	snd->PlaySound(primaryBuf, size1, 0, volume, true);
	uint64_t startUs = sceKernelGetProcessTimeWide();

	m_mutex.Lock();
	while (true) {
		if (IsCanceled()) {
			snd->EnableSound(true);
			m_mutex.Unlock();
			return 0;
		}
		uint64_t nowUs = sceKernelGetProcessTimeWide();
		int remainMs = PANORAMA_SHUTTER_WAIT_MS - (int)((nowUs - startUs) / 1000ULL);

		if (remainMs <= 0)
			break;
		m_cond.Wait(remainMs);
	}
	m_mutex.Unlock();
	sceAppMgrReleaseSoundOutExclusive3();
	if (snd != NULL) {
		snd->EnableSound(true);
	} else if (ret == 0) {
		ret = -1;
	}
	return ret;
}

void PanoramaShutterSoundJob::Finish(int result)
{
	common::SlotJobItem::Finish(result);
}
