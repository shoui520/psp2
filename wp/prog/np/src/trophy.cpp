/*
 * Welcome Park NP Trophy (NPWR02174) & Activity manager
 * (wp/prog/np/src/trophy.cpp).
 */
#include "trophy.h"

#include <cstring>

namespace wp {

static TrophySys sTrophySys;

struct WpNpCommId {
	char data[9];
	char term;
	uint8_t num;
	uint8_t pad;
};

struct WpNpCommSignature {
	uint8_t data[160];
};

TrophySys::TrophySys()
	: mInitialized(false), mContext(-1), mHandle(-1),
	  mUnlockedMask(0U), mPendingTrophyId(-1), mWorkerThread(-1)
{
	std::memset(&mLock, 0, sizeof(mLock));
}

TrophySys::~TrophySys()
{
	finalize();
}

bool TrophySys::initialize()
{
	if (mInitialized)
		return true;

	WpKernelLwMutexOptParam opt;
	opt.size = sizeof(opt);
	sceKernelCreateLwMutex(&mLock, "WpTrophyLock", 2U, 0, &opt);

	sceNpInit(NULL);
	sceNpActivityInit(NULL);
	if (sceNpTrophyInit(NULL) >= 0) {
		WpNpCommId commId;
		WpNpCommSignature commSig;
		std::memset(&commId, 0, sizeof(commId));
		std::memset(&commSig, 0, sizeof(commSig));
		std::memcpy(commId.data, "NPWR02174", 9U);
		commId.num = 0U;

		if (sceNpTrophyCreateContext(&mContext, &commId, &commSig, 0ULL) >= 0)
			sceNpTrophyCreateHandle(&mHandle);
	}

	mInitialized = true;
	return true;
}

void TrophySys::finalize()
{
	if (!mInitialized)
		return;
	if (mWorkerThread >= 0) {
		sceKernelWaitThreadEnd(mWorkerThread, NULL, NULL);
		sceKernelDeleteThread(mWorkerThread);
		mWorkerThread = -1;
	}
	if (mHandle >= 0) {
		sceNpTrophyDestroyHandle(mHandle);
		mHandle = -1;
	}
	if (mContext >= 0) {
		sceNpTrophyDestroyContext(mContext);
		mContext = -1;
	}
	sceNpTrophyTerm();
	sceNpActivityTerm();
	sceNpTerm();
	sceKernelDeleteLwMutex(&mLock);
	mInitialized = false;
}

int TrophySys::queryThreadEntry(SceSize args, void *argp)
{
	(void)args;
	TrophySys *self = *(TrophySys **)argp;
	if (self && self->mContext >= 0 && self->mHandle >= 0) {
		uint32_t flagArray[4];
		uint32_t count = 0U;
		std::memset(flagArray, 0, sizeof(flagArray));
		if (sceNpTrophyGetTrophyUnlockState(self->mContext, self->mHandle, flagArray, &count) >= 0) {
			wpLockLwMutex(&self->mLock);
			self->mUnlockedMask = flagArray[0];
			wpUnlockLwMutex(&self->mLock);
		}
	}
	return sceKernelExitDeleteThread(0);
}

int TrophySys::unlockThreadEntry(SceSize args, void *argp)
{
	(void)args;
	TrophySys *self = *(TrophySys **)argp;
	if (self && self->mContext >= 0 && self->mHandle >= 0 && self->mPendingTrophyId >= 0) {
		int32_t platId = -1;
		int32_t tid = self->mPendingTrophyId;
		if (sceNpTrophyUnlockTrophy(self->mContext, self->mHandle, tid, &platId) >= 0) {
			wpLockLwMutex(&self->mLock);
			self->mUnlockedMask |= (1U << (uint32_t)tid);
			wpUnlockLwMutex(&self->mLock);
		}
	}
	return sceKernelExitDeleteThread(0);
}

void TrophySys::requestRefresh()
{
	if (!mInitialized || mContext < 0 || mHandle < 0)
		return;
	SceUID th = sceKernelCreateThread("TrophyGetUnlockInfo", queryThreadEntry, 0x10000100, 0x4000, 0, 0, NULL);
	if (th >= 0) {
		TrophySys *arg = this;
		sceKernelStartThread(th, sizeof(arg), &arg);
	}
}

void TrophySys::unlockTrophy(WpTrophyId trophyId)
{
	if (!mInitialized || trophyId < 0 || trophyId >= WP_TROPHY_COUNT)
		return;
	if (isUnlocked(trophyId))
		return;

	wpLockLwMutex(&mLock);
	mUnlockedMask |= (1U << (uint32_t)trophyId);
	mPendingTrophyId = (int32_t)trophyId;
	wpUnlockLwMutex(&mLock);

	if (mContext >= 0 && mHandle >= 0) {
		SceUID th = sceKernelCreateThread("TrophyUnlock", unlockThreadEntry, 0x10000100, 0x4000, 0, 0, NULL);
		if (th >= 0) {
			TrophySys *arg = this;
			sceKernelStartThread(th, sizeof(arg), &arg);
		}
	}
}

bool TrophySys::isUnlocked(WpTrophyId trophyId) const
{
	if (trophyId < 0 || trophyId >= WP_TROPHY_COUNT)
		return false;
	return (mUnlockedMask & (1U << (uint32_t)trophyId)) != 0U;
}

uint32_t TrophySys::unlockedCount() const
{
	uint32_t count = 0U;
	for (int i = 0; i < WP_TROPHY_COUNT; ++i) {
		if (mUnlockedMask & (1U << (uint32_t)i))
			count++;
	}
	return count;
}

TrophySys &getTrophySys()
{
	return sTrophySys;
}

} /* namespace wp */
