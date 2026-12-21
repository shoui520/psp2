/*
 * musiccore_mp4_factory.cpp: MusicCoreMp4Factory and MusicCoreMp4ParserThread
 * (3.650.011-CEX: 0x811F8CAA..0x811FA247, vtables 0x81533AFC, 0x81533B0C).
 */
#include "musiccore_codec_helper.h"
#include "musiccore_pipeline.h"
#include "musiccore_audio_decoders.h"
#include "musiccore_mp4_parser.h"
#include "musiccore_heap.h"
#include "musiccore_thread.h"
#include <allocator/heap_allocator.h>
#include <std/string.h>
#include <std/new>
#include <stddef.h>
#include <stdint.h>

static const uint32_t kMusicCoreMp4Fourcc = 0x204D5034u; /* "MP4 " */
static uint32_t s_mp4LastSampleRate = 0;

/* 0x811F9214 */
int musicCoreMapMp4Error(uint32_t err)
{
	if (err <= 0x8010A007u) {
		if (err == 0u)
			return 0;
		if (err > 0x8010A000u) {
			switch (err) {
			case 0x8010A001u: return 17;
			case 0x8010A002u: return 18;
			case 0x8010A003u: return 20;
			case 0x8010A004u: return 19;
			case 0x8010A005u: return 33;
			case 0x8010A006u: return -1;
			case 0x8010A007u: return 5;
			}
		}
		return -1;
	}
	if (err <= 0x80280020u) {
		if (err > 0x8010AFF1u) {
			if (err == 0x8010AFFFu)
				return 4;
		} else if (err > 0x8010AFF0u) {
			return 241;
		}
		return -1;
	}
	if (err > 0x8028002Au)
		return -1;
	switch (err) {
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
	}
	return -1;
}

/* vtable 0x81533B0C + -4 (0x81533B74), size 0x88 */
class MusicCoreMp4ParserThread : public MusicCoreParserThreadBase {
public:
	MusicCoreMp4ParserThread(const char *name, int srcMode);
	virtual ~MusicCoreMp4ParserThread();
	virtual int OnPipeOutputEvent(int arg);
	virtual int OnStart();
	virtual int OnStop();
	virtual int OnProcess(MusicCorePipeChunk *outChunk);
	virtual int LookupCachedParser(const char *path, MusicCoreParserBase **outParser);
	virtual int SetParser(MusicCoreParserBase *parser);
	virtual int SetNextParser(MusicCoreParserBase *parser);
	virtual bool HasNextParser();
	virtual const void *GetConfig(uint32_t *outSize);
	virtual void SetSpeed(int speed);
	virtual int SetStartMs(int startMs);
	virtual int SetEndMs(int endMs);
	virtual int GetDurationMs();
	virtual int SeekMs(int posMs);
	virtual int ResetPosition();
	virtual int GetSpeed();
	virtual int GetStartMs();
	virtual int GetEndMs();
	virtual bool IsValid();

private:
	int m_srcMode;				/* +0x30 */
	int m_speed;				/* +0x34 */
	int m_startMs;				/* +0x38 */
	int m_endMs;				/* +0x3C */
	uint32_t m_durationMs;			/* +0x40 */
	int m_curSpeed;				/* +0x44 */
	int m_curSampleIdx;			/* +0x48 */
	float m_frameDurMs;			/* +0x4C */
	uint8_t m_seekDirty;			/* +0x50 */
	uint8_t m_seekPad[3];			/* +0x51..+0x53 */
	int m_pendingSeek;			/* +0x54 */
	MusicCoreFileStream *m_curStream;	/* +0x58 */
	MusicCoreFileStream *m_nextStream;	/* +0x5C */
	MusicCoreMp4Reader *m_curReader;	/* +0x60 */
	MusicCoreMp4Reader *m_nextReader;	/* +0x64 */
	MusicCoreMp4Parser *m_curParser;	/* +0x68 */
	MusicCoreMp4Parser *m_nextParser;	/* +0x6C */
	uint8_t m_valid;			/* +0x70 */
	uint8_t m_validPad[3];			/* +0x71..+0x73 */
	uint32_t m_cfgOutRate;			/* +0x74 */
	uint32_t m_cfgCoreRate;			/* +0x78 */
	int m_cfgErr;				/* +0x7C */
	uint8_t m_cfgHasSbr;			/* +0x80 */
	uint8_t m_cfgSbrPad[3];			/* +0x81..+0x83 */
	int m_skipCount;			/* +0x84 */
};

