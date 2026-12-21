/*
 * musiccore_wav_factory.cpp: MusicCoreWavFactory and MusicCoreWavParserThread
 * (3.650.011-CEX: 0x811FA25C..0x811FAE28, vtables 0x81533B98, 0x81533BA8).
 */
#include "musiccore_codec_helper.h"
#include "musiccore_pipeline.h"
#include "musiccore_wav_parser.h"
#include "musiccore_heap.h"
#include "musiccore_thread.h"
#include <allocator/heap_allocator.h>
#include <std/string.h>
#include <std/stdio.h>
#include <std/new>
#include <stddef.h>
#include <stdint.h>

static const uint32_t kMusicCoreWavFourcc = 0x20574156u; /* "WAV " */

/* vtable 0x81533BA8 + -4 (0x81533C10), size 0x70 */
class MusicCoreWavParserThread : public MusicCoreParserThreadBase {
public:
	MusicCoreWavParserThread(const char *name);
	virtual ~MusicCoreWavParserThread();
	virtual int OnPipeOutputReady(int arg);
	virtual int OnPipeOutputWait();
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
	int InitHeaderInfo();

	int m_speed;				/* +0x30 */
	int m_appliedSpeed;			/* +0x34 */
	int m_startMs;				/* +0x38 */
	int m_endMs;				/* +0x3C */
	int m_curBlock;				/* +0x40 */
	int m_formatTag;			/* +0x44 */
	uint16_t m_channels;			/* +0x48 */
	uint32_t m_sampleRate;			/* +0x4C */
	uint16_t m_bitsPerSample;		/* +0x50 */
	int m_blockBytes;			/* +0x54 */
	int m_totalBlocks;			/* +0x58 */
	float m_bytesPerMs;			/* +0x5C */
	MusicCoreWavReader *m_curReader;	/* +0x60 */
	MusicCoreWavReader *m_nextReader;	/* +0x64 */
	MusicCoreWavParser *m_curParser;	/* +0x68 */
	MusicCoreWavParser *m_nextParser;	/* +0x6C */
};

/* 0x811FA3F4 */
__attribute__((noinline)) MusicCoreWavParserThread::MusicCoreWavParserThread(const char *name)
	: MusicCoreParserThreadBase(1, name),
	  m_speed(0),
	  m_appliedSpeed(0),
	  m_startMs(-1),
	  m_endMs(-1),
	  m_curBlock(-1),
	  m_formatTag(-1),
	  m_channels(0),
	  m_sampleRate(0),
	  m_bitsPerSample(0),
	  m_blockBytes(0),
	  m_totalBlocks(0),
	  m_bytesPerMs(0.0f),
	  m_curReader(NULL),
	  m_nextReader(NULL),
	  m_curParser(NULL),
	  m_nextParser(NULL)
{
}

/* 0x811FA44A / 0x811FA4B0 */
MusicCoreWavParserThread::~MusicCoreWavParserThread()
{
	if (m_nextParser != NULL) {
		MusicCoreParserBase *p = m_nextParser;
		musicCoreCloseParser(&p, 1);
		m_nextParser = NULL;
		m_nextReader = NULL;
	}
	if (m_curParser != NULL) {
		MusicCoreParserBase *p = m_curParser;
		musicCoreCloseParser(&p, 1);
		m_curParser = NULL;
		m_curReader = NULL;
	}
}

/* 0x811FADE0 */
int MusicCoreWavParserThread::OnPipeOutputReady(int arg)
{
	int ret = OnPipeOutputEvent(arg);
	m_evf.Set(4u);
	return ret;
}

/* 0x811FADFA */
int MusicCoreWavParserThread::OnPipeOutputWait()
{
	m_evf.Set(4u);
	return 0;
}

/* 0x81409E2C (ICF) */
int MusicCoreWavParserThread::OnPipeOutputEvent(int arg)
{
	(void)arg;
	return 0;
}

