/*
 * RiffPromoter: RIFF/WAVE chunk parser, promoter entry points, and module lifecycle.
 */
#include "riff_promoter.h"
#include <std/string.h>

static inline uint32_t ReadU32LE(const uint8_t *p)
{
	return (uint32_t)p[0] |
	       (((uint32_t)p[1] |
		 ((uint32_t)(uint16_t)((uint32_t)p[2] | ((uint32_t)p[3] << 8)) << 8)) << 8);
}

static inline uint16_t ReadU16LE(const uint8_t *p)
{
	return (uint16_t)((uint32_t)p[0] | ((uint32_t)p[1] << 8));
}

namespace metagen {

RiffPromoter::RiffPromoter()
	: BufferedFileReader(), m_meta()
{
	m_flags = 0;
}

int RiffPromoter::Release()
{
	FreeScratchBuffer();
	return 0;
}

RiffPromoter::~RiffPromoter()
{
	FreeScratchBuffer();
}

int RiffPromoter::Initialize()
{
	if (AllocScratchBuffer() != 0)
		return 11;
	return 0;
}

void RiffPromoter::ParseDisp(int64_t chunkSize)
{
	uint8_t typeBuf[4];
	int32_t readBytes = 0;

	Read(typeBuf, 4, &readBytes);
	if (readBytes == 4 && ReadU32LE(typeBuf) == 1 && (uint64_t)chunkSize < 0x100) {
		int32_t dataRead = 0;
		Read(m_buf, (size_t)chunkSize, &dataRead);
	}
}

int RiffPromoter::ParseAdtl()
{
	int32_t readBytes = 0;
	Read(m_buf, 8, &readBytes);

	int64_t chunkSize;
	if (readBytes == 0)
		chunkSize = 0;
	else if (readBytes == 8)
		chunkSize = (int64_t)ReadU32LE(m_buf + 4);
	else
		chunkSize = -1;

	if (chunkSize == 0)
		return 0;
	if (chunkSize < 0)
		return -1;

	int64_t startPos = m_pos;
	if (chunkSize % 2 == 1)
		chunkSize++;

	m_buf[4] = 0;
	if (sce_paf_memcmp(m_buf, "labl", 4) != 0 &&
	    sce_paf_memcmp(m_buf, "note", 4) != 0 &&
	    sce_paf_memcmp(m_buf, "ltxt", 4) != 0) {
		sce_paf_memcmp(m_buf, "file", 4);
	}

	int32_t chRead;
	do {
		chRead = 0;
	} while (Read(m_buf, 1, &chRead) == 0 && chRead != 0 && chRead == 1 && m_buf[0] != 0);

	int64_t newPos = 0;
	Seek(startPos + chunkSize, 0, &newPos);
	return 0;
}

int RiffPromoter::ParseInfo()
{
	int32_t readBytes = 0;
	Read(m_buf, 8, &readBytes);

	int64_t chunkSize;
	if (readBytes == 0)
		chunkSize = 0;
	else if (readBytes == 8)
		chunkSize = (int64_t)ReadU32LE(m_buf + 4);
	else
		chunkSize = -1;

	if (chunkSize == 0)
		return 0;
	if (chunkSize < 0)
		return -1;

	char tag[5];
	sce_paf_memcpy(tag, m_buf, 4);
	tag[4] = 0;

	int64_t startPos = m_pos;
	if (chunkSize % 2 == 1)
		chunkSize++;

	if (chunkSize > 256)
		return -1;

	int32_t dataRead = 0;
	Read(m_buf, (size_t)chunkSize, &dataRead);
	if (dataRead != chunkSize)
		return -1;

	paf::string rawStr((const char *)m_buf, (size_t)dataRead);
	paf::string utf8Str;
	TextEncodingConverter conv;
	if (conv.SjisToUtf8(&rawStr, &utf8Str) != 0)
		return -1;

	uint8_t ch = m_buf[1];
	if (ch == 'A') {
		if (sce_paf_memcmp(m_buf, "IART", 4) == 0)
			m_meta.artist = utf8Str;
	} else if (ch == 'C') {
		if (sce_paf_memcmp(m_buf, "ICMS", 4) != 0) {
			if (sce_paf_memcmp(m_buf, "ICMT", 4) == 0) {
				m_meta.comment = utf8Str;
			} else if (sce_paf_memcmp(m_buf, "ICOP", 4) != 0) {
				sce_paf_memcmp(m_buf, "ICRD", 4);
			}
		}
	} else if (ch == 'N') {
		if (sce_paf_memcmp(m_buf, "INAM", 4) == 0)
			m_meta.title = utf8Str;
	} else if (ch == 'P') {
		sce_paf_memcmp(m_buf, "IPRD", 4);
	} else if (ch == 'G') {
		if (sce_paf_memcmp(m_buf, "IGNR", 4) == 0)
			m_meta.genre = utf8Str;
	} else if (ch == 'E') {
		sce_paf_memcmp(m_buf, "IENG", 4);
	} else if (ch == 'S') {
		if (sce_paf_memcmp(m_buf, "ISRC", 4) != 0 &&
		    sce_paf_memcmp(m_buf, "ISFT", 4) != 0 &&
		    sce_paf_memcmp(m_buf, "ISBJ", 4) == 0) {
			m_meta.title = utf8Str;
		}
	} else if (ch == 'K') {
		sce_paf_memcmp(m_buf, "IKEY", 4);
	} else if (ch == 'T') {
		sce_paf_memcmp(m_buf, "ITCH", 4);
	}

	int64_t newPos = 0;
	Seek(startPos + chunkSize, 0, &newPos);
	return 0;
}

int RiffPromoter::ParseList(uint32_t endPos)
{
	int32_t readBytes = 0;
	Read(m_buf, 4, &readBytes);
	if (readBytes != 4)
		return -1;

	m_buf[4] = 0;
	if (sce_paf_memcmp(m_buf, "INFO", 4) == 0) {
		while ((uint64_t)m_pos < (uint64_t)endPos)
			ParseInfo();
		return 0;
	}

	if (sce_paf_memcmp(m_buf, "adtl", 4) == 0) {
		while ((uint64_t)m_pos < (uint64_t)endPos)
			ParseAdtl();
		return 0;
	}

	while ((uint64_t)m_pos < (uint64_t)endPos) {
		int32_t hdrRead = 0;
		Read(m_buf, 8, &hdrRead);
		int64_t startPos = m_pos;

		int64_t chunkSize;
		if (hdrRead == 0)
			chunkSize = 0;
		else if (hdrRead == 8)
			chunkSize = (int64_t)ReadU32LE(m_buf + 4);
		else
			chunkSize = -1;

		if (chunkSize <= 0)
			return -1;

		m_buf[4] = 0;
		if (chunkSize % 2 == 1)
			chunkSize++;

		int64_t newPos = 0;
		Seek(startPos + chunkSize, 0, &newPos);
	}
	return 0;
}

int RiffPromoter::ParseCue()
{
	uint8_t countBuf[4];
	int32_t readBytes = 0;

	Read(countBuf, 4, &readBytes);
	if (readBytes == 4) {
		int32_t count = (int32_t)ReadU32LE(countBuf);
		for (int32_t i = 0; i < count; i++) {
			uint8_t entryBuf[5];
			int32_t itemRead = 0;
			Read(entryBuf, 4, &itemRead);
			if (itemRead != 4)
				return 37;
			entryBuf[4] = 0;
		}
	}
	return 0;
}

void RiffPromoter::ParseFmt()
{
	uint8_t fmtBuf[2];
	uint8_t chBuf[2];
	uint8_t srBuf[4];
	uint8_t avgBuf[4];
	uint8_t alignBuf[2];
	uint8_t bpsBuf[2];

	int32_t readBytes = 0;
	Read(fmtBuf, 2, &readBytes);

	readBytes = 0;
	Read(chBuf, 2, &readBytes);
	int32_t channels = (readBytes == 2) ? (int32_t)ReadU16LE(chBuf) : 0xFFFF;
	if (channels != 0) {
		int32_t chType = 0;
		switch (channels) {
		case 1:
			chType = 1;
			break;
		case 2:
			chType = 2;
			break;
		case 3:
		case 4:
			chType = 0;
			break;
		case 5:
			chType = 8;
			break;
		case 6:
			chType = 9;
			break;
		case 7:
			chType = 11;
			break;
		default:
			chType = 0;
			break;
		}
		m_meta.channelType = chType;
	}

	readBytes = 0;
	Read(srBuf, 4, &readBytes);
	int32_t samplingRate = (readBytes == 4) ? (int32_t)ReadU32LE(srBuf) : -1;
	if (samplingRate != 0)
		m_meta.samplingRate = samplingRate;

	readBytes = 0;
	Read(avgBuf, 4, &readBytes);
	int32_t avgBytes = (readBytes == 4) ? (int32_t)ReadU32LE(avgBuf) : -1;

	readBytes = 0;
	Read(alignBuf, 2, &readBytes);

	readBytes = 0;
	Read(bpsBuf, 2, &readBytes);
	int32_t bitsPerSample = (readBytes == 2) ? (int32_t)ReadU16LE(bpsBuf) : 0xFFFF;

	if (avgBytes != 0 && channels > 0 && bitsPerSample > 0 && samplingRate != 0) {
		uint32_t bitrate = (uint32_t)(samplingRate * bitsPerSample * channels);
		m_meta.bitrate = (int32_t)bitrate;
		m_meta.duration = (int64_t)(((uint64_t)m_fileSize * 8ULL * 1000ULL) /
					    (uint64_t)bitrate);
	}
}

int RiffPromoter::ParseChunks(uint64_t startOffset, uint64_t endOffset)
{
	if (endOffset != 0 && endOffset <= startOffset)
		return 1;

	int64_t curPos = 0;
	if (Seek((int64_t)startOffset, 0, &curPos) != 0)
		return 2;

	while (1) {
		int32_t hdrRead = 0;
		Read(m_buf, 8, &hdrRead);

		int64_t chunkSize;
		if (hdrRead == 0)
			chunkSize = 0;
		else if (hdrRead == 8)
			chunkSize = (int64_t)ReadU32LE(m_buf + 4);
		else
			chunkSize = -1;

		if (chunkSize <= 0)
			break;

		uint64_t bodyPos = (uint64_t)m_pos;
		if (endOffset != 0 && bodyPos > endOffset)
			break;

		m_buf[4] = 0;
		if (chunkSize % 2 == 1)
			chunkSize++;

		int64_t nextPos = (int64_t)bodyPos + chunkSize;
		if (sce_paf_memcmp(m_buf, "fmt ", 4) == 0) {
			ParseFmt();
		} else if (sce_paf_memcmp(m_buf, "fact", 4) == 0) {
		} else if (sce_paf_memcmp(m_buf, "cue ", 4) == 0) {
			ParseCue();
		} else if (sce_paf_memcmp(m_buf, "LIST", 4) == 0) {
			ParseList((uint32_t)nextPos);
		} else if (sce_paf_memcmp(m_buf, "DISP", 4) == 0) {
			ParseDisp(chunkSize);
		} else if (sce_paf_memcmp(m_buf, "plst", 4) == 0) {
			uint8_t plstBuf[4];
			int32_t plstRead = 0;
			Read(plstBuf, 4, &plstRead);
		} else if (sce_paf_memcmp(m_buf, "data", 4) == 0) {
			m_flags |= 4;
		}

		int64_t soughtPos = 0;
		Seek(nextPos, 0, &soughtPos);
	}
	return 0;
}

int RiffPromoter::ParseRiff()
{
	int64_t startPos = 0;
	if (Seek(0, 0, &startPos) != 0)
		return 37;

	int32_t readBytes = 0;
	Read(m_buf, 8, &readBytes);
	if (readBytes == 0)
		return 0;
	if (readBytes != 8)
		return 37;

	if (ReadU32LE(m_buf + 4) == 0)
		return 0;

	if (sce_paf_memcmp(m_buf, "RIFF", 4) != 0) {
		m_buf[4] = 0;
		return 15015;
	}
	m_flags |= 1;

	int32_t waveRead = 0;
	if (Read(m_buf, 4, &waveRead) != 0)
		return 37;
	if (waveRead != 4)
		return 15015;

	if (sce_paf_memcmp(m_buf, "WAVE", 4) != 0) {
		m_buf[4] = 0;
		return 15015;
	}
	m_flags |= 2;

	int ret = ParseChunks((uint64_t)m_pos, 50000);
	if (ret == 0) {
		uint64_t pos = (uint64_t)m_pos;
		uint64_t size = (uint64_t)m_fileSize;
		if (pos < size) {
			uint64_t tailStart = pos;
			if (size >= 5000) {
				uint64_t cand = size - 5000;
				if (cand >= pos)
					tailStart = cand;
			}
			ret = ParseChunks(tailStart, 0);
		}
	}
	return ret;
}

int RiffPromoter::Parse(const char *path, MusicMetadata *outMeta)
{
	if (path == NULL)
		return 1;

	m_fileSize = 0;
	m_pos = 0;
	m_flags = 0;
	m_meta = *outMeta;

	if (Open(path, 1, 512) != 0)
		return 33;

	int ret;
	if (RefreshFileSize() != 0) {
		ret = 37;
	} else {
		m_meta.codecType = 15;
		m_meta.containerType = 10;
		ret = ParseRiff();
		if (ret == 0 && m_flags >= 7)
			m_meta.status = 2;

		MusicFileInfoUtil fileInfo;
		fileInfo.Populate(path, &m_meta);
	}

	Close();
	*outMeta = m_meta;
	return ret;
}

} /* namespace metagen */

