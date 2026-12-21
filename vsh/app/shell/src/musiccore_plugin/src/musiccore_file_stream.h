/*
 * musiccore_file_stream.h: MusicCoreStreamBase, MusicCoreFileStream, and
 * CacheIo C API wrappers (3.650.011-CEX: 0x811F3C98..0x811F51FB,
 * 0x8120305C..0x81203293, 0x81206DF0, 0x8142641C).
 */
#ifndef MUSICCORE_FILE_STREAM_H
#define MUSICCORE_FILE_STREAM_H

#include <stddef.h>
#include <stdint.h>
#include <file/localfile.h>

class MusicCoreStreamBase {
public:
	MusicCoreStreamBase();
	virtual ~MusicCoreStreamBase();
	virtual uint8_t IsInitialized() = 0;				/* slot 2 (+0x08) */
	virtual int Open() = 0;						/* slot 3 (+0x0C) */
	virtual int Close() = 0;					/* slot 4 (+0x10) */
	virtual uint8_t IsOpen() = 0;					/* slot 5 (+0x14) */
	virtual int GetSize() = 0;					/* slot 6 (+0x18) */
	virtual const char *GetPath() = 0;				/* slot 7 (+0x1C) */
	virtual int SetPath(const char *path) = 0;			/* slot 8 (+0x20) */
	virtual int SetIoPriority(int prio) = 0;			/* slot 9 (+0x24) */
	virtual int ApplyIoPriority(int prio) = 0;			/* slot 10 (+0x28) */
	virtual void OnNotify() = 0;					/* slot 11 (+0x2C) */
	virtual void SetReadAheadMode(int mode, int extra) = 0;		/* slot 12 (+0x30) */
	virtual void *ReadBlock(int offset, int size, int unused,
				int *outErr, int timeout) = 0;		/* slot 13 (+0x34) */
	virtual void *ReadRange(int offset, int size, uint8_t flag,
				int *outRead, int *outErr,
				int timeout) = 0;			/* slot 14 (+0x38) */
	virtual int Prefetch(int offset, int *outErr) = 0;		/* slot 15 (+0x3C) */
	virtual int GetCacheParam(int *outBlockCount,
				  int *outBlockSize) = 0;		/* slot 16 (+0x40) */
	virtual void *ReadSync(uint8_t slot, int offset, int size,
			       int *outErr) = 0;			/* slot 17 (+0x44) */
};

class MusicCoreFileStream : public MusicCoreStreamBase {
public:
	MusicCoreFileStream(const char *path, int blockSize, int blockCount,
			    uint8_t cacheFlag);
	MusicCoreFileStream(const char *path, int blockSize, int blockCount,
			    uint8_t cacheFlag, int fixedSize, int fixedCount);
	virtual ~MusicCoreFileStream();

	virtual uint8_t IsInitialized();
	virtual int Open();
	virtual int Close();
	virtual uint8_t IsOpen();
	virtual int GetSize();
	virtual const char *GetPath();
	virtual int SetPath(const char *path);
	virtual int SetIoPriority(int prio);
	virtual int ApplyIoPriority(int prio);
	virtual void OnNotify();
	virtual void SetReadAheadMode(int mode, int extra);
	virtual void *ReadBlock(int offset, int size, int unused,
				int *outErr, int timeout);
	virtual void *ReadRange(int offset, int size, uint8_t flag,
				int *outRead, int *outErr, int timeout);
	virtual int Prefetch(int offset, int *outErr);
	virtual int GetCacheParam(int *outBlockCount, int *outBlockSize);
	virtual void *ReadSync(uint8_t slot, int offset, int size, int *outErr);

	static int OpenCallback(const char *path, void *userArg);
	static int CloseCallback(void *userArg);
	static int64_t SeekCallback(void *userArg, int unused, int64_t offset);
	static int ReadCallback(void *userArg, void *buf, size_t nbyte);
	static int GetFileSizeCallback(const char *path, uint32_t *outSize);
	static int SetThreadPriorityCallback(int prio);

	void *m_cacheIo;				/* +0x04 */
	uint8_t m_initialized;				/* +0x08 */
	uint8_t m_initPad[3];				/* +0x09..+0x0B */
	char *m_path;					/* +0x0C */
	paf::common::SharedPtr<paf::File> m_file;	/* +0x10..+0x17 */
	int m_ioPrio;					/* +0x18 */
	int m_alignPad;					/* +0x1C */
	int64_t m_pos;					/* +0x20..+0x27 */
	int m_blockSize;				/* +0x28 */
	int m_blockCount;				/* +0x2C */
};

MusicCoreFileStream *musicCoreCreateFileStream(const char *path, int blockSize,
					       int blockCount, uint8_t cacheFlag);
MusicCoreFileStream *musicCoreCreateFileStreamEx(const char *path, int blockSize,
						 int blockCount, uint8_t cacheFlag,
						 int fixedSize, int fixedCount);

void *musicCoreCacheIoAllocBytes(size_t size);
void *musicCoreCacheIoAllocU32(size_t count);
int musicCoreCacheIoCreate(uint8_t fixedCount, const int *fixedSizes,
			   uint8_t poolCount, const int *poolParams,
			   uint8_t cacheFlag, void *notifyCb,
			   void *notifyArg, int extra, void **outHandle);
int musicCoreCacheIoDestroy(void *handle);
int musicCoreCacheIoSetCallbacks(void *handle, void *openCb, void *closeCb,
				 void *seekCb, void *readCb, void *sizeCb,
				 void *prioCb);
int musicCoreCacheIoSetPath(void *handle, const char *path);
int musicCoreCacheIoResetError(void *handle, int *errPtr);
int musicCoreCacheIoOpen(void *handle, void *userArg);
int musicCoreCacheIoClose(void *handle);
int musicCoreCacheIoIsOpen(void *handle, uint8_t *outOpen);
int musicCoreCacheIoGetSize(void *handle, int64_t *outSize);
int musicCoreCacheIoSetReadAhead(void *handle, int mode);
int musicCoreCacheIoReadSync(void *handle, uint8_t slot, int64_t offset,
			     int size, void **outPtr, uint8_t *outEof, int timeout);
int musicCoreCacheIoReadAsync(void *handle, uint8_t slot, int64_t offset,
			      int size, uint8_t flag, void **outPtr,
			      int *outRead, uint8_t *outEof, int timeout);
int musicCoreCacheIoPrefetch(void *handle, uint8_t slot, int *offsetPtr);

#endif /* MUSICCORE_FILE_STREAM_H */
