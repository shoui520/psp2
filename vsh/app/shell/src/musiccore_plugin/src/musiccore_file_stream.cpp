/*
 * musiccore_file_stream.cpp: MusicCoreStreamBase, MusicCoreFileStream, and
 * CacheIo C API wrappers (3.650.011-CEX: 0x811F3C98..0x811F51FB,
 * 0x8120305C..0x81203293, 0x81206DF0, 0x8142641C).
 */
#include "musiccore_file_stream.h"
#include "musiccore_heap.h"
#include "musiccore_thread.h"
#include <std/new>
#include <std/string.h>
#include <allocator/heap_allocator.h>

void *operator new[](size_t size, paf::memory::HeapAllocator *heap) throw();

struct MusicCoreCacheIoEngine {
	virtual ~MusicCoreCacheIoEngine() {}
};

extern MusicCoreCacheIoEngine *musicCoreCacheIoEngineCtor(
	void *mem, uint8_t fixedCount, const int *fixedSizes,
	uint8_t poolCount, const int *poolParams,
	uint8_t cacheFlag, void *notifyCb, void *notifyArg, int extra);
extern uint8_t musicCoreCacheIoEngineIsValid(void *eng);
extern int musicCoreCacheIoEngineSetCallbacks(void *eng, void *openCb, void *closeCb,
					      void *seekCb, void *readCb, void *sizeCb,
					      void *prioCb);
extern int musicCoreCacheIoEngineSetPath(void *eng, const char *path);
extern int musicCoreCacheIoEngineResetError(void *eng, int *errPtr);
extern int musicCoreCacheIoEngineOpen(void *eng, void *userArg);
extern int musicCoreCacheIoEngineClose(void *eng);
extern uint8_t musicCoreCacheIoEngineIsOpen(void *eng);
extern int musicCoreCacheIoEngineGetSize(void *eng, int64_t *outSize);
extern int musicCoreCacheIoEngineSetReadAhead(void *eng, int mode);
extern int musicCoreCacheIoEngineReadSync(void *eng, uint8_t slot, int64_t offset,
					  int size, void **outPtr, uint8_t *outEof,
					  int timeout);
extern int musicCoreCacheIoEngineReadAsync(void *eng, uint8_t slot, int64_t offset,
					   int size, uint8_t flag, void **outPtr,
					   int *outRead, uint8_t *outEof, int timeout);
extern int musicCoreCacheIoEnginePrefetch(void *eng, uint8_t slot, int *offsetPtr);

static void musicCoreCacheIoNullNotify(void *)
{
}

static inline __attribute__((always_inline)) int mapCacheIoError(int err)
{
	switch ((uint32_t)err) {
	case 0x8000C003u: return (int)0x8010A003u;
	case 0x8000C004u: return (int)0x8010A004u;
	case 0x8000C005u: return (int)0x8010A005u;
	case 0x8000C007u: return (int)0x8010A007u;
	case 0x8000C0FFu: return (int)0x8010AFF1u;
	case 0x8000CFFFu: return -1;
	default: return -1;
	}
}

/* =========================================================================
 * MusicCoreStreamBase (0x81206DF0, vtable 0x81534514)
 * ========================================================================= */

/* 0x81206DF0 */
__attribute__((noinline)) MusicCoreStreamBase::MusicCoreStreamBase()
{
}

MusicCoreStreamBase::~MusicCoreStreamBase()
{
}

/* =========================================================================
 * MusicCoreFileStream factories (0x811F3C98, 0x811F3CD2)
 * ========================================================================= */

/* 0x811F3C98 */
MusicCoreFileStream *musicCoreCreateFileStream(const char *path, int blockSize,
					       int blockCount, uint8_t cacheFlag)
{
	return new (musicCoreGetAllocator()) MusicCoreFileStream(path, blockSize, blockCount, cacheFlag);
}

/* 0x811F3CD2 */
MusicCoreFileStream *musicCoreCreateFileStreamEx(const char *path, int blockSize,
						 int blockCount, uint8_t cacheFlag,
						 int fixedSize, int fixedCount)
{
	return new (musicCoreGetAllocator()) MusicCoreFileStream(
		path, blockSize, blockCount, cacheFlag, fixedSize, fixedCount);
}

/* =========================================================================
 * MusicCoreFileStream (0x811F3D14..0x811F51FB, vtable 0x815337A8)
 * ========================================================================= */

