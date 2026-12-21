/*
 * musiccore_at9_factory.cpp: MusicCoreAt9Factory, MusicCoreAt9ParserThread,
 * and musicCoreMapAt9Error (3.650.011-CEX: 0x811FAE64..0x811FBEEC,
 * vtable 0x81533C3C).
 */
#include "musiccore_audio_decoders.h"
#include "musiccore_at9_parser.h"
#include "musiccore_wav_parser.h"
#include "musiccore_codec_helper.h"
#include "musiccore_heap.h"
#include "musiccore_pipeline.h"
#include "musiccore_thread.h"
#include <allocator/heap_allocator.h>
#include <std/string.h>
#include <std/new>
#include <stddef.h>
#include <stdint.h>

static const char kMusicCoreAt9Fourcc[] = "9TA ";

/* vtable 0x81533C34 (0x811FAE40 / 0x811FAE4E, static init 0x811FB0D4) */
class MusicCoreAt9CodecFactory {
public:
	__attribute__((noinline)) MusicCoreAt9CodecFactory() {}
	__attribute__((noinline)) virtual ~MusicCoreAt9CodecFactory() {}
};

static MusicCoreAt9CodecFactory s_at9CodecFactory;

/* vtable 0x81533C3C + -4 (0x81533CAC), size 0xA8 */
class MusicCoreAt9ParserThread : public MusicCoreParserThreadBase {
public:
	MusicCoreAt9ParserThread(const char *name, int srcMode, int loopCount);
	virtual ~MusicCoreAt9ParserThread();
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
	int InitHeaderInfo(uint8_t reqMask);
	void InitFirstBlock(MusicCorePipeChunk *chunk, int block, int sampleOff, int startMs);

	int m_srcMode;			/* +0x30 */
	int m_speed;			/* +0x34 */
	int m_appliedSpeed;		/* +0x38 */
	int m_startMs;			/* +0x3C */
	int m_endMs;			/* +0x40 */
	int m_effStartMs;		/* +0x44 */
	int m_effEndMs;			/* +0x48 */
	int m_curBlock;			/* +0x4C */
	int m_nextBlock;		/* +0x50 */
	int m_blockAlign;		/* +0x54 */
	int m_totalBlocks;		/* +0x58 */
	int m_formatTag;		/* +0x5C */
	uint16_t m_channels;		/* +0x60 */
	uint16_t m_bitsPerSample;	/* +0x62 */
	uint32_t m_sampleRate;		/* +0x64 */
	float m_bytesPerMs;		/* +0x68 */
	uint16_t m_samplesPerBlock;	/* +0x6C */
	float m_msPerBlock;		/* +0x70 */
	uint32_t m_loopStartSample;	/* +0x74 */
	uint32_t m_loopEndSample;	/* +0x78 */
	uint32_t m_loopStartBlock;	/* +0x7C */
	uint32_t m_loopEndBlock;	/* +0x80 */
	int m_loopCount;		/* +0x84 */
	int m_curLoop;			/* +0x88 */
	MusicCoreAt9Reader *m_curReader;/* +0x8C */
	MusicCoreAt9Reader *m_nextReader;/* +0x90 */
	MusicCoreAt9Parser *m_curParser;/* +0x94 */
	MusicCoreAt9Parser *m_nextParser;/* +0x98 */
	int m_state;			/* +0x9C */
	uint32_t m_configErr;		/* +0xA0 */
	uint8_t m_configData[4];	/* +0xA4 (total 0xA8) */
};

