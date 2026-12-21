/*
 * musiccore_mp4_decoder.cpp: MusicCoreMp4DecoderThread and musicCoreMapMp4Error
 * (3.650.011-CEX: 0x8120825C..0x81208793, 0x811F9214, vtable 0x81534830).
 */
#include "musiccore_audio_decoders.h"
#include "musiccore_bufpool.h"
#include <std/string.h>
#include <stddef.h>
#include <stdint.h>

static const int kAudioCodecTypeAac = 0x1003;

struct MusicCoreAacConfig {
	uint32_t sampleRate;
	uint32_t coreRate;
	uint32_t err;
	uint8_t sbr;
};

/* 0x8120825C */
MusicCoreMp4DecoderThread::MusicCoreMp4DecoderThread(const char *name)
	: MusicCoreDecoderThreadBase(2, name),
	  m_codecCtrl(NULL),
	  m_workBuf(NULL),
	  m_initialized(0),
	  m_lastFlags(255)
{
	uintptr_t addr = reinterpret_cast<uintptr_t>(m_codecCtrlBuf);
	m_codecCtrl = reinterpret_cast<MusicCoreAudiocodecCtrl *>((addr + 3u) & ~3u);
	sce_paf_memset(m_codecCtrl->codecInfo, 0, sizeof(m_codecCtrl->codecInfo));
	m_cfgSampleRate = 0;
	m_cfgCoreRate = 0;
	m_cfgErr = 0xFFFFFFFFu;
	m_cfgSbr = 0;
	m_curSampleRate = 0;
	m_curCoreRate = 0;
	m_curErr = 0xFFFFFFFFu;
}

/* 0x812082C8 / 0x81208308 */
MusicCoreMp4DecoderThread::~MusicCoreMp4DecoderThread()
{
	if (m_workBuf != NULL) {
		MusicCoreBufPoolMgr::GetInstance()->FreeKind2(m_workBuf);
	}
	if (m_codecCtrl != NULL) {
		m_codecCtrl = NULL;
	}
}

/* 0x81207F34 */
int MusicCoreMp4DecoderThread::OnPipeOutputReady(int arg)
{
	int ret = OnPipeOutputEvent(arg);
	m_evf.Set(4u);
	return ret;
}

/* 0x81207F4E */
int MusicCoreMp4DecoderThread::OnPipeOutputWait()
{
	m_evf.Set(4u);
	return 0;
}

/* 0x81409E2C */
int MusicCoreMp4DecoderThread::OnPipeOutputEvent(int arg)
{
	(void)arg;
	return 0;
}

/* 0x8120834C */
int MusicCoreMp4DecoderThread::SetConfig(const void *data, uint32_t size)
{
	if (data == NULL || size != 16u) {
		m_cfgSbr = 0;
		m_cfgSampleRate = 0;
		m_cfgCoreRate = 0;
		m_cfgErr = 0xFFFFFFFFu;
	}
	const MusicCoreAacConfig *cfg = static_cast<const MusicCoreAacConfig *>(data);
	m_cfgSampleRate = cfg->sampleRate;
	m_cfgCoreRate = cfg->coreRate;
	m_cfgErr = cfg->err;
	m_cfgSbr = cfg->sbr;
	return 0;
}

/* 0x81208382 */
int MusicCoreMp4DecoderThread::OnStart()
{
	if (musicCoreIsAudioCodecLoaded() == 0)
		return -1;

	m_errCount = 0;
	if (m_cfgErr != 0) {
		switch (m_cfgErr) {
		case 0x8010A001u:
			return 17;
		case 0x8010A003u:
			return 20;
		case 0x8010A004u:
			return 19;
		case 0x80280021u:
			return 81;
		case 0x80280022u:
		case 0x80280028u:
			return 95;
		case 0x80280029u:
			return 69;
		case 0x8028002Au:
			return 21;
		default:
			return musicCoreMapMp4Error(m_cfgErr);
		}
	}

	if (m_lastFlags == 2 && m_curCoreRate == m_cfgCoreRate && m_curSbr == m_cfgSbr)
		return 0;

	if (m_codecCtrl == NULL)
		return 4;

	if (SceAudiocodec_E2AF3A54(m_codecCtrl, kAudioCodecTypeAac) < 0)
		return 97;

	if (m_workBuf != NULL) {
		MusicCoreBufPoolMgr::GetInstance()->FreeKind2(m_workBuf);
	}
	m_workBuf = MusicCoreBufPoolMgr::GetInstance()->AllocKind2(2);
	if (m_workBuf == NULL)
		return 4;

	m_initialized = 0;
	uintptr_t aligned = (reinterpret_cast<uintptr_t>(m_workBuf) + 3u) & ~3u;
	m_codecCtrl->workBuf = reinterpret_cast<void *>(aligned);
	sce_paf_memset(m_codecCtrl->codecInfo, 0, sizeof(m_codecCtrl->codecInfo));
	m_codecCtrl->codecInfo[0] = 0;
	*reinterpret_cast<uint32_t *>(m_codecCtrl->codecInfo + 8) = m_cfgCoreRate;
	m_codecCtrl->codecInfo[12] = m_cfgSbr;

	if (SceAudiocodec_1F9A3722(m_codecCtrl, kAudioCodecTypeAac) < 0)
		return -1;

	m_curSampleRate = m_cfgSampleRate;
	m_curCoreRate = m_cfgCoreRate;
	m_curErr = m_cfgErr;
	m_curSbr = m_cfgSbr;
	return 0;
}

