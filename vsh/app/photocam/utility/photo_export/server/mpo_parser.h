/*
 * MPO (Multi-Picture Format) / JPEG Exif header parser used by ScePhotoExport to locate the
 * primary image offset and size inside MPO files before handing them to paf::image::Image.
 */
#ifndef PHOTO_EXPORT_MPO_PARSER_H
#define PHOTO_EXPORT_MPO_PARSER_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void *(*MpoAllocFunc)(SceSize size, void *userData);
typedef int (*MpoFreeFunc)(void *ptr, void *userData);
typedef int (*MpoReadFunc)(int64_t offset, int64_t size, void *buf, void *userData);

typedef struct MpoCallbacks {
	MpoAllocFunc alloc;
	void *allocUserData;
	MpoFreeFunc free;
	void *freeUserData;
	MpoReadFunc read;
	void *readUserData;
} MpoCallbacks;

typedef struct MpoParser MpoParser;

int mpoOpen(MpoParser **outParser, const MpoCallbacks *callbacks, const char *path);
int mpoClose(MpoParser *parser);
int mpoGetImageOffset(MpoParser *parser, int index);
int mpoGetImageSize(MpoParser *parser, int index);
int mpoFindPrimaryImage(MpoParser *parser);

#if defined(MPO_PARSER_IMPLEMENTATION) || defined(MPO_PARSER_EXIF_EXTRA)
#define MPO_MAX_SEGMENTS	64

typedef struct MpoSegment {
	uint32_t marker;
	uint32_t fileOffset;
	uint32_t length;
	uint8_t *data;
	uint32_t idOffset;
	uint8_t *idPtr;
	uint32_t idLen;
	uint8_t *tiffBase;
	uint32_t tiffSize;
	int endian;
	uint8_t *tiffHeader;
	int ifdCount;
	uint8_t *ifdPtrs[4];
	uint8_t *curBase;
	uint8_t *curIfd;
	uint8_t parsed;
	uint8_t pad[3];
} MpoSegment;

typedef struct MpoImageInfo {
	uint32_t size;
	uint32_t offset;
} MpoImageInfo;

typedef struct MpoMpEntry {
	uint32_t attribute;
	uint32_t size;
	uint32_t offset;
	uint16_t dep1;
	uint16_t dep2;
} MpoMpEntry;

typedef struct MpoSegmentTable {
	int count;
	MpoSegment segments[MPO_MAX_SEGMENTS];
} MpoSegmentTable;

struct MpoParser {
	MpoCallbacks cb;
	int useReadCallback;
	SceUID fd;
	uint8_t *readBuf;
	int imageCount;
	int currentImageIndex;
	MpoSegmentTable segmentTable;
	MpoSegment *curSegment;
	uint32_t searchMarker;
	int searchIndex;
	int curIfdIndex;
	uint32_t curSubIfdTag;
	int curIfdLevel;
	int imageWidth;
	int imageHeight;
	uint8_t hasExif;
	uint8_t hasMpf;
	uint8_t reservedAfterFlags[2];
	MpoImageInfo *imageInfos;
	MpoMpEntry *mpEntries;
	uint8_t hasMpfIndex;
	uint8_t reservedTail[3];
};
#endif

#ifdef MPO_PARSER_EXIF_EXTRA
typedef struct MpoTagInfo {
	uint16_t tag;
	uint16_t type;
	uint32_t count;
	uint32_t valueOrSize;
} MpoTagInfo;

int mpoGetImageCount(MpoParser *parser);
int mpoGetImageType(MpoParser *parser, int index);
int mpoSelectImage(MpoParser *parser, int index);
int mpoFindSegment(MpoParser *parser, uint32_t marker);
int mpoSelectIfd(MpoParser *parser, int ifdIndex);
int mpoSetIfdOffset(MpoParser *parser, int offset);
int mpoGetTagValue(MpoParser *parser, uint16_t tag, MpoTagInfo *outInfo, void *buf, int bufSize);
#endif

#ifdef __cplusplus
}
#endif

#endif
