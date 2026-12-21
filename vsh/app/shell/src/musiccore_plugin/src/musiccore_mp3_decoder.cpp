/*
 * musiccore_mp3_decoder.cpp: MusicCoreMp3DecoderThread
 * (3.650.011-CEX: 0x81207E74..0x8120825B, vtable 0x815347B8).
 */
#include "musiccore_audio_decoders.h"
#include "musiccore_bufpool.h"
#include <std/string.h>
#include <stddef.h>
#include <stdint.h>

static const int kAudioCodecTypeMp3 = 0x1002;

/* 0x81207E74 */
MusicCoreMp3DecoderThread::MusicCoreMp3DecoderThread(const char *name)
	: MusicCoreDecoderThreadBase(2, name),
	  m_codecCtrl(NULL),
	  m_workBuf(NULL),
	  m_initialized(0)
{
	uintptr_t addr = reinterpret_cast<uintptr_t>(m_codecCtrlBuf);
	m_codecCtrl = reinterpret_cast<MusicCoreAudiocodecCtrl *>((addr + 3u) & ~3u);
}

/* 0x81207EB0 / 0x81207EF0 */
MusicCoreMp3DecoderThread::~MusicCoreMp3DecoderThread()
{
	if (m_workBuf != NULL) {
		MusicCoreBufPoolMgr::GetInstance()->FreeKind2(m_workBuf);
	}
	if (m_codecCtrl != NULL) {
		m_codecCtrl = NULL;
	}
}

/* 0x81207F34 */
int MusicCoreMp3DecoderThread::OnPipeOutputReady(int arg)
{
	int ret = OnPipeOutputEvent(arg);
	m_evf.Set(4u);
	return ret;
}

/* 0x81207F4E */
int MusicCoreMp3DecoderThread::OnPipeOutputWait()
{
	m_evf.Set(4u);
	return 0;
}

/* 0x81409E2C */
int MusicCoreMp3DecoderThread::OnPipeOutputEvent(int arg)
{
	(void)arg;
	return 0;
}

/* 0x814098DC */
int MusicCoreMp3DecoderThread::SetConfig(const void *data, uint32_t size)
{
	(void)data;
	(void)size;
	return 0;
}

/* 0x81207F5E */
int MusicCoreMp3DecoderThread::OnStart()
{
	if (musicCoreIsAudioCodecLoaded() == 0)
		return -1;
	if (m_codecCtrl == NULL)
		return 4;
	if (SceAudiocodec_E2AF3A54(m_codecCtrl, kAudioCodecTypeMp3) < 0)
		return 97;

	m_workBuf = MusicCoreBufPoolMgr::GetInstance()->AllocKind2(2);
	if (m_workBuf == NULL)
		return 4;

	m_initialized = 0;
	uintptr_t aligned = (reinterpret_cast<uintptr_t>(m_workBuf) + 3u) & ~3u;
	m_codecCtrl->workBuf = reinterpret_cast<void *>(aligned);
	if (SceAudiocodec_1F9A3722(m_codecCtrl, kAudioCodecTypeMp3) < 0)
		return -1;
	return 0;
}

/* 0x81207FC8 */
int MusicCoreMp3DecoderThread::OnStop()
{
	if (m_workBuf != NULL) {
		MusicCoreBufPoolMgr::GetInstance()->FreeKind2(m_workBuf);
	}
	return 0;
}