/* 0x811FAA76 */
int MusicCoreWavParserThread::OnStart()
{
	if (m_curReader == NULL)
		return 4;
	m_curReader->SetIoPriority(0);
	if (m_curReader->IsOpen() != 1 && m_curReader->Open() < 0)
		return 17;
	m_appliedSpeed = 0;
	return 0;
}

/* 0x811FAAAC */
int MusicCoreWavParserThread::OnStop()
{
	if (m_curReader == NULL)
		return 4;
	m_curReader->SetIoPriority(1);
	return 0;
}

/* 0x811FA88C */
int MusicCoreWavParserThread::InitHeaderInfo()
{
	MusicCoreWavFmt fmt;
	fmt.formatTag = 0;
	fmt.channels = 0;
	fmt.sampleRate = 0;
	fmt.avgBytesPerSec = 0;
	fmt.blockAlign = 0;
	fmt.bitsPerSample = 0;

	int ret = m_curReader->ParseChunks(3);
	if (ret != 0)
		return ret;
	ret = m_curReader->ReadFmt(&fmt);
	if (ret != 0)
		return ret;
	if (fmt.avgBytesPerSec == 0)
		return (int)0x80280031;
	if (fmt.formatTag != 1)
		return (int)0x80280031;

	uint32_t sr = fmt.sampleRate;
	if (sr != 8000 && sr != 11025 && sr != 12000 && sr != 16000 &&
	    sr != 22050 && sr != 24000 && sr != 32000 && sr != 44100 && sr != 48000)
		return (int)0x80280031;

	bool validFmt =
		(fmt.channels == 1 && fmt.blockAlign == 1 && fmt.bitsPerSample == 8) ||
		(fmt.channels == 1 && fmt.blockAlign == 2 && fmt.bitsPerSample == 16) ||
		(fmt.channels == 2 && fmt.blockAlign == 2 && fmt.bitsPerSample == 8) ||
		(fmt.channels == 2 && fmt.blockAlign == 4 && fmt.bitsPerSample == 16);
	if (!validFmt)
		return (int)0x80280031;

	m_blockBytes = static_cast<int>(static_cast<float>(sr) * 0.02f) * fmt.blockAlign;
	m_totalBlocks = static_cast<int>((m_curReader->m_dataSize - 1u) /
					 static_cast<uint32_t>(m_blockBytes));
	m_formatTag = fmt.formatTag;
	m_channels = fmt.channels;
	m_sampleRate = sr;
	m_bitsPerSample = fmt.bitsPerSample;
	m_bytesPerMs = static_cast<float>(fmt.avgBytesPerSec) * 0.001f;
	return 0;
}