/* 0x811F8F24 */
MusicCoreMp4ParserThread::MusicCoreMp4ParserThread(const char *name, int srcMode)
	: MusicCoreParserThreadBase(1, name),
	  m_srcMode(srcMode),
	  m_speed(0),
	  m_startMs(-1),
	  m_endMs(-1),
	  m_durationMs(0xFFFFFFFFu),
	  m_curSpeed(0),
	  m_curSampleIdx(-1),
	  m_frameDurMs(0.0f),
	  m_seekDirty(0),
	  m_pendingSeek(0),
	  m_curStream(NULL),
	  m_nextStream(NULL),
	  m_curReader(NULL),
	  m_nextReader(NULL),
	  m_curParser(NULL),
	  m_nextParser(NULL),
	  m_valid(1),
	  m_cfgOutRate(0),
	  m_cfgCoreRate(0),
	  m_cfgErr(0),
	  m_cfgHasSbr(0),
	  m_skipCount(0)
{
}

/* 0x811F8F8C / 0x811F9010 */
MusicCoreMp4ParserThread::~MusicCoreMp4ParserThread()
{
	if (m_nextParser != NULL) {
		if (m_curParser == m_nextParser) {
			m_curParser = NULL;
			m_curReader = NULL;
			m_curStream = NULL;
		}
		MusicCoreParserBase *p = m_nextParser;
		musicCoreCloseParser(&p, 1);
		m_nextParser = NULL;
		m_nextReader = NULL;
		m_nextStream = NULL;
	}
	if (m_curParser != NULL) {
		MusicCoreParserBase *p = m_curParser;
		musicCoreCloseParser(&p, 1);
		m_curParser = NULL;
		m_curReader = NULL;
		m_curStream = NULL;
	}
	m_cfgOutRate = 0;
	m_cfgCoreRate = 0;
	m_cfgErr = 0;
	m_cfgHasSbr = 0;
}

/* 0x811F9020 */
bool MusicCoreMp4ParserThread::IsValid()
{
	return (m_valid == 1) && IsThreadReady();
}

/* 0x811F97C2 */
int MusicCoreMp4ParserThread::OnPipeOutputEvent(int arg)
{
	if (arg == 0)
		return 0;
	MusicCoreMp4FramePacket pkt;
	pkt.data = (void *)-1;
	pkt.size = 0xFFFFFFFFu;
	pkt.sampleRate = 0xFFFFFFFFu;
	pkt.samplesPerFrame = 0xFFFFFFFFu;
	pkt.profile = 0xFFu;
	pkt.channels = 0xFFu;
	pkt.extraFlags = 0xFFFFu;
	pkt.pinToken = (void *)(uintptr_t)arg;
	pkt.encoderDelay = 0xFFFFu;
	pkt.encoderPadding = 0xFFFFu;
	int err = -1;
	m_curReader->ReleaseFrame(pkt, &err);
	return (err != 0) ? -1 : 0;
}

/* 0x811F903A */
int MusicCoreMp4ParserThread::LookupCachedParser(const char *path,
						 MusicCoreParserBase **outParser)
{
	if (path == NULL) {
		*outParser = NULL;
		return 241;
	}
	m_sema.Lock();
	if (m_curReader != NULL && sce_paf_strcmp(m_curReader->GetPath(), path) == 0) {
		m_sema.Unlock();
		*outParser = m_curParser;
		return 0;
	}
	if (m_nextReader != NULL && sce_paf_strcmp(m_nextReader->GetPath(), path) == 0) {
		*outParser = m_nextParser;
		m_sema.Unlock();
		return 0;
	}
	m_sema.Unlock();
	*outParser = NULL;
	return 0;
}