/* 0x811F3D14 */
MusicCoreFileStream::MusicCoreFileStream(const char *path, int blockSize,
					 int blockCount, uint8_t cacheFlag)
	: m_cacheIo(NULL),
	  m_initialized(0),
	  m_path(NULL),
	  m_file(),
	  m_ioPrio(1),
	  m_pos(0),
	  m_blockSize(blockSize),
	  m_blockCount(blockCount)
{
	int poolParams[2] = { blockSize, blockCount };
	if (musicCoreCacheIoCreate(0, NULL, 1, poolParams, cacheFlag,
				   reinterpret_cast<void *>(&musicCoreCacheIoNullNotify),
				   NULL, 0, &m_cacheIo) != 0)
		return;

	if (musicCoreCacheIoSetCallbacks(m_cacheIo,
					 reinterpret_cast<void *>(&OpenCallback),
					 reinterpret_cast<void *>(&CloseCallback),
					 reinterpret_cast<void *>(&SeekCallback),
					 reinterpret_cast<void *>(&ReadCallback),
					 reinterpret_cast<void *>(&GetFileSizeCallback),
					 reinterpret_cast<void *>(&SetThreadPriorityCallback)) != 0) {
		musicCoreCacheIoDestroy(m_cacheIo);
		return;
	}

	if (path != NULL) {
		if (m_path != NULL) {
			delete[] m_path;
			m_path = NULL;
		}
		size_t len = sce_paf_strlen(path);
		m_path = static_cast<char *>(musicCoreCacheIoAllocBytes(len + 1));
		if (m_path == NULL)
			return;
		sce_paf_memset(m_path, 0, len + 1);
		sce_paf_strncpy(m_path, path, len);
	}

	if (musicCoreCacheIoSetPath(m_cacheIo, m_path) != 0) {
		musicCoreCacheIoDestroy(m_cacheIo);
		return;
	}
	m_initialized = 1;
}

/* 0x811F3E4E / 0x811F3FE4 */
MusicCoreFileStream::MusicCoreFileStream(const char *path, int blockSize,
					 int blockCount, uint8_t cacheFlag,
					 int fixedSize, int fixedCount)
	: m_cacheIo(NULL),
	  m_initialized(0),
	  m_path(NULL),
	  m_file(),
	  m_ioPrio(1),
	  m_pos(0),
	  m_blockSize(blockSize),
	  m_blockCount(blockCount)
{
	int poolParams[2] = { blockSize, blockCount };
	int *fixedSizes = static_cast<int *>(musicCoreCacheIoAllocU32((size_t)fixedCount));
	if (fixedSizes == NULL)
		return;

	for (int i = 0; i < fixedCount; i++)
		fixedSizes[i] = fixedSize;

	if (musicCoreCacheIoCreate((uint8_t)fixedCount, fixedSizes, 1, poolParams, cacheFlag,
				   reinterpret_cast<void *>(&musicCoreCacheIoNullNotify),
				   NULL, 0, &m_cacheIo) != 0) {
		delete[] fixedSizes;
		return;
	}
	delete[] fixedSizes;

	if (musicCoreCacheIoSetCallbacks(m_cacheIo,
					 reinterpret_cast<void *>(&OpenCallback),
					 reinterpret_cast<void *>(&CloseCallback),
					 reinterpret_cast<void *>(&SeekCallback),
					 reinterpret_cast<void *>(&ReadCallback),
					 reinterpret_cast<void *>(&GetFileSizeCallback),
					 reinterpret_cast<void *>(&SetThreadPriorityCallback)) != 0) {
		musicCoreCacheIoDestroy(m_cacheIo);
		return;
	}

	if (path != NULL) {
		if (m_path != NULL) {
			delete[] m_path;
			m_path = NULL;
		}
		size_t len = sce_paf_strlen(path);
		m_path = static_cast<char *>(musicCoreCacheIoAllocBytes(len + 1));
		if (m_path == NULL)
			return;
		sce_paf_memset(m_path, 0, len + 1);
		sce_paf_strncpy(m_path, path, len);
	}

	if (musicCoreCacheIoSetPath(m_cacheIo, m_path) != 0) {
		musicCoreCacheIoDestroy(m_cacheIo);
		return;
	}
	m_initialized = 1;
}