/* 0x811FAAC2 */
int MusicCoreWavParserThread::OnProcess(MusicCorePipeChunk *outChunk)
{
	if (m_curReader == NULL)
		return 4;
	if (outChunk == NULL)
		return 241;

	if (m_formatTag < 0) {
		int err = InitHeaderInfo();
		if (err != 0) {
			switch (static_cast<uint32_t>(err)) {
			case 0x8010A003u:
				return 20;
			case 0x8010A004u:
				return 19;
			case 0x80280031u:
				return 81;
			case 0x80280032u:
				return 95;
			default:
				return -1;
			}
		}
	}

	if (m_curReader->m_dataSize == 0)
		return 5;

	int minBlock = 0;
	if (m_startMs >= 0) {
		minBlock = static_cast<int>(m_bytesPerMs * static_cast<float>(m_startMs)) / m_blockBytes;
		if (minBlock > m_totalBlocks)
			minBlock = m_totalBlocks;
	}
	int maxBlock = m_totalBlocks;
	if (m_endMs >= 0) {
		maxBlock = static_cast<int>(m_bytesPerMs * static_cast<float>(m_endMs)) / m_blockBytes;
		if (maxBlock > m_totalBlocks)
			maxBlock = m_totalBlocks;
	}

	if (m_curBlock < 0) {
		m_curBlock = (m_speed > 0) ? minBlock : maxBlock;
	} else {
		m_curBlock += m_speed;
		if (m_curBlock < minBlock || m_curBlock > maxBlock)
			return 5;
	}

	m_sema.Lock();
	if (m_speed == 0) {
		m_sema.Unlock();
		return 241;
	}
	if (m_speed != m_appliedSpeed) {
		if (m_speed == 1)
			m_curReader->SetReadAheadMode(1, 0);
		else if (m_speed > 0)
			m_curReader->SetReadAheadMode(2, 0);
		else if (m_speed < 0)
			m_curReader->SetReadAheadMode(3, 0);
		m_appliedSpeed = m_speed;
	}
	m_sema.Unlock();

	uint32_t byteOff = static_cast<uint32_t>(m_blockBytes * m_curBlock);
	void *src = NULL;
	uint32_t readBytes = 0;
	int ret = m_curReader->ReadData(byteOff, static_cast<uint32_t>(m_blockBytes),
					&src, &readBytes);
	if (ret != 0) {
		if (static_cast<uint32_t>(ret) == 0x8010A003u)
			return 20;
		if (static_cast<uint32_t>(ret) == 0x8010A004u)
			return 19;
		return -1;
	}

	if (m_formatTag == 1) {
		if (m_channels == 1) {
			if (m_bitsPerSample == 8) {
				int16_t *dst = static_cast<int16_t *>(outChunk->data);
				for (uint32_t i = 0; i < readBytes; ++i) {
					uint8_t *p = static_cast<uint8_t *>(src);
					int16_t sample = static_cast<int16_t>((static_cast<int>(*p) - 128) << 8);
					dst[0] = sample;
					dst[1] = sample;
					dst += 2;
					src = p + 1;
				}
				outChunk->dataSize = static_cast<int>(readBytes * 4u);
			} else if (m_bitsPerSample == 16) {
				readBytes >>= 1;
				int16_t *dst = static_cast<int16_t *>(outChunk->data);
				int16_t *srcSamples = static_cast<int16_t *>(src);
				for (uint32_t i = 0; i < readBytes; ++i) {
					int16_t sample = *srcSamples++;
					dst[0] = sample;
					dst[1] = sample;
					dst += 2;
				}
				outChunk->dataSize = static_cast<int>(readBytes * 4u);
			}
		} else if (m_channels == 2) {
			if (m_bitsPerSample == 8) {
				readBytes &= ~1u;
				int16_t *dst = static_cast<int16_t *>(outChunk->data);
				for (uint32_t i = 0; i < readBytes; ++i) {
					uint8_t *p = static_cast<uint8_t *>(src);
					*dst++ = static_cast<int16_t>((static_cast<int>(*p) - 128) << 8);
					src = p + 1;
				}
				outChunk->dataSize = static_cast<int>(readBytes * 2u);
			} else if (m_bitsPerSample == 16) {
				readBytes &= ~3u;
				sce_paf_memcpy(outChunk->data, src, readBytes);
				outChunk->dataSize = static_cast<int>(readBytes);
			}
		}
	}

	outChunk->sampleRate = static_cast<int>(m_sampleRate);
	outChunk->ptsMs = static_cast<float>(byteOff) / m_bytesPerMs;
	if (m_channels == 1 || m_channels == 2) {
		outChunk->channels = 2;
		return 0;
	}
	return -1;
}

/* 0x811FA51C */
int MusicCoreWavParserThread::LookupCachedParser(const char *path, MusicCoreParserBase **outParser)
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

