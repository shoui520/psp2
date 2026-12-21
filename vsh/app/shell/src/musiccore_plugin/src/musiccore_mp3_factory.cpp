/*
 * musiccore_mp3_factory.cpp: MusicCoreMp3Factory and MusicCoreMp3ParserThread
 * (3.650.011-CEX: 0x811F7624..0x811F8C7C, vtables 0x81533A60, 0x81533A70).
 */
#include "musiccore_codec_helper.h"
#include "musiccore_pipeline.h"
#include "musiccore_audio_decoders.h"
#include "musiccore_mp3_parser.h"
#include "musiccore_heap.h"
#include "musiccore_thread.h"
#include <allocator/heap_allocator.h>
#include <std/string.h>
#include <std/new>
#include <stddef.h>
#include <stdint.h>

static const uint32_t kMusicCoreMp3Fourcc = 0x204D5033u; /* "MP3 " */
static uint32_t s_mp3LastSampleRate = 0;

/* 0x811F7C60 */
int musicCoreMapMp3Error(uint32_t err)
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
	if (err <= 0x80280015u) {
		if (err == 0x8010AFF1u)
			return 241;
		return -1;
	}
	if (err > 0x8028001Bu)
		return -1;
	switch (err) {
	case 0x80280016u:
	case 0x80280019u:
		return 81;
	case 0x80280017u:
	case 0x80280018u:
		return 95;
	case 0x8028001Au:
		return 4;
	case 0x8028001Bu:
		return 69;
	}
	return -1;
}

/* vtable 0x81533A70 + -4 (0x81533AD8), size 0x7C */
class MusicCoreMp3ParserThread : public MusicCoreParserThreadBase {
public:
	MusicCoreMp3ParserThread(const char *name, int srcMode);
	virtual ~MusicCoreMp3ParserThread();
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
	float m_curPosMs;			/* +0x48 */
	float m_frameDurMs;			/* +0x4C */
	uint8_t m_seekDirty;			/* +0x50 */
	uint8_t m_seekPad[3];			/* +0x51..+0x53 */
	int m_pendingSeek;			/* +0x54 */
	MusicCoreFileStream *m_curStream;	/* +0x58 */
	MusicCoreFileStream *m_nextStream;	/* +0x5C */
	MusicCoreMp3Reader *m_curReader;	/* +0x60 */
	MusicCoreMp3Reader *m_nextReader;	/* +0x64 */
	MusicCoreMp3Parser *m_curParser;	/* +0x68 */
	MusicCoreMp3Parser *m_nextParser;	/* +0x6C */
	uint8_t m_discontinuity;		/* +0x70 */
	uint8_t m_discPad[3];			/* +0x71..+0x73 */
	int m_skipCount;			/* +0x74 */
	uint8_t m_valid;			/* +0x78 */
	uint8_t m_lastChannels;			/* +0x79 */
	uint8_t m_tailPad[2];			/* +0x7A..+0x7B */
};

/* 0x811F792C */
MusicCoreMp3ParserThread::MusicCoreMp3ParserThread(const char *name, int srcMode)
	: MusicCoreParserThreadBase(1, name),
	  m_srcMode(srcMode),
	  m_speed(0),
	  m_startMs(-1),
	  m_endMs(-1),
	  m_durationMs(0xFFFFFFFFu),
	  m_curSpeed(0),
	  m_curPosMs(-1.0f),
	  m_frameDurMs(15.0f),
	  m_seekDirty(0),
	  m_pendingSeek(0),
	  m_curStream(NULL),
	  m_nextStream(NULL),
	  m_curReader(NULL),
	  m_nextReader(NULL),
	  m_curParser(NULL),
	  m_nextParser(NULL),
	  m_discontinuity(1),
	  m_skipCount(0),
	  m_valid(1),
	  m_lastChannels(0)
{
}

/* 0x811F7992 / 0x811F7A0A */
MusicCoreMp3ParserThread::~MusicCoreMp3ParserThread()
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
}

