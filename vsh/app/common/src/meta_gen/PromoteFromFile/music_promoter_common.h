/*
 * Shared music promoter infrastructure for RiffPromoter, Mp3Promoter, and AACPromoter.
 */
#ifndef META_GEN_MUSIC_PROMOTER_COMMON_H
#define META_GEN_MUSIC_PROMOTER_COMMON_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <module/module.h>
#include <file/bufferedfile.h>
#include <buffer/buffer.h>
#include <common/shared_ptr.h>
#include <memory/heap_allocator.h>
#include "../MDGenerator/md_generator.h"

extern "C" {
void *ScePafStdc_3CF19248(size_t size, paf::memory::HeapAllocator *allocator);
paf::memory::HeapAllocator *GetGlobalHeapAllocator(void);
}

namespace metagen {

struct MusicHeapOps {
	void *(*mallocFn)(size_t size);
	void (*freeFn)(void *ptr);
	size_t (*getFreeSizeFn)(void);
	paf::memory::HeapAllocator *(*getAllocatorFn)(void);
};

extern MusicHeapOps g_musicHeapOps;
MusicHeapOps * __attribute__((noinline)) InitMusicHeap(paf::memory::HeapAllocator *allocator);

/* Metadata collected by an audio format parser (328 bytes) */
struct MusicMetadata {
	MusicMetadata()
		: mrid(-1), contentId(-1), hasContent(false), status(0),
		  artist(), artistReading(), albumName(), albumNameReading(),
		  albumArtist(), albumArtistReading(), title(), titleReading(),
		  genre(), genreReading(), dirPath(), fileName(),
		  trackNum(0), totalTracks(0), discNum(0),
		  releasedDate(), comment(), iconPath(),
		  iconOffset(0), iconSize(0), iconCodecType(0),
		  iconWidth(0), iconHeight(0), iconDataType(0),
		  composer(), lyricist(),
		  drmType(0), reservedFlags(0), duration(0),
		  bitrate(0), samplingRate(0), codecType(0),
		  channelType(0), containerType(0), fileSize(0),
		  titleFromFilename(false)
	{
		artist.clear();
		artistReading.clear();
		albumName.clear();
		albumNameReading.clear();
		albumArtist.clear();
		albumArtistReading.clear();
		title.clear();
		titleReading.clear();
		genre.clear();
		genreReading.clear();
		dirPath.clear();
		fileName.clear();
		releasedDate.clear();
		comment.clear();
		iconPath.clear();
		composer.clear();
		lyricist.clear();
	}

