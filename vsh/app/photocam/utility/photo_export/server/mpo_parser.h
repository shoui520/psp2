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

#ifdef __cplusplus
}
#endif

#endif