/* 0x811F90A6 */
int MusicCoreMp4ParserThread::SetParser(MusicCoreParserBase *parser)
{
	if (parser == NULL || parser->m_fourcc != kMusicCoreMp4Fourcc)
		return 241;
	MusicCoreMp4Parser *mp4 = static_cast<MusicCoreMp4Parser *>(parser);
	if (mp4->m_reader == NULL || mp4->m_stream == NULL)
		return -1;

	m_sema.Lock();
	if (m_threadState != 2) {
		m_sema.Unlock();
		return 33;
	}

	const char *newPath = mp4->m_reader->GetPath();
	if (m_curReader != NULL) {
		if (sce_paf_strcmp(m_curReader->GetPath(), newPath) == 0) {
			if (m_curReader == m_nextReader) {
				m_nextReader = NULL;
				m_nextStream = NULL;
				m_nextParser = NULL;
			}
			m_sema.Unlock();
			musicCoreDelayThread(20000u);
			return 0;
		}
		if (m_curParser != NULL) {
			MusicCoreParserBase *p = m_curParser;
			musicCoreCloseParser(&p, 1);
			m_curParser = NULL;
		}
		if (m_nextReader == m_curReader) {
			m_nextReader = NULL;
			m_curParser = NULL;
		}
		m_curReader = NULL;
		m_curStream = NULL;
	}

	m_curSampleIdx = -1;
	if (m_nextReader != NULL) {
		if (sce_paf_strcmp(m_nextReader->GetPath(), newPath) == 0) {
			m_curReader = m_nextReader;
			m_curParser = m_nextParser;
			m_curStream = m_nextStream;
			if (m_curStream != NULL)
				m_curStream->SetIoPriority(0);
			m_nextReader = NULL;
			m_nextStream = NULL;
			m_nextParser = NULL;
			m_durationMs = 0xFFFFFFFFu;
			m_sema.Unlock();
			return 0;
		}
		if (m_nextParser != NULL) {
			MusicCoreParserBase *p = m_nextParser;
			musicCoreCloseParser(&p, 1);
			m_nextParser = NULL;
		}
		m_nextReader = NULL;
		m_nextStream = NULL;
	}

	if (m_curParser != NULL || m_nextParser != NULL) {
		m_sema.Unlock();
		return -1;
	}

	mp4->m_bound = 1;
	m_curParser = mp4;
	m_curReader = mp4->m_reader;
	m_curStream = mp4->m_stream;
	m_durationMs = 0xFFFFFFFFu;
	m_sema.Unlock();
	return 0;
}

/* 0x811F92F6 */
int MusicCoreMp4ParserThread::SetNextParser(MusicCoreParserBase *parser)
{
	if (parser == NULL || parser->m_fourcc != kMusicCoreMp4Fourcc)
		return 241;
	MusicCoreMp4Parser *mp4 = static_cast<MusicCoreMp4Parser *>(parser);
	if (mp4->m_reader == NULL || mp4->m_stream == NULL)
		return -1;

	m_sema.Lock();
	if (m_srcMode == 5) {
		m_sema.Unlock();
		return 0;
	}

	const char *newPath = mp4->m_reader->GetPath();
	if (m_nextReader != NULL) {
		if (sce_paf_strcmp(m_nextReader->GetPath(), newPath) == 0) {
			m_sema.Unlock();
			return 0;
		}
		if (sce_paf_strcmp(m_nextReader->GetPath(), m_curReader->GetPath()) == 0) {
			m_nextReader = m_curReader;
			m_nextStream = m_curStream;
			m_nextParser = m_curParser;
			m_sema.Unlock();
			return 0;
		}
		if (m_curReader == m_nextReader) {
			m_nextParser = NULL;
		} else if (m_nextParser != NULL) {
			MusicCoreParserBase *p = m_nextParser;
			musicCoreCloseParser(&p, 1);
			m_nextParser = NULL;
		}
		m_nextReader = NULL;
		m_nextStream = NULL;
	}

	if (m_nextParser != NULL)
		return -1;

	mp4->m_bound = 1;
	m_nextParser = mp4;
	m_nextReader = mp4->m_reader;
	m_nextStream = mp4->m_stream;
	m_nextStream->SetIoPriority(1);

	int err = -1;
	uint32_t dur = 0;
	if (m_nextReader->ParseHeader(&err) < 0) {
		m_sema.Unlock();
		switch ((uint32_t)err) {
		case 0x8010A001u: return 17;
		case 0x80280021u: return 81;
		case 0x80280022u: return 95;
		case 0x8028002Au: return 21;
		case 0xFFFFFFFFu: return -1;
		default: return musicCoreMapMp4Error((uint32_t)err);
		}
	}
	if (m_nextReader->GetDuration(&dur, &err) != 0) {
		m_sema.Unlock();
		return 0;
	}
	int mapped;
	switch ((uint32_t)err) {
	case 0xFFFFFFFFu: mapped = -1; break;
	case 0x80280022u: return 95;
	case 0x80280021u: mapped = 81; break;
	case 0x8010A004u: mapped = 19; break;
	case 0x8010A003u: mapped = 20; break;
	default: mapped = musicCoreMapMp4Error((uint32_t)err); break;
	}
	m_sema.Unlock();
	return mapped;
}