/* 0x811F3FFE / 0x811F4080 / 0x811F4090 */
MusicCoreFileStream::~MusicCoreFileStream()
{
	if (m_cacheIo != NULL)
		musicCoreCacheIoDestroy(m_cacheIo);
	if (m_path != NULL) {
		delete[] m_path;
		m_path = NULL;
	}
	m_initialized = 0;
}

/* 0x811F4098 */
uint8_t MusicCoreFileStream::IsInitialized()
{
	return m_initialized;
}

/* 0x811F409C */
int MusicCoreFileStream::Open()
{
	if (m_initialized == 0)
		return -1;
	int ret = musicCoreCacheIoOpen(m_cacheIo, this);
	if (ret < 0) {
		int err = 0;
		musicCoreCacheIoResetError(m_cacheIo, &err);
	}
	return ret;
}

/* 0x811F40E8 */
int MusicCoreFileStream::Close()
{
	if (m_initialized == 0)
		return -1;
	if (m_file.get() == NULL)
		return 0;
	if (musicCoreCacheIoClose(m_cacheIo) != 0)
		return -1;
	return 0;
}

/* 0x811F4110 */
uint8_t MusicCoreFileStream::IsOpen()
{
	if (m_initialized == 0)
		return 0;
	uint8_t openFlag = 0;
	if (musicCoreCacheIoIsOpen(m_cacheIo, &openFlag) != 0)
		return 0;
	return openFlag;
}

/* 0x811F414E */
int MusicCoreFileStream::GetSize()
{
	if (m_initialized == 0)
		return -1;
	int64_t sz = -1;
	if (musicCoreCacheIoGetSize(m_cacheIo, &sz) != 0)
		return -1;
	return (int)sz;
}

/* 0x81409E68 */
const char *MusicCoreFileStream::GetPath()
{
	return m_path;
}

/* 0x811F419C */
int MusicCoreFileStream::SetPath(const char *path)
{
	if (m_initialized == 0)
		return -1;
	if (path != NULL) {
		if (m_path != NULL) {
			delete[] m_path;
			m_path = NULL;
		}
		size_t len = sce_paf_strlen(path);
		m_path = static_cast<char *>(musicCoreCacheIoAllocBytes(len + 1));
		if (m_path != NULL) {
			sce_paf_memset(m_path, 0, len + 1);
			sce_paf_strncpy(m_path, path, len);
		}
	} else if (m_path != NULL) {
		delete[] m_path;
		m_path = NULL;
	}
	if (musicCoreCacheIoSetPath(m_cacheIo, m_path) != 0)
		return -1;
	return 0;
}

/* 0x811F420C */
int MusicCoreFileStream::SetIoPriority(int prio)
{
	if (m_initialized == 0)
		return -1;
	if (m_file.get() != NULL)
		return ApplyIoPriority(prio);
	if ((uint32_t)prio > 1u)
		return (int)0x8000C0FFu;
	m_ioPrio = prio;
	return 0;
}

/* 0x811F4240 */
int MusicCoreFileStream::ApplyIoPriority(int prio)
{
	if (m_initialized == 0)
		return -1;
	if (m_file.get() == NULL)
		return -1;
	int filePrio;
	if (prio == 0)
		filePrio = 1;
	else if (prio == 1)
		filePrio = 14;
	else
		return -1;
	if (m_file->SetPriority(filePrio) != 0)
		return -1;
	m_ioPrio = prio;
	return 0;
}

/* 0x814098DC */
void MusicCoreFileStream::OnNotify()
{
}

/* 0x811F4D9E */
void MusicCoreFileStream::SetReadAheadMode(int mode, int extra)
{
	(void)extra;
	if (m_initialized == 0)
		return;
	int cacheMode;
	if (mode == 0)
		cacheMode = 0;
	else if (mode > 0 && mode <= 2)
		cacheMode = 1;
	else if (mode == 3)
		cacheMode = 2;
	else
		return;
	musicCoreCacheIoSetReadAhead(m_cacheIo, cacheMode);
}

/* 0x811F4DCA */
void *MusicCoreFileStream::ReadBlock(int offset, int size, int unused,
				     int *outErr, int timeout)
{
	(void)unused;
	if (m_initialized == 0) {
		*outErr = -1;
		return NULL;
	}
	if ((offset | size) < 0) {
		*outErr = (int)0x8010AFF1u;
		return NULL;
	}
	void *ptr = NULL;
	uint8_t eofFlag = 0;
	int ret = musicCoreCacheIoReadAsync(m_cacheIo, 1, (int64_t)offset, size, 0,
					    &ptr, NULL, &eofFlag, timeout);
	if (ret != 0) {
		*outErr = mapCacheIoError(ret);
		return NULL;
	}
	*outErr = 0;
	return ptr;
}