	int64_t mrid;			/* +0x000 */
	int64_t contentId;		/* +0x008 */
	bool hasContent;		/* +0x010 */
	int32_t status;			/* +0x014 */
	paf::string artist;		/* +0x018 */
	paf::string artistReading;	/* +0x024 */
	paf::string albumName;		/* +0x030 */
	paf::string albumNameReading;	/* +0x03C */
	paf::string albumArtist;	/* +0x048 */
	paf::string albumArtistReading;	/* +0x054 */
	paf::string title;		/* +0x060 */
	paf::string titleReading;	/* +0x06C */
	paf::string genre;		/* +0x078 */
	paf::string genreReading;	/* +0x084 */
	paf::string dirPath;		/* +0x090 */
	paf::string fileName;		/* +0x09C */
	int32_t trackNum;		/* +0x0A8 */
	int32_t totalTracks;		/* +0x0AC */
	int32_t discNum;		/* +0x0B0 */
	paf::string releasedDate;	/* +0x0B4 */
	paf::string comment;		/* +0x0C0 */
	paf::string iconPath;		/* +0x0CC */
	int64_t iconOffset;		/* +0x0D8 */
	int64_t iconSize;		/* +0x0E0 */
	int32_t iconCodecType;		/* +0x0E8 */
	int32_t iconWidth;		/* +0x0EC */
	int32_t iconHeight;		/* +0x0F0 */
	int32_t iconDataType;		/* +0x0F4 */
	paf::string composer;		/* +0x0F8 */
	paf::string lyricist;		/* +0x104 */
	int32_t drmType;		/* +0x110 */
	int32_t reservedFlags;		/* +0x114 */
	int64_t duration;		/* +0x118 */
	int32_t bitrate;		/* +0x120 */
	int32_t samplingRate;		/* +0x124 */
	int32_t codecType;		/* +0x128 */
	int32_t channelType;		/* +0x12C */
	int32_t containerType;		/* +0x130 */
	int64_t fileSize;		/* +0x138 */
	bool titleFromFilename;		/* +0x140 */
};

/* SensMe analysis + fallback metadata (232 bytes) */
struct SensMeInfo {
	SensMeInfo()
		: analyzed(false), contentId(-1), status(0), pcsd(0),
		  sensmeVersion(0), bestSabi(0), peak(0), rms(0), gain(0),
		  title(), artist(), albumName(), comment(),
		  genre(), releasedDate(), trackNum(0), totalTracks(0),
		  iconPath(), iconOffset(0), iconSize(0), iconCodecType(0),
		  iconWidth(0), iconHeight(0), bpm(0)
	{
		keys[0] = 0.0;
		keys[1] = 0.0;
		keys[2] = 0.0;
		keys[3] = 0.0;
		keys[4] = 0.0;
		channels[0] = 0;
		channels[1] = 0;
		channels[2] = 0;
		channels[3] = 0;
		channels[4] = 0;
		channels[5] = 0;
		channels[6] = 0;
		channels[7] = 0;
		channels[8] = 0;
		channels[9] = 0;
		channels[10] = 0;
		channels[11] = 0;
		channels[12] = 0;
		channels[13] = 0;
	}

	bool analyzed;			/* +0x00 */
	int64_t contentId;		/* +0x08 */
	int32_t status;			/* +0x10 */
	uint8_t pcsd;			/* +0x14 */
	int32_t sensmeVersion;		/* +0x18 */
	int32_t bestSabi;		/* +0x1C */
	int32_t peak;			/* +0x20 */
	int32_t rms;			/* +0x24 */
	int32_t gain;			/* +0x28 */
	double keys[5];			/* +0x30: tempo, mood, type, style, time */
	uint8_t channels[14];		/* +0x58 */
	paf::string title;		/* +0x68 */
	paf::string artist;		/* +0x74 */
	paf::string albumName;		/* +0x80 */
	paf::string comment;		/* +0x8C */
	paf::string genre;		/* +0x98 */
	paf::string releasedDate;	/* +0xA4 */
	int32_t trackNum;		/* +0xB0 */
	int32_t totalTracks;		/* +0xB4 */
	paf::string iconPath;		/* +0xB8 */
	int64_t iconOffset;		/* +0xC8 */
	int64_t iconSize;		/* +0xD0 */
	int32_t iconCodecType;		/* +0xD8 */
	int32_t iconWidth;		/* +0xDC */
	int32_t iconHeight;		/* +0xE0 */
	int32_t bpm;			/* +0xE4 */
};

/* Dynamic dependency module loader for audio promoters (16 bytes) */
class MusicModuleLoader {
public:
	MusicModuleLoader();
	~MusicModuleLoader();

	int LoadForRiff(bool loadRiff);
	int LoadForAac(bool loadAac);
	int Load(uint32_t mode);
	int UnloadForRiff();
	int UnloadForAac();
	int Unload(uint32_t mode);

	paf::Module *m_sensMe;		/* +0x00 */
	paf::Module *m_mp3;		/* +0x04 */
	paf::Module *m_riff;		/* +0x08 */
	paf::Module *m_aac;		/* +0x0C */
};

/* Buffered file reader wrapping paf::BufferedFile and a 1 KiB scratch buffer (52 bytes) */
class BufferedFileReader {
public:
	BufferedFileReader();
	~BufferedFileReader();