bool MusicCoreMp4ParserThread::HasNextParser()
{
	return m_nextParser != NULL;
}

/* 0x811F94EA */
const void *MusicCoreMp4ParserThread::GetConfig(uint32_t *outSize)
{
	int err = -1;
	m_cfgHasSbr = 0;
	m_cfgCoreRate = 0;
	m_cfgErr = 0;
	m_cfgOutRate = 0;
	m_curReader->ParseHeader(&err);
	if (err != 0) {
		m_cfgErr = err;
		m_cfgCoreRate = 0;
		m_cfgOutRate = 0;
		m_cfgHasSbr = 0;
		*outSize = 16;
		return &m_cfgOutRate;
	}
	if (m_cfgErr == 0) {
		uint32_t coreRate = 0;
		m_curReader->GetSampleRate(&coreRate, &m_cfgErr);
		m_cfgCoreRate = coreRate;
		if (m_cfgErr == 0) {
			uint8_t sbr = 0;
			m_curReader->HasSbr(&sbr, &m_cfgErr);
			m_cfgHasSbr = sbr;
			if (m_cfgErr == 0) {
				if (m_cfgHasSbr == 1) {
					uint32_t sbrRate = 0;
					m_curReader->GetSbrSampleRate(&sbrRate, &m_cfgErr);
					if (m_cfgErr != 0) {
						m_cfgErr = 0;
						m_cfgOutRate = m_cfgCoreRate;
					} else if (sbrRate != 0) {
						m_cfgOutRate = sbrRate;
					} else {
						m_cfgOutRate = m_cfgCoreRate;
					}
				} else {
					m_cfgOutRate = m_cfgCoreRate;
				}
			}
		}
	}
	*outSize = 16;
	return &m_cfgOutRate;
}

/* 0x811F95C8 */
void MusicCoreMp4ParserThread::SetSpeed(int speed)
{
	m_speed = speed;
}

/* 0x811F95CC */
int MusicCoreMp4ParserThread::SetStartMs(int startMs)
{
	m_sema.Lock();
	if (m_threadState != 2) {
		m_sema.Unlock();
		return 33;
	}
	m_startMs = startMs;
	m_curSampleIdx = -1;
	m_sema.Unlock();
	return 0;
}

/* 0x811F95FE */
int MusicCoreMp4ParserThread::SetEndMs(int endMs)
{
	m_sema.Lock();
	if (m_threadState != 2) {
		m_sema.Unlock();
		return 33;
	}
	m_endMs = endMs;
	m_curSampleIdx = -1;
	m_sema.Unlock();
	return 0;
}

