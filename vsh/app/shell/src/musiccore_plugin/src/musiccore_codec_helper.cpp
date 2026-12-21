/*
 * musiccore_codec_helper.cpp: MusicCore codec/parser helper & factory dispatch
 * (3.650.011-CEX: 0x811E91C4..0x811E9AEF, 0x811F428E, 0x811F78EC).
 */
#include "musiccore_codec_helper.h"
#include "musiccore_track_meta.h"
#include "musiccore_heap.h"
#include "musiccore_msgqueue.h"
#include <std/new>
#include <std/string.h>
#include <string.h>
#include <allocator/heap_allocator.h>
#include <file/localfile.h>
#include <thread/thread.h>

extern void *musicCoreAllocWithHeap(size_t size, paf::memory::HeapAllocator *heap)
	__asm__("_ZnwjPN3paf6memory13HeapAllocatorE");

extern MusicCoreCodecBase *musicCoreConstructCodecWav(void *mem, const char *semaName, const char *evfName);
extern MusicCoreCodecBase *musicCoreConstructCodecMp3(void *mem, const char *semaName, const char *evfName);
extern MusicCoreCodecBase *musicCoreConstructCodecMp4(void *mem, const char *semaName, const char *evfName);
extern MusicCoreCodecBase *musicCoreConstructCodecAt9(void *mem, const char *semaName, const char *evfName);

extern MusicCoreParserBase *musicCoreCreateWavParser(void *factory, const char *path);
extern MusicCoreParserBase *musicCoreCreateMp4Parser(void *factory, const char *path, int mode);
extern MusicCoreParserBase *musicCoreCreateMp3Parser(void *factory, const char *path, int mode);
extern MusicCoreParserBase *musicCoreCreateAtracParser(void *factory, const char *path, int mode);

static paf::thread::Semaphore g_musicCorePAdapterSema("SceShellMusicCorePAdapterNum", 2, 2, 0);

static const uint32_t kFourccMp3 = 0x204D5033u; /* "3PM " */
static const uint32_t kFourccMp4 = 0x204D5034u; /* "4PM " */
static const uint32_t kFourccWav = 0x20574156u; /* "VAW " */
static const uint32_t kFourccAt9 = 0x20415439u; /* "9TA " */

/* 0x811F428E */
__attribute__((noinline)) int musicCoreLocalFileExists(const char *path)
{
	if (path == NULL)
		return 0;
	if (paf::LocalFile::Exists(path) == 1 && paf::LocalFile::IsFile(path) == 1)
		return 1;
	return 0;
}

/* 0x811F78EC */
int musicCoreParserFactoryDestroy(void *factory, MusicCoreParserBase **ioParser)
{
	(void)factory;
	if (*ioParser == NULL)
		return 241;
	delete *ioParser;
	*ioParser = NULL;
	return 0;
}

/* 0x811E91C4 */
MusicCoreCodecHelper::MusicCoreCodecHelper()
	: m_codec(NULL),
	  m_codecId(7),
	  m_cbOpen(NULL),
	  m_cbClose(NULL),
	  m_cbEnd(NULL),
	  m_cbError(NULL),
	  m_cbUserArg(NULL),
	  m_audioStartCb(NULL),
	  m_audioStopCb(NULL),
	  m_audioPushCb(NULL),
	  m_audioUserArg(NULL),
	  m_extra(0)
{
}

/* 0x811E91F0 / 0x811E91FE */
MusicCoreCodecHelper::~MusicCoreCodecHelper()
{
}

/* 0x811E934E */
int MusicCoreCodecHelper::SetCallbacks(void *cbOpen, void *cbClose, void *cbError, void *cbEnd, void *userArg)
{
	m_cbOpen = cbOpen;
	m_cbClose = cbClose;
	m_cbEnd = cbEnd;
	m_cbError = cbError;
	m_cbUserArg = userArg;
	return 0;
}

/* 0x811E9362 */
int MusicCoreCodecHelper::SetAudioCallbacks(void *startCb, void *stopCb, void *pushCb, void *userArg)
{
	m_audioStartCb = startCb;
	m_audioStopCb = stopCb;
	m_audioPushCb = pushCb;
	m_audioUserArg = userArg;
	return 0;
}