/* 0x811F7A1A */
bool MusicCoreMp3ParserThread::IsValid()
{
	return (m_valid == 1) && IsThreadReady();
}

/* 0x811F7A34 */
int MusicCoreMp3ParserThread::OnPipeOutputEvent(int arg)
{
	if (arg == 0)
		return 0;
	MusicCoreMp3FramePacket pkt;
	pkt.pinToken = reinterpret_cast<void *>((uintptr_t)arg);
	int err = -1;
	m_curReader->ReleaseFrame(pkt, &err);
	return (err != 0) ? -1 : 0;
}

/* 0x811F7A88 */
int MusicCoreMp3ParserThread::LookupCachedParser(const char *path,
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

/* 0x811F7AF4 */
int MusicCoreMp3ParserThread::SetParser(MusicCoreParserBase *parser)
{
	if (parser == NULL || parser->m_fourcc != kMusicCoreMp3Fourcc)
		return 241;
	MusicCoreMp3Parser *mp3 = static_cast<MusicCoreMp3Parser *>(parser);
	if (mp3->m_reader == NULL || mp3->m_stream == NULL)
		return -1;

	m_sema.Lock();
	if (m_threadState != 2) {
		m_sema.Unlock();
		return 33;
	}

	const char *newPath = mp3->m_reader->GetPath();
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
			m_nextStream = NULL;
			m_nextParser = NULL;
		}
		m_curReader = NULL;
		m_curStream = NULL;
	}

	m_curPosMs = -1.0f;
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

	if (m_curParser != NULL || m_nextParser != NULL)
		return -1;

	mp3->m_bound = 1;
	m_curParser = mp3;
	m_curReader = mp3->m_reader;
	m_curStream = mp3->m_stream;
	m_durationMs = 0xFFFFFFFFu;
	m_sema.Unlock();
	return 0;
}

/* 0x811F7D18 */
int MusicCoreMp3ParserThread::SetNextParser(MusicCoreParserBase *parser)
{
	if (parser == NULL || parser->m_fourcc != kMusicCoreMp3Fourcc)
		return 241;
	MusicCoreMp3Parser *mp3 = static_cast<MusicCoreMp3Parser *>(parser);
	if (mp3->m_reader == NULL || mp3->m_stream == NULL)
		return -1;

	m_sema.Lock();
	if (m_srcMode == 5) {
		m_sema.Unlock();
		return 0;
	}

	const char *newPath = mp3->m_reader->GetPath();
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

	mp3->m_bound = 1;
	m_nextParser = mp3;
	m_nextReader = mp3->m_reader;
	m_nextStream = mp3->m_stream;
	m_nextStream->SetIoPriority(1);

	int err = -1;
	uint32_t dur = 0;
	if (m_nextReader->Open() < 0) {
		m_sema.Unlock();
		return 17;
	}
	if (m_nextReader->GetDuration(&dur, &err) != 0) {
		m_sema.Unlock();
		return 0;
	}
	int mapped;
	switch ((uint32_t)err) {
	case 0xFFFFFFFFu: mapped = -1; break;
	case 0x80280016u: mapped = 81; break;
	case 0x8010A004u: mapped = 19; break;
	case 0x8010A003u: mapped = 20; break;
	default: mapped = musicCoreMapMp3Error((uint32_t)err); break;
	}
	m_sema.Unlock();
	return mapped;
}

bool MusicCoreMp3ParserThread::HasNextParser()
{
	return m_nextParser != NULL;
}

const void *MusicCoreMp3ParserThread::GetConfig(uint32_t *outSize)
{
	if (outSize != NULL)
		*outSize = 0;
	return NULL;
}

/* 0x811F7EB6 */
void MusicCoreMp3ParserThread::SetSpeed(int speed)
{
	m_speed = speed;
	m_seekDirty = 1;
}

/* 0x811F7EC0 */
int MusicCoreMp3ParserThread::SetStartMs(int startMs)
{
	m_sema.Lock();
	if (m_threadState != 2) {
		m_sema.Unlock();
		return 33;
	}
	m_startMs = startMs;
	m_curPosMs = -1.0f;
	m_sema.Unlock();
	return 0;
}