/* 0x81207FC8 */
int MusicCoreMp4DecoderThread::OnStop()
{
	if (m_workBuf != NULL) {
		MusicCoreBufPoolMgr::GetInstance()->FreeKind2(m_workBuf);
	}
	return 0;
}

/* 0x81208502 */
int MusicCoreMp4DecoderThread::OnProcess(MusicCorePipeChunk *inChunk,
					 MusicCorePipeChunk *outChunk)
{
	if (inChunk == NULL || outChunk == NULL)
		return 241;

	if (inChunk->flags == 4) {
		int silenceBytes = static_cast<int>(
			((inChunk->durationMs * 4.0f) * static_cast<float>(inChunk->sampleRate)) * 0.001f);
		outChunk->dataSize = silenceBytes;
		sce_paf_memset(outChunk->data, 0, static_cast<size_t>(silenceBytes));
		outChunk->ptsMs = inChunk->ptsMs;
		outChunk->durationMs = inChunk->durationMs;
		outChunk->sampleRate = static_cast<int>(m_cfgSampleRate);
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

	m_lastFlags = inChunk->flags;
	if (inChunk->flags == 2) {
		outChunk->dataSize = 0;
		outChunk->ptsMs = inChunk->ptsMs;
		outChunk->durationMs = inChunk->durationMs;
		outChunk->sampleRate = static_cast<int>(m_cfgSampleRate);
		outChunk->bitRate = inChunk->bitRate;
		outChunk->flags = inChunk->flags;
		outChunk->channels = inChunk->channels;
		return 0;
	}

	m_codecCtrl->inBuf = inChunk->data;
	m_codecCtrl->outBuf = outChunk->data;
	if (SceAudiocodec_E827E04F(m_codecCtrl, kAudioCodecTypeAac) < 0) {
		if (m_errCount >= 10u || SceAudiocodec_1F9A3722(m_codecCtrl, kAudioCodecTypeAac) != 0) {
			outChunk->dataSize = 0;
			outChunk->ptsMs = inChunk->ptsMs;
			outChunk->durationMs = inChunk->durationMs;
			outChunk->sampleRate = static_cast<int>(m_cfgSampleRate);
			outChunk->bitRate = 255;
			outChunk->flags = 3;
			outChunk->trimFront = 0;
			outChunk->trimBack = 0;
			outChunk->channels = inChunk->channels;
			return 97;
		}
		outChunk->dataSize = 0;
		outChunk->ptsMs = inChunk->ptsMs;
		outChunk->durationMs = inChunk->durationMs;
		outChunk->sampleRate = static_cast<int>(m_cfgSampleRate);
		outChunk->bitRate = 255;
		outChunk->flags = inChunk->flags;
		outChunk->trimFront = 0;
		outChunk->trimBack = 0;
		outChunk->channels = inChunk->channels;
		m_errCount++;
		return 0;
	}

	int outBytes = m_codecCtrl->outSize;
	outChunk->dataSize = outBytes;
	uint32_t sampleRate = m_cfgSampleRate;
	uint8_t channels = inChunk->channels;
	if (m_codecCtrl->codecInfo[12] != 0) {
		if (outBytes == (static_cast<int>(channels) << 11)) {
			sampleRate >>= 1;
			m_cfgSampleRate = sampleRate;
			m_codecCtrl->codecInfo[12] = 0;
			m_curSbr = 0;
			m_cfgSbr = 0;
			m_curSampleRate = sampleRate;
		}
	} else if (outBytes == (static_cast<int>(channels) << 12)) {
		sampleRate <<= 1;
		m_cfgSampleRate = sampleRate;
		m_codecCtrl->codecInfo[12] = 1;
		m_curSbr = 1;
		m_cfgSbr = 1;
		m_curSampleRate = sampleRate;
	}

	outChunk->ptsMs = inChunk->ptsMs;
	outChunk->durationMs = inChunk->durationMs;
	outChunk->sampleRate = static_cast<int>(sampleRate);
	outChunk->bitRate = inChunk->bitRate;
	outChunk->flags = inChunk->flags;
	outChunk->eos = inChunk->eos;
	outChunk->trimFront = inChunk->trimFront;
	outChunk->trimBack = inChunk->trimBack;
	outChunk->channels = channels;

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

	if (m_errCount != 0)
		m_errCount = 0;
	return 0;
}

/* 0x8142669C */
bool MusicCoreMp4DecoderThread::IsValid()
{
	return IsThreadReady();
}

/* 0x811F9214 */
int musicCoreMapMp4Error(uint32_t err)
{
	switch (err) {
	case 0u:
		return 0;
	case 0x8010A001u:
		return 17;
	case 0x8010A002u:
		return 18;
	case 0x8010A003u:
		return 20;
	case 0x8010A004u:
		return 19;
	case 0x8010A005u:
		return 33;
	case 0x8010A006u:
		return -1;
	case 0x8010A007u:
		return 5;
	case 0x8010AFF1u:
		return 241;
	case 0x8010AFFFu:
		return 4;
	case 0x80280021u:
	case 0x80280023u:
		return 81;
	case 0x80280022u:
	case 0x80280028u:
		return 95;
	case 0x80280024u:
	case 0x80280025u:
		return 33;
	case 0x80280026u:
	case 0x80280027u:
		return -1;
	case 0x80280029u:
		return 69;
	case 0x8028002Au:
		return 82;
	case 0xFFFFFFFFu:
	default:
		return -1;
	}
}