/* 0x811F9630 */
int MusicCoreMp4ParserThread::GetDurationMs()
{
	m_sema.Lock();
	if (m_durationMs <= 0x7FFFFFFFu) {
		m_sema.Unlock();
		return (int)m_durationMs;
	}
	if (m_curReader == NULL) {
		m_sema.Unlock();
		return -1;
	}
	int err = -1;
	if (m_curReader->ParseHeader(&err) < 0) {
		m_sema.Unlock();
		if (err == (int)0x80280022u)
			return 95;
		if (err == (int)0x80280021u)
			return 81;
		return err;
	}
	if (m_curReader->GetDuration(&m_durationMs, &err) != 0) {
		m_sema.Unlock();
		return (int)m_durationMs;
	}
	m_sema.Unlock();
	uint32_t uerr = (uint32_t)err;
	if (uerr == 0x80280021u || uerr == 0x80280022u || uerr == 0x80280028u)
		return 0;
	return err;
}

/* 0x811F9706 */
int MusicCoreMp4ParserThread::SeekMs(int posMs)
{
	m_sema.Lock();
	if (m_threadState != 2) {
		m_sema.Unlock();
		return 33;
	}
	if (posMs >= 0) {
		if (m_frameDurMs > 0.0f) {
			int idx = (int)((float)posMs / m_frameDurMs);
			if (idx != m_curSampleIdx) {
				m_seekDirty = 1;
				m_curSampleIdx = idx;
			}
		} else if (m_curSampleIdx != -1) {
			m_seekDirty = 1;
			m_curSampleIdx = -1;
		}
	}
	m_sema.Unlock();
	return 0;
}

/* 0x811F9794 */
int MusicCoreMp4ParserThread::ResetPosition()
{
	m_sema.Lock();
	if (m_threadState != 2) {
		m_sema.Unlock();
		return 33;
	}
	m_curSampleIdx = -1;
	m_sema.Unlock();
	return 0;
}

/* 0x811F9816 */
int MusicCoreMp4ParserThread::OnStart()
{
	if (m_curReader == NULL)
		return 4;
	m_curStream->SetIoPriority(0);
	int err = -1;
	if (m_curReader->ParseHeader(&err) >= 0) {
		m_curSpeed = 0;
		return 0;
	}
	switch ((uint32_t)err) {
	case 0x8010A001u: return 17;
	case 0x80280021u: return 81;
	case 0x80280022u: return 95;
	case 0x8028002Au: return 21;
	case 0xFFFFFFFFu: return -1;
	default: return musicCoreMapMp4Error((uint32_t)err);
	}
}

/* 0x811F98B2 */
int MusicCoreMp4ParserThread::OnStop()
{
	if (m_curReader == NULL)
		return 4;
	m_curStream->SetIoPriority(1);
	return 0;
}