/* 0x811F4EFE */
void *MusicCoreFileStream::ReadRange(int offset, int size, uint8_t flag,
				     int *outRead, int *outErr, int timeout)
{
	if (m_initialized == 0) {
		*outErr = -1;
		return NULL;
	}
	if ((offset | size) < 0) {
		*outErr = (int)0x8010AFF1u;
		return NULL;
	}
	*outRead = 0;
	void *ptr = NULL;
	int actualRead = 0;
	uint8_t eofFlag = 0;
	int ret = musicCoreCacheIoReadAsync(m_cacheIo, 1, (int64_t)offset, size, flag,
					    &ptr, &actualRead, &eofFlag, timeout);
	if (ret != 0) {
		*outErr = mapCacheIoError(ret);
		return NULL;
	}
	*outErr = 0;
	*outRead = actualRead;
	return ptr;
}

/* 0x811F5062 */
int MusicCoreFileStream::Prefetch(int offset, int *outErr)
{
	if (m_initialized == 0) {
		*outErr = (int)0x8010AFFFu;
		return 0;
	}
	int off = offset;
	int ret = musicCoreCacheIoPrefetch(m_cacheIo, 1, &off);
	if (ret != 0) {
		*outErr = (ret == (int)0x8000C0FFu) ? (int)0x8010AFF1u : -1;
		return 0;
	}
	*outErr = 0;
	return 1;
}

/* 0x8142641C */
int MusicCoreFileStream::GetCacheParam(int *outBlockCount, int *outBlockSize)
{
	*outBlockCount = m_blockCount;
	*outBlockSize = m_blockSize;
	return m_blockSize;
}

/* 0x811F50CE */
void *MusicCoreFileStream::ReadSync(uint8_t slot, int offset, int size, int *outErr)
{
	if (m_initialized == 0) {
		*outErr = -1;
		return NULL;
	}
	if ((offset | size) < 0) {
		*outErr = (int)0x8010AFF1u;
		return NULL;
	}
	void *ptr = NULL;
	uint8_t eofFlag = 0;
	int ret = musicCoreCacheIoReadSync(m_cacheIo, slot, (int64_t)offset, size,
					   &ptr, &eofFlag, 0);
	if (ret != 0) {
		*outErr = mapCacheIoError(ret);
		return NULL;
	}
	*outErr = 0;
	return ptr;
}

/* =========================================================================
 * MusicCoreFileStream static I/O callbacks (0x811F42B4..0x811F4D9D)
 * ========================================================================= */

/* 0x811F42B4 */
int MusicCoreFileStream::OpenCallback(const char *path, void *userArg)
{
	MusicCoreFileStream *self = static_cast<MusicCoreFileStream *>(userArg);
	if (self == NULL || path == NULL)
		return (int)0x8000C0FFu;

	int err = 0;
	paf::common::SharedPtr<paf::File> opened = paf::LocalFile::Open(path, 1u, 0x1FFu, &err);
	if (err != 0)
		return (int)0x8010A001u;

	self->m_file = opened;
	self->ApplyIoPriority(self->m_ioPrio);
	self->m_pos = 0;
	return 0;
}

/* 0x811F4446 */
int MusicCoreFileStream::CloseCallback(void *userArg)
{
	MusicCoreFileStream *self = static_cast<MusicCoreFileStream *>(userArg);
	if (self == NULL)
		return (int)0x8000C0FFu;

	paf::common::SharedPtr<paf::File> file = self->m_file;
	if (file.get() == NULL)
		return (int)0x8010AFF1u;

	if (file->Close() != 0)
		return (int)0x8010A002u;

	self->m_file.reset();
	self->m_pos = 0;
	return 0;
}

