/*
 * musiccore_at9_decoder.cpp: MusicCoreAt9DecoderThread
 * (3.650.011-CEX: 0x81208794..0x81208C33, vtable 0x815348A8).
 */
#include "musiccore_audio_decoders.h"
#include "musiccore_bufpool.h"
#include <std/string.h>
#include <stddef.h>
#include <stdint.h>

static const int kAudioCodecTypeAt9 = 0x1004;

/* 0x81208794 */
MusicCoreAt9DecoderThread::MusicCoreAt9DecoderThread(const char *name)
	: MusicCoreDecoderThreadBase(2, name),
	  m_codecCtrl(NULL),
	  m_workBuf(NULL),
	  m_configErr(0)
{
	uintptr_t addr = reinterpret_cast<uintptr_t>(m_codecCtrlBuf);
	m_codecCtrl = reinterpret_cast<MusicCoreAudiocodecCtrl *>((addr + 3u) & ~3u);
	sce_paf_memset(m_codecCtrl->codecInfo, 0, sizeof(m_codecCtrl->codecInfo));
	m_configErr = 0;
	sce_paf_memset(m_configData, 0, sizeof(m_configData));
}

/* 0x812087E8 / 0x81208828 */
MusicCoreAt9DecoderThread::~MusicCoreAt9DecoderThread()
{
	if (m_workBuf != NULL) {
		MusicCoreBufPoolMgr::GetInstance()->FreeKind2(m_workBuf);
	}
	if (m_codecCtrl != NULL) {
		m_codecCtrl = NULL;
	}
}

/* 0x81207F34 (ICF-folded across MP3/AAC/AT9 decoders) */
int MusicCoreAt9DecoderThread::OnPipeOutputReady(int arg)
{
	int ret = OnPipeOutputEvent(arg);
	m_evf.Set(4u);
	return ret;
}

/* 0x81207F4E (ICF-folded across MP3/AAC/AT9 decoders) */
int MusicCoreAt9DecoderThread::OnPipeOutputWait()
{
	m_evf.Set(4u);
	return 0;
}

/* 0x81409E2C */
int MusicCoreAt9DecoderThread::OnPipeOutputEvent(int arg)
{
	(void)arg;
	return 0;
}

/* 0x8120886C */
int MusicCoreAt9DecoderThread::SetConfig(const void *data, uint32_t size)
{
	if (data == NULL || size != 8u) {
		m_configErr = 0xFFFFFFFFu;
		sce_paf_memset(m_configData, 0, sizeof(m_configData));
	}
	const uint32_t *hdr = static_cast<const uint32_t *>(data);
	m_configErr = hdr[0];
	uint32_t copyLen = size;
	if (copyLen > 4u)
		copyLen = 4u;
	sce_paf_memcpy(m_configData, hdr + 1, copyLen);
	return 0;
}

/* 0x812088AC */
int MusicCoreAt9DecoderThread::OnStart()
{
	if (musicCoreIsAudioCodecLoaded() == 0)
		return -1;

	if (m_configErr != 0) {
		switch (m_configErr) {
		case 0x8010A001u:
			return 17;
		case 0x8010A003u:
			return 20;
		case 0x8010A004u:
			return 19;
		case 0x80280022u:
		case 0x80280028u:
			return 95;
		case 0x80280029u:
			return 69;
		case 0x8028002Au:
			return 21;
		case 0x80280031u:
			return 81;
		default:
			return musicCoreMapAt9Error(m_configErr);
		}
	}

	if (m_codecCtrl == NULL)
		return 4;

	if (SceAudiocodec_E2AF3A54(m_codecCtrl, kAudioCodecTypeAt9) < 0)
		return 97;

	if (m_workBuf != NULL) {
		MusicCoreBufPoolMgr::GetInstance()->FreeKind2(m_workBuf);
	}
	m_workBuf = MusicCoreBufPoolMgr::GetInstance()->AllocKind2(2);
	if (m_workBuf == NULL)
		return 4;

	uintptr_t aligned = (reinterpret_cast<uintptr_t>(m_workBuf) + 3u) & ~3u;
	m_codecCtrl->workBuf = reinterpret_cast<void *>(aligned);
	sce_paf_memset(m_codecCtrl->codecInfo, 0, sizeof(m_codecCtrl->codecInfo));
	sce_paf_memcpy(m_codecCtrl->codecInfo, m_configData, sizeof(m_configData));
	if (SceAudiocodec_1F9A3722(m_codecCtrl, kAudioCodecTypeAt9) < 0)
		return -1;
	return 0;
}