/* 0x811F98CA */
int MusicCoreMp4ParserThread::OnProcess(MusicCorePipeChunk *outChunk)
{
	if (m_curReader == NULL)
		return 4;
	if (outChunk == NULL)
		return 241;

	MusicCoreMp4FramePacket pkt;
	pkt.size = outChunk->capacity;
	pkt.channels = 0;
	int err = -1;
	int fastSkip = 0;
	if (m_srcMode == 5 && (m_speed > 20 || m_speed < -20))
		fastSkip = 1;

	m_sema.Lock();
	if (m_speed == 0 || (m_srcMode != 16 && m_srcMode != 5 && m_srcMode != 1)) {
		m_sema.Unlock();
		return 241;
	}
	int srcMode = m_srcMode;
	if (m_speed != m_curSpeed) {
		if (m_speed == 1)
			m_curReader->SetDirection(1, 0, 0);
		else if (m_speed < 0)
			m_curReader->SetDirection(4, 0, 0);
		else if (m_speed > 0)
			m_curReader->SetDirection(2, 0, 0);
		m_curSpeed = m_speed;
	}
	m_sema.Unlock();

	int ok = 0;
	if (m_curSampleIdx >= 0) {
		int spd = m_curSpeed;
		if (spd <= 0) {
			if (m_startMs >= (int)((float)m_curSampleIdx * m_frameDurMs)) {
				outChunk->dataSize = 0;
				outChunk->flags = 2;
				return 5;
			}
		} else if (m_endMs >= 0 && m_endMs <= (int)((float)m_curSampleIdx * m_frameDurMs)) {
			outChunk->dataSize = 0;
			outChunk->flags = 2;
			return 5;
		}
		if (fastSkip != 0) {
			int nextMs = (int)((float)(m_curSampleIdx + spd) * m_frameDurMs);
			if (nextMs > 0 && (uint32_t)nextMs < m_durationMs) {
				if (s_mp4LastSampleRate == 0)
					s_mp4LastSampleRate = 44100;
				outChunk->dataSize = 0;
				outChunk->readCtx = 0;
				outChunk->ptsMs = (float)m_curSampleIdx * m_frameDurMs;
				outChunk->sampleRate = s_mp4LastSampleRate;
				outChunk->flags = 4;
				outChunk->durationMs = m_frameDurMs;
				outChunk->channels = pkt.channels;
				m_curSampleIdx += spd;
				m_curReader->m_curSampleIdx += spd;
				if (m_curReader->m_curSampleIdx < 0)
					m_curReader->m_curSampleIdx = 0;
				return 0;
			}
		}
		if (m_seekDirty != 0) {
			if (spd < 0) {
				if (m_endMs >= 0) {
					if (m_endMs < (int)((float)m_curSampleIdx * m_frameDurMs))
						m_curSampleIdx = (int)((float)m_endMs / m_frameDurMs);
				} else if (m_durationMs < (uint32_t)((float)m_curSampleIdx * m_frameDurMs)) {
					m_curSampleIdx = (int)(((float)m_durationMs - m_frameDurMs) / m_frameDurMs);
				}
			}
			uint32_t foundIdx = 0xFFFFFFFFu;
			ok = m_curReader->SeekSample((uint32_t)(m_frameDurMs * (float)m_curSampleIdx),
						     &pkt, &foundIdx, &err);
			if (ok != 0) {
				m_curSampleIdx = (int)foundIdx;
				outChunk->eos = 1;
				m_frameDurMs = ((float)pkt.samplesPerFrame * 1000.0f) / (float)pkt.sampleRate;
				if (m_curSpeed == 1)
					m_skipCount = 0;
				else if (m_curSpeed < 0)
					m_skipCount = (srcMode == 5) ? 20 : 1;
				else
					m_skipCount = 1;
			}
		} else if (spd == 1) {
			ok = m_curReader->ReadNextSample(0, &pkt, &err);
			if (ok != 0) {
				m_skipCount = 0;
				m_curSampleIdx++;
				outChunk->eos = 0;
			}
		} else {
			int nextIdx = -1;
			if (spd > 0) {
				nextIdx = m_curSampleIdx + spd;
				if (m_endMs >= 0 && m_endMs <= (int)((float)nextIdx * m_frameDurMs)) {
					outChunk->dataSize = 0;
					outChunk->flags = 2;
					return 5;
				}
			}
			if (spd < 0) {
				nextIdx = m_curSampleIdx + spd;
				if (m_startMs >= (int)((float)nextIdx * m_frameDurMs)) {
					outChunk->dataSize = 0;
					outChunk->flags = 2;
					return 5;
				}
			}
			bool doJump = false;
			if (srcMode == 16 || srcMode == 1)
				doJump = (m_skipCount > 0);
			else if (srcMode == 5)
				doJump = (m_skipCount >= 20);

			if (doJump) {
				if (spd <= 0) {
					uint32_t skip = (srcMode == 5) ? (uint32_t)(-20 * spd - 20)
								       : (uint32_t)(-spd - 1);
					ok = m_curReader->ReadPrevSample(skip, &pkt, &err);
				} else {
					uint32_t skip = (srcMode == 5) ? (uint32_t)(20 * spd - 20)
								       : (uint32_t)(spd - 1);
					ok = m_curReader->ReadNextSample(skip, &pkt, &err);
				}
				if (ok != 0) {
					m_curSampleIdx = (nextIdx <= 0) ? 1 : nextIdx;
					outChunk->eos = 1;
					m_skipCount = 1;
				}
			} else {
				ok = m_curReader->ReadNextSample(0, &pkt, &err);
				if (ok != 0) {
					m_curSampleIdx = (nextIdx <= 0) ? 1 : nextIdx;
					outChunk->eos = 0;
					m_skipCount++;
				}
			}
		}
	} else {
		if (m_curReader->GetDuration(&m_durationMs, &err) == 0) {
			switch ((uint32_t)err) {
			case 0x8010A003u: return 20;
			case 0x8010A004u: return 19;
			case 0x80280021u: return 81;
			case 0x80280022u: return 95;
			case 0xFFFFFFFFu: return -1;
			default: return musicCoreMapMp4Error((uint32_t)err);
			}
		}
		if (m_durationMs > 0x7FFFFFFFu)
			return 82;

		if (m_curSpeed <= 0) {
			if (m_endMs >= 0) {
				if ((float)m_endMs > (float)m_durationMs * 1000.0f) {
					outChunk->dataSize = 0;
					outChunk->flags = 2;
					return 5;
				}
				uint32_t foundIdx = 0xFFFFFFFFu;
				ok = m_curReader->SeekSample((uint32_t)m_endMs, &pkt, &foundIdx, &err);
				if (ok != 0) {
					m_curSampleIdx = (int)foundIdx;
					outChunk->eos = 1;
					m_frameDurMs = ((float)pkt.samplesPerFrame * 1000.0f) / (float)pkt.sampleRate;
					m_skipCount = (srcMode == 5) ? 20 : 1;
				}
			} else {
				uint32_t sr = 0;
				uint16_t spf = 0;
				if (m_curReader->GetSampleRate(&sr, &err) == 0 ||
				    m_curReader->GetFrameSamples(&spf, &err) == 0) {
					switch ((uint32_t)err) {
					case 0x8010A003u: return 20;
					case 0x8010A004u: return 19;
					case 0x80280021u: return 81;
					case 0x80280022u: return 95;
					case 0xFFFFFFFFu: return -1;
					default: return musicCoreMapMp4Error((uint32_t)err);
					}
				}
				float seekMs = (float)m_durationMs - (((float)spf * 1000.0f) / (float)sr);
				uint32_t foundIdx = 0xFFFFFFFFu;
				ok = m_curReader->SeekSample((uint32_t)seekMs, &pkt, &foundIdx, &err);
				if (ok != 0) {
					m_curSampleIdx = (int)foundIdx;
					outChunk->eos = 1;
					m_frameDurMs = ((float)pkt.samplesPerFrame * 1000.0f) / (float)pkt.sampleRate;
					m_skipCount = (srcMode == 5) ? 20 : 1;
				}
			}
		} else if (m_startMs >= 0) {
			uint32_t foundIdx = 0xFFFFFFFFu;
			ok = m_curReader->SeekSample((uint32_t)m_startMs, &pkt, &foundIdx, &err);
			if (ok != 0) {
				m_curSampleIdx = (int)foundIdx;
				outChunk->eos = 1;
				m_frameDurMs = ((float)pkt.samplesPerFrame * 1000.0f) / (float)pkt.sampleRate;
				m_skipCount = (m_curSpeed != 1) ? 1 : 0;
			}
		} else {
			ok = m_curReader->ReadFirstSample(&pkt, &err);
			if (ok != 0) {
				m_curSampleIdx = 1;
				outChunk->eos = 0;
				m_frameDurMs = ((float)pkt.samplesPerFrame * 1000.0f) / (float)pkt.sampleRate;
				m_skipCount = (m_curSpeed != 1) ? 1 : 0;
			}
		}
	}

	if (ok == 0) {
		switch ((uint32_t)err) {
		case 0x8010A007u:
			outChunk->dataSize = 0;
			outChunk->flags = 2;
			return 5;
		case 0x8010A003u: return 20;
		case 0x8010A004u: return 19;
		case 0x80280021u: return 81;
		case 0x80280022u: return 95;
		case 0x80280029u: return 69;
		case 0xFFFFFFFFu: return -1;
		default: return musicCoreMapMp4Error((uint32_t)err);
		}
	}

	m_seekDirty = 0;
	s_mp4LastSampleRate = m_cfgCoreRate;
	outChunk->data = pkt.data;
	outChunk->dataSize = pkt.size;
	outChunk->ptsMs = (float)m_curSampleIdx * m_frameDurMs;
	outChunk->durationMs = ((float)(pkt.samplesPerFrame - pkt.encoderDelay - pkt.encoderPadding) * 1000.0f) / (float)pkt.sampleRate;
	outChunk->sampleRate = pkt.sampleRate;
	outChunk->readCtx = (int)(uintptr_t)pkt.pinToken;
	outChunk->channels = pkt.channels;

	if (pkt.profile <= 1u) {
		outChunk->bitRate = (pkt.profile > 0u) ? 1u : 0u;
	} else if (pkt.profile <= 3u) {
		outChunk->bitRate = 2u;
	} else {
		return -1;
	}
	outChunk->trimFront = pkt.encoderDelay;
	outChunk->trimBack = pkt.encoderPadding;
	outChunk->flags = (m_curSpeed != 1) ? 1u : 0u;
	return 0;
}