/* 0x811E9370 */
int MusicCoreCodecHelper::OpenCodec(int codecId, void *paramA, void *paramB)
{
	if (m_codec != NULL)
		return 0;
	if (m_cbOpen == NULL || m_cbClose == NULL || m_cbError == NULL || m_cbEnd == NULL)
		return MUSICCORE_MQ_NOT_INIT;
	if (m_audioStartCb == NULL || m_audioStopCb == NULL || m_audioPushCb == NULL)
		return MUSICCORE_MQ_NOT_INIT;

	MusicCoreCodecBase *codec = NULL;
	switch (codecId) {
	case 0: {
		void *mem = musicCoreAllocWithHeap(0x50u, musicCoreGetAllocator());
		if (mem != NULL)
			codec = musicCoreConstructCodecWav(mem, "SceShellMusicCoreCodecWav", "SceShellMusicCoreCodecWav");
		m_codec = codec;
		m_codecId = 0;
		break;
	}
	case 1: {
		void *mem = musicCoreAllocWithHeap(0x50u, musicCoreGetAllocator());
		if (mem != NULL)
			codec = musicCoreConstructCodecMp3(mem, "SceShellMusicCoreCodecMp3", "SceShellMusicCoreCodecMp3");
		m_codec = codec;
		m_codecId = 1;
		break;
	}
	case 4: {
		void *mem = musicCoreAllocWithHeap(0x50u, musicCoreGetAllocator());
		if (mem != NULL)
			codec = musicCoreConstructCodecMp4(mem, "SceShellMusicCoreCodecMp4", "SceShellMusicCoreCodecMp4");
		m_codec = codec;
		m_codecId = 4;
		break;
	}
	case 6: {
		void *mem = musicCoreAllocWithHeap(0x50u, musicCoreGetAllocator());
		if (mem != NULL)
			codec = musicCoreConstructCodecAt9(mem, "SceShellMusicCoreCodecAt9", "SceShellMusicCoreCodecAt9");
		m_codec = codec;
		m_codecId = 6;
		break;
	}
	default:
		return (int)0x8FFF0009u;
	}

	if (m_codec == NULL) {
		m_codecId = 7;
		return MUSICCORE_MQ_NO_MEM;
	}

	int ret = m_codec->SetCallbacks(m_cbOpen, m_cbClose, m_cbError, m_cbEnd, m_cbUserArg);
	if (ret != 0) {
		if (m_codec != NULL)
			delete m_codec;
		m_codec = NULL;
		m_codecId = 7;
		return ret;
	}

	ret = m_codec->SetAudioCallbacks(m_audioStartCb, m_audioStopCb, m_audioPushCb, m_audioUserArg);
	if (ret != 0) {
		if (m_codec != NULL)
			delete m_codec;
		m_codec = NULL;
		m_codecId = 7;
		return ret;
	}

	ret = m_codec->Open(paramA, paramB);
	if (ret != 0) {
		if (m_codec != NULL)
			delete m_codec;
		m_codec = NULL;
		m_codecId = 7;
	}
	return ret;
}

/* 0x811E9510 */
int MusicCoreCodecHelper::CloseCodec()
{
	if (m_codec == NULL)
		return 0;
	int ret = m_codec->Close();
	if (m_codec != NULL)
		delete m_codec;
	m_codec = NULL;
	m_codecId = 7;
	return ret;
}

/* 0x811E953A */
int musicCoreCheckUriSource(const char *path, int *outSourceType)
{
	if (path == NULL)
		return 0;
	if (sce_paf_strncmp(path, "sd0:", sce_paf_strlen("sd0:")) == 0) {
		*outSourceType = 3;
		return musicCoreLocalFileExists(path);
	}
	if (sce_paf_strncmp(path, "http:", sce_paf_strlen("http:")) == 0) {
		*outSourceType = 2;
		return 0;
	}
	if (sce_paf_strncmp(path, "vs0:", sce_paf_strlen("vs0:")) == 0) {
		*outSourceType = 3;
	} else if (sce_paf_strncmp(path, "ur0:", sce_paf_strlen("ur0:")) == 0) {
		*outSourceType = 3;
	} else if (sce_paf_strncmp(path, "ux0:", sce_paf_strlen("ux0:")) == 0) {
		*outSourceType = 3;
	} else {
		*outSourceType = 3;
	}
	return musicCoreLocalFileExists(path);
}