/* 0x811FAE64 */
void *musicCoreCreateAtracDecoder(void *factory, int srcMode,
				  void *cbOpen, void *cbClose, void *cbError,
				  void *cbEnd, void *cbUserArg, void *paramB)
{
	(void)factory;
	int loopCount = static_cast<int>(reinterpret_cast<intptr_t>(paramB));
	MusicCoreAt9ParserThread *parser = new (musicCoreGetAllocator())
		MusicCoreAt9ParserThread("SceShellMusicCoreAt9Parser", srcMode, loopCount);

	void *decMem = musicCoreMalloc(sizeof(MusicCoreAt9DecoderThread));
	MusicCoreAt9DecoderThread *dec = NULL;
	if (decMem != NULL) {
		dec = new (decMem) MusicCoreAt9DecoderThread("SceShellMusicCoreAt9Decoder");
	}

	MusicCorePipeBase *pipe = NULL;
	MusicCoreAIF *aif = NULL;
	if (srcMode == 1 || srcMode == 16) {
		pipe = musicCoreCreatePipe(512, 6, parser, dec);
		aif = musicCoreCreateAif(4096, 16, dec, cbOpen, cbClose, cbError, cbEnd, cbUserArg);
	} else if (srcMode == 5) {
		pipe = musicCoreCreatePipe(512, 64, parser, dec);
		aif = musicCoreCreateAif(4096, 16, dec, cbOpen, cbClose, cbError, cbEnd, cbUserArg);
	} else {
		if (parser != NULL)
			delete parser;
		if (dec != NULL) {
			dec->~MusicCoreAt9DecoderThread();
			musicCoreFree(dec);
		}
		return NULL;
	}

	if (parser != NULL)
		parser->SetOutputPipe(pipe);
	if (dec != NULL) {
		dec->SetInputPipe(pipe);
		dec->SetOutputPipe(aif);
	}

	MusicCoreDecoderBase *mgr = musicCoreCreateDecoderMgr(parser, pipe, dec, aif);
	if (mgr == NULL) {
		if (parser != NULL)
			delete parser;
		if (dec != NULL) {
			dec->~MusicCoreAt9DecoderThread();
			musicCoreFree(dec);
		}
		if (aif != NULL)
			delete aif;
		return NULL;
	}
	if (parser == NULL || dec == NULL || aif == NULL || pipe == NULL) {
		delete mgr;
		if (parser != NULL)
			delete parser;
		if (dec != NULL) {
			dec->~MusicCoreAt9DecoderThread();
			musicCoreFree(dec);
		}
		if (aif != NULL)
			delete aif;
		return NULL;
	}

	if (mgr->IsValid() && parser->IsValid() && dec->IsValid() &&
	    aif->IsValid() && pipe->IsValid()) {
		static_cast<MusicCoreStageInterface *>(parser)->SetListener(mgr);
		static_cast<MusicCoreStageInterface *>(dec)->SetListener(mgr);
		aif->SetListener(mgr);
		return mgr;
	}

	delete mgr;
	delete parser;
	dec->~MusicCoreAt9DecoderThread();
	musicCoreFree(dec);
	delete aif;
	delete pipe;
	return NULL;
}

/* 0x811FB0FC */
MusicCoreAt9ParserThread::MusicCoreAt9ParserThread(const char *name, int srcMode, int loopCount)
	: MusicCoreParserThreadBase(1, name),
	  m_srcMode(srcMode),
	  m_speed(0),
	  m_appliedSpeed(0),
	  m_startMs(-1),
	  m_endMs(-1),
	  m_effStartMs(-1),
	  m_effEndMs(-1),
	  m_curBlock(-1),
	  m_nextBlock(-1),
	  m_blockAlign(-1),
	  m_totalBlocks(-1),
	  m_formatTag(-1),
	  m_channels(0),
	  m_bitsPerSample(0),
	  m_sampleRate(0),
	  m_bytesPerMs(0.0f),
	  m_samplesPerBlock(0),
	  m_msPerBlock(0.0f),
	  m_loopStartSample(0),
	  m_loopEndSample(0),
	  m_loopStartBlock(0),
	  m_loopEndBlock(0),
	  m_loopCount(loopCount),
	  m_curLoop(0),
	  m_curReader(NULL),
	  m_nextReader(NULL),
	  m_curParser(NULL),
	  m_nextParser(NULL),
	  m_state(0),
	  m_configErr(0)
{
	sce_paf_memset(m_configData, 0, sizeof(m_configData));
}

/* 0x811FB192 / 0x811FB216 */
MusicCoreAt9ParserThread::~MusicCoreAt9ParserThread()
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
	m_configErr = 0;
	sce_paf_memset(m_configData, 0, sizeof(m_configData));
}

/* 0x81409E2C */
int MusicCoreAt9ParserThread::OnPipeOutputEvent(int arg)
{
	(void)arg;
	return 0;
}

