/*
 * Welcome Park SoundX wrapper & bank manager (wp/prog/sound/src/snd_sys.cpp).
 */
#include "snd_sys.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace wp {

static SndSys sSndSys;

SndSys::SndSys()
	: mInitialized(false), mBgmPortOwned(false), mLastUpdateUs(0ULL),
	  mBgmVoice(-1), mFxBuffer(NULL)
{
	for (int i = 0; i < SND_BANK_MAX; ++i)
		mBanks[i] = -1;
}

SndSys::~SndSys()
{
	finalize();
}

bool SndSys::initialize()
{
	if (mInitialized)
		return true;

	if (sceAppMgrAcquireBgmPort() >= 0)
		mBgmPortOwned = true;

	WpSndxSystemParam param;
	std::memset(&param, 0, sizeof(param));
	param.maxVoices = 32U;
	param.sampleRate = 48000U;
	param.grainSamples = 256U;
	param.threadPriority = 0x100000E0;

	if (sceSndxSystemInit(&param) < 0)
		return false;

	mLastUpdateUs = sceKernelGetProcessTimeWide();
	mInitialized = true;

	/* Load Welcome Park common sound effects bank */
	loadBank(SND_BANK_COMMON_SE, "sound/WP_COM_SE.sxd");
	return true;
}

void SndSys::finalize()
{
	if (!mInitialized)
		return;
	stopAll();
	for (int i = 0; i < SND_BANK_MAX; ++i)
		unloadBank((SndBankSlot)i);
	if (mFxBuffer) {
		std::free(mFxBuffer);
		mFxBuffer = NULL;
	}
	sceSndxSystemFinalize();
	if (mBgmPortOwned) {
		sceAppMgrReleaseBgmPort();
		mBgmPortOwned = false;
	}
	mInitialized = false;
}

void SndSys::update()
{
	if (!mInitialized)
		return;
	uint64_t now = sceKernelGetProcessTimeWide();
	uint64_t delta = now >= mLastUpdateUs ? (now - mLastUpdateUs) : 0ULL;
	mLastUpdateUs = now;
	sceSndxSystemUpdate(delta);
}

bool SndSys::loadBank(SndBankSlot slot, const char *sxdRelPath)
{
	if (!mInitialized || slot < 0 || slot >= SND_BANK_MAX || !sxdRelPath)
		return false;
	unloadBank(slot);

	if (!getFileSys().loadFile(sxdRelPath, mBankHeaders[slot]))
		return false;

	/* Construct companion .sxd2 wave body path just like Sony's snd_sys.cpp */
	char bodyPath[260];
	std::snprintf(bodyPath, sizeof(bodyPath), "%s%s2",
		getFileSys().rootPrefix(),
		sxdRelPath[0] == '/' ? (sxdRelPath + 1) : sxdRelPath);

	WpSndxResourceId id = sceSndxResourceRegister(
		mBankHeaders[slot].data, mBankHeaders[slot].size,
		NULL, 0U, bodyPath);
	if (id < 0) {
		mBankHeaders[slot].release();
		return false;
	}
	mBanks[slot] = id;
	return true;
}

bool SndSys::registerMemoryBank(SndBankSlot slot, const void *sxdData, size_t size)
{
	if (!mInitialized || slot < 0 || slot >= SND_BANK_MAX || !sxdData || size == 0U)
		return false;
	unloadBank(slot);

	WpSndxResourceId id = sceSndxResourceRegister(sxdData, size, sxdData, size, NULL);
	if (id < 0)
		return false;
	mBanks[slot] = id;
	return true;
}

void SndSys::unloadBank(SndBankSlot slot)
{
	if (slot < 0 || slot >= SND_BANK_MAX)
		return;
	if (mBanks[slot] > 0) {
		sceSndxResourceUnregister(mBanks[slot], NULL);
		mBanks[slot] = -1;
	}
	mBankHeaders[slot].release();
}

bool SndSys::setupBussFx(SndBankSlot slot, const char *patchName)
{
	if (!mInitialized || slot < 0 || slot >= SND_BANK_MAX || mBanks[slot] <= 0)
		return false;
	uint32_t needed = 0U;
	if (sceSndxBussFxGetNeededBufferSize(mBanks[slot], &needed) < 0)
		return false;
	if (mFxBuffer) {
		std::free(mFxBuffer);
		mFxBuffer = NULL;
	}
	mFxBuffer = std::malloc(needed ? needed : 4096U);
	if (!mFxBuffer)
		return false;
	if (sceSndxBussFxSetup(mBanks[slot], mFxBuffer, needed) < 0)
		return false;
	return sceSndxBussFxPatchByName(patchName) >= 0;
}

WpSndxVoiceHandle SndSys::playSe(uint32_t index, float volume, float pan, float pitch)
{
	if (!mInitialized || mBanks[SND_BANK_COMMON_SE] <= 0)
		return -1;
	return sceSndxPlayByIndex(mBanks[SND_BANK_COMMON_SE], index, volume, pan, pitch, 0);
}

WpSndxVoiceHandle SndSys::playSeByName(SndBankSlot slot, const char *name, float volume, float pan, float pitch)
{
	if (!mInitialized || slot < 0 || slot >= SND_BANK_MAX || mBanks[slot] <= 0)
		return -1;
	return sceSndxPlayByName(mBanks[slot], name, volume, pan, pitch, 0);
}

WpSndxVoiceHandle SndSys::playBgm(SndBankSlot slot, uint32_t index, float volume)
{
	stopBgm();
	if (!mInitialized || slot < 0 || slot >= SND_BANK_MAX || mBanks[slot] <= 0)
		return -1;
	mBgmVoice = sceSndxPlayByIndex(mBanks[slot], index, volume, 0.0f, 1.0f, 1);
	return mBgmVoice;
}

void SndSys::stopBgm()
{
	if (mBgmVoice >= 0) {
		sceSndxVoiceStop(mBgmVoice);
		mBgmVoice = -1;
	}
}

void SndSys::stopAll()
{
	mBgmVoice = -1;
	sceSndxVoiceStopAll();
}

SndSys &getSndSys()
{
	return sSndSys;
}

} /* namespace wp */
