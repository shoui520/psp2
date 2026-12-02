/*
 * Mp3Promoter: MPEG header/VBR/ID3v1 parser, promoter entry points, heap helpers, and module glue.
 */
#include "mp3_promoter.h"
#include <std/string.h>
#include <std/stdlib.h>

namespace metagen {

static const uint32_t s_mpegBitrates[2][3][15] = {
	{
		{ 0, 32, 64, 96, 128, 160, 192, 224, 256, 288, 320, 352, 384, 416, 448 },
		{ 0, 32, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 384 },
		{ 0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320 },
	},
	{
		{ 0, 32, 48, 56, 64, 80, 96, 112, 128, 144, 160, 176, 192, 224, 256 },
		{ 0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160 },
		{ 0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160 },
	},
};

static const int32_t s_mpegSampleRates[9] = {
	44100, 48000, 32000,
	22050, 24000, 16000,
	11025, 12000, 8000
};

static paf::memory::HeapAllocator *s_mp3Heap = NULL;
Mp3HeapOps g_mp3HeapOps;

static void *Mp3HeapMalloc(size_t size)
{
	return s_mp3Heap->sce_paf_malloc(size);
}

static void Mp3HeapFree(void *ptr)
{
	s_mp3Heap->sce_paf_free(ptr);
}

static size_t Mp3HeapGetFreeSize(void)
{
	return s_mp3Heap->GetFreeSize();
}

static paf::memory::HeapAllocator *Mp3HeapGetAllocator(void)
{
	return s_mp3Heap;
}

Mp3HeapOps *InitMp3Heap(paf::memory::HeapAllocator *allocator)
{
	if (allocator == NULL)
		allocator = GetGlobalHeapAllocator();
	s_mp3Heap = allocator;
	g_mp3HeapOps.mallocFn = &Mp3HeapMalloc;
	g_mp3HeapOps.freeFn = &Mp3HeapFree;
	g_mp3HeapOps.getFreeSizeFn = &Mp3HeapGetFreeSize;
	g_mp3HeapOps.getAllocatorFn = &Mp3HeapGetAllocator;
	return &g_mp3HeapOps;
}

Mp3Promoter::Mp3Promoter()
	: m_meta()
{
}

Mp3Promoter::~Mp3Promoter()
{
}

int32_t Mp3Promoter::Initialize()
{
	return 0;
}

int32_t Mp3Promoter::Release()
{
	return 0;
}

int32_t Mp3Promoter::ParseMpegHeader(int64_t startOffset, int32_t bufSize,
				     BufferedFileReader *reader, int32_t id3v1Flag)
{
	if (reader == NULL || bufSize == 0)
		return 1;

	uint64_t curPos = 0;
	int64_t fileSize = 0;
	paf::string filePath(reader->m_path);

	if (BufferedFileReader::GetFileSizeByPath(filePath.c_str(), &fileSize) != 0)
		return 37;

	int64_t seekPos = 0;
	if (reader->Seek(startOffset, 0, &seekPos) != 0)
		return 37;
	curPos = (uint64_t)seekPos;

	int32_t v1Flag = id3v1Flag;
	if (v1Flag == 0 && curPos + 128 < (uint64_t)fileSize)
		v1Flag = 2;

	int32_t ret = 0;
	bool isMpeg25 = false;
	uint64_t scanLimit = (uint64_t)startOffset + 0x10000ULL;
	uint64_t minV1Size = (uint64_t)startOffset + 128ULL;
	int64_t vbriOffset = startOffset + 36;
	uint64_t prevPos = 0;

	for (;;) {
		uint8_t hdrBytes[4];
		int32_t bytesRead = 0;
		if (reader->Read(hdrBytes, 4, &bytesRead) != 0) {
			ret = 37;
			break;
		}
		curPos += (uint32_t)bytesRead;
		if (curPos == prevPos) {
			ret = 37;
			break;
		}
		prevPos = curPos;

		uint32_t hdr = ReadU32BE(hdrBytes);
		if ((hdr & 0xFFE00000U) == 0xFFE00000U) {
			uint32_t layerBits = (hdr >> 17) & 3;
			uint32_t brIdx = (hdr >> 12) & 0xF;
			uint32_t srIdx = (hdr >> 10) & 3;
			if (layerBits != 0 && brIdx != 15 && srIdx != 3) {
				int32_t mpegVer = 2 - (((hdr & 0x80000U) != 0) ? 1 : 0);
				if ((hdr & 0x100000U) == 0)
					isMpeg25 = true;
				if (mpegVer <= 0 || mpegVer > 2) {
					ret = 15009;
					break;
				}

				m_meta.codecType = 12;
				m_meta.containerType = 7;

				int32_t layer = 4 - (int32_t)layerBits;
				if (brIdx == 0) {
					ret = 15009;
					break;
				}

				uint32_t bitrateKbps = s_mpegBitrates[mpegVer - 1][layer - 1][brIdx];
				m_meta.bitrate = (int32_t)(1000 * bitrateKbps);

				int32_t srTableIdx = (mpegVer == 2 ? 3 : 0) + (isMpeg25 ? 3 : 0) + (int32_t)srIdx;
				if (srTableIdx > 8)
					srTableIdx = 8;
				int32_t sampleRate = s_mpegSampleRates[srTableIdx];
				m_meta.samplingRate = sampleRate;

				int32_t padding = (hdr & 0x200U) != 0 ? 1 : 0;
				int32_t channels = (((hdr >> 6) & 3) == 3) ? 1 : 2;
				m_meta.channelType = channels;

				int32_t frameLen;
				if (layer == 1) {
					frameLen = padding * 4;
				} else if (layer == 2) {
					frameLen = (int32_t)((144000U * bitrateKbps) / (uint32_t)sampleRate) + padding;
				} else if (layer == 3) {
					uint32_t denom = (uint32_t)sampleRate << (((hdr & 0x80000U) == 0) ? 1 : 0);
					frameLen = (int32_t)((144000U * bitrateKbps) / denom) + padding;
				} else {
					frameLen = (int32_t)bitrateKbps + 4;
				}

				int32_t tailFlag = v1Flag;
				if (tailFlag == 0 && minV1Size < (uint64_t)fileSize)
					tailFlag = 2;
				int32_t tailSize = (tailFlag == 2) ? 128 : 0;

				if (frameLen != 0 && bitrateKbps != 0) {
					uint64_t audioBytes = (uint64_t)fileSize - (uint64_t)startOffset - (uint64_t)tailSize;
					uint64_t duration = (audioBytes * 8ULL) / (uint64_t)bitrateKbps;

					int64_t xingSkip = (mpegVer == 2) ? (channels == 2 ? 17 : 9)
									  : (channels == 2 ? 32 : 17);
					if (reader->Seek(xingSkip, 1, &seekPos) != 0)
						return 32;

					uint8_t xingBuf[16];
					if (reader->Read(xingBuf, 16, &bytesRead) != 0)
						return 37;

					if (sce_paf_memcmp(xingBuf, "Xing", 4) == 0 &&
					    (ReadU32BE(xingBuf + 4) & 1) != 0) {
						uint32_t totalFrames = ReadU32BE(xingBuf + 8) + 1;
						uint64_t scale = (mpegVer == 2) ? 1ULL : 2ULL;
						duration = ((uint64_t)totalFrames * scale * 576000ULL) /
							   (uint64_t)(int64_t)sampleRate;
					}

					if (reader->Seek(vbriOffset, 0, &seekPos) != 0)
						return 32;

					uint8_t vbriMagic[4];
					uint8_t vbriVer[2], vbriDelay[2], vbriQual[2];
					uint8_t vbriBytes[4], vbriFramesBytes[4];
					uint8_t vbriTocEntries[2], vbriTocScale[2], vbriTocSize[2], vbriTocFrames[2];
					if (reader->Read(vbriMagic, 4, &bytesRead) != 0 ||
					    reader->Read(vbriVer, 2, &bytesRead) != 0 ||
					    reader->Read(vbriDelay, 2, &bytesRead) != 0 ||
					    reader->Read(vbriQual, 2, &bytesRead) != 0 ||
					    reader->Read(vbriBytes, 4, &bytesRead) != 0 ||
					    reader->Read(vbriFramesBytes, 4, &bytesRead) != 0 ||
					    reader->Read(vbriTocEntries, 2, &bytesRead) != 0 ||
					    reader->Read(vbriTocScale, 2, &bytesRead) != 0 ||
					    reader->Read(vbriTocSize, 2, &bytesRead) != 0 ||
					    reader->Read(vbriTocFrames, 2, &bytesRead) != 0) {
						return 32;
					}

					(void)ReadU16BE(vbriVer);
					(void)ReadU16BE(vbriDelay);
					(void)ReadU16BE(vbriQual);
					(void)ReadU32BE(vbriBytes);
					uint32_t vbriFrames = ReadU32BE(vbriFramesBytes);
					(void)ReadU16BE(vbriTocEntries);
					(void)ReadU16BE(vbriTocScale);
					(void)ReadU16BE(vbriTocSize);
					(void)ReadU16BE(vbriTocFrames);

					if (sce_paf_memcmp(vbriMagic, "VBRI", 4) == 0) {
						uint64_t scale = (mpegVer == 2) ? 1ULL : 2ULL;
						duration = ((uint64_t)vbriFrames * scale * 576000ULL) /
							   (uint64_t)(int64_t)sampleRate;
					}

					if (duration != 0)
						m_meta.duration = (int64_t)duration;
				}
				break;
			}
		}

		int seekRet = reader->Seek(-3, 1, &seekPos);
		curPos = (uint64_t)seekPos;
		if (curPos > scanLimit)
			break;
		if (seekRet != 0)
			return 32;
	}

	return ret;
}

int32_t Mp3Promoter::DecodeId3v1Field(const char *src, size_t len, paf::string *dst)
{
	if (len == 0)
		return 0;

	size_t trimmedLen = len;
	const char *p = src + len - 1;
	while (p >= src && (*p == '\0' || *p == ' ')) {
		--p;
		--trimmedLen;
	}

	char *buf = (char *)ScePafStdc_3CF19248(trimmedLen + 1, g_mp3HeapOps.getAllocatorFn());
	if (buf != NULL) {
		sce_paf_memcpy(buf, src, trimmedLen);
		buf[trimmedLen] = 0;

		paf::string sjis(buf, sce_paf_strlen(buf));
		TextEncodingConverter conv;
		conv.SjisToUtf8(&sjis, dst);
		delete[] buf;
	}
	return 0;
}

int32_t Mp3Promoter::ParseId3v1(const uint8_t *tag128)
{
	if (tag128 == NULL)
		return 1;

	/* Title (+3..+32) */
	{
		const char *field = reinterpret_cast<const char *>(tag128 + 3);
		const char *p = field;
		while (p < field + 30 && *p == ' ')
			++p;
		size_t len = (p != field + 30) ? sce_paf_strlen(field) : 0;
		if (len > 30)
			len = 30;
		DecodeId3v1Field(field, len, &m_meta.title);
	}

	/* Artist (+33..+62) */
	{
		const char *field = reinterpret_cast<const char *>(tag128 + 33);
		const char *p = field;
		while (p < field + 30 && *p == ' ')
			++p;
		size_t len = (p != field + 30) ? sce_paf_strlen(field) : 0;
		if (len > 30)
			len = 30;
		DecodeId3v1Field(field, len, &m_meta.artist);
	}

	/* Album (+63..+92) */
	{
		const char *field = reinterpret_cast<const char *>(tag128 + 63);
		const char *p = field;
		while (p < field + 30 && *p == ' ')
			++p;
		size_t len = (p != field + 30) ? sce_paf_strlen(field) : 0;
		if (len > 30)
			len = 30;
		DecodeId3v1Field(field, len, &m_meta.albumName);
	}

	/* Year (+93..+96) */
	{
		char year[8];
		sce_paf_strncpy(year, reinterpret_cast<const char *>(tag128 + 93), 4);
		year[4] = 0;
		m_meta.releasedDate.assign(year, sce_paf_strlen(year));
	}

	/* Comment (+97..+126) & ID3v1.1 track number */
	if (tag128[124] != 0) {
		const char *field = reinterpret_cast<const char *>(tag128 + 97);
		const char *p = field;
		while (p < field + 30 && *p == ' ')
			++p;
		size_t len = (p != field + 30) ? sce_paf_strlen(field) : 0;
		if (len > 30)
			len = 30;
		DecodeId3v1Field(field, len, &m_meta.comment);
	} else {
		const char *field = reinterpret_cast<const char *>(tag128 + 97);
		const char *p = field;
		while (p < field + 28 && *p == ' ')
			++p;
		size_t len = (p != field + 28) ? sce_paf_strlen(field) : 0;
		if (len > 28)
			len = 28;
		DecodeId3v1Field(field, len, &m_meta.comment);

		int32_t track = ((int32_t)(int8_t)tag128[125] << 8) + (int32_t)(int8_t)tag128[126];
		if (track > 0)
			m_meta.trackNum = track;
	}

	/* Genre (+127) */
	const char *genreName = GetId3GenreName(tag128[127]);
	if (genreName != NULL && genreName[0] != '\0')
		m_meta.genre.assign(genreName, sce_paf_strlen(genreName));

	return 0;
}

int32_t Mp3Promoter::Parse(const char *path, MusicMetadata *outMeta)
{
	if (path == NULL)
		return 1;

	m_meta = *outMeta;

	paf::string pathStr(path);
	if (!pathStr.empty()) {
		size_t slashPos = pathStr.rfind("/", pathStr.size(), sce_paf_strlen("/"));
		if (slashPos == paf::string::npos) {
			m_meta.fileName = pathStr;
		} else {
			m_meta.dirPath = pathStr.substr(0, slashPos);
			m_meta.fileName = pathStr.substr(slashPos + 1, pathStr.size() - slashPos);
		}
	}

	BufferedFileReader reader;
	if (reader.Open(path, 1, 512) != 0)
		return 33;

	int32_t ret = 2;
	uint8_t buf[128];
	int32_t bytesRead = 0;

	if (reader.Read(buf, 10, &bytesRead) == 0) {
		bool parsedId3v2 = false;
		int64_t tagEnd = 0;
		if (sce_paf_memcmp(buf, "ID3", 3) == 0) {
			Id3TagParser *parser = new Id3TagParser(path, &m_meta);
			if (parser != NULL) {
				if (parser->Parse(buf, &reader, &tagEnd) == 0) {
					delete parser;
					parsedId3v2 = true;
					ret = ParseMpegHeader(tagEnd, 512, &reader, 0);
				} else {
					delete parser;
				}
			}
		}

		if (!parsedId3v2) {
			int64_t seekPos = 0;
			if (reader.Seek(-128, 2, &seekPos) == 0 &&
			    reader.Read(buf, 128, &bytesRead) == 0) {
				int32_t v1Flag = 1;
				if (sce_paf_memcmp(buf, "TAG", 3) == 0) {
					v1Flag = 2;
					ParseId3v1(buf);
				}
				ret = ParseMpegHeader(0, 512, &reader, v1Flag);
			}
		}
	}

	reader.Close();
	m_meta.status = (ret == 0) ? 2 : 7;
	*outMeta = m_meta;

	MusicFileInfoUtil fileInfo;
	fileInfo.Populate(path, outMeta);
	return ret;
}

} /* namespace metagen */

