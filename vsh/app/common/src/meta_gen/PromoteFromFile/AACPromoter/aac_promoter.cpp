/*
 * AACPromoter: AAC/MP4 promoter class, entry points, and module lifecycle.
 */
#include "aac_promoter.h"
#include <std/string.h>
#include <std/stdlib.h>

namespace metagen {

static const char *const s_unsupportedAacExts[] = {
	"aac",
	"m2a",
	"m1a",
	"m4p",
	NULL
};

AACPromoter::AACPromoter()
	: Mp4ParserBase(), m_aacReserved(0), m_mdatBox(), m_id3Parser(NULL)
{
}

int32_t AACPromoter::Release()
{
	return 0;
}

int32_t AACPromoter::Initialize()
{
	int32_t ret = Mp4ParserBase::Initialize();
	if (AllocScratchBuffer() != 0)
		return 11;
	return ret;
}

int32_t AACPromoter::Parse(const char *path, MusicMetadata *outMeta)
{
	if (path == NULL)
		return 1;

	m_meta = *outMeta;
	m_parseMode = 1;
	ClearTags();
	g_mp4ParseFlags &= 0x800U;

	if (Open(path, 1, 512) != 0)
		return 33;

	int32_t ret = ParseFile();
	Close();

	if (m_id3Parser != NULL) {
		delete m_id3Parser;
		m_id3Parser = NULL;
	}

	if (!m_slots[13].present && m_slots[15].present && m_slots[15].value.durationMs != 0) {
		if (m_mdatBox.m_size != 0) {
			uint64_t avgBitrate = (m_mdatBox.m_size * 8000ULL) / m_slots[15].value.durationMs;
			m_slots[13].present = true;
			m_meta.bitrate = (int32_t)avgBitrate;
		}
	}

	const char *dot = sce_paf_strrchr(path, '.');
	if (dot != NULL) {
		const char *ext = dot + 1;
		for (const char *const *it = s_unsupportedAacExts; *it != NULL; ++it) {
			if (sce_paf_strncasecmp(*it, ext, 4) == 0) {
				m_meta.status = 7;
				break;
			}
		}
	}

	*outMeta = m_meta;

	MusicFileInfoUtil fileInfo;
	fileInfo.Populate(path, outMeta);
	return ret;
}

bool AACPromoter::HasVideoTrack() const
{
	return HasVideo();
}

int32_t AACPromoter::ParseMdat()
{
	m_mdatBox = m_box;
	return SeekEndOfBox();
}

int32_t AACPromoter::ParseUuidPayload()
{
	uint32_t rem = (uint32_t)m_box.m_size - m_box.m_bytesRead;
	if (rem > 0x500000 || rem <= 6)
		return SeekEndOfBox();

	if (m_id3Parser == NULL) {
		m_id3Parser = new Id3TagParser(m_path.c_str(), &m_meta);
		if (m_id3Parser == NULL)
			return -1;
	}

	uint8_t *buf = (uint8_t *)_ZnajPN3paf6memory13HeapAllocatorE(rem, g_musicHeapOps.getAllocatorFn());
	if (buf == NULL)
		return -1;

	int64_t payloadPos = m_pos;
	int32_t ret = ReadBoxData(rem, buf);
	if ((uint32_t)ret == rem) {
		struct Id3FrameHeader {
			char id[4];
			uint16_t flags;
		};
		const Id3FrameHeader *header = reinterpret_cast<const Id3FrameHeader *>(buf);
		uint32_t frameId;
		__builtin_memcpy(&frameId, header->id, sizeof(frameId));
		uint16_t frameFlags = header->flags;
		Id3Frame *frame = new Id3Frame(NULL);
		if (frame != NULL) {
			__builtin_memcpy(frame->m_id, &frameId, sizeof(frameId));
			frame->m_flags = frameFlags;
			frame->m_data = buf + sizeof(Id3FrameHeader);
			frame->m_size = rem - sizeof(Id3FrameHeader);
			m_id3Parser->SetOffset((uint32_t)(payloadPos - 4));
			ret = m_id3Parser->ApplyFrame(frame);
			frame->m_data = NULL;
			delete frame;
		} else {
			ret = -1;
		}
	}

	delete[] buf;
	return ret;
}

} /* namespace metagen */

static metagen::MusicModuleLoader g_moduleLoader;

extern "C" int AACPromoterInit(metagen::DbContext *dbCtx, metagen::PromoterFileContext *fileCtx)
{
	(void)dbCtx;
	metagen::InitMusicHeap(reinterpret_cast<paf::memory::HeapAllocator *>((uintptr_t)fileCtx->extraFlags));
	return 0;
}

extern "C" int AACPromoterTerm(metagen::DbContext *dbCtx, void *promoterCtx)
{
	(void)dbCtx;
	(void)promoterCtx;
	return 0;
}

extern "C" int AACPromoterPromote(metagen::DbContext *dbCtx,
				  int (*const *checkCancel)(metagen::DbContext *),
				  const metagen::DbCallbacks *callbacks,
				  metagen::PromoterFileContext *fileCtx)
{
	metagen::MusicMetadata meta;
	metagen::AACPromoter *promoter = NULL;
	int32_t configVer = -1;
	bool hasVideo = false;

	if (fileCtx != NULL && fileCtx->filePath != NULL) {
		promoter = new metagen::AACPromoter();
		if (promoter != NULL && promoter->Initialize() == 0 &&
		    promoter->Parse(fileCtx->filePath, &meta) == 0) {
			hasVideo = promoter->HasVideoTrack();
			promoter->Release();
		} else {
			meta.status = 7;
		}
	} else {
		meta.status = 7;
	}

	int ret;
	if (hasVideo) {
		ret = SCE_METAGEN_ERROR_SKIPPED;
	} else {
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
		ret = writer.Write(dbCtx, callbacks, checkCancel, &meta, true, configVer);
		if (ret != 0)
			ret = 0;
	}

	if (promoter != NULL)
		delete promoter;

	return ret;
}

extern "C" metagen::PromoterInterface SceAACPromoter_CB9AB056 = {
	(int (*)(metagen::DbContext *, void *))&AACPromoterInit,
	&AACPromoterTerm,
	(int (*)(metagen::DbContext *, int (*const *)(metagen::DbContext *),
		 const metagen::DbCallbacks *, void *))&AACPromoterPromote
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
		mod->SetInterface(1, &SceAACPromoter_CB9AB056);
		g_moduleLoader.Load(2);
	}
	return 0;
}

extern "C" int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	g_moduleLoader.Unload(2);
	runFini();
	return 0;
}