/* 0x811F7EF4 */
int MusicCoreMp3ParserThread::SetEndMs(int endMs)
{
	m_sema.Lock();
	if (m_threadState != 2) {
		m_sema.Unlock();
		return 33;
	}
	m_endMs = endMs;
	m_curPosMs = -1.0f;
	m_sema.Unlock();
	return 0;
}

/* 0x811F7F28 */
int MusicCoreMp3ParserThread::GetDurationMs()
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
	int openRet = m_curReader->Open();
	if (openRet < 0) {
		m_sema.Unlock();
		return openRet;
	}
	int err = -1;
	if (m_curReader->GetDuration(&m_durationMs, &err) != 0) {
		m_sema.Unlock();
		return (int)m_durationMs;
	}
	m_sema.Unlock();
	uint32_t uerr = (uint32_t)err;
	if (uerr == 0x80280016u || uerr == 0x80280018u)
		return 0;
	return err;
}

/* 0x811F7FDA */
int MusicCoreMp3ParserThread::SeekMs(int posMs)
{
	m_sema.Lock();
	if (m_threadState != 2) {
		m_sema.Unlock();
		return 33;
	}
	if (posMs >= 0) {
		if (m_curPosMs != (float)posMs)
			m_curPosMs = (float)posMs;
		m_seekDirty = 1;
	} else if (m_curPosMs >= 0.0f) {
		m_seekDirty = 1;
		m_curPosMs = -1.0f;
	}
	m_sema.Unlock();
	return 0;
}

/* 0x811F8052 */
int MusicCoreMp3ParserThread::ResetPosition()
{
	m_sema.Lock();
	if (m_threadState != 2) {
		m_sema.Unlock();
		return 33;
	}
	m_curPosMs = -1.0f;
	m_sema.Unlock();
	return 0;
}

/* 0x811F8082 */
int MusicCoreMp3ParserThread::OnStart()
{
	if (m_curReader == NULL)
		return 4;
	if (m_curStream != NULL)
		m_curStream->SetIoPriority(0);
	int ret = m_curReader->Open();
	if (ret < 0)
		return musicCoreMapMp3Error((uint32_t)ret);
	m_curSpeed = 0;
	return 0;
}

/* 0x811F80B2 */
int MusicCoreMp3ParserThread::OnStop()
{
	if (m_curReader == NULL)
		return 4;
	if (m_curStream != NULL)
		m_curStream->SetIoPriority(1);
	return 0;
}