/* 0x81207FE2 */
int MusicCoreMp3DecoderThread::OnProcess(MusicCorePipeChunk *inChunk,
					 MusicCorePipeChunk *outChunk)
{
	if (inChunk == NULL || outChunk == NULL)
		return 241;

	if (inChunk->flags == 4) {
		int silenceBytes = static_cast<int>(
			((inChunk->durationMs * 4.0f) * static_cast<float>(inChunk->sampleRate)) * 0.001f);
		if (outChunk->capacity < silenceBytes)
			silenceBytes = outChunk->capacity;
		outChunk->dataSize = silenceBytes;
		sce_paf_memset(outChunk->data, 0, static_cast<size_t>(silenceBytes));
		outChunk->ptsMs = inChunk->ptsMs;
		outChunk->durationMs = inChunk->durationMs;
		outChunk->sampleRate = inChunk->sampleRate;
		outChunk->bitRate = inChunk->bitRate;
		outChunk->flags = inChunk->flags;
		outChunk->eos = inChunk->eos;
		outChunk->trimFront = 0;
		outChunk->trimBack = 0;
		outChunk->channels = inChunk->channels;
		return 0;
	}

	if (inChunk->data == NULL || outChunk->data == NULL)
		return 241;

	if (inChunk->flags == 1 && inChunk->eos != 0) {
		if (SceAudiocodec_1F9A3722(m_codecCtrl, kAudioCodecTypeMp3) < 0)
			return -1;
	}

	uint32_t *inSizeField = reinterpret_cast<uint32_t *>(m_codecCtrl->codecInfo);
	*inSizeField = static_cast<uint32_t>(inChunk->dataSize);
	m_codecCtrl->inBuf = inChunk->data;
	m_codecCtrl->outBuf = outChunk->data;

	if (SceAudiocodec_E827E04F(m_codecCtrl, kAudioCodecTypeMp3) < 0) {
		if (m_codecCtrl->error == -8) {
			int silenceBytes = 0;
			if (inChunk->eos == 0) {
				silenceBytes = static_cast<int>(
					(inChunk->durationMs * 4.0f) /
					(1000.0f / static_cast<float>(inChunk->sampleRate)));
			}
			outChunk->dataSize = silenceBytes;
			if (outChunk->capacity < silenceBytes)
				silenceBytes = outChunk->capacity;
			sce_paf_memset(outChunk->data, 0, static_cast<size_t>(silenceBytes));
			outChunk->ptsMs = inChunk->ptsMs;
			outChunk->durationMs = inChunk->durationMs;
			outChunk->sampleRate = inChunk->sampleRate;
			outChunk->bitRate = inChunk->bitRate;
			outChunk->flags = inChunk->flags;
			outChunk->eos = inChunk->eos;
			outChunk->trimFront = 0;
			outChunk->trimBack = 0;
			outChunk->channels = inChunk->channels;
			return 0;
		}
		outChunk->dataSize = 0;
		outChunk->ptsMs = inChunk->ptsMs;
		outChunk->durationMs = inChunk->durationMs;
		outChunk->sampleRate = inChunk->sampleRate;
		outChunk->bitRate = 255;
		outChunk->flags = 3;
		outChunk->trimFront = 0;
		outChunk->trimBack = 0;
		outChunk->channels = inChunk->channels;
		return 97;
	}

	int outBytes = 0;
	if (inChunk->eos == 0)
		outBytes = m_codecCtrl->outSize;
	outChunk->dataSize = outBytes;
	outChunk->ptsMs = inChunk->ptsMs;
	outChunk->durationMs = inChunk->durationMs;
	outChunk->sampleRate = inChunk->sampleRate;
	outChunk->bitRate = inChunk->bitRate;
	outChunk->flags = inChunk->flags;
	outChunk->eos = inChunk->eos;
	outChunk->trimFront = inChunk->trimFront;
	outChunk->trimBack = inChunk->trimBack;
	outChunk->channels = inChunk->channels;

	if (outBytes > 0) {
		int curBytes = outBytes;
		if (inChunk->trimFront != 0) {
			int trimBytes = static_cast<int>(inChunk->trimFront & 0x3FFFu) * 4;
			if (trimBytes > curBytes)
				return 81;
			int moveBytes = (curBytes > trimBytes) ? (curBytes - trimBytes) : 0;
			if (outChunk->capacity < moveBytes)
				moveBytes = outChunk->capacity;
			uint8_t *dst = static_cast<uint8_t *>(outChunk->data);
			sce_paf_memmove(dst, dst + trimBytes, static_cast<size_t>(moveBytes));
			curBytes = outChunk->dataSize - trimBytes;
			outChunk->dataSize = curBytes;
		}
		if (inChunk->trimBack != 0) {
			int trimBytes = static_cast<int>(inChunk->trimBack & 0x3FFFu) * 4;
			if (trimBytes > curBytes)
				return 81;
			outChunk->dataSize = curBytes - trimBytes;
		}
	}
	return 0;
}

/* 0x8142669C */
bool MusicCoreMp3DecoderThread::IsValid()
{
	return IsThreadReady();
}
