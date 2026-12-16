#include "PlayerImpl.h"
#include "AudioOutVita.h"
#include "AvcDecoderVita.h"
#include "CryptOpenSsl.h"
#include "GaikaiProfiler.h"

#include <iostream>
#include <kernel/threadmgr.h>

struct AvcDecodeFrameEx : public AvcDecodeFrame {
	int frameId;
};

bool PlayerImpl::platformInit()
{
	setCryptoCallbacks(
		&gk_aes128EcbEncrypt,
		&gk_hmacSha256,
		&gk_ecdhGenerateKeyPair,
		&gk_ecdhComputeSharedSecret);
	m_platformCtx = new PictureDecodeContext(this);
	m_platformCtx->m_decodeThread = new WorkerThread(
		"Picture Decode Thread", 5, 0,
		&PictureDecodeContext::decodeThreadFunc, m_platformCtx,
		false, 0x8000);
	return true;
}

int PlayerImpl::platformTerm()
{
	m_platformCtx->m_stop = true;
	m_platformCtx->m_decodeThread->stop();
	if (m_platformCtx->m_decodeThread != 0)
		delete m_platformCtx->m_decodeThread;
	m_platformCtx->m_decodeThread = 0;
	avcdecTerm();
	if (m_enableAudio)
		audioOutTerm();
	if (m_platformCtx != 0)
		delete m_platformCtx;
	m_platformCtx = 0;
	return 0;
}

void PlayerImpl::platformUpdate()
{
}

void PlayerImpl::platformInitVideo(int width, int height, int fps)
{
	(void)fps;
	int alignedW = (width + 15) & ~15;
	int alignedH = (height + 15) & ~15;
	if (avcdecInit(alignedW, alignedH, 9) >= 0) {
		if (m_platformCtx->allocBuffers(alignedW, alignedH)) {
			m_videoInitialized = true;
			m_platformCtx->m_decodeThread->start();
		}
	} else if (m_listener != 0) {
		std::string msg("failed to initalize video decoder");
		m_listener->onError(0x001607E0, msg);
	}
}

int PlayerImpl::platformInitAudio(int sampleRate, int bits, int channels, bool isFloat, uint32_t frameSize)
{
	(void)bits;
	(void)isFloat;
	(void)frameSize;
	if (m_enableAudio) {
		int err = audioOutInit(sampleRate, channels);
		if (err < 0)
			return err;
	}
	m_audioInitialized = true;
	return 1;
}

int PlayerImpl::platformDecodeVideo(MediaFrame *frame, bool *shouldDelete)
{
	*shouldDelete = true;
	if (GaikaiProfiler::isEnabled() && GaikaiProfiler::getInstance() != 0)
		GaikaiProfiler::getInstance()->markEvent(GaikaiProfiler::Category_VideoDecode, frame->getFrameId());
	int ret = avcdecDecodeAu(frame->getData(), frame->getSize(), 2000);
	m_platformCtx->m_decodeEvent.set();
	if (ret != 0) {
		if (GaikaiProfiler::isEnabled() && GaikaiProfiler::getInstance() != 0)
			GaikaiProfiler::getInstance()->markEvent(GaikaiProfiler::Category_VideoDecode, frame->getFrameId());
		return 2;
	}
	if (!frame->m_isConfig) {
		int frameId = frame->getFrameId();
		m_platformCtx->m_frameIdQueue.push(frameId);
	}
	return 0;
}

int PlayerImpl::platformDecodeAudio(MediaFrame *frame)
{
	if (m_listener != 0)
		m_listener->onAudioFrame(frame->getData(), frame->getSize());
	if (m_enableAudio)
		audioOutWrite(static_cast<char *>(frame->getData()), frame->getSize());
	if (GaikaiProfiler::isEnabled() && GaikaiProfiler::getInstance() != 0)
		GaikaiProfiler::getInstance()->markEvent(GaikaiProfiler::Category_AudioFrameLifetime, frame->getFrameId());
	return 0;
}

PictureDecodeContext::PictureDecodeContext(PlayerImpl *owner)
	: m_player(owner),
	  m_frameSize(0),
	  m_bufIndex(0),
	  m_stop(false),
	  m_frameIdQueue(0),
	  m_decodeEvent(false, 0)
{
	for (int i = 0; i < 4; ++i)
		m_frameBuffers[i] = 0;
}

PictureDecodeContext::~PictureDecodeContext()
{
	freeBuffers();
}

bool PictureDecodeContext::allocBuffers(int width, int height)
{
	m_frameSize = static_cast<uint32_t>(3 * height * width) >> 1;
	if (m_player->m_listener == 0)
		return false;
	uint8_t *base = static_cast<uint8_t *>(m_player->m_listener->allocVideoBuffers(4 * m_frameSize));
	if (base == 0)
		return false;
	for (int i = 0; i < 4; ++i)
		m_frameBuffers[i] = base + i * m_frameSize;
	return true;
}

void PictureDecodeContext::freeBuffers()
{
	if (m_player->m_listener != 0)
		m_player->m_listener->freeVideoBuffers();
	for (int i = 0; i < 4; ++i)
		m_frameBuffers[i] = 0;
}

void PictureDecodeContext::decodeThreadFunc(void *arg)
{
	PictureDecodeContext *self = static_cast<PictureDecodeContext *>(arg);
	if (!self->m_stop && self->m_decodeEvent.timedWait(100)) {
		self->m_decodeEvent.reset();
		int gotPic = 1;
		while (gotPic == 1 && !self->m_stop) {
			AvcDecodeFrameEx frame;
			frame.pBuffer = self->m_frameBuffers[self->m_bufIndex];
			avcdecSetupPicture(&frame);
			gotPic = avcdecDecodeGetPicture(&frame, 500000);
			if (gotPic == 1) {
				int frameId = -1;
				if (self->m_frameIdQueue.pop(&frameId, 0)) {
					if (GaikaiProfiler::isEnabled() && GaikaiProfiler::getInstance() != 0)
						GaikaiProfiler::getInstance()->markEvent(GaikaiProfiler::Category_VideoDecode, frameId);
					if (GaikaiProfiler::isEnabled() && GaikaiProfiler::getInstance() != 0)
						GaikaiProfiler::getInstance()->recordInt32(
							GaikaiProfiler::Category_VideoDecoderFrameQueue,
							frameId,
							static_cast<int32_t>(self->m_frameIdQueue.size()));
				}
				frame.frameId = frameId;
				if (self->m_player->m_listener != 0) {
					VideoFrameOutput out;
					out.data = frame.pBuffer;
					out.size = self->m_frameSize;
					out.height = self->m_player->m_videoHeight;
					out.width = self->m_player->m_videoWidth;
					out.format = 0;
					out.cropHeight = static_cast<int>(frame.picture.frame.frameHeight);
					out.cropWidth = static_cast<int>(frame.picture.frame.frameWidth);
					self->m_player->m_listener->onVideoFrame(&out);
				}
				self->m_bufIndex = (self->m_bufIndex + 1) % 4;
				if (GaikaiProfiler::isEnabled() && GaikaiProfiler::getInstance() != 0)
					GaikaiProfiler::getInstance()->markEvent(GaikaiProfiler::Category_VideoFrameLifetime, frameId);
			}
		}
		sceKernelDelayThread(1000);
	}
}