static metagen::MusicModuleLoader g_moduleLoader;

extern "C" int RiffPromoterInit(metagen::DbContext *dbCtx, void *promoterCtx)
{
	(void)dbCtx;
	(void)promoterCtx;
	return 0;
}

extern "C" int RiffPromoterTerm(metagen::DbContext *dbCtx, void *promoterCtx)
{
	(void)dbCtx;
	(void)promoterCtx;
	return 0;
}

extern "C" int RiffPromoterPromote(metagen::DbContext *dbCtx,
				   int (*const *checkCancel)(metagen::DbContext *),
				   const metagen::DbCallbacks *callbacks,
				   metagen::PromoterFileContext *fileCtx)
{
	metagen::MusicMetadata meta;
	metagen::RiffPromoter *promoter = NULL;
	int32_t configVer = -1;

	if (fileCtx != NULL && fileCtx->filePath != NULL) {
		promoter = new metagen::RiffPromoter();
		if (promoter != NULL && promoter->Initialize() == 0 &&
		    promoter->Parse(fileCtx->filePath, &meta) == 0) {
			promoter->Release();
		} else {
			meta.status = 7;
		}
	} else {
		meta.status = 7;
	}

	if (fileCtx != NULL) {
		paf::string path(fileCtx->filePath);
		if (!path.empty()) {
			size_t slashPos = path.rfind("/", path.size(), sce_paf_strlen("/"));
			if (slashPos == paf::string::npos) {
				meta.fileName = path;
			} else {
				meta.dirPath = path.substr(0, slashPos);
				meta.fileName = path.substr(slashPos + 1, path.size() - slashPos);
			}
		}
		configVer = fileCtx->configVersion;
	}

	metagen::MusicDbWriter writer;
	int ret = writer.Write(dbCtx, callbacks, checkCancel, &meta, true, configVer);
	if (ret != 0)
		ret = 0;

	if (promoter != NULL)
		delete promoter;

	return ret;
}