/* 0x811FA58C */
int MusicCoreWavParserThread::SetParser(MusicCoreParserBase *parser)
{
	if (parser == NULL || parser->m_fourcc != kMusicCoreWavFourcc)
		return 241;
	MusicCoreWavParser *wav = static_cast<MusicCoreWavParser *>(parser);
	if (wav->m_reader == NULL) {
		MusicCoreParserBase *p = wav;
		musicCoreCloseParser(&p, 1);
		return -1;
	}

	m_sema.Lock();
	if (m_threadState != 2) {
		m_sema.Unlock();
		return 33;
	}

	const char *newPath = wav->m_reader->GetPath();
	if (m_curReader != NULL) {
		if (sce_paf_strcmp(m_curReader->GetPath(), newPath) == 0) {
			m_sema.Unlock();
			musicCoreDelayThread(20000);
			return 0;
		}
		if (m_curParser == m_nextParser) {
			m_nextParser = NULL;
			m_nextReader = NULL;
		}
		if (m_curParser != NULL) {
			MusicCoreParserBase *p = m_curParser;
			musicCoreCloseParser(&p, 1);
			m_curParser = NULL;
		}
		m_curReader = NULL;
	}

	m_curBlock = -1;
	m_formatTag = -1;

	if (m_nextReader != NULL) {
		if (sce_paf_strcmp(m_nextReader->GetPath(), newPath) == 0) {
			m_curReader = m_nextReader;
			m_curParser = m_nextParser;
			if (m_curReader != NULL)
				m_curReader->SetIoPriority(0);
			m_nextReader = NULL;
			m_nextParser = NULL;
			m_sema.Unlock();
			return 0;
		}
		if (m_nextParser != NULL) {
			MusicCoreParserBase *p = m_nextParser;
			musicCoreCloseParser(&p, 1);
			m_nextParser = NULL;
		}
		m_nextReader = NULL;
	}

	wav->m_bound = 1;
	m_curParser = wav;
	m_curReader = wav->m_reader;
	m_sema.Unlock();
	return 0;
}

/* 0x811FA6C4 */
int MusicCoreWavParserThread::SetNextParser(MusicCoreParserBase *parser)
{
	if (parser == NULL || parser->m_fourcc != kMusicCoreWavFourcc)
		return 241;
	MusicCoreWavParser *wav = static_cast<MusicCoreWavParser *>(parser);
	if (wav->m_reader == NULL)
		return -1;

	m_sema.Lock();
	const char *newPath = wav->m_reader->GetPath();
	if (m_nextReader != NULL) {
		if (sce_paf_strcmp(m_nextReader->GetPath(), newPath) == 0) {
			m_sema.Unlock();
			return 0;
		}
		if (sce_paf_strcmp(m_nextReader->GetPath(), m_curReader->GetPath()) == 0) {
			m_nextReader = m_curReader;
			m_nextParser = m_curParser;
			m_sema.Unlock();
			return 0;
		}
	}
	if (m_nextParser != NULL)
		return -1;

	m_nextParser = wav;
	m_nextReader = wav->m_reader;
	wav->m_bound = 1;
	m_nextReader->SetIoPriority(1);
	if (m_nextReader->IsOpen() != 1 && m_nextReader->Open() < 0) {
		m_sema.Unlock();
		return 17;
	}
	int err = m_nextReader->ParseChunks(3);
	m_sema.Unlock();
	if (err == 0)
		return 0;
	switch (static_cast<uint32_t>(err)) {
	case 0x8010A003u:
		return 20;
	case 0x8010A004u:
		return 19;
	case 0x80280032u:
		return 95;
	default:
		return -1;
	}
}

/* 0x81426620 */
bool MusicCoreWavParserThread::HasNextParser()
{
	return m_nextParser != NULL;
}

/* 0x8141038C (ICF) */
const void *MusicCoreWavParserThread::GetConfig(uint32_t *outSize)
{
	*outSize = 0;
	return NULL;
}

/* 0x81426634 */
void MusicCoreWavParserThread::SetSpeed(int speed)
{
	m_speed = (speed == 1) ? 1 : (speed & ~1);
}

/* 0x811FA7FA */
int MusicCoreWavParserThread::SetStartMs(int startMs)
{
	m_sema.Lock();
	if (m_threadState != 2) {
		m_sema.Unlock();
		return 33;
	}
	m_startMs = startMs;
	m_curBlock = -1;
	m_sema.Unlock();
	return 0;
}

/* 0x811FA82C */
int MusicCoreWavParserThread::SetEndMs(int endMs)
{
	m_sema.Lock();
	if (m_threadState != 2) {
		m_sema.Unlock();
		return 33;
	}
	m_endMs = endMs;
	m_curBlock = -1;
	m_sema.Unlock();
	return 0;
}