/* 0x811E9606 */
int musicCoreCloseParser(MusicCoreParserBase **ioParser, uint8_t releaseSema)
{
	MusicCoreParserBase *parser = *ioParser;
	if (parser == NULL)
		return MUSICCORE_MQ_BAD_PARAM;

	uint32_t fourcc = parser->m_fourcc;
	if (fourcc == kFourccMp3) {
		void *factory = musicCoreCodecMp4GetFactory();
		if (factory == NULL) {
			if (*ioParser != NULL)
				delete *ioParser;
			*ioParser = NULL;
		} else {
			musicCoreParserFactoryDestroy(factory, ioParser);
		}
	} else if (fourcc == kFourccMp4) {
		void *factory = musicCoreCodecMp3GetFactory();
		if (factory == NULL) {
			if (*ioParser != NULL)
				delete *ioParser;
			*ioParser = NULL;
		} else {
			musicCoreParserFactoryDestroy(factory, ioParser);
		}
	} else if (fourcc == kFourccWav) {
		void *factory = &g_musicCoreCodecWavFactory;
		if (factory == NULL) {
			delete parser;
			*ioParser = NULL;
		} else {
			musicCoreParserFactoryDestroy(factory, ioParser);
		}
	} else if (fourcc == kFourccAt9) {
		void *factory = musicCoreCodecAtracGetFactory();
		if (factory == NULL) {
			if (*ioParser != NULL)
				delete *ioParser;
			*ioParser = NULL;
		} else {
			musicCoreParserFactoryDestroy(factory, ioParser);
		}
	} else {
		delete parser;
		*ioParser = NULL;
	}

	if (releaseSema == 1)
		g_musicCorePAdapterSema.Release();
	return 0;
}

struct MusicCoreParserProbeEntry {
	uint8_t tried;
	uint8_t entryAlign[3];
	int order;
	int codecId;
};

static int mapSourceToIoMode(int sourceType)
{
	switch (sourceType) {
	case 0: return 1;
	case 1: return 1;
	case 2: return 5;
	case 3: return 16;
	default: return 0;
	}
}

