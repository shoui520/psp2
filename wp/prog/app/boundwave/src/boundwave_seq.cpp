/*
 * Welcome Park Loop It microphone sampler & dynamic SXD beat sequencer
 * (wp/prog/app/boundwave/src/boundwave_seq.cpp).
 */
#include "boundwave_seq.h"
#include "menu.h"
#include "trophy.h"
#include "cdialog.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace wp {

BoundWaveSeq::BoundWaveSeq()
	: mPackedSxdBuf(NULL), mPackedSxdSize(0U), mMicThread(-1),
	  mRecordingOrb(-1), mMicStop(false), mBeatPhase(0.0f), mLastStep(0U), mActive(false)
{
	std::memset(mOrbs, 0, sizeof(mOrbs));
}

BoundWaveSeq::~BoundWaveSeq()
{
	leave();
}

int BoundWaveSeq::micThreadEntry(SceSize args, void *argp)
{
	(void)args;
	BoundWaveSeq *self = *(BoundWaveSeq **)argp;
	SceUID port = sceAudioInOpenPort(0, 256, 16000, 0);
	int16_t grain[256];

	while (self && !self->mMicStop) {
		int32_t target = self->mRecordingOrb;
		if (target >= 0 && (uint32_t)target < kOrbCount) {
			SoundOrb &orb = self->mOrbs[target];
			uint32_t pos = 0U;
			while (pos + 256U <= kMicSamples && !self->mMicStop && self->mRecordingOrb == target) {
				if (port >= 0 && sceAudioInInput(port, grain) >= 0) {
					std::memcpy(orb.pcm + pos, grain, sizeof(grain));
				} else {
					/* Generate clean test chime if hardware mic is unavailable */
					for (uint32_t i = 0U; i < 256U; ++i) {
						float t = (float)(pos + i) / 16000.0f;
						float freq = 330.0f + (float)target * 110.0f;
						orb.pcm[pos + i] = (int16_t)(std::sin(t * freq * 6.2831853f) * 14000.0f);
					}
					sceKernelDelayThread(16000U);
				}
				pos += 256U;
			}
			orb.sampleCount = pos;
			orb.recorded = (pos > 0U);
			self->mRecordingOrb = -1;
			self->rebuildDynamicSxdBank();
		} else {
			sceKernelDelayThread(10000U);
		}
	}

	if (port >= 0)
		sceAudioInReleasePort(port);
	return sceKernelExitThread(0);
}

void BoundWaveSeq::rebuildDynamicSxdBank()
{
	WpSndxWaveDesc descs[kOrbCount];
	std::memset(descs, 0, sizeof(descs));
	for (uint32_t i = 0U; i < kOrbCount; ++i) {
		descs[i].pcmData = mOrbs[i].pcm;
		descs[i].dataSize = mOrbs[i].sampleCount * sizeof(int16_t);
		descs[i].sampleRate = 16000U;
		descs[i].channels = 1U;
		descs[i].format = 0U;
		std::snprintf(descs[i].name, sizeof(descs[i].name), "m03%u_music0%u", i, i);
	}

	uint32_t needed = 0U;
	if (sceSndxBuilderGetSndxNeededMemorySize(descs, kOrbCount, &needed) != SCE_OK || needed == 0U)
		return;

	uint8_t *buf = (uint8_t *)std::malloc(needed);
	if (!buf)
		return;
	if (sceSndxBuildPackSndxd(descs, kOrbCount, buf, needed) >= 0) {
		getSndSys().unloadBank(SND_BANK_DYNAMIC);
		if (mPackedSxdBuf)
			std::free(mPackedSxdBuf);
		mPackedSxdBuf = buf;
		mPackedSxdSize = needed;
		getSndSys().registerMemoryBank(SND_BANK_DYNAMIC, mPackedSxdBuf, mPackedSxdSize);
	} else {
		std::free(buf);
	}
}

bool BoundWaveSeq::enter()
{
	leave();
	std::memset(mOrbs, 0, sizeof(mOrbs));
	for (uint32_t i = 0U; i < kOrbCount; ++i) {
		mOrbs[i].angle = (float)i * 2.0943951f;
		mOrbs[i].radius = 135.0f;
		mOrbs[i].pitch = 1.0f;
		/* Pre-populate gentle harmonic tones so orbs are immediately playable */
		for (uint32_t s = 0U; s < kMicSamples / 2U; ++s) {
			float t = (float)s / 16000.0f;
			float env = 1.0f - (float)s / (float)(kMicSamples / 2U);
			float freq = 261.63f * (float)(i + 1U);
			mOrbs[i].pcm[s] = (int16_t)(std::sin(t * freq * 6.2831853f) * env * 12000.0f);
		}
		mOrbs[i].sampleCount = kMicSamples / 2U;
		mOrbs[i].recorded = true;
	}
	rebuildDynamicSxdBank();

	mMicStop = false;
	mRecordingOrb = -1;
	mMicThread = sceKernelCreateThread("micThread", micThreadEntry, 0x10000100, 0x8000, 0, 0, NULL);
	if (mMicThread >= 0) {
		BoundWaveSeq *arg = this;
		sceKernelStartThread(mMicThread, sizeof(arg), &arg);
	}

	mBeatPhase = 0.0f;
	mLastStep = 0U;
	mActive = true;
	getSndSys().loadBank(SND_BANK_MINIGAME, "sound/WP_SW_SE.sxd");
	return true;
}