/* 0x811F80CC */
int MusicCoreMp3ParserThread::OnProcess(MusicCorePipeChunk *outChunk)
{
	if (m_curReader == NULL)
		return 4;
	if (outChunk == NULL)
		return 241;

	MusicCoreMp3FramePacket pkt;
	pkt.size = outChunk->capacity;
	int err = -1;
	int fastSkip = 0;
	if (m_srcMode == 5 && (m_speed > 20 || m_speed < -20))
		fastSkip = 1;

	m_sema.Lock();
	if (m_speed == 0 || (m_srcMode != 5 && m_srcMode != 1 && m_srcMode != 16)) {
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
	if (m_curPosMs >= 0.0f) {
		int spd = m_curSpeed;
		if (spd <= 0) {
			if (m_startMs >= (int)m_curPosMs) {
				outChunk->dataSize = 0;
				outChunk->flags = 2;
				return 5;
			}
		} else if (m_endMs >= 0 && m_endMs <= (int)m_curPosMs) {
			outChunk->dataSize = 0;
			outChunk->flags = 2;
			return 5;
		}
		if (fastSkip != 0) {
			int nextMs = (int)(m_curPosMs + (m_frameDurMs * (float)spd));
			if (nextMs > 0 && (uint32_t)nextMs < m_durationMs) {
				if (s_mp3LastSampleRate == 0)
					s_mp3LastSampleRate = 44100;
				uint8_t ch = m_lastChannels;
				if (ch == 0) {
					ch = 2;
					m_lastChannels = 2;
				}
				outChunk->readCtx = 0;
				outChunk->ptsMs = m_curPosMs;
				outChunk->dataSize = 0;
				outChunk->sampleRate = s_mp3LastSampleRate;
				outChunk->channels = ch;
				outChunk->durationMs = m_frameDurMs;
				m_curPosMs = (float)nextMs;
				outChunk->flags = 4;
				return 0;
			}
		}
		if (m_seekDirty != 0) {
			float seekMs = 0.0f;
			if (spd > 0)
				seekMs = m_curPosMs;
			if (spd < 0) {
				if (m_endMs >= 0) {
					if (m_endMs < (int)m_curPosMs)
						m_curPosMs = (float)m_endMs;
				} else if (m_durationMs < (uint32_t)m_curPosMs) {
					m_curPosMs = (float)m_durationMs - m_frameDurMs;
				}
				if (srcMode == 1 || srcMode == 16)
					seekMs = m_curPosMs - (m_frameDurMs * 2.0f);
				else if (srcMode == 5)
					seekMs = m_curPosMs - (m_frameDurMs * 20.0f);
				if (seekMs < 0.0f)
					seekMs = 0.0f;
			}
			ok = m_curReader->SeekAndReadFrame((uint32_t)(int)seekMs, &pkt, &err);
			if (ok != 0) {
				m_discontinuity = 1;
				outChunk->eos = 1;
				m_skipCount = 1;
				m_frameDurMs = ((float)pkt.samplesPerFrame * 1000.0f) / (float)pkt.sampleRate;
			}
		} else if (spd == 1) {
			ok = m_curReader->ReadNextFrame(&pkt, &err);
			if (ok != 0) {
				m_curPosMs = m_curPosMs + (float)(int)m_frameDurMs;
				outChunk->eos = 0;
				m_discontinuity = 0;
			}
		} else {
			bool doSeek = false;
			if (srcMode == 16 || srcMode == 1)
				doSeek = (m_skipCount > 2);
			else if (srcMode == 5)
				doSeek = (m_skipCount > 20);

			if (doSeek) {
				int nextMs = -1;
				if (spd > 0) {
					nextMs = (int)(m_curPosMs + (m_frameDurMs * (float)spd));
					if (m_endMs >= 0 && m_endMs <= nextMs) {
						outChunk->dataSize = 0;
						outChunk->flags = 2;
						return 5;
					}
				}
				if (spd < 0) {
					nextMs = (int)(m_curPosMs + (m_frameDurMs * (float)spd));
					if (m_startMs >= nextMs) {
						outChunk->dataSize = 0;
						outChunk->flags = 2;
						return 5;
					}
				}
				ok = m_curReader->SeekAndReadFrame((uint32_t)nextMs, &pkt, &err);
				if (ok != 0) {
					m_curPosMs = (float)nextMs;
					if (m_curPosMs < 0.0f)
						m_curPosMs = 0.0f;
					m_discontinuity = 1;
					outChunk->eos = 1;
					m_skipCount = 1;
				}
			} else {
				int nextMs = -1;
				if (spd > 0) {
					nextMs = (int)(m_curPosMs + (m_frameDurMs * (float)m_speed));
					if (m_endMs >= 0 && m_endMs <= nextMs) {
						outChunk->dataSize = 0;
						outChunk->flags = 2;
						return 5;
					}
				}
				if (spd < 0) {
					nextMs = (int)(m_curPosMs + (m_frameDurMs * (float)m_speed));
					if (m_startMs >= nextMs) {
						outChunk->dataSize = 0;
						outChunk->flags = 2;
						return 5;
					}
				}
				ok = m_curReader->ReadNextFrame(&pkt, &err);
				if (ok != 0) {
					m_curPosMs = (float)nextMs;
					if (m_curPosMs < 0.0f)
						m_curPosMs = 0.0f;
					outChunk->eos = 0;
					m_discontinuity = 0;
					m_skipCount++;
				}
			}
		}
	} else {
		if (m_curReader->GetDuration(&m_durationMs, &err) == 0) {
			switch ((uint32_t)err) {
			case 0x8010A003u: return 20;
			case 0x8010A004u: return 19;
			case 0x80280016u: return 81;
			case 0xFFFFFFFFu: return -1;
			default: return musicCoreMapMp3Error((uint32_t)err);
			}
		}
		if (m_durationMs > 0x7FFFFFFFu)
			return 82;

		if (m_curSpeed > 0) {
			if (m_startMs >= 0) {
				ok = m_curReader->SeekAndReadFrame((uint32_t)m_startMs, &pkt, &err);
				if (ok != 0) {
					m_discontinuity = 1;
					outChunk->eos = 1;
					m_curPosMs = (float)m_startMs;
					m_skipCount = 1;
					m_frameDurMs = ((float)pkt.samplesPerFrame * 1000.0f) / (float)pkt.sampleRate;
				}
			} else {
				ok = m_curReader->ReadFirstFrame(&pkt, &err);
				if (ok != 0) {
					outChunk->eos = 0;
					m_discontinuity = 0;
					m_curPosMs = 0.0f;
					m_skipCount = 1;
					m_frameDurMs = ((float)pkt.samplesPerFrame * 1000.0f) / (float)pkt.sampleRate;
				}
			}
		} else {
			uint32_t sr = 0;
			uint16_t spf = 0;
			if (m_curReader->GetSampleRate(&sr, &err) == 0 ||
			    m_curReader->GetFrameSamples(&spf, &err) == 0) {
				switch ((uint32_t)err) {
				case 0x8010A003u: return 20;
				case 0x8010A004u: return 19;
				case 0x80280016u: return 81;
				case 0xFFFFFFFFu: return -1;
				default: return musicCoreMapMp3Error((uint32_t)err);
				}
			}
			float fDur = ((float)spf * 1000.0f) / (float)sr;
			if (m_endMs < 0) {
				float seekMs = 0.0f;
				if (srcMode == 1 || srcMode == 16)
					seekMs = (float)m_durationMs - (fDur * 2.0f);
				else if (srcMode == 5)
					seekMs = (float)m_durationMs - (fDur * 20.0f);
				if (seekMs < 0.0f)
					seekMs = 0.0f;
				if (srcMode == 1 || srcMode == 16 || srcMode == 5)
					ok = m_curReader->SeekAndReadFrame((uint32_t)seekMs, &pkt, &err);
				if (ok != 0) {
					float d = ((float)pkt.samplesPerFrame * 1000.0f) / (float)pkt.sampleRate;
					m_discontinuity = 1;
					outChunk->eos = 1;
					m_frameDurMs = d;
					m_curPosMs = (float)m_durationMs - d;
					if (srcMode == 1 || srcMode == 16)
						m_skipCount = 2;
					else if (srcMode == 5)
						m_skipCount = 20;
				}
			} else {
				if ((float)m_endMs > (float)m_durationMs * 1000.0f) {
					outChunk->dataSize = 0;
					outChunk->flags = 2;
					return 5;
				}
				float seekMs = 0.0f;
				if (srcMode == 1 || srcMode == 16)
					seekMs = (float)m_endMs - (fDur * 2.0f);
				else if (srcMode == 5)
					seekMs = (float)m_endMs - (fDur * 20.0f);
				if (seekMs < 0.0f)
					seekMs = 0.0f;
				if (srcMode == 1 || srcMode == 16 || srcMode == 5)
					ok = m_curReader->SeekAndReadFrame((uint32_t)seekMs, &pkt, &err);
				if (ok != 0) {
					m_discontinuity = 1;
					outChunk->eos = 1;
					m_curPosMs = (float)m_endMs;
					m_frameDurMs = ((float)pkt.samplesPerFrame * 1000.0f) / (float)pkt.sampleRate;
					if (srcMode == 1)
						m_skipCount = 2;
					else if (srcMode == 5)
						m_skipCount = 20;
				}
			}
		}
	}

	if (ok == 0) {
		switch ((uint32_t)err) {
		case 0x8010A003u: return 20;
		case 0x8010A004u: return 19;
		case 0x8010A007u:
			outChunk->dataSize = 0;
			outChunk->flags = 2;
			return 5;
		case 0x80280018u: return 95;
		case 0x8028001Bu: return 69;
		case 0xFFFFFFFFu: return -1;
		default: return musicCoreMapMp3Error((uint32_t)err);
		}
	}

	s_mp3LastSampleRate = pkt.sampleRate;
	m_seekDirty = 0;
	outChunk->data = pkt.data;
	outChunk->dataSize = pkt.size;
	outChunk->ptsMs = m_curPosMs;
	outChunk->durationMs = ((float)(pkt.samplesPerFrame - pkt.encoderDelay - pkt.encoderPadding) * 1000.0f) / (float)pkt.sampleRate;
	outChunk->sampleRate = pkt.sampleRate;
	outChunk->readCtx = (int)(uintptr_t)pkt.pinToken;

	if (pkt.mpegVersion <= 1u) {
		outChunk->bitRate = (pkt.mpegVersion > 0u) ? 1u : 0u;
	} else if (pkt.mpegVersion <= 3u) {
		outChunk->bitRate = 2u;
	} else {
		return -1;
	}
	outChunk->trimFront = pkt.encoderDelay;
	outChunk->trimBack = pkt.encoderPadding;

	uint8_t ch;
	if (pkt.channelMode <= 2u) {
		ch = 2;
	} else if (pkt.channelMode <= 3u) {
		ch = 1;
	} else {
		return -1;
	}
	outChunk->channels = ch;
	m_lastChannels = ch;
	outChunk->flags = (m_curSpeed != 1) ? 1u : 0u;
	return 0;
}

int MusicCoreMp3ParserThread::GetSpeed()
{
	return m_speed;
}

int MusicCoreMp3ParserThread::GetStartMs()
{
	return m_startMs;
}

int MusicCoreMp3ParserThread::GetEndMs()
{
	return m_endMs;
}

/* =========================================================================
 * MusicCoreMp3Factory (0x811F7624..0x811F792B, vtable 0x81533A60)
 * ========================================================================= */

class MusicCoreMp3Factory {
public:
	virtual ~MusicCoreMp3Factory() {}
};

static MusicCoreMp3Factory s_mp3Factory;

/* 0x811F764A */
void *musicCoreCreateMp3Decoder(void *factory, int srcMode,
				void *cbOpen, void *cbClose, void *cbError,
				void *cbEnd, void *cbUserArg)
{
	(void)factory;
	MusicCoreMp3ParserThread *parser = new (musicCoreGetAllocator())
		MusicCoreMp3ParserThread("SceShellMusicCoreMp3Parser", srcMode);
	void *decMem = musicCoreMalloc(sizeof(MusicCoreMp3DecoderThread));
	MusicCoreMp3DecoderThread *decoder = NULL;
	if (decMem != NULL)
		decoder = new (decMem) MusicCoreMp3DecoderThread("SceShellMusicCoreMp3Decoder");

	int pipeSlots = 0;
	if (srcMode == 1 || srcMode == 16)
		pipeSlots = 6;
	else if (srcMode == 5)
		pipeSlots = 16;
	else
		return NULL;

	MusicCoreBufRefPipe *pipe = musicCoreCreateBufRefPipe(
		pipeSlots, parser,
		decoder != NULL ? static_cast<MusicCorePipeConsumer *>(decoder) : NULL);
	MusicCoreAIF *aif = musicCoreCreateAif(4608, 16, decoder,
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
		if (pipe != NULL) delete pipe;
		if (decoder != NULL) {
			decoder->~MusicCoreMp3DecoderThread();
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
	decoder->~MusicCoreMp3DecoderThread();
	musicCoreFree(decoder);
	delete aif;
	delete pipe;
	return NULL;
}
