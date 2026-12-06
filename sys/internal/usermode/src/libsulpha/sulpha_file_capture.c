/*
 * SceSulpha buffered capture of the event stream to a file.
 */

#include "sulpha_internal.h"

extern SceUID sceIoOpen(const char *file, int flags, int mode);
extern SceSSize sceIoWrite(SceUID fd, const void *buf, SceSize nbyte);
extern int sceIoClose(SceUID fd);

static inline __attribute__((always_inline)) void sulphaIoWriteAll(SceUID fd, const void *buf, SceUInt32 size)
{
	const SceUInt8 *p = (const SceUInt8 *)buf;

	while (size != 0) {
		SceSize chunk = (size >= SULPHA_FILE_WRITE_CHUNK) ? SULPHA_FILE_WRITE_CHUNK : size;
		SceSSize written = sceIoWrite(fd, p, chunk);
		if (written <= 0)
			break;
		p += written;
		size -= (SceUInt32)written;
	}
}

void sulphaFileCaptureInit(SulphaFileCapture *fc, SulphaAllocator *alloc)
{
	fc->fd = -1;
	fc->enabled = 0;
	fc->buffered = 0;
	fc->capacity = SULPHA_FILE_BUF_SIZE;
	fc->filename[0] = '\0';
	fc->buffer = (SceUInt8 *)alloc->alloc(alloc, SULPHA_FILE_BUF_SIZE, 16);
}

void sulphaFileCaptureShutdown(SulphaFileCapture *fc)
{
	fc->enabled = 0;
	if (fc->fd != -1) {
		if (fc->buffered != 0) {
			sulphaIoWriteAll(fc->fd, fc->buffer, fc->buffered);
			fc->buffered = 0;
		}
		sceIoClose(fc->fd);
		fc->fd = -1;
	}
}

SceInt32 sulphaFileCaptureOpen(SulphaFileCapture *fc, const char *filename)
{
	sulphaStrncpy(fc->filename, filename, sizeof(fc->filename) - 1);
	fc->enabled = 1;
	fc->filename[sizeof(fc->filename) - 1] = '\0';
	return 0;
}

SceInt32 sulphaFileCaptureClose(SulphaFileCapture *fc)
{
	fc->enabled = 0;
	if (fc->fd != -1) {
		if (fc->buffered != 0) {
			sulphaIoWriteAll(fc->fd, fc->buffer, fc->buffered);
			fc->buffered = 0;
		}
		sceIoClose(fc->fd);
		fc->fd = -1;
	}
	return 0;
}

SceInt32 sulphaFileCaptureWrite(SulphaFileCapture *fc, const void *buf, SceUInt32 size)
{
	if (fc->enabled != 0 && fc->fd == -1) {
		SceUInt32 magic = SULPHA_FILE_MAGIC;
		SceUInt32 version = SULPHA_FILE_VERSION;
		SceUID fd = sceIoOpen(fc->filename, 0x0602, 0600);
		if (fd < 0) {
			fc->fd = -1;
			return 0;
		}
		fc->fd = fd;
		sulphaIoWriteAll(fd, &magic, sizeof(magic));
		sulphaIoWriteAll(fc->fd, &version, sizeof(version));
	}

	if (fc->fd == -1)
		return 0;

	if (size <= fc->capacity) {
		SceUInt32 space = fc->capacity - fc->buffered;
		SceUInt32 copyLen = (size < space) ? size : space;
		if (copyLen != 0) {
			sulphaMemcpy(fc->buffer + fc->buffered, buf, copyLen);
			fc->buffered += copyLen;
		}
		if (fc->buffered == fc->capacity && fc->capacity != 0) {
			sulphaIoWriteAll(fc->fd, fc->buffer, fc->capacity);
			fc->buffered = 0;
		}
		SceUInt32 rem = size - copyLen;
		if (rem != 0) {
			sulphaMemcpy(fc->buffer, (const SceUInt8 *)buf + copyLen, rem);
			fc->buffered = rem;
		}
	} else {
		if (fc->buffered != 0) {
			sulphaIoWriteAll(fc->fd, fc->buffer, fc->buffered);
			fc->buffered = 0;
		}
		sulphaIoWriteAll(fc->fd, buf, size);
	}

	return 0;
}