/* 0x811F4598 */
int64_t MusicCoreFileStream::SeekCallback(void *userArg, int unused, int64_t offset)
{
	(void)unused;
	MusicCoreFileStream *self = static_cast<MusicCoreFileStream *>(userArg);
	if (self == NULL)
		return (int64_t)0x800000008000C0FFULL;
	if (self->m_file.get() == NULL)
		return (int64_t)0x800000008000C004ULL;

	paf::common::SharedPtr<paf::File> file = self->m_file;
	int64_t pos;
	for (;;) {
		pos = file->Seek(offset, 0);
		if ((int32_t)pos != (int32_t)0x80AF5024u)
			break;
		int err = 0;
		musicCoreDelayThread(0xF4240u);
		if (file.get() != NULL) {
			file->Close();
			file.reset();
		}
		file = paf::LocalFile::Open(self->m_path, 1u, 0x1FFu, &err);
		if (err < 0)
			file.reset();
		if (file.get() == NULL)
			return (int64_t)0x800000008000C004ULL;
		self->m_file = file;
		self->ApplyIoPriority(self->m_ioPrio);
	}
	if ((int32_t)pos < 0)
		return (int64_t)0x800000008000C004ULL;
	self->m_pos = pos;
	return pos;
}

/* 0x811F4952 */
int MusicCoreFileStream::ReadCallback(void *userArg, void *buf, size_t nbyte)
{
	MusicCoreFileStream *self = static_cast<MusicCoreFileStream *>(userArg);
	if (self == NULL || self->m_file.get() == NULL)
		return (int)0x8000C0FFu;

	paf::common::SharedPtr<paf::File> file = self->m_file;
	int readRet;
	for (;;) {
		readRet = file->Read(buf, nbyte);
		if (readRet != (int)0x80AF5024u)
			break;
		int64_t seekRet = (int32_t)0x80AF5024u;
		do {
			musicCoreDelayThread(0xF4240u);
			if (file.get() != NULL) {
				file->Close();
				file.reset();
			}
			int err = 0;
			file = paf::LocalFile::Open(self->m_path, 1u, 0x1FFu, &err);
			if (err != 0)
				file.reset();
			if (file.get() == NULL)
				break;
			self->m_file = file;
			self->ApplyIoPriority(self->m_ioPrio);
			seekRet = file->Seek(self->m_pos, 0);
		} while ((int32_t)seekRet == (int32_t)0x80AF5024u);
		if (file.get() == NULL || (int32_t)seekRet < 0)
			return (int)0x8000C003u;
	}
	if (readRet < 0)
		return (int)0x8000C003u;
	self->m_pos += readRet;
	return readRet;
}

/* 0x811F4D2E */
int MusicCoreFileStream::GetFileSizeCallback(const char *path, uint32_t *outSize)
{
	if (path == NULL || outSize == NULL)
		return (int)0x8000C0FFu;
	int64_t sz = paf::LocalFile::GetFileSize(path);
	if (sz < 0)
		return (int)0x8000C00Au;
	*outSize = (uint32_t)sz;
	return 0;
}

/* 0x811F4D66 */
int MusicCoreFileStream::SetThreadPriorityCallback(int prio)
{
	int filePrio;
	if (prio == 0)
		filePrio = 1;
	else if (prio == 1)
		filePrio = 14;
	else
		return (int)0x8000C0FFu;
	if (paf::LocalFile::SetThreadDefaultPriority(filePrio) != 0)
		return -1;
	return 0;
}

/* =========================================================================
 * MusicCoreCacheIo C API wrappers (0x8120305C..0x81203293)
 * ========================================================================= */

/* 0x8120305C */
__attribute__((noinline)) void *musicCoreCacheIoAllocBytes(size_t size)
{
	return operator new[](size, musicCoreGetAllocator());
}

/* 0x81203070 */
__attribute__((noinline)) void *musicCoreCacheIoAllocU32(size_t count)
{
	return operator new[](count * 4u, musicCoreGetAllocator());
}

/* 0x81203084 */
__attribute__((noinline)) int musicCoreCacheIoCreate(uint8_t fixedCount, const int *fixedSizes,
			   uint8_t poolCount, const int *poolParams,
			   uint8_t cacheFlag, void *notifyCb,
			   void *notifyArg, int extra, void **outHandle)
{
	if (fixedCount != 0 && fixedSizes == NULL)
		return (int)0x8000C0FFu;
	if (poolCount != 0 && poolParams == NULL)
		return (int)0x8000C0FFu;

	void *mem = operator new(0xD0u, musicCoreGetAllocator());
	if (mem == NULL) {
		*outHandle = NULL;
		return (int)0x8000CFFFu;
	}
	MusicCoreCacheIoEngine *eng = musicCoreCacheIoEngineCtor(
		mem, fixedCount, fixedSizes, poolCount, poolParams,
		cacheFlag, notifyCb, notifyArg, extra);
	if (eng == NULL || musicCoreCacheIoEngineIsValid(eng) == 0) {
		*outHandle = NULL;
		return (int)0x8000CFFFu;
	}
	*outHandle = eng;
	return 0;
}