/* 0x811FB226 */
int MusicCoreAt9ParserThread::LookupCachedParser(const char *path,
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

/* 0x811FB29E */
int MusicCoreAt9ParserThread::SetParser(MusicCoreParserBase *parser)
{
	if (parser == NULL)
		return 241;
	uint32_t tag = *reinterpret_cast<const uint32_t *>(kMusicCoreAt9Fourcc);
	if (parser->m_fourcc != tag)
		return 241;

	MusicCoreAt9Parser *at9 = static_cast<MusicCoreAt9Parser *>(parser);
	if (at9->m_reader == NULL) {
		MusicCoreParserBase *p = parser;
		musicCoreCloseParser(&p, 1);
		return -1;
	}

	m_sema.Lock();
	if (m_threadState != 2) {
		m_sema.Unlock();
		return 33;
	}

	const char *newPath = at9->m_reader->GetPath();
	if (m_curReader != NULL) {
		if (sce_paf_strcmp(m_curReader->GetPath(), newPath) == 0) {
			m_sema.Unlock();
			musicCoreDelayThread(20000u);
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
	m_nextBlock = -1;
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

	at9->m_bound = 1;
	m_curParser = at9;
	m_curReader = at9->m_reader;
	m_sema.Unlock();
	return 0;
}

/* 0x811FB3FE */
int MusicCoreAt9ParserThread::SetNextParser(MusicCoreParserBase *parser)
{
	if (parser == NULL)
		return 241;
	uint32_t tag = *reinterpret_cast<const uint32_t *>(kMusicCoreAt9Fourcc);
	if (parser->m_fourcc != tag)
		return 241;

	MusicCoreAt9Parser *at9 = static_cast<MusicCoreAt9Parser *>(parser);
	if (at9->m_reader == NULL)
		return -1;

	m_sema.Lock();
	const char *newPath = at9->m_reader->GetPath();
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

	if (m_nextParser != NULL) {
		m_sema.Unlock();
		return -1;
	}

	m_nextParser = at9;
	m_nextReader = at9->m_reader;
	at9->m_bound = 1;
	m_nextReader->SetIoPriority(1);
	if (m_nextReader->IsOpen() != 1 && m_nextReader->Open() < 0) {
		m_sema.Unlock();
		return 17;
	}

	uint32_t err = static_cast<uint32_t>(m_nextReader->ParseChunks(7u));
	if (err == 0) {
		m_sema.Unlock();
		return 0;
	}
	m_sema.Unlock();
	if (err == 0x8010A003u)
		return 20;
	if (err == 0x8010A004u)
		return 19;
	if (err == 0x80280032u)
		return 95;
	return -1;
}

/* 0x81426668 */
bool MusicCoreAt9ParserThread::HasNextParser()
{
	return m_nextParser != NULL;
}

/* 0x811FBD26 */
const void *MusicCoreAt9ParserThread::GetConfig(uint32_t *outSize)
{
	m_configErr = 0;
	sce_paf_memset(m_configData, 0, sizeof(m_configData));
	if (m_curReader->IsOpen() == 1 || m_curReader->Open() == 0) {
		MusicCoreAt9Fmt fmt;
		fmt.formatTag = 0;
		fmt.channels = 0;
		fmt.sampleRate = 0;
		fmt.avgBytesPerSec = 0;
		fmt.blockAlign = 0;
		fmt.bitsPerSample = 16;
		fmt.cbSize = 0;
		fmt.samplesPerBlock = 0;
		fmt.channelMask = 0;
		fmt.versionInfo = 0;
		sce_paf_memset(fmt.subFormat, 0, sizeof(fmt.subFormat));
		sce_paf_memset(fmt.configData, 0, sizeof(fmt.configData));

		if (m_curReader->ReadFmt(&fmt) != 0) {
			m_configErr = 0x8010A001u;
			sce_paf_memset(m_configData, 0, sizeof(m_configData));
		} else {
			sce_paf_memcpy(m_configData, fmt.configData, sizeof(m_configData));
			*outSize = 8u;
		}
		return &m_configErr;
	}
	m_configErr = 0x8010A001u;
	sce_paf_memset(m_configData, 0, sizeof(m_configData));
	return &m_configErr;
}

/* 0x81426674 */
void MusicCoreAt9ParserThread::SetSpeed(int speed)
{
	m_speed = (speed == 1) ? 1 : (speed & ~1);
}

/* 0x811FB554 */
int MusicCoreAt9ParserThread::SetStartMs(int startMs)
{
	m_sema.Lock();
	if (m_threadState != 2) {
		m_sema.Unlock();
		return 33;
	}
	m_startMs = startMs;
	int eff = (m_startMs >= 0) ? m_startMs : 0;
	m_effStartMs = eff;
	m_curBlock = -1;
	m_nextBlock = -1;
	m_sema.Unlock();
	return 0;
}

/* 0x811FB59E */
int MusicCoreAt9ParserThread::InitHeaderInfo(uint8_t reqMask)
{
	int ret = m_curReader->ParseChunks(reqMask);
	if (ret != 0)
		return ret;

	MusicCoreAt9Fmt fmt;
	fmt.formatTag = 0;
	fmt.channels = 0;
	fmt.sampleRate = 0;
	fmt.avgBytesPerSec = 0;
	fmt.blockAlign = 0;
	fmt.bitsPerSample = 16;
	fmt.cbSize = 0;
	fmt.samplesPerBlock = 0;
	fmt.channelMask = 0;
	fmt.versionInfo = 0;
	sce_paf_memset(fmt.subFormat, 0, sizeof(fmt.subFormat));
	sce_paf_memset(fmt.configData, 0, sizeof(fmt.configData));

	ret = m_curReader->ReadFmt(&fmt);
	if (ret != 0)
		return ret;

	if (fmt.avgBytesPerSec == 0)
		return static_cast<int>(0x80280031u);
	if (fmt.formatTag != 0xFFFEu)
		return static_cast<int>(0x80280031u);
	if (fmt.sampleRate != 48000u || fmt.bitsPerSample != 16u ||
	    (fmt.channels != 1u && fmt.channels != 2u))
		return static_cast<int>(0x80280031u);

	m_blockAlign = fmt.blockAlign;
	uint32_t dataSize = m_curReader->m_dataSize;
	if ((dataSize % static_cast<uint32_t>(m_blockAlign)) != 0)
		m_totalBlocks = static_cast<int>(dataSize / static_cast<uint32_t>(m_blockAlign)) + 1;
	else
		m_totalBlocks = static_cast<int>(dataSize / static_cast<uint32_t>(m_blockAlign));

	m_sampleRate = fmt.sampleRate;
	m_samplesPerBlock = fmt.samplesPerBlock;
	m_formatTag = fmt.formatTag;
	m_channels = fmt.channels;
	m_bitsPerSample = fmt.bitsPerSample;
	m_bytesPerMs = static_cast<float>(fmt.avgBytesPerSec) * 0.001f;
	m_msPerBlock = (static_cast<float>(m_samplesPerBlock) / static_cast<float>(m_sampleRate)) * 1000.0f;

	MusicCoreAt9LoopInfo loopInfo;
	loopInfo.loopStart = 0;
	loopInfo.loopEnd = 0;
	ret = m_curReader->ReadSmpl(&loopInfo);
	if (ret == 0 || ret == static_cast<int>(0x80280032u)) {
		m_loopStartSample = loopInfo.loopStart;
		m_loopEndSample = loopInfo.loopEnd;
		m_loopStartBlock = m_loopStartSample / m_samplesPerBlock;
		m_loopEndBlock = m_loopEndSample / m_samplesPerBlock;
		return 0;
	}
	return ret;
}

/* 0x811FB750 */
int MusicCoreAt9ParserThread::SetEndMs(int endMs)
{
	m_sema.Lock();
	if (m_threadState != 2) {
		m_sema.Unlock();
		return 33;
	}
	m_endMs = endMs;
	int eff = (m_endMs >= 0) ? m_endMs : 0;
	m_effEndMs = eff;
	m_curBlock = -1;
	m_nextBlock = -1;
	if (m_formatTag >= 0 || InitHeaderInfo(7u) == 0) {
		uint32_t loopEndMs = 0;
		if (m_loopEndSample != 0 || m_sampleRate != 0) {
			loopEndMs = static_cast<uint32_t>(
				(static_cast<uint64_t>(m_loopEndSample) * 1000ull) / m_sampleRate);
		}
		if (m_effEndMs < static_cast<int>(loopEndMs))
			m_effEndMs = static_cast<int>(loopEndMs);
	}
	m_sema.Unlock();
	return 0;
}

/* 0x811FB812 */
int MusicCoreAt9ParserThread::GetDurationMs()
{
	m_sema.Lock();
	if (m_curReader == NULL) {
		m_sema.Unlock();
		return 0;
	}
	if (m_formatTag < 0) {
		if (m_curReader->IsOpen() != 1 && m_curReader->Open() < 0) {
			m_sema.Unlock();
			return 0;
		}
		if (InitHeaderInfo(7u) != 0) {
			m_sema.Unlock();
			return 0;
		}
	}
	int dur = static_cast<int>(static_cast<float>(m_curReader->m_dataSize) / m_bytesPerMs);
	m_sema.Unlock();
	return dur;
}

/* 0x81409E2C */
int MusicCoreAt9ParserThread::SeekMs(int posMs)
{
	(void)posMs;
	return 0;
}

/* 0x811FB7E2 */
int MusicCoreAt9ParserThread::ResetPosition()
{
	m_sema.Lock();
	if (m_threadState != 2) {
		m_sema.Unlock();
		return 33;
	}
	m_curBlock = -1;
	m_nextBlock = -1;
	m_sema.Unlock();
	return 0;
}

/* 0x81190950 */
int MusicCoreAt9ParserThread::GetSpeed()
{
	return m_speed;
}

/* 0x8118F65C */
int MusicCoreAt9ParserThread::GetStartMs()
{
	return m_startMs;
}

/* 0x81426684 */
int MusicCoreAt9ParserThread::GetEndMs()
{
	return m_endMs;
}

/* 0x8142664C */
bool MusicCoreAt9ParserThread::IsValid()
{
	return IsThreadReady();
}

/* 0x811FB896 */
int MusicCoreAt9ParserThread::OnStart()
{
	if (m_curReader == NULL)
		return 4;
	m_curReader->SetIoPriority(0);
	if (m_curReader->IsOpen() != 1 && m_curReader->Open() < 0)
		return 17;
	m_appliedSpeed = 0;
	return 0;
}

/* 0x811FB8D2 */
int MusicCoreAt9ParserThread::OnStop()
{
	if (m_curReader == NULL)
		return 4;
	m_curReader->SetIoPriority(1);
	return 0;
}

/* 0x811FB8EA */
__attribute__((noinline)) void MusicCoreAt9ParserThread::InitFirstBlock(MusicCorePipeChunk *chunk,
					      int block, int sampleOff, int startMs)
{
	m_curBlock = block;
	chunk->sampleStart = static_cast<uint32_t>(sampleOff);
	chunk->sampleEnd = static_cast<uint32_t>(m_samplesPerBlock) - 1u;
	if ((m_speed > 1 || m_speed < 0) && m_samplesPerBlock == 1024u) {
		chunk->sampleEnd = static_cast<uint32_t>(sampleOff) + 256u;
	}
	if (startMs >= 0) {
		uint32_t startSample = static_cast<uint32_t>(startMs) * (m_sampleRate / 1000u);
		if (startSample < m_loopStartSample) {
			m_curLoop = 0;
		} else if (startSample > m_loopEndSample) {
			m_curLoop = m_loopCount - 1;
		}
	}
}

/* 0x811FB95C */
int MusicCoreAt9ParserThread::OnProcess(MusicCorePipeChunk *outChunk)
{
	if (m_curReader == NULL)
		return 4;
	if (outChunk == NULL)
		return 241;

	if (m_formatTag < 0) {
		int err = InitHeaderInfo(7u);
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

	outChunk->sampleStart = 0;
	outChunk->sampleEnd = static_cast<uint32_t>(m_samplesPerBlock) - 1u;

	int startBlock = 0;
	int sampleOff = 0;
	if (m_effStartMs >= 0) {
		startBlock = static_cast<int>(static_cast<float>(m_effStartMs) / m_msPerBlock);
		if (m_totalBlocks - 1 < startBlock)
			startBlock = m_totalBlocks - 1;
		if (m_samplesPerBlock == 1024u) {
			int rem = (m_effStartMs * 1000) % static_cast<int>(m_msPerBlock * 1000.0f);
			sampleOff = static_cast<int>(
				(static_cast<float>(rem) / 1000.0f) / (m_msPerBlock * 0.25f)) << 8;
		}
	}

	int endBlock = m_totalBlocks - 1;
	if (m_samplesPerBlock != 0) {
		endBlock = static_cast<int>(m_loopEndSample / m_samplesPerBlock);
		if (m_totalBlocks - 1 < endBlock)
			endBlock = m_totalBlocks - 1;
	}

	if (m_nextBlock >= 0) {
		m_curBlock = m_nextBlock;
		m_nextBlock = -1;
	} else if (m_curBlock >= 0) {
		if (m_speed == 1)
			m_curBlock += m_speed;
		else if (m_speed > 1)
			m_curBlock += m_speed;
		else if (m_speed <= 0)
			m_curBlock += m_speed;

		if (m_curBlock < startBlock || endBlock < m_curBlock)
			return 5;
	} else {
		InitFirstBlock(outChunk, startBlock, sampleOff, m_effStartMs);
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
			m_curReader->SetReadAheadMode(1, 0);
		else if (m_speed < 0)
			m_curReader->SetReadAheadMode(1, 0);
		m_appliedSpeed = m_speed;
	}
	m_sema.Unlock();

	uint32_t byteOff = static_cast<uint32_t>(m_blockAlign * m_curBlock);
	void *srcBuf = NULL;
	uint32_t readBytes = 0;
	uint32_t readErr = static_cast<uint32_t>(
		reinterpret_cast<MusicCoreWavReader *>(m_curReader)->ReadData(
			byteOff, static_cast<uint32_t>(m_blockAlign),
			&srcBuf, &readBytes));
	if (readErr != 0) {
		if (readErr == 0x8010A003u)
			return 20;
		if (readErr == 0x8010A004u)
			return 19;
		return -1;
	}

	if (static_cast<uint32_t>(outChunk->capacity) < readBytes)
		readBytes = static_cast<uint32_t>(outChunk->capacity);
	sce_paf_memcpy(outChunk->data, srcBuf, readBytes);

	outChunk->dataSize = static_cast<int>(readBytes);
	outChunk->sampleRate = static_cast<int>(m_sampleRate);
	outChunk->channels = static_cast<uint8_t>(m_channels);
	outChunk->ptsMs = static_cast<float>(byteOff) / m_bytesPerMs;

	int isLoopStart = 0;
	int isLoopEnd = 0;
	if (m_curLoop > 0 &&
	    (m_curLoop < m_loopCount - 1 || m_loopCount == -1) &&
	    static_cast<uint32_t>(m_curBlock) == (m_loopStartSample / m_samplesPerBlock) &&
	    static_cast<uint32_t>(m_curBlock) == (m_loopEndSample / m_samplesPerBlock)) {
		m_curLoop++;
		m_nextBlock = m_curBlock;
		isLoopStart = 1;
		isLoopEnd = 1;
	} else {
		if (m_curLoop > 0 &&
		    static_cast<uint32_t>(m_curBlock) == (m_loopStartSample / m_samplesPerBlock)) {
			isLoopStart = 1;
		}
		if ((m_loopCount == -1 || m_curLoop < m_loopCount - 1) &&
		    static_cast<uint32_t>(m_curBlock) == (m_loopEndSample / m_samplesPerBlock)) {
			m_curLoop++;
			m_nextBlock = static_cast<int>(m_loopStartSample / m_samplesPerBlock);
			uint32_t loopStartMs = 0;
			if (m_loopStartSample != 0 || m_sampleRate != 0) {
				loopStartMs = static_cast<uint32_t>(
					(static_cast<uint64_t>(m_loopStartSample) * 1000ull) / m_sampleRate);
			}
			if (static_cast<int>(loopStartMs) < m_effStartMs)
				m_effStartMs = static_cast<int>(loopStartMs);
			isLoopEnd = 1;
		}
	}

	if (isLoopStart == 1) {
		uint32_t rem = m_loopStartSample % m_samplesPerBlock;
		if (outChunk->sampleStart < rem)
			outChunk->sampleStart = rem;
	}
	if (isLoopEnd == 1) {
		uint32_t rem = m_loopEndSample % m_samplesPerBlock;
		if (rem < outChunk->sampleEnd)
			outChunk->sampleEnd = rem;
	}
	return 0;
}

/* 0x811FBE12 */
int musicCoreMapAt9Error(uint32_t err)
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
	case 0x80280028u:
	case 0x80280032u:
	case 0x80280033u:
		return 95;
	case 0x80280029u:
		return 69;
	case 0x8028002Au:
		return 21;
	case 0x80280031u:
		return 81;
	case 0xFFFFFFFFu:
	default:
		return -1;
	}
}
