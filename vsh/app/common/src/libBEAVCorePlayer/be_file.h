/*
 * BECore's files: thin wrappers of the kernel's file calls. A name starting with "/" is taken
 * below the root directory set with beFileSetRoot, a name starting with "::" is the rest of it as
 * it is, any other name is used unchanged.
 *
 * The function and constant names are ours: Sony's binary carries none.
 */
#ifndef BE_FILE_H
#define BE_FILE_H

#include <stdint.h>
#include <scetypes.h>

#define BE_FILE_PATH_MAX	0x200

/* beFileOpen's flags; a file is opened for reading without the first two. */
#define BE_FILE_WRITE		0x0001
#define BE_FILE_READ_WRITE	0x0002
#define BE_FILE_APPEND		0x0010
#define BE_FILE_CREATE		0x0020
#define BE_FILE_TRUNCATE	0x1000

/* beFileSeek's origins. */
#define BE_FILE_SEEK_SET	0
#define BE_FILE_SEEK_CUR	1
#define BE_FILE_SEEK_END	2

/* The path the kernel is given for name, in path (BE_FILE_PATH_MAX bytes). */
void beFileMakePath(char *path, const char *name);
void beFileGetRoot(char *root, int size);
void beFileSetRoot(const char *root);
SceUID beFileOpen(const char *name, int flags);
SceInt64 beFileRead(SceUID file, void *data, SceSize size);
SceInt64 beFileWrite(SceUID file, const void *data, SceSize size);
SceInt64 beFileSeek(SceUID file, SceInt64 offset, int origin);
/* Reads or writes at offset and leaves the file position after the bytes transferred. */
SceInt64 beFilePread(SceUID file, void *data, SceSize size, SceInt64 offset);
SceInt64 beFilePwrite(SceUID file, const void *data, SceSize size, SceInt64 offset);
SceInt64 beFileTell(SceUID file);
bool beFileSync(SceUID file);
SceInt64 beFileGetSize(SceUID file);
int beFileClose(SceUID file);
bool beFileRemove(const char *name);

#endif