/* 0x81207FC8 (ICF-folded across MP3/AAC/AT9 decoders) */
int MusicCoreAt9DecoderThread::OnStop()
{
	if (m_workBuf != NULL) {
		MusicCoreBufPoolMgr::GetInstance()->FreeKind2(m_workBuf);
	}
	return 0;
}

/* 0x812089DC */
int MusicCoreAt9DecoderThread::OnProcess(MusicCorePipeChunk *inChunk,
					 MusicCorePipeChunk *outChunk)
{
	if (inChunk == NULL || outChunk == NULL)
		return 241;
	if (inChunk->data == NULL || outChunk->data == NULL)
		return 241;

	int16_t *pcmPtrs[2];
	pcmPtrs[0] = NULL;
	pcmPtrs[1] = NULL;
	int channels = inChunk->channels;
	for (int ch = 0; ch < channels; ch++) {
		pcmPtrs[ch] = m_pcmBuf[ch];
	}

	m_codecCtrl->outBuf = pcmPtrs;
	m_codecCtrl->inBuf = inChunk->data;

	int consumed = 0;
	int outBytes = 0;
	int64_t outEnd = static_cast<int64_t>(reinterpret_cast<uintptr_t>(outChunk->data)) + outChunk->capacity;
	uint64_t sampleStride = static_cast<uint64_t>(static_cast<uint8_t>(channels)) * 2u;

	do {
		if (SceAudiocodec_E827E04F(m_codecCtrl, kAudioCodecTypeAt9) < 0) {
			outChunk->dataSize = 0;
			outChunk->ptsMs = inChunk->ptsMs;
			outChunk->durationMs = inChunk->durationMs;
			outChunk->sampleRate = inChunk->sampleRate;
			outChunk->channels = inChunk->channels;
			outChunk->sampleStart = inChunk->sampleStart;
			outChunk->sampleEnd = inChunk->sampleEnd;
			return 97;
		}

		int16_t *dst = reinterpret_cast<int16_t *>(
			static_cast<uint8_t *>(outChunk->data) + outBytes);
		int curCh = inChunk->channels;
		for (int i = 0; i < 256; i++) {
			if (static_cast<int64_t>(reinterpret_cast<uintptr_t>(dst)) +
			    static_cast<int64_t>(sampleStride) > outEnd)
				break;
			for (int ch = 0; ch < curCh; ch++) {
				*dst++ = pcmPtrs[ch][i];
				curCh = inChunk->channels;
			}
		}

		consumed += m_codecCtrl->readSize;
		outBytes += m_codecCtrl->outSize;
		if (consumed < inChunk->dataSize) {
			m_codecCtrl->inBuf = static_cast<uint8_t *>(inChunk->data) + consumed;
		}
	} while (consumed < inChunk->dataSize);

	uint32_t sampleStart = inChunk->sampleStart;
	uint32_t frameBytes = static_cast<uint32_t>(inChunk->channels & 0x7F) * 2u;
	uint32_t sampleEnd = inChunk->sampleEnd;
	uint32_t trimFront = sampleStart * frameBytes;
	uint32_t endByte = sampleEnd * frameBytes;
	int finalSize = 0;
	if (endByte > trimFront + frameBytes) {
		finalSize = static_cast<int>(endByte - trimFront + frameBytes);
	}
	if (outChunk->capacity < finalSize) {
		finalSize = outChunk->capacity;
	}
	if (trimFront != 0) {
		sce_paf_memmove(outChunk->data,
				static_cast<uint8_t *>(outChunk->data) + trimFront,
				static_cast<size_t>(finalSize));
		sampleStart = inChunk->sampleStart;
		sampleEnd = inChunk->sampleEnd;
	}

	outChunk->dataSize = finalSize;
	outChunk->ptsMs = inChunk->ptsMs;
	if (outChunk->sampleStart != 0) {
		outChunk->ptsMs = inChunk->ptsMs +
			(static_cast<float>(sampleStart) / static_cast<float>(inChunk->sampleRate)) * 1000.0f;
	}
	outChunk->durationMs = inChunk->durationMs;
	outChunk->sampleRate = inChunk->sampleRate;
	outChunk->channels = inChunk->channels;
	outChunk->sampleStart = sampleStart;
	outChunk->sampleEnd = sampleEnd;
	return 0;
}

/* 0x8142669C */
bool MusicCoreAt9DecoderThread::IsValid()
{
	return IsThreadReady();
}