/* 0x811FA9FA */
int MusicCoreWavParserThread::GetDurationMs()
{
	m_sema.Lock();
	if (m_curReader == NULL) {
		m_sema.Lock();
		return 0;
	}
	if (m_formatTag < 0) {
		if (m_curReader->IsOpen() != 1 && m_curReader->Open() < 0) {
			m_sema.Unlock();
			return 0;
		}
		if (InitHeaderInfo() != 0) {
			m_sema.Unlock();
			return 0;
		}
	}
	int dur = static_cast<int>(static_cast<float>(m_curReader->m_dataSize) / m_bytesPerMs);
	m_sema.Unlock();
	return dur;
}

/* 0x81409E2C (ICF) */
int MusicCoreWavParserThread::SeekMs(int posMs)
{
	(void)posMs;
	return 0;
}

/* 0x811FA85E */
int MusicCoreWavParserThread::ResetPosition()
{
	m_sema.Lock();
	if (m_threadState != 2) {
		m_sema.Unlock();
		return 33;
	}
	m_curBlock = -1;
	m_sema.Unlock();
	return 0;
}

/* 0x81426644 */
int MusicCoreWavParserThread::GetSpeed()
{
	return m_speed;
}

/* 0x814262C0 (ICF) */
int MusicCoreWavParserThread::GetStartMs()
{
	return m_startMs;
}

/* 0x8118F65C (ICF) */
int MusicCoreWavParserThread::GetEndMs()
{
	return m_endMs;
}

/* 0x8142664C */
bool MusicCoreWavParserThread::IsValid()
{
	return IsThreadReady();
}

/* =========================================================================
 * MusicCoreWavFactory (0x811FA25C..0x811FA3F3, vtable 0x81533B98)
 * ========================================================================= */

class MusicCoreWavFactory {
public:
	MusicCoreWavFactory() {}
	virtual ~MusicCoreWavFactory() {}
};

static MusicCoreWavFactory s_wavFactory;

/* 0x811FA282 */
void *musicCoreCreateWavDecoder(void *factory,
				void *cbOpen, void *cbClose, void *cbError,
				void *cbEnd, void *cbUserArg)
{
	(void)factory;
	MusicCoreWavParserThread *parser = new (musicCoreGetAllocator())
		MusicCoreWavParserThread("SceShellMusicCoreWavParser");
	if (parser == NULL) {
		sce_paf_printf_dummy();
		return NULL;
	}
	MusicCoreAIF *aif = musicCoreCreateAif(4096, 16, parser,
					       cbOpen, cbClose, cbError, cbEnd, cbUserArg);
	if (aif == NULL) {
		delete parser;
		return NULL;
	}
	parser->SetOutputPipe(static_cast<MusicCorePipeBase *>(aif));
	MusicCoreDecoderBase *mgr = musicCoreCreateDecoderMgr(parser, NULL, NULL, aif);
	if (mgr == NULL) {
		delete aif;
		delete parser;
		return NULL;
	}
	static_cast<MusicCoreThreadBase *>(parser)->SetListener(mgr);
	static_cast<MusicCoreStageInterface *>(aif)->SetListener(mgr);
	if (parser->IsValid() && aif->IsValid() && mgr->IsValid())
		return mgr;

	delete mgr;
	delete aif;
	delete parser;
	return NULL;
}

/* 0x811FA36A */
int musicCoreDestroyWavDecoder(void *factory, void *decoder)
{
	(void)factory;
	if (decoder == NULL)
		return 241;
	MusicCoreDecoderBase *mgr = static_cast<MusicCoreDecoderBase *>(decoder);
	if (mgr->m_parserCache != NULL)
		delete static_cast<MusicCoreParserThreadBase *>(mgr->m_parserCache);
	if (mgr->m_extraObj != NULL)
		delete static_cast<MusicCoreAIF *>(mgr->m_extraObj);
	delete mgr;
	return 0;
}