int MusicCoreMp4ParserThread::GetSpeed()
{
	return m_speed;
}

int MusicCoreMp4ParserThread::GetStartMs()
{
	return m_startMs;
}

int MusicCoreMp4ParserThread::GetEndMs()
{
	return m_endMs;
}

/* =========================================================================
 * MusicCoreMp4Factory (0x811F8CAA..0x811F8F23, vtable 0x81533AFC)
 * ========================================================================= */

class MusicCoreMp4Factory {
public:
	virtual ~MusicCoreMp4Factory() {}
};

static MusicCoreMp4Factory s_mp4Factory;

/* 0x811F8CC2 */
void *musicCoreCreateMp4Decoder(void *factory, int srcMode,
				void *cbOpen, void *cbClose, void *cbError,
				void *cbEnd, void *cbUserArg)
{
	(void)factory;
	MusicCoreMp4ParserThread *parser = new (musicCoreGetAllocator())
		MusicCoreMp4ParserThread("SceShellMusicCoreMp4Parser", srcMode);
	void *decMem = musicCoreMalloc(sizeof(MusicCoreMp4DecoderThread));
	MusicCoreMp4DecoderThread *decoder = NULL;
	if (decMem != NULL)
		decoder = new (decMem) MusicCoreMp4DecoderThread("SceShellMusicCoreMp4Decoder");

	int pipeSlots = 0;
	if (srcMode == 1 || srcMode == 16)
		pipeSlots = 6;
	else if (srcMode == 5)
		pipeSlots = 64;
	else
		return NULL;

	MusicCoreBufRefPipe *pipe = musicCoreCreateBufRefPipe(
		pipeSlots, parser,
		decoder != NULL ? static_cast<MusicCorePipeConsumer *>(decoder) : NULL);
	MusicCoreAIF *aif = musicCoreCreateAif(0x2000, 16, decoder,
					       cbOpen, cbClose, cbError, cbEnd, cbUserArg);

	if (parser != NULL)
		parser->SetOutputPipe(pipe);
	if (decoder != NULL) {
		decoder->SetInputPipe(pipe);
		decoder->SetOutputPipe(aif != NULL ? static_cast<MusicCorePipeBase *>(aif) : NULL);
	}

	MusicCoreDecoderBase *mgr = musicCoreCreateDecoderMgr(parser, pipe, decoder, aif);
	if (mgr == NULL || parser == NULL || decoder == NULL || aif == NULL || pipe == NULL) {
		if (mgr != NULL) delete mgr;
		if (parser != NULL) delete parser;
		if (decoder != NULL) {
			decoder->~MusicCoreMp4DecoderThread();
			musicCoreFree(decoder);
		}
		if (aif != NULL) delete aif;
		return NULL;
	}

	if (mgr->IsValid() && parser->IsValid() && decoder->IsValid() &&
	    aif->IsValid() && pipe->IsValid()) {
		static_cast<MusicCoreThreadBase *>(parser)->SetListener(mgr);
		static_cast<MusicCoreThreadBase *>(decoder)->SetListener(mgr);
		static_cast<MusicCoreStageInterface *>(aif)->SetListener(mgr);
		return mgr;
	}

	delete mgr;
	delete parser;
	decoder->~MusicCoreMp4DecoderThread();
	musicCoreFree(decoder);
	delete aif;
	delete pipe;
	return NULL;
}