extern "C" metagen::PromoterInterface SceRiffPromoter_974CC698 = {
	&RiffPromoterInit,
	&RiffPromoterTerm,
	(int (*)(metagen::DbContext *, int (*const *)(metagen::DbContext *),
		 const metagen::DbCallbacks *, void *))&RiffPromoterPromote
};

extern "C" {
void *__dso_handle;
void __cxa_finalize(void *dso);
extern void (*__start__Zpreinit_array[])(void) __attribute__((weak));
extern void (*__stop__Zpreinit_array[])(void) __attribute__((weak));
extern void (*__start__Zinit_array[])(void) __attribute__((weak));
extern void (*__stop__Zinit_array[])(void) __attribute__((weak));
}

static __attribute__((noinline)) void runInitArray(void)
{
	void (**init)(void);

	__dso_handle = &__dso_handle;
	for (init = __start__Zpreinit_array; init < __stop__Zpreinit_array; ++init) {
		if (*init != NULL)
			(*init)();
	}
	for (init = __start__Zinit_array; init < __stop__Zinit_array; ++init) {
		if (*init != NULL)
			(*init)();
	}
}

static __attribute__((noinline)) void runFini(void)
{
	__cxa_finalize(&__dso_handle);
}

extern "C" int module_start(SceSize arglen, const void *argp)
{
	(void)arglen;
	runInitArray();
	if (argp != NULL) {
		paf::Module *mod = *(paf::Module *const *)argp;
		mod->SetInterface(1, &SceRiffPromoter_974CC698);
	}
	g_moduleLoader.Load(3);
	return 0;
}

extern "C" int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	g_moduleLoader.Unload(3);
	runFini();
	return 0;
}