/* 0x8120313E */
__attribute__((noinline)) int musicCoreCacheIoDestroy(void *handle)
{
	if (handle == NULL)
		return (int)0x8000C0FFu;
	delete static_cast<MusicCoreCacheIoEngine *>(handle);
	return 0;
}

/* 0x81203156 */
__attribute__((noinline)) int musicCoreCacheIoSetCallbacks(void *handle, void *openCb, void *closeCb,
				 void *seekCb, void *readCb, void *sizeCb,
				 void *prioCb)
{
	if (handle == NULL)
		return (int)0x8000C0FFu;
	return musicCoreCacheIoEngineSetCallbacks(handle, openCb, closeCb,
						  seekCb, readCb, sizeCb, prioCb);
}

/* 0x8120317E */
__attribute__((noinline)) int musicCoreCacheIoSetPath(void *handle, const char *path)
{
	if (handle == NULL)
		return (int)0x8000C0FFu;
	return musicCoreCacheIoEngineSetPath(handle, path);
}

/* 0x81203192 */
__attribute__((noinline)) int musicCoreCacheIoResetError(void *handle, int *errPtr)
{
	if (handle == NULL)
		return (int)0x8000C0FFu;
	return musicCoreCacheIoEngineResetError(handle, errPtr);
}

/* 0x812031A6 */
__attribute__((noinline)) int musicCoreCacheIoOpen(void *handle, void *userArg)
{
	if (handle == NULL)
		return (int)0x8000C0FFu;
	return musicCoreCacheIoEngineOpen(handle, userArg);
}

/* 0x812031BA */
__attribute__((noinline)) int musicCoreCacheIoClose(void *handle)
{
	if (handle == NULL)
		return (int)0x8000C0FFu;
	return musicCoreCacheIoEngineClose(handle);
}

/* 0x812031CE */
__attribute__((noinline)) int musicCoreCacheIoIsOpen(void *handle, uint8_t *outOpen)
{
	if (handle == NULL)
		return (int)0x8000C0FFu;
	*outOpen = musicCoreCacheIoEngineIsOpen(handle);
	return 0;
}

/* 0x812031E8 */
__attribute__((noinline)) int musicCoreCacheIoGetSize(void *handle, int64_t *outSize)
{
	if (handle == NULL)
		return (int)0x8000C0FFu;
	return musicCoreCacheIoEngineGetSize(handle, outSize);
}

/* 0x812031FC */
__attribute__((noinline)) int musicCoreCacheIoSetReadAhead(void *handle, int mode)
{
	if (handle == NULL)
		return (int)0x8000C0FFu;
	return musicCoreCacheIoEngineSetReadAhead(handle, mode);
}

/* 0x81203210 */
__attribute__((noinline)) int musicCoreCacheIoReadSync(void *handle, uint8_t slot, int64_t offset,
			     int size, void **outPtr, uint8_t *outEof, int timeout)
{
	if (handle == NULL)
		return (int)0x8000C0FFu;
	return musicCoreCacheIoEngineReadSync(handle, slot, offset, size,
					      outPtr, outEof, timeout);
}

/* 0x8120323C */
__attribute__((noinline)) int musicCoreCacheIoReadAsync(void *handle, uint8_t slot, int64_t offset,
			      int size, uint8_t flag, void **outPtr,
			      int *outRead, uint8_t *outEof, int timeout)
{
	if (handle == NULL)
		return (int)0x8000C0FFu;
	return musicCoreCacheIoEngineReadAsync(handle, slot, offset, size, flag,
					       outPtr, outRead, outEof, timeout);
}

/* 0x8120327C */
__attribute__((noinline)) int musicCoreCacheIoPrefetch(void *handle, uint8_t slot, int *offsetPtr)
{
	if (handle == NULL)
		return (int)0x8000C0FFu;
	return musicCoreCacheIoEnginePrefetch(handle, slot, offsetPtr);
}