static metagen::MusicModuleLoader g_moduleLoader;

extern "C" int Mp3PromoterInit(metagen::DbContext *dbCtx, metagen::PromoterFileContext *fileCtx)
{
	(void)dbCtx;
	metagen::InitMp3Heap(reinterpret_cast<paf::memory::HeapAllocator *>((uintptr_t)fileCtx->extraFlags));
	return 0;
}

extern "C" int Mp3PromoterTerm(metagen::DbContext *dbCtx, void *promoterCtx)
{
	(void)dbCtx;
	(void)promoterCtx;
	return 0;
}

extern "C" int Mp3PromoterPromote(metagen::DbContext *dbCtx,
				  int (*const *checkCancel)(metagen::DbContext *),
				  const metagen::DbCallbacks *callbacks,
				  metagen::PromoterFileContext *fileCtx)
{
	metagen::MusicMetadata meta;
	metagen::Mp3Promoter *promoter = NULL;
	int32_t configVer = -1;

	if (fileCtx != NULL && fileCtx->filePath != NULL) {
		promoter = new metagen::Mp3Promoter();
		if (promoter == NULL || promoter->Initialize() != 0 ||
		    promoter->Parse(fileCtx->filePath, &meta) != 0) {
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

	if (promoter != NULL) {
		if (promoter->Release() != 0)
			ret = 0;
		delete promoter;
	}

	return ret;
}

extern "C" metagen::PromoterInterface SceMp3Promoter_4D6FC690 = {
	(int (*)(metagen::DbContext *, void *))&Mp3PromoterInit,
	&Mp3PromoterTerm,
	(int (*)(metagen::DbContext *, int (*const *)(metagen::DbContext *),
		 const metagen::DbCallbacks *, void *))&Mp3PromoterPromote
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
		mod->SetInterface(1, &SceMp3Promoter_4D6FC690);
	}
	g_moduleLoader.Load(1);
	return 0;
}

extern "C" int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	g_moduleLoader.Unload(1);
	runFini();
	return 0;
}