/* 0x811E96F0 */
int musicCoreOpenParser(const char *path, int codecHint, uint8_t parseHeader,
			MusicCoreCodecBase *codec,
			MusicCoreParserBase **outParser,
			MusicCoreParserTrackInfo *outInfo, int extraParam)
{
	if (path == NULL)
		return (int)0x8FFF000Au;

	MusicCoreParserBase *parser = NULL;
	if (codec != NULL) {
		codec->LookupCachedParser(path, &parser);
		if (parser != NULL) {
			*outParser = parser;
			return 0;
		}
	}

	int sourceType = 4;
	if (musicCoreCheckUriSource(path, &sourceType) == 0)
		return (int)0x8FFF0008u;

	MusicCoreParserProbeEntry table[4] = {
		{ 0, { 0, 0, 0 }, -1, 0 },
		{ 0, { 0, 0, 0 }, -1, 1 },
		{ 0, { 0, 0, 0 }, -1, 4 },
		{ 0, { 0, 0, 0 }, -1, 6 }
	};

	int nextOrder = 0;
	if (codecHint != 7) {
		for (int i = 0; i < 4; i++) {
			if (table[i].codecId == codecHint) {
				if (table[i].order == -1) {
					table[i].order = 0;
					nextOrder = 1;
				}
				break;
			}
		}
	}

	if (parseHeader == 1) {
		const char *ext = sce_paf_strrchr(path, '.');
		if (ext != NULL) {
			int extCodec = 7;
			if (sce_paf_strcasecmp(ext, ".mp3") == 0) {
				extCodec = 1;
			} else if (sce_paf_strcasecmp(ext, ".mp4") == 0 ||
				   sce_paf_strcasecmp(ext, ".m4a") == 0 ||
				   sce_paf_strcasecmp(ext, ".3gp") == 0) {
				extCodec = 4;
			} else if (sce_paf_strcasecmp(ext, ".wav") == 0) {
				extCodec = 0;
			} else if (sce_paf_strcasecmp(ext, ".at9") == 0) {
				extCodec = 6;
			}
			if (extCodec != 7) {
				for (int i = 0; i < 4; i++) {
					if (table[i].codecId == extCodec) {
						if (table[i].order == -1)
							table[i].order = nextOrder++;
						break;
					}
				}
			}
		}
		for (int i = 0; i < 4; i++) {
			if (table[i].order == -1)
				table[i].order = nextOrder++;
		}
	}

	g_musicCorePAdapterSema.Acquire();

	int lastErr = 0;
	for (int order = 0; order < 4; order++) {
		for (int j = 0; j < 4; j++) {
			if (table[j].tried != 0 || table[j].order != order)
				continue;
			switch (table[j].codecId) {
			case 0:
				if (&g_musicCoreCodecWavFactory != NULL)
					parser = musicCoreCreateWavParser(&g_musicCoreCodecWavFactory, path);
				break;
			case 1: {
				void *factory = musicCoreCodecMp4GetFactory();
				if (factory != NULL)
					parser = musicCoreCreateMp4Parser(factory, path, mapSourceToIoMode(sourceType));
				break;
			}
			case 4: {
				void *factory = musicCoreCodecMp3GetFactory();
				if (factory != NULL)
					parser = musicCoreCreateMp3Parser(factory, path, mapSourceToIoMode(sourceType));
				break;
			}
			case 6: {
				void *factory = musicCoreCodecAtracGetFactory();
				if (factory != NULL)
					parser = musicCoreCreateAtracParser(factory, path, mapSourceToIoMode(sourceType));
				break;
			}
			default:
				break;
			}
			if (parser != NULL && parseHeader == 1) {
				int parseRet = parser->ParseHeader(outInfo, extraParam);
				if (parseRet != 0) {
					musicCoreCloseParser(&parser, 0);
					lastErr = musicCoreMapCodecError((uint32_t)parseRet);
					if (lastErr != (int)0x8FFF000Bu)
						order = 4;
				} else {
					order = 4;
				}
			}
			table[j].tried = 1;
			break;
		}
	}

	MusicCoreParserBase *finalParser = parser;
	if (parser != NULL) {
		lastErr = 0;
		*outParser = parser;
	} else {
		finalParser = *outParser;
		if (lastErr == 0)
			lastErr = MUSICCORE_MQ_NOT_INIT;
	}
	if (finalParser == NULL)
		g_musicCorePAdapterSema.Release();
	return lastErr;
}

/* 0x811E9A0E */
int MusicCoreCodecHelper::IsCodecSupported(int codecType)
{
	if (m_codec == NULL)
		return 0;
	return m_codec->IsCodecSupported(codecType);
}

/* 0x811E9A20 */
int MusicCoreCodecHelper::StartDecode(MusicCoreParserBase *parser, uint32_t startMs,
				      uint32_t endMs, uint32_t posMs, int speed)
{
	MusicCoreParserBase *localParser = parser;
	if (localParser == NULL)
		return MUSICCORE_MQ_BAD_PARAM;
	if (m_codec == NULL) {
		musicCoreCloseParser(&localParser, 1);
		return MUSICCORE_MQ_NOT_INIT;
	}
	int ret = m_codec->StartDecode(localParser, startMs, endMs, posMs, speed);
	if (localParser->m_bound == 0)
		musicCoreCloseParser(&localParser, 1);
	return ret;
}

/* 0x811E9A88 */
int MusicCoreCodecHelper::StopDecode()
{
	if (m_codec == NULL)
		return MUSICCORE_MQ_NOT_INIT;
	return m_codec->StopDecode();
}

/* 0x811E9A9E */
int MusicCoreCodecHelper::Seek(uint32_t posMs, int speed)
{
	if (m_codec == NULL)
		return MUSICCORE_MQ_NOT_INIT;
	return m_codec->Seek(posMs, speed);
}
