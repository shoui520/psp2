/*
 * Mp3Promoter (vs0:vsh/common/mms/Mp3Promoter.suprx): ID3v1/ID3v2/MPEG audio metadata promoter.
 */
#ifndef META_GEN_MP3_PROMOTER_H
#define META_GEN_MP3_PROMOTER_H

#include "../music_promoter_common.h"
#include <memory/heap_allocator.h>

extern "C" {
void *ScePafStdc_3CF19248(size_t size, paf::memory::HeapAllocator *allocator);
paf::memory::HeapAllocator *GetGlobalHeapAllocator(void);
}

namespace metagen {

struct Mp3HeapOps {
	void *(*mallocFn)(size_t size);
	void (*freeFn)(void *ptr);
	size_t (*getFreeSizeFn)(void);
	paf::memory::HeapAllocator *(*getAllocatorFn)(void);
};

extern Mp3HeapOps g_mp3HeapOps;

Mp3HeapOps * __attribute__((noinline)) InitMp3Heap(paf::memory::HeapAllocator *allocator);

struct Id3AllocatorPair {
	void *(*allocFn)(size_t size);
	void (*freeFn)(void *ptr);
};

/* Single parsed ID3v2 frame (40 bytes) */
class Id3Frame {
public:
	Id3Frame(const Id3AllocatorPair *alloc);
	virtual ~Id3Frame();

	int32_t ParseV24(const uint8_t *src, uint32_t avail);
	int32_t ParseV23(const uint8_t *src, uint32_t avail);
	int32_t ParseV22(const uint8_t *src, uint32_t avail);
	int32_t DecodeSjis(uint32_t offset);
	int32_t DetectEncoding(uint32_t *outFlags, uint32_t offset);
	int32_t DecodeComm();
	int32_t DecodeText();
	int32_t __attribute__((noinline)) Decode();

	uint8_t *m_data;			/* +0x04 */
	uint32_t m_size;			/* +0x08 */
	uint16_t m_flags;			/* +0x0C */
	char m_id[4];				/* +0x0E */
	char *m_decoded;			/* +0x14 */
	bool m_hasData;				/* +0x18 */
	bool m_hasDecoded;			/* +0x19 */
	char *m_descPtr;			/* +0x1C */
	void *(*m_allocFn)(size_t size);	/* +0x20 */
	void (*m_freeFn)(void *ptr);		/* +0x24 */
};

/* ID3v2 tag parser (72 bytes) */
class Id3TagParser {
public:
	Id3TagParser(const char *path, MusicMetadata *meta);
	virtual ~Id3TagParser();

	int32_t ParseGeob(Id3Frame *frame);
	int32_t ParseJpegDimensions(const uint8_t *data, int32_t len, int32_t *outW, int32_t *outH);
	int32_t ParseApic(Id3Frame *frame, int32_t *outCodec, int64_t *outOffset,
			  uint64_t *outSize, int32_t *outW, int32_t *outH);
	int32_t ApplyFrame(Id3Frame *frame);
	int32_t Parse(uint8_t *hdr10, BufferedFileReader *reader, int64_t *outTagEnd);
	void SetOffset(uint32_t offset);

	bool m_field04;				/* +0x04 */
	int32_t m_encoding;			/* +0x08 */
	bool m_unsync;				/* +0x0C */
	char m_header[10];			/* +0x0D */
	uint16_t m_version;			/* +0x18 */
	uint32_t m_reserved1C;			/* +0x1C */
	bool m_field20;				/* +0x20 */
	int32_t m_apicCount;			/* +0x24 */
	uint32_t m_frameOffset;			/* +0x28 */
	const char *m_path;			/* +0x2C */
	void *m_extraBuf;			/* +0x30 */
	int32_t m_datePriority;			/* +0x34 */
	int64_t m_baseOffset;			/* +0x38 */
	MusicMetadata *m_meta;			/* +0x40 */
};

/* MP3 file metadata parser (328 bytes) */
class Mp3Promoter {
public:
	Mp3Promoter();
	~Mp3Promoter();

	int32_t Initialize();
	int32_t Release();
	int32_t ParseMpegHeader(int64_t startOffset, int32_t bufSize,
				BufferedFileReader *reader, int32_t id3v1Flag);
	int32_t DecodeId3v1Field(const char *src, size_t len, paf::string *dst);
	int32_t ParseId3v1(const uint8_t *tag128);
	int32_t Parse(const char *path, MusicMetadata *outMeta);

	MusicMetadata m_meta;			/* +0x000..+0x147 */
};

uint16_t __attribute__((noinline)) ReadU16BE(const uint8_t *p);
uint32_t __attribute__((noinline)) ReadU32BE(const uint8_t *p);
const char *ParseId3Genre(const char **inOutStr);

} /* namespace metagen */

#endif /* META_GEN_MP3_PROMOTER_H */