	int FreeScratchBuffer();
	int ReleaseReadBuffer();
	int AllocReadBuffer();
	int Open(const char *path, uint32_t flag, uint32_t mode);
	int Close();
	int Read(void *buf, size_t nbyte, int32_t *outRead);
	int Seek(int64_t offset, int32_t whence, int64_t *outPos);
	static int GetFileSizeByPath(const char *path, int64_t *outSize);
	int AllocScratchBuffer();
	int RefreshFileSize();

	int64_t m_pos;					/* +0x00 */
	int64_t m_fileSize;				/* +0x08 */
	uint8_t *m_buf;					/* +0x10 */
	paf::string m_path;				/* +0x14 */
	paf::BufferedFile *m_file;			/* +0x20 */
	paf::common::SharedPtr<paf::File> m_fileRef;	/* +0x24 */
	paf::common::SharedPtr<paf::Buffer> m_readBuf;	/* +0x2C */
};

/* Fills fallback title, dir/file split, and file size into MusicMetadata */
class MusicFileInfoUtil {
public:
	MusicFileInfoUtil();
	~MusicFileInfoUtil();

	int Populate(const char *path, MusicMetadata *meta);
};

/* Writes tbl_Music, sort keys, and tbl_SensMe rows */
class MusicDbWriter {
public:
	MusicDbWriter();
	~MusicDbWriter();

	int WriteSensMe(DbContext *dbCtx, const DbCallbacks *callbacks,
			int (*const *checkCancel)(DbContext *), SensMeInfo *info);
	int UpdateSortKeys(dbutil::Connection *conn, int64_t mrid,
			   const paf::string *title, const paf::string *albumName,
			   const paf::string *artist, const paf::string *genre,
			   const paf::string *albumArtist, int32_t lang);
	paf::string GetCurrentUtcTime();
	int MergeSensMe(MusicMetadata *meta, const SensMeInfo *sensMe);
	int Write(DbContext *dbCtx, const DbCallbacks *callbacks,
		  int (*const *checkCancel)(DbContext *), MusicMetadata *meta,
		  bool useSensMe, int32_t lang);
};

/* Reads SensMe tags and analysis vectors via SceSensMe */
class SensMeClient {
public:
	SensMeClient();
	~SensMeClient();

	static int ApplyChunkData(int32_t chunkType, const float *data, SensMeInfo *outInfo);
	int ReadChannels(const void *buf, uint32_t size, SensMeInfo *outInfo);
	int ReadAnalysis(const void *buf, uint32_t size, SensMeInfo *outInfo);
	int ReadChunks(const void *buf, uint32_t size, SensMeInfo *outInfo);
	int DecodeUtf16ToUtf8(uint8_t *buf, uint32_t byteLen, uint32_t encoding,
			      paf::string *outStr);
	int ReadTagString(void *handle, int32_t tagId, paf::string *outStr);
	int ReadTagMetadata(void *handle, SensMeInfo *outInfo);
	int LoadPayload(const char *path, void **outBuf, uint32_t *outSize, SensMeInfo *outInfo);
	int Read(const paf::string *path, SensMeInfo *outInfo);
};

/* Shift_JIS -> UTF-8 conversion and music0:/ <-> ux0:/music/ path normalization */
class TextEncodingConverter {
public:
	TextEncodingConverter();
	~TextEncodingConverter();

	int Utf16ToUtf8(uint8_t *buf, uint32_t byteLen, uint32_t mode, paf::string *outStr);
	int SjisToUtf8(const paf::string *src, paf::string *dst);
	static int ConvertMusicPath(paf::string *path, int32_t mode);
	static int ConvertPathToUx0(paf::string *path);
};

const char *GetId3GenreName(int32_t genreId);

} /* namespace metagen */

#endif /* META_GEN_MUSIC_PROMOTER_COMMON_H */
