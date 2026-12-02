/*
 * Welcome Park Guide Movie sequence (app0:data/guidemovie/movie.mp4)
 * (wp/prog/app/avplayer/src/avplayer_seq.cpp).
 */
#include "avplayer_seq.h"
#include "menu.h"

#include <cstdlib>
#include <cstring>

namespace wp {

AvPlayerSeq::AvPlayerSeq()
	: mPlayer(NULL), mAudioThread(-1), mAudioPort(-1),
	  mCurVideoData(NULL), mVideoW(960U), mVideoH(544U),
	  mFinished(false), mElapsed(0.0f)
{
}

AvPlayerSeq::~AvPlayerSeq()
{
	leave();
}

void *AvPlayerSeq::allocMem(void *arg, uint32_t align, uint32_t size)
{
	(void)arg;
	(void)align;
	return std::malloc(size);
}

void AvPlayerSeq::freeMem(void *arg, void *mem)
{
	(void)arg;
	std::free(mem);
}

void *AvPlayerSeq::allocTex(void *arg, uint32_t align, uint32_t size)
{
	(void)arg;
	(void)align;
	return std::malloc(size);
}

void AvPlayerSeq::freeTex(void *arg, void *mem)
{
	(void)arg;
	std::free(mem);
}

void AvPlayerSeq::eventCallback(void *arg, int32_t eventId, int32_t sourceId, void *eventData)
{
	(void)sourceId;
	(void)eventData;
	AvPlayerSeq *self = (AvPlayerSeq *)arg;
	if (!self || !self->mPlayer)
		return;
	if (eventId == WP_AVPLAYER_STATE_READY) {
		int32_t cnt = sceAvPlayerStreamCount(self->mPlayer);
		for (int32_t i = 0; i < cnt; ++i) {
			WpAvPlayerStreamInfo info;
			if (sceAvPlayerGetStreamInfo(self->mPlayer, (uint32_t)i, &info) == SCE_OK) {
				if (info.type == WP_AVPLAYER_VIDEO || info.type == WP_AVPLAYER_AUDIO)
					sceAvPlayerEnableStream(self->mPlayer, (uint32_t)i);
			}
		}
		sceAvPlayerStart(self->mPlayer);
	} else if (eventId == WP_AVPLAYER_STATE_STOP) {
		self->mFinished = true;
	}
}

int AvPlayerSeq::audioThreadEntry(SceSize args, void *argp)
{
	(void)args;
	AvPlayerSeq *self = *(AvPlayerSeq **)argp;
	uint8_t *silence = (uint8_t *)std::malloc(0x4000U);
	if (silence)
		std::memset(silence, 0, 0x4000U);

	while (self && self->mPlayer && sceAvPlayerIsActive(self->mPlayer) && !self->mFinished) {
		WpAvPlayerFrameInfo frame;
		std::memset(&frame, 0, sizeof(frame));
		if (sceAvPlayerGetAudioData(self->mPlayer, &frame) && frame.pData && self->mAudioPort >= 0)
			sceAudioOutOutput(self->mAudioPort, frame.pData);
		else if (silence && self->mAudioPort >= 0)
			sceAudioOutOutput(self->mAudioPort, silence);
		else
			sceKernelDelayThread(10000U);
	}

	std::free(silence);
	return sceKernelExitThread(0);
}

bool AvPlayerSeq::enter()
{
	leave();
	mFinished = false;
	mElapsed = 0.0f;

	WpAvPlayerInitData init;
	std::memset(&init, 0, sizeof(init));
	init.memoryReplacement.objectPointer = this;
	init.memoryReplacement.allocate = allocMem;
	init.memoryReplacement.deallocate = freeMem;
	init.memoryReplacement.allocateTexture = allocTex;
	init.memoryReplacement.deallocateTexture = freeTex;
	init.eventReplacement.objectPointer = this;
	init.eventReplacement.eventCallback = eventCallback;

	mPlayer = sceAvPlayerInit(&init);
	if (!mPlayer)
		return false;

	sceAvPlayerSetLooping(mPlayer, 0);
	sceAvPlayerAddSource(mPlayer, "app0:data/guidemovie/movie.mp4");

	mAudioPort = sceAudioOutOpenPort(0, 1024, 48000, 1);
	mAudioThread = sceKernelCreateThread("AudioOutput", audioThreadEntry, 0x100000F6, 0x4000, 0, 0x70000, NULL);
	if (mAudioThread >= 0) {
		AvPlayerSeq *arg = this;
		sceKernelStartThread(mAudioThread, sizeof(arg), &arg);
	}
	return true;
}

void AvPlayerSeq::leave()
{
	mFinished = true;
	if (mPlayer)
		sceAvPlayerStop(mPlayer);
	if (mAudioThread >= 0) {
		sceKernelWaitThreadEnd(mAudioThread, NULL, NULL);
		sceKernelDeleteThread(mAudioThread);
		mAudioThread = -1;
	}
	if (mAudioPort >= 0) {
		sceAudioOutReleasePort(mAudioPort);
		mAudioPort = -1;
	}
	if (mPlayer) {
		sceAvPlayerClose(mPlayer);
		mPlayer = NULL;
	}
	mCurVideoData = NULL;
}

bool AvPlayerSeq::update(float dtSec)
{
	mElapsed += dtSec;
	if (mPlayer && sceAvPlayerIsActive(mPlayer)) {
		WpAvPlayerFrameInfo vframe;
		std::memset(&vframe, 0, sizeof(vframe));
		if (sceAvPlayerGetVideoData(mPlayer, &vframe) && vframe.pData) {
			mCurVideoData = vframe.pData;
			mVideoW = vframe.details.video.width ? vframe.details.video.width : 960U;
			mVideoH = vframe.details.video.height ? vframe.details.video.height : 544U;
		}
	}

	float tx = 0.0f, ty = 0.0f;
	if (getTouchSys().isTapped(WP_TOUCH_PORT_FRONT, &tx, &ty)) {
		if (getMenuSys().hitButton(tx, ty, 12.0f, 6.0f, 110.0f, 36.0f))
			mFinished = true;
	}
	if (getTouchSys().ctrlPressed() & 0x00002000U) /* SCE_CTRL_CIRCLE */
		mFinished = true;

	return !mFinished;
}

void AvPlayerSeq::render(RenderSystem &render)
{
	getMenuSys().drawHeaderBar(render, "GUIDE MOVIE", "PS VITA WELCOME PARK");
	render.drawRect2D(80.0f, 80.0f, 800.0f, 420.0f, 0xFF101824U);
	getMenuSys().drawText(render, 280.0f, 260.0f, 3.0f, 0xFFFFFFFFU, "PLAYING GUIDE MOVIE...");
}

} /* namespace wp */