void BoundWaveSeq::leave()
{
	mActive = false;
	mMicStop = true;
	mRecordingOrb = -1;
	if (mMicThread >= 0) {
		sceKernelWaitThreadEnd(mMicThread, NULL, NULL);
		sceKernelDeleteThread(mMicThread);
		mMicThread = -1;
	}
	getSndSys().unloadBank(SND_BANK_DYNAMIC);
	if (mPackedSxdBuf) {
		std::free(mPackedSxdBuf);
		mPackedSxdBuf = NULL;
		mPackedSxdSize = 0U;
	}
}

void BoundWaveSeq::triggerOrb(uint32_t index)
{
	if (index >= kOrbCount)
		return;
	char name[32];
	std::snprintf(name, sizeof(name), "m03%u_music0%u", index, index);
	getSndSys().playSeByName(SND_BANK_DYNAMIC, name, 0.9f, (float)index - 1.0f, mOrbs[index].pitch);
	getCommonDialogMgr().saveData().loopItPlayCount++;
	getTrophySys().unlockTrophy(WP_TROPHY_LOOP_IT_PLAYER);
}

bool BoundWaveSeq::update(float dtSec)
{
	if (!mActive)
		return false;

	TouchSys &input = getTouchSys();
	float tapX = 0.0f, tapY = 0.0f;
	bool tapped = input.isTapped(WP_TOUCH_PORT_FRONT, &tapX, &tapY);

	if (tapped && getMenuSys().hitButton(tapX, tapY, 12.0f, 6.0f, 110.0f, 36.0f))
		return false;
	if (input.ctrlPressed() & 0x00002000U)
		return false;

	mBeatPhase += dtSec * 1.5f;
	uint32_t curStep = (uint32_t)(mBeatPhase * 2.0f);
	if (curStep != mLastStep) {
		mLastStep = curStep;
		uint32_t idx = curStep % kOrbCount;
		if (mOrbs[idx].playing)
			triggerOrb(idx);
	}

	if (tapped) {
		for (uint32_t i = 0U; i < kOrbCount; ++i) {
			float ox = 480.0f + std::cos(mOrbs[i].angle + mBeatPhase * 0.4f) * mOrbs[i].radius;
			float oy = 290.0f + std::sin(mOrbs[i].angle + mBeatPhase * 0.4f) * mOrbs[i].radius;
			float dx = tapX - ox;
			float dy = tapY - oy;
			if (dx * dx + dy * dy <= 52.0f * 52.0f) {
				mOrbs[i].playing = !mOrbs[i].playing;
				triggerOrb(i);
			}
			float recX = 720.0f;
			float recY = 120.0f + (float)i * 110.0f;
			if (getMenuSys().hitButton(tapX, tapY, recX, recY, 200.0f, 68.0f))
				mRecordingOrb = (int32_t)i;
		}
	}

	return true;
}

void BoundWaveSeq::render(RenderSystem &render)
{
	const char *status = (mRecordingOrb >= 0) ? "RECORDING MIC..." : "TAP ORBS TO LOOP";
	getMenuSys().drawHeaderBar(render, "LOOP IT", status);

	/* Center speaker ring */
	render.drawCircle2D(480.0f, 290.0f, 140.0f, 0xFF203448U);
	render.drawCircle2D(480.0f, 290.0f, 52.0f, 0xFF3890D0U);

	static const uint32_t kOrbCols[kOrbCount] = { 0xFF50E050U, 0xFF40B0FFU, 0xFFE060FFU };
	for (uint32_t i = 0U; i < kOrbCount; ++i) {
		float ox = 480.0f + std::cos(mOrbs[i].angle + mBeatPhase * 0.4f) * mOrbs[i].radius;
		float oy = 290.0f + std::sin(mOrbs[i].angle + mBeatPhase * 0.4f) * mOrbs[i].radius;
		render.drawCircle2D(ox, oy, mOrbs[i].playing ? 46.0f : 38.0f, kOrbCols[i]);
		char lbl[16];
		std::snprintf(lbl, sizeof(lbl), "MIC %u", i + 1U);
		getMenuSys().drawText(render, ox - 28.0f, oy - 8.0f, 2.0f, 0xFFFFFFFFU, lbl);

		float recX = 720.0f;
		float recY = 120.0f + (float)i * 110.0f;
		uint32_t btnCol = (mRecordingOrb == (int32_t)i) ? 0xFF3030E0U : 0xFF385070U;
		char recLbl[24];
		std::snprintf(recLbl, sizeof(recLbl), "REC ORB %u", i + 1U);
		getMenuSys().drawButton(render, recX, recY, 200.0f, 68.0f, btnCol, recLbl);
	}
}

} /* namespace wp */
