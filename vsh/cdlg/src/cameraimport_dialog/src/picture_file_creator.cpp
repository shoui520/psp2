/*
 * SceCamImportDialogPlugin: ScePictureFileCreator (JPEG/BMP/RAW image encoder,
 * EXIF/GPS/MakerNote writer, overlay alpha-blending, and photo0 export).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <scejpegenc.h>
extern "C" {
#include <libsfmt19937.h>
}
#include <kernel/processmgr.h>
#include <std/string.h>
#include <std/string>
#include <std/stdio.h>
#include <std/new>
#include <dir/dir.h>
#include <file/localfile.h>
#include <memory/heap_allocator.h>
#include <rtc/rtc.h>
#include <graphics/surface/surface.h>
#include <thread/thread.h>
#include "camera_core.h"
#include "picture_file_creator.h"

void *operator new(size_t size, paf::memory::HeapAllocator *heap);

extern "C" {
int sceJpegArmEncoderGetContextSize(void);
int sceJpegArmEncoderInit(void *ctx, int width, int height, int pixelFormat, void *outBuf,
			  SceSize outBufSize);
int sceJpegArmEncoderSetValidRegion(void *ctx, uint16_t width, uint16_t height);
int sceJpegArmEncoderSetCompressionRatio(void *ctx, uint8_t ratio);
int SceJpegEncArm_4EE1BAED(void *ctx, const void *yPlane, const void *cbPlane,
			   const void *crPlane, int mode, void *outBuf, SceSize outBufSize,
			   int *outSize);
int sceJpegArmEncoderEnd(void *ctx);
void *ScePafStdc_3CF19248(size_t size, void *heap);
int sceKernelGetSystemSwVersion(void *info);
int ScePhotoExport_2EFB7250(const void *param, int count, void *workMem,
			    int (*cancelCb)(void *), void *cancelArg, void *progressCb,
			    int flags, void *result);
}

using namespace paf;
using namespace paf::graph;
using namespace paf::memory;

/* Global state */
static bool s_creatorInitialized = false;
static HeapAllocator *s_workHeap = NULL;
static bool s_photoExportInitialized = false;

static __attribute__((noinline)) void ClearWorkHeap(void)
{
	s_workHeap = NULL;
}

static __attribute__((noinline)) int SetWorkHeap(HeapAllocator *heap)
{
	if (s_workHeap != NULL)
		return PIC_CREATOR_ERROR_INVALID_STATE;
	s_workHeap = heap;
	if (heap == NULL) {
		s_workHeap = NULL;
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
	}
	return 0;
}

static __attribute__((noinline)) HeapAllocator *GetWorkHeap(void)
{
	return s_workHeap;
}

static int OpenLocalFileSync(LocalFile &file, const LocalFile::OpenArg &arg)
{
	int ret = file.OpenAsync(&arg);

	if (ret != 0)
		return ret;
	int64_t asyncRes = 0;

	ret = file.WaitAsync(&asyncRes);
	if (ret != 0)
		return ret;
	return (int)asyncRes;
}

static const char *const s_photoBaseDir = "photo0:/CAMERA/";
static const char *const s_extJpg = "jpg";
static const char *const s_extBmp = "bmp";
static const char *const s_extDat = "dat";

/* Cancel callback wrapper */
struct EncodeCancelHook {
	int (*isCanceled)(void *arg);
	void *arg;
};

static bool IsEncodeCanceled(const EncodeCancelHook *hook)
{
	return (hook != NULL && hook->isCanceled != NULL && hook->isCanceled(hook->arg) != 0);
}

/* Output stream interface */
class PictureOutputStream {
public:
	virtual ~PictureOutputStream() {}
	virtual bool IsOpen() const = 0;
	virtual int Write(const void *src, SceSize len) = 0;
	virtual int Flush() = 0;
	virtual int Rewind() = 0;
	virtual uint32_t GetWrittenSize() const = 0;
	virtual int Close() = 0;
	virtual int CopyTo(PictureOutputStream *dst) = 0;
};

/* Memory-backed output stream */
class MemoryOutputStream : public PictureOutputStream {
public:
	MemoryOutputStream() : m_buffer(NULL), m_capacity(0), m_written(0) {}
	virtual ~MemoryOutputStream() {}

	int Open(void *buffer, uint32_t capacity)
	{
		if (IsOpen())
			return (int)0x80000003;
		if (buffer == NULL || capacity == 0)
			return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
		m_buffer = (uint8_t *)buffer;
		m_capacity = capacity;
		m_written = 0;
		return 0;
	}

	virtual bool IsOpen() const { return m_buffer != NULL; }

	virtual int Write(const void *src, SceSize len)
	{
		if (!IsOpen())
			return PIC_CREATOR_ERROR_INVALID_STATE;
		if (len == 0)
			return 0;
		if (src == NULL)
			return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
		if (m_written + len > m_capacity)
			return PIC_CREATOR_ERROR_OUT_OF_MEMORY;
		sce_paf_memcpy(m_buffer + m_written, src, len);
		m_written += len;
		return 0;
	}

	virtual int Flush() { return IsOpen() ? 0 : PIC_CREATOR_ERROR_INVALID_STATE; }

	virtual int Rewind()
	{
		if (!IsOpen())
			return PIC_CREATOR_ERROR_INVALID_STATE;
		m_written = 0;
		return 0;
	}

	virtual uint32_t GetWrittenSize() const { return IsOpen() ? m_written : 0; }

	virtual int Close()
	{
		m_buffer = NULL;
		m_capacity = 0;
		m_written = 0;
		return 0;
	}

	virtual int CopyTo(PictureOutputStream *dst)
	{
		if (!IsOpen())
			return PIC_CREATOR_ERROR_INVALID_STATE;
		if (dst == NULL || !dst->IsOpen())
			return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
		return dst->Write(m_buffer, m_written);
	}

private:
	uint8_t *m_buffer;
	uint32_t m_capacity;
	uint32_t m_written;
};

/* Double-buffered file output stream */
class FileOutputStream : public PictureOutputStream {
public:
	FileOutputStream(uint32_t totalBufSize)
		: m_activeIdx(0), m_bufSize(totalBufSize >> 1), m_bufferedBytes(0), m_opened(false),
		  m_pendingAsync(false), m_pendingBytes(0), m_totalWritten(0),
		  m_file((HeapAllocator *)s_workHeap)
	{
		m_buffers[0] = NULL;
		m_buffers[1] = NULL;
		m_openArg.filename = NULL;
		m_openArg.flag = 0;
		m_openArg.mode = 0;
		if (m_bufSize != 0) {
			m_buffers[0] = (uint8_t *)ScePafStdc_3CF19248(m_bufSize, s_workHeap);
			m_buffers[1] = (uint8_t *)ScePafStdc_3CF19248(m_bufSize, s_workHeap);
			if (m_buffers[0] == NULL || m_buffers[1] == NULL) {
				m_bufSize = 0;
				if (m_buffers[0] != NULL) {
					operator delete(m_buffers[0]);
					m_buffers[0] = NULL;
				}
				if (m_buffers[1] != NULL) {
					operator delete(m_buffers[1]);
					m_buffers[1] = NULL;
				}
			}
		}
	}

	virtual ~FileOutputStream()
	{
		if (m_opened)
			Close();
		if (m_buffers[0] != NULL) {
			operator delete(m_buffers[0]);
			m_buffers[0] = NULL;
		}
		if (m_buffers[1] != NULL) {
			operator delete(m_buffers[1]);
			m_buffers[1] = NULL;
		}
	}

	int Open(const char *path, uint32_t extraFlags)
	{
		if (m_bufSize != 0 && (m_buffers[0] == NULL || m_buffers[1] == NULL))
			return PIC_CREATOR_ERROR_OUT_OF_MEMORY;
		if (m_opened)
			return PIC_CREATOR_ERROR_INVALID_STATE;
		if (path == NULL)
			return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
		m_openArg.filename = path;
		m_openArg.flag = extraFlags | 0x603U;
		m_openArg.mode = 6;
		m_pendingAsync = false;
		int ret = OpenLocalFileSync(m_file, m_openArg);

		if (ret == 0) {
			m_opened = true;
			m_totalWritten = 0;
			m_bufferedBytes = 0;
		}
		return ret;
	}

	virtual bool IsOpen() const { return m_opened; }

	int WaitPendingWrite()
	{
		bool wasPending = m_pendingAsync;
		int expected = (int)m_pendingBytes;
		int64_t asyncRes = 0;

		m_pendingAsync = false;
		int ret = m_file.WaitAsync(&asyncRes);
		int lowRes = (int)asyncRes;

		if (wasPending) {
			if (ret != 0)
				return (ret < 0) ? ret : PIC_CREATOR_ERROR_IO_ERROR;
			if (lowRes != expected)
				return (lowRes < 0) ? lowRes : PIC_CREATOR_ERROR_IO_ERROR;
			return 0;
		}
		if (ret == (int)0x80AF5002 || (ret == 0 && lowRes >= 0))
			return 0;
		if (ret < 0)
			return ret;
		return (lowRes < 0) ? lowRes : PIC_CREATOR_ERROR_IO_ERROR;
	}

	int FlushBuffer()
	{
		int ret = 0;

		if (!m_opened) {
			ret = PIC_CREATOR_ERROR_INVALID_STATE;
		} else if (m_bufferedBytes != 0) {
			uint8_t *buf = m_buffers[m_activeIdx];

			if (buf == NULL) {
				ret = PIC_CREATOR_ERROR_INVALID_ARGUMENT;
			} else {
				ret = WaitPendingWrite();
				if (ret == 0) {
					m_pendingBytes = m_bufferedBytes;
					m_pendingAsync = true;
					ret = m_file.WriteAsync(buf, m_bufferedBytes);
					m_totalWritten += m_bufferedBytes;
					if (ret >= 0)
						ret = 0;
				}
			}
		}
		m_activeIdx = 1 - m_activeIdx;
		m_bufferedBytes = 0;
		return ret;
	}

	virtual int Write(const void *src, SceSize len)
	{
		if (m_bufSize != 0 && (m_buffers[0] == NULL || m_buffers[1] == NULL))
			return PIC_CREATOR_ERROR_OUT_OF_MEMORY;
		if (!m_opened)
			return PIC_CREATOR_ERROR_INVALID_STATE;
		if (len == 0)
			return 0;
		if (src == NULL)
			return PIC_CREATOR_ERROR_INVALID_ARGUMENT;

		const uint8_t *cur = (const uint8_t *)src;
		SceSize remaining = len;

		if (m_bufferedBytes != 0) {
			SceSize space = m_bufSize - m_bufferedBytes;
			SceSize chunk = (remaining < space) ? remaining : space;

			sce_paf_memcpy(m_buffers[m_activeIdx] + m_bufferedBytes, cur, chunk);
			cur += chunk;
			m_bufferedBytes += chunk;
			remaining -= chunk;
			if (m_bufferedBytes == m_bufSize) {
				int flushRet = FlushBuffer();

				if (flushRet != 0)
					return flushRet;
			} else {
				return 0;
			}
		}
		if (remaining < m_bufSize) {
			sce_paf_memcpy(m_buffers[m_activeIdx], cur, remaining);
			m_bufferedBytes = remaining;
			return 0;
		}
		int waitRet = WaitPendingWrite();

		if (waitRet != 0)
			return waitRet;
		m_pendingBytes = remaining;
		m_pendingAsync = true;
		int writeRet = m_file.WriteAsync(cur, remaining);

		m_totalWritten += remaining;
		if (writeRet < 0)
			return writeRet;
		return WaitPendingWrite();
	}

	virtual int Flush() { return m_opened ? FlushBuffer() : PIC_CREATOR_ERROR_INVALID_STATE; }

	virtual int Rewind()
	{
		if (!m_opened)
			return PIC_CREATOR_ERROR_INVALID_STATE;
		if (GetWrittenSize() == 0)
			return 0;
		const char *savedPath = m_openArg.filename;
		uint32_t savedFlag = m_openArg.flag;

		Close();
		return Open(savedPath, savedFlag);
	}

	virtual uint32_t GetWrittenSize() const
	{
		return m_opened ? (m_totalWritten + m_bufferedBytes) : 0;
	}

	virtual int Close()
	{
		if (!m_opened)
			return 0;
		int flushRet = FlushBuffer();
		int waitRet = WaitPendingWrite();

		m_pendingAsync = false;
		int closeRet = m_file.Close();

		m_totalWritten = 0;
		m_opened = false;
		if (closeRet != 0)
			return closeRet;
		if (waitRet != 0)
			return waitRet;
		return flushRet;
	}

	virtual int CopyTo(PictureOutputStream *dst)
	{
		if (!m_opened)
			return PIC_CREATOR_ERROR_INVALID_STATE;
		if (dst == NULL || !dst->IsOpen())
			return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
		int ret = WaitPendingWrite();

		if (ret != 0)
			return ret;
		uint8_t *copyBuf = (uint8_t *)ScePafStdc_3CF19248(1024, s_workHeap);

		if (copyBuf == NULL)
			return PIC_CREATOR_ERROR_OUT_OF_MEMORY;
		m_pendingAsync = false;
		m_file.Seek(0, 0);
		for (;;) {
			m_pendingAsync = false;
			int nRead = m_file.Read(copyBuf, 1024);

			if (nRead < 0) {
				ret = nRead;
				break;
			}
			if (nRead > 0) {
				ret = dst->Write(copyBuf, (SceSize)nRead);
				if (ret != 0)
					break;
			}
			if (nRead < 1024) {
				ret = 0;
				break;
			}
		}
		m_pendingAsync = false;
		m_file.Seek(0, 0);
		operator delete(copyBuf);
		return ret;
	}

private:
	uint8_t *m_buffers[2];
	int m_activeIdx;
	uint32_t m_bufSize;
	uint32_t m_bufferedBytes;
	bool m_opened;
	bool m_pendingAsync;
	uint32_t m_pendingBytes;
	uint32_t m_totalWritten;
	LocalFile m_file;
	LocalFile::OpenArg m_openArg;
};

/* Endian-aware memory writer used by EXIF and MakerNote builders */
class ByteBufferWriter {
public:
	ByteBufferWriter() : m_base(NULL), m_capacity(0), m_cursor(0), m_bigEndian(true) {}

	bool Attach(void *buffer, uint32_t capacity)
	{
		if (m_base != NULL)
			return false;
		if (buffer == NULL || capacity == 0) {
			Reset();
			return false;
		}
		m_base = (uint8_t *)buffer;
		m_capacity = capacity;
		m_cursor = 0;
		return true;
	}

	void Reset()
	{
		m_base = NULL;
		m_capacity = 0;
		m_cursor = 0;
	}

	bool WriteRaw(const void *src, uint32_t len)
	{
		if (m_base == NULL || m_cursor + len > m_capacity)
			return false;
		sce_paf_memcpy(m_base + m_cursor, src, len);
		m_cursor += len;
		return true;
	}

	bool WriteValue(const void *src, uint32_t len)
	{
		if (!m_bigEndian)
			return WriteRaw(src, len);
		if (len > 8 || m_base == NULL || m_cursor + len > m_capacity)
			return false;
		uint8_t swapped[8];
		const uint8_t *bytes = (const uint8_t *)src;

		for (uint32_t i = 0; i < len; ++i)
			swapped[i] = bytes[len - 1 - i];
		return WriteRaw(swapped, len);
	}

	bool ReserveZero(uint32_t len, uint32_t *outOffset)
	{
		if (m_base == NULL || m_cursor + len > m_capacity)
			return false;
		if (outOffset != NULL)
			*outOffset = m_cursor;
		sce_paf_memset(m_base + m_cursor, 0, len);
		m_cursor += len;
		return true;
	}

	uint32_t Tell() const { return m_cursor; }

	bool Seek(uint32_t pos)
	{
		if (pos > m_capacity)
			return false;
		m_cursor = pos;
		return true;
	}

	void GetResult(void **outPtr, uint32_t *outLen) const
	{
		if (outPtr != NULL)
			*outPtr = m_base;
		if (outLen != NULL)
			*outLen = m_cursor;
	}

private:
	uint8_t *m_base;
	uint32_t m_capacity;
	uint32_t m_cursor;
	bool m_bigEndian;
};

/* TIFF/EXIF APP1 writer */
struct ExifTypeLayout {
	uint32_t unitSize;
	uint32_t swapSize;
};

static const ExifTypeLayout s_exifTypeTable[11] = {
	{ 0, 0 }, { 1, 1 }, { 1, 1 }, { 2, 2 }, { 4, 4 }, { 8, 4 },
	{ 0, 0 }, { 1, 1 }, { 0, 0 }, { 4, 4 }, { 8, 4 }
};

class ExifApp1Writer {
public:
	ExifApp1Writer()
		: m_ifdCapacity(0), m_ifdWritten(0), m_inApp1(false), m_inTiff(false),
		  m_inIfd(false), m_buffer(NULL), m_bufferSize(4096), m_tiffBase(0),
		  m_app1LenOffset(0), m_nextIfdOffset(0), m_externalPayloadSize(0),
		  m_ifdEntryBase(0)
	{
		m_buffer = (uint8_t *)ScePafStdc_3CF19248(m_bufferSize, s_workHeap);
	}

	~ExifApp1Writer()
	{
		if (m_buffer != NULL) {
			operator delete(m_buffer);
			m_buffer = NULL;
		}
	}

	int BeginApp1()
	{
		if (m_buffer == NULL)
			return (int)0x8000000C;
		if (m_inApp1)
			return (int)0x80000003;
		m_externalPayloadSize = 0;
		bool ok = m_stream.Attach(m_buffer, m_bufferSize);
		static const uint8_t app1Marker[2] = { 0xFF, 0xE1 };
		static const uint8_t exifHeader[6] = { 'E', 'x', 'i', 'f', '\0', '\0' };

		ok = ok && m_stream.WriteRaw(app1Marker, 2);
		ok = ok && m_stream.ReserveZero(2, &m_app1LenOffset);
		ok = ok && m_stream.WriteRaw(exifHeader, 6);
		m_inApp1 = true;
		return ok ? 0 : (int)0x80000001;
	}

	int BeginTiff(uint32_t *outIfd0PatchOffset)
	{
		if (m_buffer == NULL)
			return (int)0x8000000C;
		if (!m_inApp1 || m_inTiff)
			return (int)0x80000003;
		if (outIfd0PatchOffset == NULL)
			return (int)0x80000002;
		m_tiffBase = m_stream.Tell();
		static const uint8_t byteOrder[2] = { 'M', 'M' };
		uint16_t magic = 42;
		bool ok = m_stream.WriteRaw(byteOrder, 2);

		ok = ok && m_stream.WriteValue(&magic, 2);
		ok = ok && m_stream.ReserveZero(4, outIfd0PatchOffset);
		m_inTiff = true;
		return ok ? 0 : (int)0x80000001;
	}

	int BeginIfd(uint16_t entryCount, uint32_t patchOffset)
	{
		if (m_buffer == NULL)
			return (int)0x8000000C;
		if (!m_inTiff || m_inIfd || !m_inApp1)
			return (int)0x80000003;
		if (entryCount == 0 || patchOffset == 0)
			return (int)0x80000002;
		uint32_t curPos = m_stream.Tell();
		uint32_t relOffset = curPos - m_tiffBase;
		bool ok = m_stream.Seek(patchOffset);

		ok = ok && m_stream.WriteValue(&relOffset, 4);
		ok = ok && m_stream.Seek(curPos);
		ok = ok && m_stream.WriteValue(&entryCount, 2);
		ok = ok && m_stream.ReserveZero(12U * entryCount, &m_ifdEntryBase);
		ok = ok && m_ifdWriter.Attach(m_buffer + m_ifdEntryBase, 12U * entryCount);
		ok = ok && m_stream.ReserveZero(4, &m_nextIfdOffset);
		m_ifdCapacity = entryCount;
		m_ifdWritten = 0;
		m_inIfd = true;
		return ok ? 0 : (int)0x80000001;
	}

	int WriteTag(uint16_t tag, uint16_t type, uint32_t count, const void *value)
	{
		if (m_buffer == NULL)
			return (int)0x8000000C;
		if (!m_inIfd || m_ifdWritten >= m_ifdCapacity)
			return (int)0x80000003;
		if (count == 0 || value == NULL || type >= 11 || s_exifTypeTable[type].unitSize == 0)
			return (int)0x80000002;
		const ExifTypeLayout &layout = s_exifTypeTable[type];
		bool ok = m_ifdWriter.WriteValue(&tag, 2);

		ok = ok && m_ifdWriter.WriteValue(&type, 2);
		ok = ok && m_ifdWriter.WriteValue(&count, 4);
		uint32_t byteLen = layout.unitSize * count;
		ByteBufferWriter *target = &m_ifdWriter;
		uint32_t paddedLen = 4;

		if (byteLen > 4) {
			uint32_t dataRelOffset = m_stream.Tell() - m_tiffBase;

			ok = ok && m_ifdWriter.WriteValue(&dataRelOffset, 4);
			target = &m_stream;
			paddedLen = (byteLen + 1U) & ~1U;
		}
		const uint8_t *src = (const uint8_t *)value;

		for (uint32_t off = 0; off < byteLen; off += layout.swapSize)
			ok = ok && target->WriteValue(src + off, layout.swapSize);
		ok = ok && target->ReserveZero(paddedLen - byteLen, NULL);
		++m_ifdWritten;
		return ok ? 0 : (int)0x80000001;
	}

	int WriteDeferredOffsetTag(uint16_t tag, uint16_t type, uint32_t count, uint32_t *outPatchPos)
	{
		if (m_buffer == NULL)
			return (int)0x8000000C;
		if (!m_inIfd || m_ifdWritten >= m_ifdCapacity)
			return (int)0x80000003;
		if (count == 0 || outPatchPos == NULL)
			return (int)0x80000002;
		bool ok = m_ifdWriter.WriteValue(&tag, 2);

		ok = ok && m_ifdWriter.WriteValue(&type, 2);
		ok = ok && m_ifdWriter.WriteValue(&count, 4);
		ok = ok && m_ifdWriter.ReserveZero(4, outPatchPos);
		*outPatchPos += m_ifdEntryBase;
		++m_ifdWritten;
		return ok ? 0 : (int)0x80000001;
	}

	int PatchExternalPayload(uint32_t payloadSize, uint32_t patchPos)
	{
		if (m_buffer == NULL)
			return (int)0x8000000C;
		if (!m_inTiff || !m_inIfd || !m_inApp1)
			return (int)0x80000003;
		if (payloadSize == 0 || patchPos == 0)
			return (int)0x80000002;
		uint32_t curPos = m_stream.Tell();
		uint32_t relOffset = curPos - m_tiffBase;
		bool ok = m_stream.Seek(patchPos);

		ok = ok && m_stream.WriteValue(&relOffset, 4);
		ok = ok && m_stream.Seek(curPos);
		if (ok)
			m_externalPayloadSize += payloadSize;
		return ok ? 0 : (int)0x80000001;
	}

	int EndIfd(uint32_t *outNextIfdPatchPos)
	{
		if (m_buffer == NULL)
			return (int)0x8000000C;
		if (!m_inIfd || m_ifdWritten != m_ifdCapacity)
			return (int)0x80000003;
		if (outNextIfdPatchPos != NULL)
			*outNextIfdPatchPos = m_nextIfdOffset;
		m_ifdWriter.Reset();
		m_inIfd = false;
		return 0;
	}

	int EndApp1(void **outPtr, uint32_t *outLen)
	{
		if (m_buffer == NULL)
			return (int)0x8000000C;
		if (outPtr == NULL || outLen == NULL)
			return (int)0x80000002;
		if (!m_inTiff || m_inIfd || !m_inApp1)
			return (int)0x80000003;
		uint32_t totalBytes = m_stream.Tell();
		uint16_t segmentLen = (uint16_t)(totalBytes + m_externalPayloadSize - 2);
		bool ok = m_stream.Seek(m_app1LenOffset);

		ok = ok && m_stream.WriteValue(&segmentLen, 2);
		ok = ok && m_stream.Seek(totalBytes);
		m_stream.GetResult(outPtr, outLen);
		m_stream.Reset();
		m_inApp1 = false;
		m_inTiff = false;
		m_inIfd = false;
		return ok ? 0 : (int)0x80000001;
	}

private:
	uint32_t m_ifdCapacity;
	uint32_t m_ifdWritten;
	bool m_inApp1;
	bool m_inTiff;
	bool m_inIfd;
	uint8_t *m_buffer;
	uint32_t m_bufferSize;
	uint32_t m_tiffBase;
	uint32_t m_app1LenOffset;
	uint32_t m_nextIfdOffset;
	uint32_t m_externalPayloadSize;
	ByteBufferWriter m_stream;
	ByteBufferWriter m_ifdWriter;
	uint32_t m_ifdEntryBase;
};

/* PlayStation MakerNote builder */
class MakerNoteWriter {
public:
	MakerNoteWriter()
		: m_buffer(NULL), m_capacity(2048), m_sizePatchOffset(0), m_countPatchOffset(0),
		  m_entryCount(0), m_active(false)
	{
		m_buffer = (uint8_t *)ScePafStdc_3CF19248(m_capacity, s_workHeap);
	}

	~MakerNoteWriter()
	{
		if (m_buffer != NULL) {
			operator delete(m_buffer);
			m_buffer = NULL;
		}
	}

	int Begin()
	{
		if (m_buffer == NULL)
			return (int)0x8000000C;
		if (m_active)
			return (int)0x80000003;
		static const char headerMagic[12] = "SONY PS";
		static const char vendorId[3] = { 'S', 'I', 'E' };
		uint8_t verMajor = 1;
		uint8_t verMinor = 0;
		uint8_t flags = 0;
		bool ok = m_stream.Attach(m_buffer, m_capacity);

		ok = ok && m_stream.WriteRaw(headerMagic, 12);
		ok = ok && m_stream.WriteRaw(vendorId, 3);
		ok = ok && m_stream.WriteValue(&verMajor, 1);
		ok = ok && m_stream.WriteValue(&verMinor, 1);
		ok = ok && m_stream.WriteValue(&flags, 1);
		ok = ok && m_stream.ReserveZero(4, &m_sizePatchOffset);
		ok = ok && m_stream.ReserveZero(2, &m_countPatchOffset);
		m_entryCount = 0;
		m_active = true;
		return ok ? 0 : (int)0x8000000C;
	}

	int AddStringTag(const char *tagName, uint16_t tagFlags, const char *str, uint32_t len)
	{
		if (m_buffer == NULL)
			return (int)0x8000000C;
		if (!m_active)
			return (int)0x80000003;
		if (tagName == NULL || str == NULL || len == 0)
			return (int)0x80000002;
		if (m_entryCount >= 10)
			return (int)0x8000000C;
		++m_entryCount;
		static const uint8_t tagPrefix[4] = { 'T', 'X', 'X', 'X' };
		static const uint8_t charsetPad[3] = { 'X', 'X', 'X' };
		uint32_t recordLen = len + 9;
		uint8_t encoding = 3;
		bool ok = m_stream.WriteRaw(tagPrefix, 4);

		ok = ok && m_stream.WriteValue(&recordLen, 4);
		ok = ok && m_stream.WriteValue(&tagFlags, 2);
		ok = ok && m_stream.WriteValue(&encoding, 1);
		ok = ok && m_stream.WriteRaw(charsetPad, 3);
		ok = ok && m_stream.WriteRaw(tagName, 5);
		ok = ok && m_stream.WriteRaw(str, len);
		return ok ? 0 : (int)0x8000000C;
	}

	int AddRationalTag(const char *tagName, uint16_t tagFlags, uint32_t numer, uint32_t denom)
	{
		if (m_buffer == NULL)
			return (int)0x8000000C;
		if (!m_active)
			return (int)0x80000003;
		if (tagName == NULL)
			return (int)0x80000002;
		if (m_entryCount >= 10)
			return (int)0x8000000C;
		++m_entryCount;
		static const uint8_t geoPrefix[4] = { 'G', 'E', 'O', 'B' };
		uint32_t recordLen = 16;
		uint8_t zeroByte = 0;
		bool ok = m_stream.WriteRaw(geoPrefix, 4);

		ok = ok && m_stream.WriteValue(&recordLen, 4);
		ok = ok && m_stream.WriteValue(&tagFlags, 2);
		ok = ok && m_stream.WriteValue(&zeroByte, 1);
		ok = ok && m_stream.WriteValue(&zeroByte, 1);
		ok = ok && m_stream.WriteValue(&zeroByte, 1);
		ok = ok && m_stream.WriteRaw(tagName, 5);
		ok = ok && m_stream.WriteValue(&numer, 4);
		ok = ok && m_stream.WriteValue(&denom, 4);
		return ok ? 0 : (int)0x8000000C;
	}

	int End(void **outPtr, uint32_t *outLen)
	{
		if (m_buffer == NULL)
			return (int)0x8000000C;
		if (outPtr == NULL || outLen == NULL)
			return (int)0x80000002;
		if (!m_active)
			return (int)0x80000003;
		uint32_t endPos = m_stream.Tell();
		uint32_t payloadLen = endPos - 22;
		uint16_t count16 = (uint16_t)m_entryCount;
		bool ok = m_stream.Seek(m_sizePatchOffset);

		ok = ok && m_stream.WriteValue(&payloadLen, 4);
		ok = ok && m_stream.Seek(m_countPatchOffset);
		ok = ok && m_stream.WriteValue(&count16, 2);
		ok = ok && m_stream.Seek(endPos);
		m_stream.GetResult(outPtr, outLen);
		m_stream.Reset();
		m_active = false;
		return ok ? 0 : (int)0x80000001;
	}

	int BuildFromParam(const CameraMakerNoteParam *param, void **outPtr, uint32_t *outLen)
	{
		if (param == NULL || outPtr == NULL || outLen == NULL)
			return (int)0x80000002;
		int err = Begin();
		struct StringTagSpec {
			const char *name;
			const CameraMakerNoteStringTag *tag;
			uint32_t maxLen;
		};
		const StringTagSpec strSpecs[7] = {
			{ "PEFV", &param->effectVersion, 4 },
			{ "GCID", &param->gameContentId, 49 },
			{ "GPNM", &param->gameTitle, 13 },
			{ "GDSC", &param->gameDescription, 512 },
			{ "ALBM", &param->album, 512 },
			{ "PSIS", &param->comment, 2 },
			{ "PTYP", &param->frameId, 2 }
		};

		for (int i = 0; i < 7; ++i) {
			if (strSpecs[i].tag->present) {
				uint32_t len = (uint32_t)strSpecs[i].tag->value.size() + 1;
				int tagErr = (len <= strSpecs[i].maxLen)
						     ? AddStringTag(strSpecs[i].name, 0,
								    strSpecs[i].tag->value.c_str(),
								    len)
						     : (int)0x8000000A;

				if ((uint32_t)tagErr > (uint32_t)err)
					err = tagErr;
			}
		}

		struct RationalTagSpec {
			const char *name;
			const CameraMakerNoteRationalTag *tag;
		};
		const RationalTagSpec ratSpecs[4] = {
			{ "LLAC", &param->locationAccuracy },
			{ "PHFR", &param->altitudeAccuracy },
			{ "PVFR", &param->directionAccuracy },
			{ "PYPR", &param->yawPitchRoll }
		};

		for (int i = 0; i < 4; ++i) {
			if (ratSpecs[i].tag->present) {
				int tagErr = AddRationalTag(ratSpecs[i].name, 0,
							    ratSpecs[i].tag->numerator,
							    ratSpecs[i].tag->denominator);

				if ((uint32_t)tagErr > (uint32_t)err)
					err = tagErr;
			}
		}
		int endErr = End(outPtr, outLen);

		if ((uint32_t)endErr > (uint32_t)err)
			err = endErr;
		return err;
	}

private:
	uint8_t *m_buffer;
	uint32_t m_capacity;
	uint32_t m_sizePatchOffset;
	uint32_t m_countPatchOffset;
	uint32_t m_entryCount;
	bool m_active;
	ByteBufferWriter m_stream;
};

/* Modular EXIF / GPS / MakerNote helpers */
static __attribute__((noinline)) int InitExifDefaults(ExifMetadata *exif)
{
	if (exif == NULL)
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
	exif->compression = 6;
	exif->hasCompression = true;
	exif->xRes.num = 72;
	exif->xRes.den = 1;
	exif->hasXRes = true;
	exif->yRes.num = 72;
	exif->yRes.den = 1;
	exif->hasYRes = true;
	exif->resUnit = 2;
	exif->hasResUnit = true;
	exif->yCbCrPositioning = 1;
	exif->hasYCbCrPositioning = true;
	sce_paf_memcpy(exif->exifVersion, "0221", 4);
	exif->hasExifVersion = true;
	exif->componentsConfig[0] = 1;
	exif->componentsConfig[1] = 2;
	exif->componentsConfig[2] = 3;
	exif->componentsConfig[3] = 0;
	exif->hasComponentsConfig = true;
	exif->flash = 32;
	exif->hasFlash = true;
	sce_paf_memcpy(exif->flashpixVersion, "0100", 4);
	exif->hasFlashpixVersion = true;
	exif->colorSpace = 1;
	exif->hasColorSpace = true;
	exif->customRendered = 0;
	exif->hasCustomRendered = true;
	exif->exposureMode = 0;
	exif->hasExposureMode = true;
	exif->whiteBalance = 0;
	exif->hasWhiteBalance = true;
	exif->sceneCaptureType = 0;
	exif->hasSceneCaptureType = true;
	exif->interopIndex = "R98";
	exif->hasInteropIndex = true;
	sce_paf_memcpy(exif->interopVersion, "0100", 4);
	exif->hasInteropVersion = true;
	return 0;
}

static __attribute__((noinline)) int InitMakerNoteDefaults(CameraMakerNoteParam *makerNote)
{
	if (makerNote == NULL)
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
	makerNote->effectVersion.value = "1.0";
	makerNote->effectVersion.present = true;
	return 0;
}

static __attribute__((noinline)) int SetExifDateTime(ExifMetadata *exif, rtc::Tick localTick)
{
	if (exif == NULL)
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
	rtc::DateTime dt;
	int ret = rtc::ConvertTickToDateTime(&localTick, &dt, NULL);

	if (ret == 0) {
		char dtStr[20];

		sce_paf_snprintf(dtStr, sizeof(dtStr), "%04d:%02d:%02d %02d:%02d:%02d", dt.year,
				 dt.month, dt.day, dt.hour, dt.minute, dt.second);
		dtStr[19] = '\0';
		paf::string formatted(dtStr);

		exif->dateTime = formatted;
		exif->hasDateTime = true;
		exif->dateTimeOriginal = formatted;
		exif->hasDateTimeOriginal = true;
		exif->dateTimeDigitized = formatted;
		exif->hasDateTimeDigitized = true;
	}
	return ret;
}

static __attribute__((noinline)) int SetExifGpsTimestamp(ExifGpsMetadata *gps, rtc::Tick utcTick)
{
	if (gps == NULL)
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
	rtc::DateTime dt;
	int ret = rtc::ConvertTickToDateTime(&utcTick, &dt, NULL);

	if (ret == 0) {
		ExifRational hms[3];

		hms[0].num = dt.hour;
		hms[0].den = 1;
		hms[1].num = dt.minute;
		hms[1].den = 1;
		hms[2].num = dt.second;
		hms[2].den = 1;
		for (int i = 0; i < 3; ++i)
			gps->timeStamp[i] = hms[i];
		gps->hasTimeStamp = true;

		char dateBuf[12];

		sce_paf_snprintf(dateBuf, 11, "%04d:%02d:%02d", dt.year, dt.month, dt.day);
		dateBuf[10] = '\0';
		gps->dateStamp = dateBuf;
		gps->hasDateStamp = true;
	}
	return ret;
}

static __attribute__((noinline)) int SetExifGpsDirection(ExifGpsMetadata *gps, double heading,
							 const char *ref)
{
	if (gps == NULL || ref == NULL)
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
	gps->imgDirection.num = (uint32_t)((int)(heading * 100.0) % 36000U);
	gps->imgDirection.den = 100;
	gps->hasImgDirection = true;
	gps->imgDirectionRef = ref;
	gps->hasImgDirectionRef = true;
	return 0;
}

static __attribute__((noinline)) int ConvertDegToDms(double degrees, ExifRational outDms[3])
{
	if (outDms == NULL)
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
	double absDeg = (degrees < 0.0) ? -degrees : degrees;
	uint32_t wholeDeg = (uint32_t)absDeg;
	double rem = absDeg - (double)wholeDeg;
	uint32_t mins = (uint32_t)(rem * 60.0);
	uint32_t secsMillis = (uint32_t)((rem - (double)mins / 60.0) * 3600000.0 + 0.5);

	outDms[0].num = wholeDeg;
	outDms[0].den = 1;
	outDms[1].num = mins;
	outDms[1].den = 1;
	outDms[2].num = secsMillis;
	outDms[2].den = 1000;
	return 0;
}

static __attribute__((noinline)) int SetExifGpsPosition(ExifGpsMetadata *gps, double latitude,
							double longitude, const char *mapDatum)
{
	if (gps == NULL || mapDatum == NULL)
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
	ExifRational latDms[3];
	ExifRational lonDms[3];

	sce_paf_memset(latDms, 0, sizeof(latDms));
	sce_paf_memset(lonDms, 0, sizeof(lonDms));
	if ((ConvertDegToDms(latitude, latDms) | ConvertDegToDms(longitude, lonDms)) != 0)
		return PIC_CREATOR_ERROR_GENERIC;
	for (int i = 0; i < 3; ++i)
		gps->lat[i] = latDms[i];
	gps->hasLat = true;
	gps->latRef = (latitude >= 0.0) ? "N" : "S";
	gps->hasLatRef = true;
	for (int i = 0; i < 3; ++i)
		gps->lon[i] = lonDms[i];
	gps->hasLon = true;
	gps->lonRef = (longitude >= 0.0) ? "E" : "W";
	gps->hasLonRef = true;
	gps->mapDatum = mapDatum;
	gps->hasMapDatum = true;
	return 0;
}

static __attribute__((noinline)) int SetExifGpsAltitude(ExifGpsMetadata *gps, double altitude)
{
	if (gps == NULL)
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
	double absAlt = (altitude < 0.0) ? -altitude : altitude;

	gps->altRef = (altitude < 0.0) ? 1 : 0;
	gps->hasAltRef = true;
	gps->alt.num = (uint32_t)absAlt;
	gps->alt.den = 1;
	gps->hasAlt = true;
	return 0;
}

static __attribute__((noinline)) int SetMakerNoteLocationAccuracy(CameraMakerNoteParam *makerNote,
								  double accuracy)
{
	if (makerNote == NULL)
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
	if (accuracy < 0.0 || accuracy >= 2147483.0)
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
	makerNote->locationAccuracy.numerator = (uint32_t)(int)(accuracy * 1000.0);
	makerNote->locationAccuracy.denominator = 1000;
	makerNote->locationAccuracy.present = true;
	return 0;
}

int BuildExifMetadata(const CameraFrameInfo *frameInfo, const CameraLocationInfo *location,
		      const CameraPhotoMeta *meta, rtc::Tick localTick, ExifMetadata *exif)
{
	if (exif == NULL)
		return 0;
	int ret = InitExifDefaults(exif);

	if (ret != 0)
		return ret;
	SetExifDateTime(exif, localTick);
	if (meta != NULL) {
		if (!meta->make.empty()) {
			exif->make = meta->make;
			exif->hasMake = true;
		}
		if (!meta->model.empty()) {
			exif->model = meta->model;
			exif->hasModel = true;
		}
		if (!meta->software.empty()) {
			exif->software = meta->software;
			exif->hasSoftware = true;
		}
		if (meta->isSelfie) {
			exif->customRendered = 1;
			exif->hasCustomRendered = true;
		}
	}
	if (location != NULL) {
		exif->orientation = (uint16_t)location->exifOrientation;
		exif->hasOrientation = true;
	}
	if (frameInfo != NULL) {
		exif->pixelXDim = (uint32_t)frameInfo->cropWidth;
		exif->hasPixelXDim = true;
		exif->pixelYDim = (uint32_t)frameInfo->cropHeight;
		exif->hasPixelYDim = true;
	}
	if (exif->makerNote != NULL) {
		ret = InitMakerNoteDefaults(exif->makerNote);
		if (ret != 0)
			return ret;
		if (frameInfo != NULL) {
			const char *camTag = NULL;

			if (frameInfo->deviceId == CAMERA_CORE_DEVICE_FRONT)
				camTag = "1";
			else if (frameInfo->deviceId == CAMERA_CORE_DEVICE_REAR)
				camTag = "2";
			if (camTag != NULL) {
				exif->makerNote->comment.value = camTag;
				exif->makerNote->comment.present = true;
			}
		}
	}
	if (exif->gps != NULL && location != NULL) {
		bool hasCoords = false;
		bool hasAlt = false;
		bool anyGps = false;

		if (location->latitude > -9998.0 && location->longitude > -9998.0 &&
		    SetExifGpsPosition(exif->gps, location->latitude, location->longitude,
				       "WGS-84") == 0) {
			hasCoords = true;
			anyGps = true;
			if (exif->makerNote != NULL && location->horizontalAccuracy > -9998.0f)
				SetMakerNoteLocationAccuracy(exif->makerNote,
							     (double)location->horizontalAccuracy);
		}
		if (location->altitude > -9998.0 &&
		    SetExifGpsAltitude(exif->gps, location->altitude) == 0) {
			hasAlt = true;
			anyGps = true;
		}
		if (hasCoords) {
			exif->gps->measureMode = hasAlt ? "3" : "2";
			exif->gps->hasMeasureMode = true;
		}
		if ((location->heading > -9998.0f &&
		     SetExifGpsDirection(exif->gps, (double)location->heading, "T") == 0) ||
		    anyGps) {
			if (location->utcTimestamp != 0)
				SetExifGpsTimestamp(exif->gps, location->utcTimestamp);
			exif->gps->version[0] = 2;
			exif->gps->version[1] = 2;
			exif->gps->version[2] = 0;
			exif->gps->version[3] = 0;
			exif->gps->hasVersion = true;
		}
	}
	return 0;
}

static int BuildExifApp1Segment(ExifApp1Writer &writer, const ExifMetadata *exif,
				uint32_t thumbSize, const void *makerNotePtr,
				uint32_t makerNoteSize, void **outPtr, uint32_t *outLen)
{
	uint16_t interopCount =
		(uint16_t)((exif->hasInteropIndex ? 1 : 0) + (exif->hasInteropVersion ? 1 : 0));
	uint16_t exifCount =
		(uint16_t)((exif->hasExifVersion ? 1 : 0) + (exif->hasDateTimeOriginal ? 1 : 0) +
			   (exif->hasDateTimeDigitized ? 1 : 0) +
			   (exif->hasComponentsConfig ? 1 : 0) + (exif->hasFlash ? 1 : 0) +
			   (makerNotePtr != NULL && makerNoteSize != 0 ? 1 : 0) +
			   (exif->hasFlashpixVersion ? 1 : 0) + (exif->hasColorSpace ? 1 : 0) +
			   (exif->hasPixelXDim ? 1 : 0) + (exif->hasPixelYDim ? 1 : 0) +
			   (interopCount != 0 ? 1 : 0) + (exif->hasCustomRendered ? 1 : 0) +
			   (exif->hasExposureMode ? 1 : 0) + (exif->hasWhiteBalance ? 1 : 0) +
			   (exif->hasSceneCaptureType ? 1 : 0));
	uint16_t gpsCount = 0;

	if (exif->gps != NULL) {
		gpsCount = (uint16_t)((exif->gps->hasVersion ? 1 : 0) +
				      (exif->gps->hasLatRef ? 1 : 0) +
				      (exif->gps->hasLat ? 1 : 0) +
				      (exif->gps->hasLonRef ? 1 : 0) +
				      (exif->gps->hasLon ? 1 : 0) +
				      (exif->gps->hasAltRef ? 1 : 0) +
				      (exif->gps->hasAlt ? 1 : 0) +
				      (exif->gps->hasTimeStamp ? 1 : 0) +
				      (exif->gps->hasMeasureMode ? 1 : 0) +
				      (exif->gps->hasImgDirectionRef ? 1 : 0) +
				      (exif->gps->hasImgDirection ? 1 : 0) +
				      (exif->gps->hasMapDatum ? 1 : 0) +
				      (exif->gps->hasDateStamp ? 1 : 0));
	}
	uint16_t ifd0Count =
		(uint16_t)((exif->hasMake ? 1 : 0) + (exif->hasModel ? 1 : 0) +
			   (exif->hasOrientation ? 1 : 0) + (exif->hasXRes ? 1 : 0) +
			   (exif->hasYRes ? 1 : 0) + (exif->hasResUnit ? 1 : 0) +
			   (exif->hasSoftware ? 1 : 0) + (exif->hasDateTime ? 1 : 0) +
			   (exif->hasYCbCrPositioning ? 1 : 0) + (exifCount != 0 ? 1 : 0) +
			   (gpsCount != 0 ? 1 : 0));
	uint16_t ifd1Count = 0;

	if (thumbSize != 0) {
		ifd1Count = (uint16_t)((exif->hasCompression ? 1 : 0) +
				       (exif->hasOrientation ? 1 : 0) + (exif->hasXRes ? 1 : 0) +
				       (exif->hasYRes ? 1 : 0) + (exif->hasResUnit ? 1 : 0) + 2);
	}

	uint32_t ifd0Patch = 0;
	uint32_t exifIfdPatch = 0;
	uint32_t gpsIfdPatch = 0;
	uint32_t interopIfdPatch = 0;
	uint32_t ifd1Patch = 0;

	int err = writer.BeginApp1();
	int step = writer.BeginTiff(&ifd0Patch);

	if ((uint32_t)step > (uint32_t)err)
		err = step;

	if (ifd0Count != 0) {
		writer.BeginIfd(ifd0Count, ifd0Patch);
		if (exif->hasMake)
			writer.WriteTag(271, 2, (uint32_t)exif->make.size() + 1,
					exif->make.c_str());
		if (exif->hasModel)
			writer.WriteTag(272, 2, (uint32_t)exif->model.size() + 1,
					exif->model.c_str());
		if (exif->hasOrientation)
			writer.WriteTag(274, 3, 1, &exif->orientation);
		if (exif->hasXRes)
			writer.WriteTag(282, 5, 1, &exif->xRes);
		if (exif->hasYRes)
			writer.WriteTag(283, 5, 1, &exif->yRes);
		if (exif->hasResUnit)
			writer.WriteTag(296, 3, 1, &exif->resUnit);
		if (exif->hasSoftware)
			writer.WriteTag(305, 2, (uint32_t)exif->software.size() + 1,
					exif->software.c_str());
		if (exif->hasDateTime)
			writer.WriteTag(306, 2, (uint32_t)exif->dateTime.size() + 1,
					exif->dateTime.c_str());
		if (exif->hasYCbCrPositioning)
			writer.WriteTag(531, 3, 1, &exif->yCbCrPositioning);
		if (exifCount != 0)
			writer.WriteDeferredOffsetTag(34665, 4, 1, &exifIfdPatch);
		if (gpsCount != 0)
			writer.WriteDeferredOffsetTag(34853, 4, 1, &gpsIfdPatch);
		writer.EndIfd(&ifd1Patch);
	}
	if (exifCount != 0) {
		writer.BeginIfd(exifCount, exifIfdPatch);
		if (exif->hasExifVersion)
			writer.WriteTag(36864, 7, 4, exif->exifVersion);
		if (exif->hasDateTimeOriginal)
			writer.WriteTag(36867, 2, (uint32_t)exif->dateTimeOriginal.size() + 1,
					exif->dateTimeOriginal.c_str());
		if (exif->hasDateTimeDigitized)
			writer.WriteTag(36868, 2, (uint32_t)exif->dateTimeDigitized.size() + 1,
					exif->dateTimeDigitized.c_str());
		if (exif->hasComponentsConfig)
			writer.WriteTag(37121, 7, 4, exif->componentsConfig);
		if (exif->hasFlash)
			writer.WriteTag(37385, 3, 1, &exif->flash);
		if (makerNotePtr != NULL && makerNoteSize != 0)
			writer.WriteTag(37500, 7, makerNoteSize, makerNotePtr);
		if (exif->hasFlashpixVersion)
			writer.WriteTag(40960, 7, 4, exif->flashpixVersion);
		if (exif->hasColorSpace)
			writer.WriteTag(40961, 3, 1, &exif->colorSpace);
		if (exif->hasPixelXDim)
			writer.WriteTag(40962, 4, 1, &exif->pixelXDim);
		if (exif->hasPixelYDim)
			writer.WriteTag(40963, 4, 1, &exif->pixelYDim);
		if (interopCount != 0)
			writer.WriteDeferredOffsetTag(40965, 4, 1, &interopIfdPatch);
		if (exif->hasCustomRendered)
			writer.WriteTag(41985, 3, 1, &exif->customRendered);
		if (exif->hasExposureMode)
			writer.WriteTag(41986, 3, 1, &exif->exposureMode);
		if (exif->hasWhiteBalance)
			writer.WriteTag(41987, 3, 1, &exif->whiteBalance);
		if (exif->hasSceneCaptureType)
			writer.WriteTag(41990, 3, 1, &exif->sceneCaptureType);
		writer.EndIfd(NULL);
	}
	if (gpsCount != 0 && exif->gps != NULL) {
		writer.BeginIfd(gpsCount, gpsIfdPatch);
		if (exif->gps->hasVersion)
			writer.WriteTag(0, 1, 4, exif->gps->version);
		if (exif->gps->hasLatRef)
			writer.WriteTag(1, 2, (uint32_t)exif->gps->latRef.size() + 1,
					exif->gps->latRef.c_str());
		if (exif->gps->hasLat)
			writer.WriteTag(2, 5, 3, exif->gps->lat);
		if (exif->gps->hasLonRef)
			writer.WriteTag(3, 2, (uint32_t)exif->gps->lonRef.size() + 1,
					exif->gps->lonRef.c_str());
		if (exif->gps->hasLon)
			writer.WriteTag(4, 5, 3, exif->gps->lon);
		if (exif->gps->hasAltRef)
			writer.WriteTag(5, 1, 1, &exif->gps->altRef);
		if (exif->gps->hasAlt)
			writer.WriteTag(6, 5, 1, &exif->gps->alt);
		if (exif->gps->hasTimeStamp)
			writer.WriteTag(7, 5, 3, exif->gps->timeStamp);
		if (exif->gps->hasMeasureMode)
			writer.WriteTag(10, 2, (uint32_t)exif->gps->measureMode.size() + 1,
					exif->gps->measureMode.c_str());
		if (exif->gps->hasImgDirectionRef)
			writer.WriteTag(16, 2, (uint32_t)exif->gps->imgDirectionRef.size() + 1,
					exif->gps->imgDirectionRef.c_str());
		if (exif->gps->hasImgDirection)
			writer.WriteTag(17, 5, 1, &exif->gps->imgDirection);
		if (exif->gps->hasMapDatum)
			writer.WriteTag(18, 2, (uint32_t)exif->gps->mapDatum.size() + 1,
					exif->gps->mapDatum.c_str());
		if (exif->gps->hasDateStamp)
			writer.WriteTag(29, 2, (uint32_t)exif->gps->dateStamp.size() + 1,
					exif->gps->dateStamp.c_str());
		writer.EndIfd(NULL);
	}
	if (interopCount != 0) {
		writer.BeginIfd(interopCount, interopIfdPatch);
		if (exif->hasInteropIndex)
			writer.WriteTag(1, 2, (uint32_t)exif->interopIndex.size() + 1,
					exif->interopIndex.c_str());
		if (exif->hasInteropVersion)
			writer.WriteTag(2, 7, 4, exif->interopVersion);
		writer.EndIfd(NULL);
	}
	if (ifd1Count != 0) {
		uint32_t thumbOffsetPatch = 0;

		writer.BeginIfd(ifd1Count, ifd1Patch);
		if (exif->hasCompression)
			writer.WriteTag(259, 3, 1, &exif->compression);
		if (exif->hasOrientation)
			writer.WriteTag(274, 3, 1, &exif->orientation);
		if (exif->hasXRes)
			writer.WriteTag(282, 5, 1, &exif->xRes);
		if (exif->hasYRes)
			writer.WriteTag(283, 5, 1, &exif->yRes);
		if (exif->hasResUnit)
			writer.WriteTag(296, 3, 1, &exif->resUnit);
		writer.WriteDeferredOffsetTag(513, 4, 1, &thumbOffsetPatch);
		writer.WriteTag(514, 4, 1, &thumbSize);
		writer.PatchExternalPayload(thumbSize, thumbOffsetPatch);
		writer.EndIfd(NULL);
	}
	return writer.EndApp1(outPtr, outLen);
}

/* Pixel source abstraction for RGBA/RGB/YUV420 reading and overlay compositing */
struct PixelDimensions {
	uint32_t width;
	uint32_t height;
};

static inline uint8_t ClampByte(int val)
{
	if (val < 0)
		return 0;
	if (val > 255)
		return 255;
	return (uint8_t)val;
}

static __attribute__((noinline)) uint32_t ConvertYuvToRgbPixel(uint32_t yuva)
{
	double yVal = (double)(uint8_t)(yuva & 0xFFU);
	int uOff = (int)(uint8_t)((yuva >> 8) & 0xFFU) - 128;
	double vOff = (double)((int)(uint8_t)((yuva >> 16) & 0xFFU) - 128);
	int rVal = (int)(yVal + vOff * 1.402);
	int gVal = (int)(yVal - (double)uOff * 0.344 - vOff * 0.714);
	int bVal = (int)(yVal + (double)uOff * 1.772);
	uint8_t r = (rVal > 254) ? 0xFFU : ((rVal > 0) ? (uint8_t)rVal : 0U);
	uint8_t g = (gVal > 254) ? 0xFFU : ((gVal > 0) ? (uint8_t)gVal : 0U);
	uint8_t b = (bVal > 254) ? 0xFFU : ((bVal > 0) ? (uint8_t)bVal : 0U);

	return (uint32_t)r | ((uint32_t)g << 8) | ((uint32_t)b << 16) | (yuva & 0xFF000000U);
}

static __attribute__((noinline)) uint32_t ConvertRgbToYuvPixel(uint32_t rgba)
{
	int r = (int)(rgba & 0xFFU);
	int g = (int)((rgba >> 8) & 0xFFU);
	int b = (int)((rgba >> 16) & 0xFFU);
	int y = (77 * r + 150 * g + 29 * b + 128) >> 8;
	int cb = ((-43 * r - 85 * g + 128 * b + 128) >> 8) + 128;
	int cr = ((128 * r - 107 * g - 21 * b + 128) >> 8) + 128;

	return (uint32_t)ClampByte(y) | ((uint32_t)ClampByte(cb) << 8) |
	       ((uint32_t)ClampByte(cr) << 16) | (rgba & 0xFF000000U);
}

class PicturePixelSource {
public:
	PicturePixelSource()
		: m_initialized(false), m_width(0), m_height(0), m_colorSpace(0)
	{
	}
	virtual ~PicturePixelSource() {}
	virtual void Close(bool destroyChildren)
	{
		(void)destroyChildren;
		m_initialized = false;
		m_width = 0;
		m_height = 0;
	}
	virtual bool IsInitialized() const { return m_initialized; }
	virtual PixelDimensions GetDimensions() const
	{
		PixelDimensions dim;

		dim.width = m_width;
		dim.height = m_height;
		return dim;
	}
	virtual int GetColorSpace() const { return m_colorSpace; }
	virtual uint32_t ReadPixel(uint32_t x, uint32_t y) const = 0;

protected:
	int InitBase(uint32_t width, uint32_t height, int colorSpace)
	{
		if (width == 0 || height == 0)
			return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
		m_width = width;
		m_height = height;
		m_colorSpace = colorSpace;
		m_initialized = true;
		return 0;
	}

	bool m_initialized;
	uint32_t m_width;
	uint32_t m_height;
	int m_colorSpace;
};

class RgbPixelSourceBase : public PicturePixelSource {
public:
	RgbPixelSourceBase()
		: m_pixels(NULL), m_channelOrder(0), m_bytesPerPixel(1), m_hasAlpha(0),
		  m_alphaOffset(0), m_blueOffset(0), m_greenOffset(0), m_redOffset(0),
		  m_fullWidth(0), m_fullHeight(0), m_pitch(0), m_imageBytes(0), m_cropX(0),
		  m_cropY(0)
	{
	}
	virtual ~RgbPixelSourceBase() {}

	int InitRgb(const RawImagePlane &plane, int outputColorSpace)
	{
		if (plane.pixels == NULL)
			return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
		uint32_t outW = (plane.cropW != 0 && plane.cropH != 0) ? plane.cropW : plane.width;
		uint32_t outH = (plane.cropW != 0 && plane.cropH != 0) ? plane.cropH : plane.height;
		int ret = InitBase(outW, outH, outputColorSpace);

		if (ret != 0)
			return ret;
		uint32_t bpp = 1;
		uint32_t hasAlpha = 0;
		uint32_t alphaOff = 3;
		uint32_t blueOff = 2;
		uint32_t greenOff = 0;
		uint32_t redOff = 0;

		switch (plane.pixelFormat) {
		case 0x19: /* RGB888 */
			bpp = 3;
			greenOff = 1;
			alphaOff = 0;
			redOff = 0;
			blueOff = 2;
			break;
		case 0x1A: /* BGR888 */
			bpp = 3;
			greenOff = 1;
			alphaOff = 0;
			redOff = 2;
			blueOff = 0;
			break;
		case 3:
		case 4: /* RGBA8888 */
			bpp = 4;
			hasAlpha = 1;
			redOff = 0;
			greenOff = 1;
			blueOff = 2;
			alphaOff = 3;
			break;
		case 5:
		case 6: /* BGRA8888 */
			bpp = 4;
			hasAlpha = 1;
			redOff = 2;
			greenOff = 1;
			blueOff = 0;
			alphaOff = 3;
			break;
		default:
			Close(false);
			return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
		}
		m_pixels = plane.pixels;
		m_channelOrder = plane.pixelFormat;
		m_bytesPerPixel = bpp;
		m_hasAlpha = hasAlpha;
		m_alphaOffset = alphaOff;
		m_blueOffset = blueOff;
		m_greenOffset = greenOff;
		m_redOffset = redOff;
		m_fullWidth = plane.width;
		m_fullHeight = plane.height;
		m_pitch = plane.pitch;
		m_imageBytes = plane.pitch * plane.height;
		m_cropX = plane.cropX;
		m_cropY = plane.cropY;
		if (bpp * plane.width > plane.pitch) {
			Close(false);
			return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
		}
		return 0;
	}

protected:
	uint32_t ReadRawRgba(uint32_t x, uint32_t y) const
	{
		uint32_t sx = m_cropX + x;
		uint32_t sy = m_cropY + y;

		if (sx >= m_fullWidth)
			sx = m_fullWidth - 1U;
		if (sy >= m_fullHeight)
			sy = m_fullHeight - 1U;
		const uint8_t *px = m_pixels + sy * m_pitch + sx * m_bytesPerPixel;
		uint32_t alpha = m_hasAlpha ? (uint32_t)px[m_alphaOffset] : 0xFFU;

		return (uint32_t)px[m_redOffset] | ((uint32_t)px[m_greenOffset] << 8) |
		       ((uint32_t)px[m_blueOffset] << 16) | (alpha << 24);
	}

	const uint8_t *m_pixels;
	int m_channelOrder;
	uint32_t m_bytesPerPixel;
	uint32_t m_hasAlpha;
	uint32_t m_alphaOffset;
	uint32_t m_blueOffset;
	uint32_t m_greenOffset;
	uint32_t m_redOffset;
	uint32_t m_fullWidth;
	uint32_t m_fullHeight;
	uint32_t m_pitch;
	uint32_t m_imageBytes;
	uint32_t m_cropX;
	uint32_t m_cropY;
};

class RgbToRgbaPixelSource : public RgbPixelSourceBase {
public:
	virtual ~RgbToRgbaPixelSource() {}
	__attribute__((noinline)) int Init(const RawImagePlane &plane)
	{
		return InitRgb(plane, 2);
	}
	virtual uint32_t ReadPixel(uint32_t x, uint32_t y) const { return ReadRawRgba(x, y); }
};

class RgbToYuvPixelSource : public RgbPixelSourceBase {
public:
	virtual ~RgbToYuvPixelSource() {}
	__attribute__((noinline)) int Init(const RawImagePlane &plane)
	{
		return InitRgb(plane, 1);
	}
	virtual uint32_t ReadPixel(uint32_t x, uint32_t y) const
	{
		return ConvertRgbToYuvPixel(ReadRawRgba(x, y));
	}
};

class YuvPixelSourceBase : public PicturePixelSource {
public:
	YuvPixelSourceBase()
		: m_yPlane(NULL), m_uPlane(NULL), m_vPlane(NULL), m_fullWidth(0), m_fullHeight(0),
		  m_yPitch(0), m_uvPitch(0), m_cropX(0), m_cropY(0), m_yuvStandard(0)
	{
	}
	virtual ~YuvPixelSourceBase() {}

	int InitYuv(const RawImagePlane &plane, int outputColorSpace)
	{
		if (plane.pixels == NULL || (plane.height & 1U) != 0 || plane.yuvStandard >= 2)
			return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
		uint32_t outW = (plane.cropW != 0 && plane.cropH != 0) ? plane.cropW : plane.width;
		uint32_t outH = (plane.cropW != 0 && plane.cropH != 0) ? plane.cropH : plane.height;
		int ret = InitBase(outW, outH, outputColorSpace);

		if (ret != 0)
			return ret;
		uint32_t ySize = plane.pitch * plane.height;
		uint32_t uvPitch = plane.pitch >> 1;
		uint32_t uvSize = uvPitch * (plane.height >> 1);

		m_yPlane = plane.pixels;
		m_uPlane = plane.pixels + ySize;
		m_vPlane = m_uPlane + uvSize;
		m_fullWidth = plane.width;
		m_fullHeight = plane.height;
		m_yPitch = plane.pitch;
		m_uvPitch = uvPitch;
		m_cropX = plane.cropX;
		m_cropY = plane.cropY;
		m_yuvStandard = plane.yuvStandard;
		if (plane.width > plane.pitch) {
			Close(false);
			return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
		}
		return 0;
	}

protected:
	uint32_t ReadRawYuva(uint32_t x, uint32_t y) const
	{
		uint32_t sx = m_cropX + x;
		uint32_t sy = m_cropY + y;

		if (sx >= m_fullWidth)
			sx = m_fullWidth - 1U;
		if (sy >= m_fullHeight)
			sy = m_fullHeight - 1U;
		uint32_t yVal = m_yPlane[sy * m_yPitch + sx];
		uint32_t uvIdx = (sy >> 1) * m_uvPitch + (sx >> 1);
		uint32_t uVal = m_uPlane[uvIdx];
		uint32_t vVal = m_vPlane[uvIdx];

		return yVal | (uVal << 8) | (vVal << 16) | 0xFF000000U;
	}

	const uint8_t *m_yPlane;
	const uint8_t *m_uPlane;
	const uint8_t *m_vPlane;
	uint32_t m_fullWidth;
	uint32_t m_fullHeight;
	uint32_t m_yPitch;
	uint32_t m_uvPitch;
	uint32_t m_cropX;
	uint32_t m_cropY;
	int m_yuvStandard;
};

class YuvToRgbaPixelSource : public YuvPixelSourceBase {
public:
	virtual ~YuvToRgbaPixelSource() {}
	__attribute__((noinline)) int Init(const RawImagePlane &plane)
	{
		return InitYuv(plane, 2);
	}
	virtual uint32_t ReadPixel(uint32_t x, uint32_t y) const
	{
		return ConvertYuvToRgbPixel(ReadRawYuva(x, y));
	}
};

class YuvToYuvPixelSource : public YuvPixelSourceBase {
public:
	virtual ~YuvToYuvPixelSource() {}
	__attribute__((noinline)) int Init(const RawImagePlane &plane)
	{
		return InitYuv(plane, 1);
	}
	virtual uint32_t ReadPixel(uint32_t x, uint32_t y) const { return ReadRawYuva(x, y); }
};

class CompositePixelSource : public PicturePixelSource {
public:
	CompositePixelSource()
		: m_base(NULL), m_overlay(NULL), m_offsetX(0), m_offsetY(0), m_overlayAlpha(0xFF)
	{
	}
	virtual ~CompositePixelSource() {}

	virtual void Close(bool destroyChildren)
	{
		if (destroyChildren) {
			if (m_base != NULL) {
				m_base->Close(true);
				delete m_base;
				m_base = NULL;
			}
			if (m_overlay != NULL) {
				m_overlay->Close(true);
				delete m_overlay;
				m_overlay = NULL;
			}
		}
		PicturePixelSource::Close(destroyChildren);
	}

	__attribute__((noinline)) int Init(PicturePixelSource *base, PicturePixelSource *overlay,
					   uint8_t overlayAlpha)
	{
		if (base == NULL || !base->IsInitialized() || overlay == NULL ||
		    !overlay->IsInitialized() || base->GetColorSpace() != overlay->GetColorSpace())
			return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
		PixelDimensions baseDim = base->GetDimensions();
		int ret = InitBase(baseDim.width, baseDim.height, base->GetColorSpace());

		if (ret != 0)
			return ret;
		PixelDimensions ovDim = overlay->GetDimensions();

		m_base = base;
		m_overlay = overlay;
		m_overlayAlpha = overlayAlpha;
		m_offsetX = ((int)baseDim.width - (int)ovDim.width) / 2;
		m_offsetY = ((int)baseDim.height - (int)ovDim.height) / 2;
		return 0;
	}

	virtual uint32_t ReadPixel(uint32_t x, uint32_t y) const
	{
		uint32_t basePx = m_base->ReadPixel(x, y);

		if (m_overlay == NULL || m_overlayAlpha == 0)
			return basePx;
		PixelDimensions ovDim = m_overlay->GetDimensions();
		int ox = (int)x - m_offsetX;
		int oy = (int)y - m_offsetY;

		if (ox < 0 || oy < 0 || (uint32_t)ox >= ovDim.width || (uint32_t)oy >= ovDim.height)
			return basePx;
		uint32_t ovPx = m_overlay->ReadPixel((uint32_t)ox, (uint32_t)oy);
		uint32_t alpha = (((ovPx >> 24) & 0xFFU) * m_overlayAlpha) / 255U;
		uint32_t invAlpha = 255U - alpha;
		uint32_t chanR = (((ovPx & 0xFFU) * alpha) + ((basePx & 0xFFU) * invAlpha)) / 255U;
		uint32_t chanG =
			((((ovPx >> 8) & 0xFFU) * alpha) + (((basePx >> 8) & 0xFFU) * invAlpha)) /
			255U;
		uint32_t chanB = ((((ovPx >> 16) & 0xFFU) * alpha) +
				  (((basePx >> 16) & 0xFFU) * invAlpha)) /
				 255U;

		return (chanR & 0xFFU) | ((chanG & 0xFFU) << 8) | ((chanB & 0xFFU) << 16) |
		       0xFF000000U;
	}

private:
	PicturePixelSource *m_base;
	PicturePixelSource *m_overlay;
	int m_offsetX;
	int m_offsetY;
	uint8_t m_overlayAlpha;
};

static __attribute__((noinline)) int CreateSinglePixelSource(const RawImagePlane *plane,
							     int targetColorSpace,
							     PicturePixelSource **outSource)
{
	if (plane == NULL || plane->pixels == NULL || plane->width == 0 || plane->height == 0 ||
	    outSource == NULL)
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
	uint32_t bpp = 0;
	int srcKind = 0;

	switch (plane->pixelFormat) {
	case 3:
	case 4:
	case 5:
	case 6:
		bpp = 4;
		srcKind = 2;
		break;
	case 0x19:
	case 0x1A:
		bpp = 3;
		srcKind = 2;
		break;
	case 0x1C:
		bpp = 1;
		srcKind = 1;
		if ((plane->height & 1U) != 0 || plane->yuvStandard >= 2)
			return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
		break;
	default:
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
	}
	if (bpp * plane->width > plane->pitch)
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;

	int ret = 0;

	*outSource = NULL;
	if (srcKind == 2) {
		if (targetColorSpace == 2) {
			RgbToRgbaPixelSource *src = new (GetWorkHeap()) RgbToRgbaPixelSource();

			if (src != NULL) {
				ret = src->Init(*plane);
				*outSource = src;
			}
		} else if (targetColorSpace == 1) {
			RgbToYuvPixelSource *src = new (GetWorkHeap()) RgbToYuvPixelSource();

			if (src != NULL) {
				ret = src->Init(*plane);
				*outSource = src;
			}
		} else {
			ret = PIC_CREATOR_ERROR_INVALID_ARGUMENT;
		}
	} else {
		if (targetColorSpace == 2) {
			YuvToRgbaPixelSource *src = new (GetWorkHeap()) YuvToRgbaPixelSource();

			if (src != NULL) {
				ret = src->Init(*plane);
				*outSource = src;
			}
		} else if (targetColorSpace == 1) {
			YuvToYuvPixelSource *src = new (GetWorkHeap()) YuvToYuvPixelSource();

			if (src != NULL) {
				ret = src->Init(*plane);
				*outSource = src;
			}
		} else {
			ret = PIC_CREATOR_ERROR_INVALID_ARGUMENT;
		}
	}
	if (ret != 0) {
		if (*outSource != NULL) {
			(*outSource)->Close(false);
			delete *outSource;
			*outSource = NULL;
		}
	} else if (*outSource == NULL) {
		ret = PIC_CREATOR_ERROR_OUT_OF_MEMORY;
	}
	return ret;
}

static __attribute__((noinline)) int CreateCompositePixelSource(const RawImagePlane *base,
								const RawImagePlane *overlay,
								uint8_t overlayAlpha,
								int targetColorSpace,
								PicturePixelSource **outSource)
{
	if (outSource == NULL)
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
	*outSource = NULL;
	PicturePixelSource *baseSrc = NULL;
	PicturePixelSource *ovSrc = NULL;
	CompositePixelSource *compSrc = NULL;
	int ret = CreateSinglePixelSource(base, targetColorSpace, &baseSrc);

	if (ret != 0 || baseSrc == NULL || !baseSrc->IsInitialized()) {
		ret = (ret == PIC_CREATOR_ERROR_OUT_OF_MEMORY) ? PIC_CREATOR_ERROR_OUT_OF_MEMORY
							       : PIC_CREATOR_ERROR_GENERIC;
	} else if (overlay == NULL || overlayAlpha == 0) {
		*outSource = baseSrc;
		return 0;
	} else {
		int ovRet = CreateSinglePixelSource(overlay, targetColorSpace, &ovSrc);

		if (ovRet != 0 || ovSrc == NULL || !ovSrc->IsInitialized()) {
			ret = (ovRet == PIC_CREATOR_ERROR_OUT_OF_MEMORY)
				      ? PIC_CREATOR_ERROR_OUT_OF_MEMORY
				      : PIC_CREATOR_ERROR_GENERIC;
		} else {
			compSrc = new (GetWorkHeap()) CompositePixelSource();
			if (compSrc == NULL) {
				ret = PIC_CREATOR_ERROR_OUT_OF_MEMORY;
			} else {
				int initRet = compSrc->Init(baseSrc, ovSrc, overlayAlpha);

				if (initRet == 0) {
					*outSource = compSrc;
					return 0;
				}
				ret = (initRet == PIC_CREATOR_ERROR_OUT_OF_MEMORY)
					      ? PIC_CREATOR_ERROR_OUT_OF_MEMORY
					      : PIC_CREATOR_ERROR_GENERIC;
			}
		}
	}
	if (baseSrc != NULL) {
		baseSrc->Close(false);
		delete baseSrc;
	}
	if (ovSrc != NULL) {
		ovSrc->Close(false);
		delete ovSrc;
	}
	if (compSrc != NULL) {
		compSrc->Close(false);
		delete compSrc;
	}
	return ret;
}

static int FindJpegDqtOffset(const uint8_t *buf, int len)
{
	if (buf == NULL || len < 2 || buf[0] != 0xFF || buf[1] != 0xD8)
		return -1;
	int pos = 2;

	while (pos + 4 <= len) {
		if (buf[pos] == 0xFF) {
			uint8_t marker = buf[pos + 1];

			if (marker == 0xDB)
				return pos;
			if (marker != 0x00 && marker != 0xFF) {
				int segLen = ((int)buf[pos + 2] << 8) | buf[pos + 3];

				pos += segLen + 2;
				continue;
			}
		}
		++pos;
	}
	return -1;
}

/* Encode an image (scaled or native) to JPEG via SceJpegEncArm MCU-by-MCU */
static int EncodeJpegStream(PicturePixelSource *pixelSrc, uint32_t outW, uint32_t outH, int mcuMode,
			    uint8_t compRatio, bool omitSoi, PictureOutputStream *outStream,
			    const EncodeCancelHook *cancelHook)
{
	if (pixelSrc == NULL || !pixelSrc->IsInitialized() || outStream == NULL ||
	    !outStream->IsOpen())
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
	uint32_t mcuH = (mcuMode == 2) ? 8U : 16U;
	uint32_t uvDivY = (mcuMode == 2) ? 1U : 2U;
	uint32_t uvH = (mcuH + uvDivY - 1U) / uvDivY;
	uint32_t uvRowBytes = 8U;
	uint32_t ySize = 16U * mcuH;
	uint32_t uvSize = uvRowBytes * uvH;
	uint8_t *mcuBuf = (uint8_t *)ScePafStdc_3CF19248(ySize + 2U * uvSize, GetWorkHeap());

	if (mcuBuf == NULL)
		return PIC_CREATOR_ERROR_OUT_OF_MEMORY;
	uint8_t *jpegChunk = (uint8_t *)ScePafStdc_3CF19248(1024, GetWorkHeap());

	if (jpegChunk == NULL) {
		operator delete(mcuBuf);
		return PIC_CREATOR_ERROR_OUT_OF_MEMORY;
	}
	int ctxSize = sceJpegArmEncoderGetContextSize();
	void *encCtx = (ctxSize > 0) ? ScePafStdc_3CF19248((size_t)ctxSize, GetWorkHeap()) : NULL;

	if (encCtx == NULL) {
		operator delete(jpegChunk);
		operator delete(mcuBuf);
		return PIC_CREATOR_ERROR_OUT_OF_MEMORY;
	}

	uint32_t alignedW = (outW + 15U) & ~15U;
	uint32_t alignedH = (outH + mcuH - 1U) & ~(mcuH - 1U);
	int pixelFmt = (mcuMode == 3) ? SCE_JPEGENC_PIXEL_YCBCR420 : SCE_JPEGENC_PIXEL_YCBCR422;
	int ret = sceJpegArmEncoderInit(encCtx, (int)alignedW, (int)alignedH, pixelFmt, NULL, 0);

	if (ret == 0) {
		if (alignedW != outW || alignedH != outH)
			ret = sceJpegArmEncoderSetValidRegion(encCtx, (uint16_t)outW,
							      (uint16_t)outH);
		if (ret == 0)
			ret = sceJpegArmEncoderSetCompressionRatio(encCtx, compRatio);
		if (ret == 0 && !omitSoi) {
			static const uint8_t soi[2] = { 0xFF, 0xD8 };

			ret = outStream->Write(soi, 2);
		}
		if (ret == 0) {
			uint8_t *yPlane = mcuBuf;
			uint8_t *cbPlane = mcuBuf + ySize;
			uint8_t *crPlane = cbPlane + uvSize;
			int headerSize = 0;

			sce_paf_memset(mcuBuf, 0, ySize + 2U * uvSize);
			ret = SceJpegEncArm_4EE1BAED(encCtx, yPlane, cbPlane, crPlane, 2,
						     jpegChunk, 1024, &headerSize);
			if (ret >= 0) {
				int dqtOff = FindJpegDqtOffset(jpegChunk, headerSize);

				if (dqtOff < 0) {
					ret = PIC_CREATOR_ERROR_GENERIC;
				} else {
					ret = outStream->Write(jpegChunk + dqtOff,
							       (SceSize)(headerSize - dqtOff));
				}
			}
			PixelDimensions srcDim = pixelSrc->GetDimensions();

			for (uint32_t my = 0; ret == 0 && my < alignedH; my += mcuH) {
				for (uint32_t mx = 0; ret == 0 && mx < alignedW; mx += 16U) {
					if (IsEncodeCanceled(cancelHook)) {
						ret = PIC_CREATOR_ERROR_CANCELED;
						break;
					}
					for (uint32_t row = 0; row < mcuH; ++row) {
						uint32_t py = (my + row < outH) ? (my + row)
										: (outH - 1U);
						uint32_t sy = (py * srcDim.height) / outH;

						for (uint32_t col = 0; col < 16U; ++col) {
							uint32_t px = (mx + col < outW)
									      ? (mx + col)
									      : (outW - 1U);
							uint32_t sx = (px * srcDim.width) / outW;
							uint32_t yuva = pixelSrc->ReadPixel(sx, sy);

							yPlane[row * 16U + col] =
								(uint8_t)(yuva & 0xFFU);
							if ((col & 1U) == 0 &&
							    (uvDivY == 1U || (row & 1U) == 0)) {
								uint32_t uIdx =
									(row / uvDivY) * 8U +
									(col >> 1);

								cbPlane[uIdx] =
									(uint8_t)((yuva >> 8) &
										  0xFFU);
								crPlane[uIdx] =
									(uint8_t)((yuva >> 16) &
										  0xFFU);
							}
						}
					}
					int chunkLen = 0;
					int encStatus = SceJpegEncArm_4EE1BAED(
						encCtx, yPlane, cbPlane, crPlane, 3, jpegChunk,
						1024, &chunkLen);

					if (encStatus < 0) {
						ret = encStatus;
						break;
					}
					ret = outStream->Write(jpegChunk, (SceSize)chunkLen);
					if (ret != 0 || encStatus > 0)
						break;
				}
			}
			if (ret == 0)
				ret = (int)outStream->GetWrittenSize();
		}
		sceJpegArmEncoderEnd(encCtx);
	}
	operator delete(encCtx);
	operator delete(jpegChunk);
	operator delete(mcuBuf);
	return ret;
}

struct JpegEncodeParam {
	const RawImagePlane *baseImage;
	const RawImagePlane *overlayImage;
	uint8_t overlayAlpha;
	const ExifMetadata *exif;
	uint8_t compRatio;
	PictureOutputStream *outStream;
	const char *thumbTempPath;
	uint32_t thumbOpenFlags;
	const EncodeCancelHook *cancelHook;
	float scaleX;
	float scaleY;
};

static __attribute__((noinline)) int EncodeJpegWithExif(const JpegEncodeParam *param)
{
	if (param == NULL || param->outStream == NULL || !param->outStream->IsOpen())
		return PIC_CREATOR_ERROR_GENERIC;
	PicturePixelSource *pixelSrc = NULL;
	int srcRet = CreateCompositePixelSource(param->baseImage, param->overlayImage,
						param->overlayAlpha, 1, &pixelSrc);

	if (srcRet != 0 || pixelSrc == NULL || !pixelSrc->IsInitialized()) {
		if (pixelSrc != NULL) {
			pixelSrc->Close(true);
			delete pixelSrc;
		}
		return (srcRet < 0) ? srcRet : PIC_CREATOR_ERROR_GENERIC;
	}
	PictureOutputStream *thumbStream = NULL;
	uint8_t *thumbBuf = NULL;
	int ret = 0;

	if (param->thumbTempPath != NULL) {
		FileOutputStream *tmpFile = new (GetWorkHeap()) FileOutputStream(1024);

		if (tmpFile == NULL) {
			pixelSrc->Close(true);
			delete pixelSrc;
			return PIC_CREATOR_ERROR_OUT_OF_MEMORY;
		}
		thumbStream = tmpFile;
		ret = tmpFile->Open(param->thumbTempPath, param->thumbOpenFlags);
	} else {
		uint32_t thumbBufSize = 39424U;

		thumbBuf = (uint8_t *)ScePafStdc_3CF19248(thumbBufSize, GetWorkHeap());
		if (thumbBuf == NULL) {
			pixelSrc->Close(true);
			delete pixelSrc;
			return PIC_CREATOR_ERROR_OUT_OF_MEMORY;
		}
		MemoryOutputStream *tmpMem = new (GetWorkHeap()) MemoryOutputStream();

		if (tmpMem == NULL) {
			operator delete(thumbBuf);
			pixelSrc->Close(true);
			delete pixelSrc;
			return PIC_CREATOR_ERROR_OUT_OF_MEMORY;
		}
		thumbStream = tmpMem;
		ret = tmpMem->Open(thumbBuf, thumbBufSize);
	}

	if (ret == 0) {
		static const uint8_t thumbRatios[6] = { 8, 32, 64, 128, 192, 255 };
		int thumbRes = PIC_CREATOR_ERROR_GENERIC;

		for (int i = 0; i < 6; ++i) {
			ret = thumbStream->Rewind();
			if (ret != 0)
				break;
			thumbRes = EncodeJpegStream(pixelSrc, 160, 120, 2, thumbRatios[i], false,
						    thumbStream, param->cancelHook);
			if (thumbRes > 0)
				break;
		}
		if (ret == 0 && thumbRes <= 0)
			ret = (thumbRes < 0) ? thumbRes : PIC_CREATOR_ERROR_GENERIC;
		if (ret == 0)
			ret = thumbStream->Flush();
		if (ret == 0 && IsEncodeCanceled(param->cancelHook))
			ret = PIC_CREATOR_ERROR_CANCELED;
		if (ret == 0) {
			static const uint8_t soi[2] = { 0xFF, 0xD8 };

			ret = param->outStream->Write(soi, 2);
		}
		if (ret == 0 && param->exif != NULL) {
			MakerNoteWriter makerWriter;
			ExifApp1Writer exifWriter;
			void *makerPtr = NULL;
			uint32_t makerLen = 0;

			if (param->exif->makerNote != NULL) {
				int mnRet = makerWriter.BuildFromParam(param->exif->makerNote,
								       &makerPtr, &makerLen);

				if (mnRet < 0)
					ret = (mnRet == (int)0x8000000C)
						      ? PIC_CREATOR_ERROR_OUT_OF_MEMORY
						      : PIC_CREATOR_ERROR_GENERIC;
			}
			if (ret == 0) {
				void *app1Ptr = NULL;
				uint32_t app1Len = 0;
				int app1Ret = BuildExifApp1Segment(
					exifWriter, param->exif, thumbStream->GetWrittenSize(),
					makerPtr, makerLen, &app1Ptr, &app1Len);

				if (app1Ret < 0) {
					ret = (app1Ret == (int)0x8000000C)
						      ? PIC_CREATOR_ERROR_OUT_OF_MEMORY
						      : PIC_CREATOR_ERROR_GENERIC;
				} else {
					ret = param->outStream->Write(app1Ptr, app1Len);
					if (ret == 0) {
						if (!param->outStream->IsOpen())
							ret = PIC_CREATOR_ERROR_INVALID_STATE;
						else if (!thumbStream->IsOpen())
							ret = PIC_CREATOR_ERROR_INVALID_ARGUMENT;
						else
							ret = thumbStream->CopyTo(param->outStream);
					}
				}
			}
		}
		if (ret == 0 && IsEncodeCanceled(param->cancelHook))
			ret = PIC_CREATOR_ERROR_CANCELED;
		if (ret == 0) {
			PixelDimensions dim = pixelSrc->GetDimensions();
			int mainRes = EncodeJpegStream(pixelSrc, dim.width, dim.height, 3,
						       param->compRatio, true, param->outStream,
						       param->cancelHook);

			ret = (mainRes > 0) ? 0
					    : ((mainRes < 0) ? mainRes : PIC_CREATOR_ERROR_GENERIC);
		}
	}
	if (thumbStream != NULL) {
		if (thumbStream->IsOpen())
			thumbStream->Close();
		delete thumbStream;
	}
	if (param->thumbTempPath != NULL)
		LocalFile::RemoveFile(param->thumbTempPath);
	if (thumbBuf != NULL)
		operator delete(thumbBuf);
	pixelSrc->Close(true);
	delete pixelSrc;
	return ret;
}

/* Modular BMP encoder and size helpers */
struct BmpHeaderParam {
	uint32_t width;
	uint32_t height;
	PictureOutputStream *outStream;
};

struct PixelWriteParam {
	PicturePixelSource *pixelSrc;
	PictureOutputStream *outStream;
	const EncodeCancelHook *cancelHook;
};

struct SimpleEncodeParam {
	const RawImagePlane *baseImage;
	const RawImagePlane *overlayImage;
	uint8_t overlayAlpha;
	PictureOutputStream *outStream;
	const EncodeCancelHook *cancelHook;
};

static __attribute__((noinline)) uint32_t GetBmpHeaderSize(void)
{
	return 54U;
}

static __attribute__((noinline)) uint32_t CalcBmpPixelSize(uint32_t width, uint32_t height)
{
	return ((3U * width + 3U) & ~3U) * height;
}

static __attribute__((noinline)) int WriteBmpHeader(const BmpHeaderParam *param)
{
	if (param == NULL || param->outStream == NULL || !param->outStream->IsOpen())
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
	uint32_t width = param->width;
	uint32_t height = param->height;
	uint32_t imgBytes = height * ((3U * width + 3U) & ~3U);
	uint8_t fileHeader[14];

	fileHeader[0] = 'B';
	fileHeader[1] = 'M';
	fileHeader[2] = 0;
	fileHeader[3] = 0;
	fileHeader[4] = 0;
	fileHeader[5] = 0;
	fileHeader[6] = 0;
	fileHeader[7] = 0;
	fileHeader[8] = 0;
	fileHeader[9] = 0;
	fileHeader[10] = 54;
	fileHeader[11] = 0;
	fileHeader[12] = 0;
	fileHeader[13] = 0;

	struct BmpDibHeader {
		uint32_t headerSize;
		int32_t width;
		int32_t height;
		uint16_t planes;
		uint16_t bpp;
		uint32_t compression;
		uint32_t imageSize;
		int32_t xPpm;
		int32_t yPpm;
		uint32_t clrUsed;
		uint32_t clrImportant;
	};
	BmpDibHeader dib;

	dib.headerSize = 40;
	dib.width = (int32_t)width;
	dib.height = -(int32_t)height;
	dib.planes = 1;
	dib.bpp = 24;
	dib.compression = 0;
	dib.imageSize = imgBytes;
	dib.xPpm = 0;
	dib.yPpm = 0;
	dib.clrUsed = 0;
	dib.clrImportant = 0;

	int ret = param->outStream->Write(fileHeader, 14);

	if (ret == 0) {
		ret = param->outStream->Write(&dib, 40);
		if (ret == 0)
			ret = 54;
	}
	return ret;
}

static __attribute__((noinline)) int WriteBmpPixels(const PixelWriteParam *param)
{
	if (param == NULL || param->pixelSrc == NULL || !param->pixelSrc->IsInitialized())
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
	if (param->outStream == NULL || !param->outStream->IsOpen())
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
	PixelDimensions dim = param->pixelSrc->GetDimensions();
	uint32_t padBytes = ((3U * dim.width + 3U) & ~3U) - 3U * dim.width;
	uint8_t zeroRow[4] = { 0, 0, 0, 0 };
	int ret = 0;

	for (uint32_t y = 0; y < dim.height; ++y) {
		if (IsEncodeCanceled(param->cancelHook))
			return PIC_CREATOR_ERROR_CANCELED;
		for (uint32_t x = 0; x < dim.width; ++x) {
			uint32_t rgba = param->pixelSrc->ReadPixel(x, y);
			uint8_t bgr[3] = { (uint8_t)((rgba >> 16) & 0xFFU),
					   (uint8_t)((rgba >> 8) & 0xFFU),
					   (uint8_t)(rgba & 0xFFU) };

			ret = param->outStream->Write(bgr, 3);
			if (ret != 0)
				break;
		}
		if (ret != 0)
			break;
		if (padBytes != 0) {
			ret = param->outStream->Write(zeroRow, padBytes);
			if (ret != 0)
				break;
		}
	}
	if (ret == 0)
		ret = (int)(dim.height * ((3U * dim.width + 3U) & ~3U));
	return ret;
}

static __attribute__((noinline)) int EncodeBmpFile(const SimpleEncodeParam *param)
{
	if (param == NULL || param->outStream == NULL || !param->outStream->IsOpen())
		return PIC_CREATOR_ERROR_GENERIC;
	PicturePixelSource *pixelSrc = NULL;
	int srcRet = CreateCompositePixelSource(param->baseImage, param->overlayImage,
						param->overlayAlpha, 2, &pixelSrc);
	int ret = PIC_CREATOR_ERROR_GENERIC;

	if (srcRet == 0 && pixelSrc != NULL && pixelSrc->IsInitialized()) {
		BmpHeaderParam hdrParam;
		PixelDimensions dim = pixelSrc->GetDimensions();

		sce_paf_memset(&hdrParam, 0, sizeof(hdrParam));
		hdrParam.width = dim.width;
		hdrParam.height = dim.height;
		hdrParam.outStream = param->outStream;
		int hdrRet = WriteBmpHeader(&hdrParam);

		if (hdrRet > 0) {
			PixelWriteParam pxParam;

			sce_paf_memset(&pxParam, 0, sizeof(pxParam));
			pxParam.pixelSrc = pixelSrc;
			pxParam.outStream = param->outStream;
			pxParam.cancelHook = param->cancelHook;
			int pxRet = WriteBmpPixels(&pxParam);

			if (pxRet > 0)
				ret = 0;
			else
				ret = (pxRet != 0) ? pxRet : PIC_CREATOR_ERROR_GENERIC;
		} else {
			ret = (hdrRet != 0) ? hdrRet : PIC_CREATOR_ERROR_GENERIC;
		}
	} else if (srcRet < 0) {
		ret = srcRet;
	}
	if (pixelSrc != NULL) {
		pixelSrc->Close(true);
		delete pixelSrc;
	}
	return ret;
}

/* Modular RAW encoder and size helpers */
static __attribute__((noinline)) uint32_t CalcRawDataSize(uint32_t width, uint32_t height)
{
	return 32U * ((width + 7U) >> 3) * height;
}

static __attribute__((noinline)) int WriteRawPixels(const PixelWriteParam *param)
{
	if (param == NULL || param->pixelSrc == NULL || !param->pixelSrc->IsInitialized())
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
	if (param->outStream == NULL || !param->outStream->IsOpen())
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
	static const uint8_t zeroTail[32] = { 0 };
	PixelDimensions dim = param->pixelSrc->GetDimensions();
	uint32_t padBytes = 4U * (((dim.width + 7U) & ~7U) - dim.width);
	int ret = 0;

	for (uint32_t y = 0; y < dim.height; ++y) {
		if (IsEncodeCanceled(param->cancelHook))
			return PIC_CREATOR_ERROR_CANCELED;
		for (uint32_t x = 0; x < dim.width; ++x) {
			uint32_t rgba = param->pixelSrc->ReadPixel(x, y);
			uint8_t px[4] = { (uint8_t)(rgba & 0xFFU), (uint8_t)((rgba >> 8) & 0xFFU),
					  (uint8_t)((rgba >> 16) & 0xFFU),
					  (uint8_t)((rgba >> 24) & 0xFFU) };

			ret = param->outStream->Write(px, 4);
			if (ret != 0)
				break;
		}
		if (ret != 0)
			break;
		if (padBytes != 0) {
			ret = param->outStream->Write(zeroTail, padBytes);
			if (ret != 0)
				break;
		}
	}
	if (ret == 0)
		ret = (int)(dim.height * 32U * ((dim.width + 7U) >> 3));
	return ret;
}

static __attribute__((noinline)) int EncodeRawFile(const SimpleEncodeParam *param)
{
	if (param == NULL || param->outStream == NULL || !param->outStream->IsOpen())
		return PIC_CREATOR_ERROR_GENERIC;
	PicturePixelSource *pixelSrc = NULL;
	int srcRet = CreateCompositePixelSource(param->baseImage, param->overlayImage,
						param->overlayAlpha, 2, &pixelSrc);
	int ret = PIC_CREATOR_ERROR_GENERIC;

	if (srcRet == 0 && pixelSrc != NULL && pixelSrc->IsInitialized()) {
		PixelWriteParam pxParam;

		sce_paf_memset(&pxParam, 0, sizeof(pxParam));
		pxParam.pixelSrc = pixelSrc;
		pxParam.outStream = param->outStream;
		pxParam.cancelHook = param->cancelHook;
		int pxRet = WriteRawPixels(&pxParam);

		if (pxRet > 0)
			ret = 0;
		else
			ret = (pxRet != 0) ? pxRet : PIC_CREATOR_ERROR_GENERIC;
	} else if (srcRet < 0) {
		ret = srcRet;
	}
	if (pixelSrc != NULL) {
		pixelSrc->Close(true);
		delete pixelSrc;
	}
	return ret;
}

/* Format-specific work & output memory size queries */
struct FormatSizeQuery {
	uint32_t width;
	uint32_t height;
};

struct JpegSizeQuery {
	uint32_t width;
	uint32_t height;
	bool useTempFile;
};

static __attribute__((noinline)) int GetRawWorkMemorySize(const FormatSizeQuery *query)
{
	(void)query;
	return 512;
}

static __attribute__((noinline)) int GetRawOutputBufferSize(const FormatSizeQuery *query)
{
	return (int)CalcRawDataSize(query->width, query->height);
}

static __attribute__((noinline)) int GetBmpWorkMemorySize(const FormatSizeQuery *query)
{
	(void)query;
	return 512;
}

static __attribute__((noinline)) int GetBmpOutputBufferSize(const FormatSizeQuery *query)
{
	uint32_t hdr = GetBmpHeaderSize();

	return (int)(hdr + CalcBmpPixelSize(query->width, query->height));
}

static __attribute__((noinline)) int GetJpegWorkMemorySize(const JpegSizeQuery *query)
{
	return query->useTempFile ? 11136 : 48512;
}

static __attribute__((noinline)) int GetJpegOutputBufferSize(const JpegSizeQuery *query)
{
	return (int)(((((query->width + 15U) >> 4) * ((query->height + 15U) >> 4)) << 10) +
		     98304U);
}

static __attribute__((noinline)) int QueryRawWorkMemorySize(const PictureEncodeConfig *config,
							    uint32_t *outSize)
{
	if (config == NULL || config->baseImage == NULL || outSize == NULL)
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
	if (config->format != PIC_FORMAT_RAW)
		return PIC_CREATOR_ERROR_GENERIC;
	FormatSizeQuery query;

	sce_paf_memset(&query, 0, sizeof(query));
	const RawImagePlane *img = config->baseImage;
	uint32_t w = img->cropW;
	uint32_t h = img->cropH;

	if (w == 0 || h == 0) {
		w = img->width;
		h = img->height;
	}
	query.width = w;
	query.height = h;
	int size = GetRawWorkMemorySize(&query);

	if (size <= 0) {
		*outSize = 0;
		return (size < 0) ? size : PIC_CREATOR_ERROR_GENERIC;
	}
	*outSize = (uint32_t)size;
	return 0;
}

static __attribute__((noinline)) int QueryRawOutputBufferSize(const PictureEncodeConfig *config,
							      uint32_t *outSize)
{
	if (config == NULL || config->baseImage == NULL || outSize == NULL)
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
	if (config->format != PIC_FORMAT_RAW)
		return PIC_CREATOR_ERROR_GENERIC;
	FormatSizeQuery query;

	sce_paf_memset(&query, 0, sizeof(query));
	const RawImagePlane *img = config->baseImage;
	uint32_t w = img->cropW;
	uint32_t h = img->cropH;

	if (w == 0 || h == 0) {
		w = img->width;
		h = img->height;
	}
	query.width = w;
	query.height = h;
	int size = GetRawOutputBufferSize(&query);

	if (size <= 0) {
		*outSize = 0;
		return (size < 0) ? size : PIC_CREATOR_ERROR_GENERIC;
	}
	*outSize = (uint32_t)size;
	return 0;
}

static __attribute__((noinline)) int QueryBmpWorkMemorySize(const PictureEncodeConfig *config,
							    uint32_t *outSize)
{
	if (config == NULL || config->baseImage == NULL || outSize == NULL)
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
	if (config->format != PIC_FORMAT_BMP)
		return PIC_CREATOR_ERROR_GENERIC;
	FormatSizeQuery query;

	sce_paf_memset(&query, 0, sizeof(query));
	const RawImagePlane *img = config->baseImage;
	uint32_t w = img->cropW;
	uint32_t h = img->cropH;

	if (w == 0 || h == 0) {
		w = img->width;
		h = img->height;
	}
	query.width = w;
	query.height = h;
	int size = GetBmpWorkMemorySize(&query);

	if (size <= 0) {
		*outSize = 0;
		return (size < 0) ? size : PIC_CREATOR_ERROR_GENERIC;
	}
	*outSize = (uint32_t)size;
	return 0;
}

static __attribute__((noinline)) int QueryBmpOutputBufferSize(const PictureEncodeConfig *config,
							      uint32_t *outSize)
{
	if (config == NULL || config->baseImage == NULL || outSize == NULL)
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
	if (config->format != PIC_FORMAT_BMP)
		return PIC_CREATOR_ERROR_GENERIC;
	FormatSizeQuery query;

	sce_paf_memset(&query, 0, sizeof(query));
	const RawImagePlane *img = config->baseImage;
	uint32_t w = img->cropW;
	uint32_t h = img->cropH;

	if (w == 0 || h == 0) {
		w = img->width;
		h = img->height;
	}
	query.width = w;
	query.height = h;
	int size = GetBmpOutputBufferSize(&query);

	if (size <= 0) {
		*outSize = 0;
		return (size < 0) ? size : PIC_CREATOR_ERROR_GENERIC;
	}
	*outSize = (uint32_t)size;
	return 0;
}

static __attribute__((noinline)) int QueryJpegWorkMemorySize(const PictureEncodeConfig *config,
							     uint32_t *outSize)
{
	if (config == NULL || config->baseImage == NULL || outSize == NULL)
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
	if (config->format != PIC_FORMAT_JPEG)
		return PIC_CREATOR_ERROR_GENERIC;
	JpegSizeQuery query;

	sce_paf_memset(&query, 0, sizeof(query));
	const RawImagePlane *img = config->baseImage;
	uint32_t w = img->cropW;
	uint32_t h = img->cropH;

	if (w == 0 || h == 0) {
		w = img->width;
		h = img->height;
	}
	query.width = w;
	query.height = h;
	query.useTempFile = (config->destFlags & 2U) != 0;
	int size = GetJpegWorkMemorySize(&query);

	if (size <= 0) {
		*outSize = 0;
		return (size < 0) ? size : PIC_CREATOR_ERROR_GENERIC;
	}
	*outSize = (uint32_t)size;
	return 0;
}

static __attribute__((noinline)) int QueryJpegOutputBufferSize(const PictureEncodeConfig *config,
							       uint32_t *outSize)
{
	if (config == NULL || config->baseImage == NULL || outSize == NULL)
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
	if (config->format != PIC_FORMAT_JPEG)
		return PIC_CREATOR_ERROR_GENERIC;
	JpegSizeQuery query;

	sce_paf_memset(&query, 0, sizeof(query));
	const RawImagePlane *img = config->baseImage;
	uint32_t w = img->cropW;
	uint32_t h = img->cropH;

	if (w == 0 || h == 0) {
		w = img->width;
		h = img->height;
	}
	query.width = w;
	query.height = h;
	query.useTempFile = (config->destFlags & 2U) != 0;
	int size = GetJpegOutputBufferSize(&query);

	if (size <= 0) {
		*outSize = 0;
		return (size < 0) ? size : PIC_CREATOR_ERROR_GENERIC;
	}
	*outSize = (uint32_t)size;
	return 0;
}

/* Compute required output buffer and work memory sizes */
int QueryWorkMemorySize(const PictureEncodeConfig *config, PictureMemoryRequirement *outReq)
{
	if (config == NULL || config->baseImage == NULL || outReq == NULL)
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
	const RawImagePlane *img = config->baseImage;

	if (img->width == 0 || img->height == 0 || img->pitch < img->width)
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
	if (img->cropW * img->cropH != 0 &&
	    (img->cropW == 0 || img->cropH == 0 || img->cropX + img->cropW > img->width ||
	     img->cropY + img->cropH > img->height))
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;

	uint32_t outSize = 0;
	uint32_t workSize = 0;
	int outRet = 0;
	int workRet = 0;

	if (config->format == PIC_FORMAT_JPEG) {
		if ((config->destFlags & 1U) == 0)
			outRet = QueryJpegOutputBufferSize(config, &outSize);
		workRet = QueryJpegWorkMemorySize(config, &workSize);
	} else if (config->format == PIC_FORMAT_BMP) {
		if ((config->destFlags & 1U) == 0)
			outRet = QueryBmpOutputBufferSize(config, &outSize);
		workRet = QueryBmpWorkMemorySize(config, &workSize);
	} else if (config->format == PIC_FORMAT_RAW) {
		if ((config->destFlags & 1U) == 0)
			outRet = QueryRawOutputBufferSize(config, &outSize);
		workRet = QueryRawWorkMemorySize(config, &workSize);
	} else {
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
	}

	uint32_t streamOverhead = ((config->destFlags & 1U) != 0) ? 9344U : 1152U;

	if ((outRet | workRet) != 0)
		return (outRet != 0) ? outRet : workRet;
	outReq->outputBufferSize = outSize;
	outReq->workMemorySize = (workSize + streamOverhead + 1535U) & ~1023U;
	return 0;
}

static __attribute__((noinline)) bool ValidateEncodeParams(const PictureEncodeRequest *req,
							   const PictureOutputTarget *target)
{
	if (req == NULL || target == NULL || req->config == NULL)
		return false;
	const PictureEncodeConfig *config = req->config;
	const RawImagePlane *base = config->baseImage;

	if (base == NULL || base->pixels == NULL || base->width == 0 || base->height == 0)
		return false;
	if (base->cropX + base->cropY + base->cropW + base->cropH != 0 &&
	    (base->cropW == 0 || base->cropH == 0 || base->cropX + base->cropW > base->width ||
	     base->cropY + base->cropH > base->height))
		return false;
	uint32_t baseBpp = 0;

	switch (base->pixelFormat) {
	case 3:
	case 4:
	case 5:
	case 6:
		baseBpp = 4;
		break;
	case 0x19:
	case 0x1A:
		baseBpp = 3;
		break;
	case 0x1C:
		baseBpp = 1;
		if ((base->height & 1U) != 0 || base->yuvStandard >= 2)
			return false;
		break;
	default:
		return false;
	}
	if (baseBpp * base->width > base->pitch)
		return false;

	const RawImagePlane *overlay = config->overlayImage;

	if (overlay != NULL) {
		if (overlay->pixels == NULL || overlay->width == 0 || overlay->height == 0)
			return false;
		if (overlay->cropX + overlay->cropY + overlay->cropW + overlay->cropH != 0 &&
		    (overlay->cropW == 0 || overlay->cropH == 0 ||
		     overlay->cropX + overlay->cropW > overlay->width ||
		     overlay->cropY + overlay->cropH > overlay->height))
			return false;
		uint32_t ovBpp = 0;

		switch (overlay->pixelFormat) {
		case 3:
		case 4:
		case 5:
		case 6:
			ovBpp = 4;
			break;
		case 0x19:
		case 0x1A:
			ovBpp = 3;
			break;
		case 0x1C:
			ovBpp = 1;
			if ((overlay->height & 1U) != 0 || overlay->yuvStandard >= 2)
				return false;
			break;
		default:
			return false;
		}
		if (ovBpp * overlay->width > overlay->pitch)
			return false;
	}

	if (config->format < PIC_FORMAT_JPEG || config->format > PIC_FORMAT_RAW)
		return false;

	PictureMemoryRequirement memReq;

	memReq.outputBufferSize = 0;
	memReq.workMemorySize = 0;
	if (QueryWorkMemorySize(config, &memReq) != 0)
		return false;
	if ((config->destFlags & 1U) != 0 &&
	    (target->filePath == NULL || target->filePath[0] == '\0'))
		return false;
	if ((config->destFlags & 2U) != 0 &&
	    (target->thumbTempPath == NULL || target->thumbTempPath[0] == '\0'))
		return false;
	if (memReq.outputBufferSize != 0 &&
	    (target->outputBuffer == NULL || target->outputBufferSize < memReq.outputBufferSize))
		return false;
	if (memReq.workMemorySize != 0 &&
	    (target->workMemory == NULL || target->workMemorySize < memReq.workMemorySize))
		return false;
	return true;
}

/* Main ScePictureFileCreator entry point */
int CreatePictureFile(const PictureEncodeRequest *req, const PictureOutputTarget *target)
{
	sceKernelGetProcessTimeWide();
	if (!s_creatorInitialized) {
		sceKernelGetProcessTimeWide();
		return PIC_CREATOR_ERROR_INVALID_STATE;
	}
	if (!ValidateEncodeParams(req, target) || req->config == NULL) {
		sceKernelGetProcessTimeWide();
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
	}

	const PictureEncodeConfig *config = req->config;
	EncodeCancelHook cancelHook;

	cancelHook.isCanceled = req->isCanceled;
	cancelHook.arg = req->cancelArg;

	uintptr_t alignedBase = ((uintptr_t)target->workMemory + 15U) & ~(uintptr_t)15U;
	HeapAllocator heapCtx((void *)alignedBase, target->workMemorySize - 16U,
			      "ScePictureFileCreatorWorkMemory", NULL);

	if (SetWorkHeap(&heapCtx) != 0) {
		sceKernelGetProcessTimeWide();
		return PIC_CREATOR_ERROR_GENERIC;
	}

	PictureOutputStream *stream = NULL;
	int ret = 0;

	if ((config->destFlags & 1U) != 0) {
		FileOutputStream *fileStream = new (GetWorkHeap()) FileOutputStream(0x2000);

		if (fileStream == NULL) {
			ClearWorkHeap();
			sceKernelGetProcessTimeWide();
			return PIC_CREATOR_ERROR_OUT_OF_MEMORY;
		}
		stream = fileStream;
		ret = fileStream->Open(target->filePath, target->fileOpenFlags);
	} else {
		MemoryOutputStream *memStream = new (GetWorkHeap()) MemoryOutputStream();

		if (memStream == NULL) {
			ClearWorkHeap();
			sceKernelGetProcessTimeWide();
			return PIC_CREATOR_ERROR_OUT_OF_MEMORY;
		}
		stream = memStream;
		ret = memStream->Open(target->outputBuffer, target->outputBufferSize);
	}

	if (ret == 0) {
		const char *thumbPath = NULL;
		uint32_t thumbFlags = 0;

		if ((config->destFlags & 2U) != 0) {
			thumbPath = target->thumbTempPath;
			thumbFlags = target->thumbOpenFlags;
		}
		if (config->format == PIC_FORMAT_JPEG) {
			JpegEncodeParam jpegParam;

			sce_paf_memset(&jpegParam, 0, sizeof(jpegParam));
			jpegParam.baseImage = config->baseImage;
			jpegParam.overlayImage = config->overlayImage;
			jpegParam.overlayAlpha = config->overlayAlpha;
			jpegParam.exif = req->exif;
			jpegParam.compRatio = config->jpegCompressionRatio;
			jpegParam.outStream = stream;
			jpegParam.thumbTempPath = thumbPath;
			jpegParam.thumbOpenFlags = thumbFlags;
			jpegParam.cancelHook = &cancelHook;
			jpegParam.scaleX = config->scaleX;
			jpegParam.scaleY = config->scaleY;
			ret = EncodeJpegWithExif(&jpegParam);
			if (ret == PIC_CREATOR_ERROR_INVALID_ARGUMENT)
				ret = PIC_CREATOR_ERROR_GENERIC;
		} else if (config->format == PIC_FORMAT_BMP) {
			SimpleEncodeParam bmpParam;

			sce_paf_memset(&bmpParam, 0, sizeof(bmpParam));
			bmpParam.baseImage = config->baseImage;
			bmpParam.overlayImage = config->overlayImage;
			bmpParam.overlayAlpha = config->overlayAlpha;
			bmpParam.outStream = stream;
			bmpParam.cancelHook = &cancelHook;
			ret = EncodeBmpFile(&bmpParam);
			if (ret == PIC_CREATOR_ERROR_INVALID_ARGUMENT)
				ret = PIC_CREATOR_ERROR_GENERIC;
		} else if (config->format == PIC_FORMAT_RAW) {
			SimpleEncodeParam rawParam;

			sce_paf_memset(&rawParam, 0, sizeof(rawParam));
			rawParam.baseImage = config->baseImage;
			rawParam.overlayImage = config->overlayImage;
			rawParam.overlayAlpha = config->overlayAlpha;
			rawParam.outStream = stream;
			rawParam.cancelHook = &cancelHook;
			ret = EncodeRawFile(&rawParam);
			if (ret == PIC_CREATOR_ERROR_INVALID_ARGUMENT)
				ret = PIC_CREATOR_ERROR_GENERIC;
		} else {
			ret = PIC_CREATOR_ERROR_INVALID_ARGUMENT;
		}
	}

	uint32_t writtenBytes = 0;

	if (stream->IsOpen()) {
		writtenBytes = stream->GetWrittenSize();
		int closeRet = stream->Close();

		if (ret == 0)
			ret = closeRet;
		if (ret != 0 && (config->destFlags & 1U) != 0) {
			LocalFile::RemoveFile(target->filePath);
			writtenBytes = 0;
		}
		delete stream;
	}
	ClearWorkHeap();
	sceKernelGetProcessTimeWide();
	return (ret == 0) ? (int)writtenBytes : ret;
}

/* Export a newly written photo file into photo0:/CAMERA/ and register it */
int ExportPhotoToDatabase(const char *srcPath, int format, rtc::Tick localTick,
			  uint64_t *outPhotoId)
{
	rtc::DateTime dt;
	int ret = rtc::ConvertTickToDateTime(&localTick, &dt, NULL);

	if (ret != 0)
		return ret;
	SceSfmt19937Context sfmtCtx;
	char subDir[3];

	subDir[0] = '\0';
	subDir[1] = '\0';
	subDir[2] = '\0';
	sceSfmt19937InitGenRand(&sfmtCtx, dt.microsecond);
	for (int i = 0; i < 2; ++i)
		subDir[i] = (char)('b' + (sceSfmt19937GenRand32(&sfmtCtx) % 10U));
	subDir[2] = '\0';

	char dirPath[64];

	dirPath[0] = '\0';
	sce_paf_memset(dirPath + 1, 0, sizeof(dirPath) - 1);
	sce_paf_snprintf(dirPath, sizeof(dirPath), "%s%s", s_photoBaseDir, subDir);
	dirPath[63] = '\0';
	if (!Dir::IsExist(dirPath)) {
		ret = Dir::Create(dirPath, 6);
		if (ret != 0)
			return ret;
	}

	const char *ext = s_extDat;

	if (format == PIC_FORMAT_JPEG)
		ext = s_extJpg;
	else if (format == PIC_FORMAT_BMP)
		ext = s_extBmp;

	char stamp[64];

	stamp[0] = '\0';
	sce_paf_memset(stamp + 1, 0, sizeof(stamp) - 1);
	sce_paf_snprintf(stamp, sizeof(stamp), "%04d-%02d-%02d-%02d%02d%02d", dt.year, dt.month,
			 dt.day, dt.hour, dt.minute, dt.second);
	stamp[63] = '\0';

	char dstPath[64];
	uint32_t suffix = 0;

	dstPath[0] = '\0';
	sce_paf_memset(dstPath + 1, 0, sizeof(dstPath) - 1);
	for (; suffix <= 9U; ++suffix) {
		if (suffix != 0)
			sce_paf_snprintf(dstPath, sizeof(dstPath), "%s/%s_%d.%s", dirPath, stamp,
					 (int)suffix, ext);
		else
			sce_paf_snprintf(dstPath, sizeof(dstPath), "%s/%s.%s", dirPath, stamp, ext);
		dstPath[63] = '\0';
		if (!LocalFile::Exists(dstPath))
			break;
	}
	if (suffix > 9U)
		return CAMERA_CORE_ERROR_FULL;
	ret = LocalFile::RenameFile(srcPath, dstPath);
	if (ret != 0)
		return ret;
	if (!s_photoExportInitialized)
		return CAMERA_CORE_ERROR_GENERIC;
	sceKernelGetProcessTimeWide();
	ret = PhotoExportRegisterFile(dstPath, outPhotoId);
	sceKernelGetProcessTimeWide();
	return ret;
}

static int PhotoExportCancelCallback(void *arg)
{
	if (arg != NULL)
		return *(const uint8_t *)arg;
	return 0;
}

/* Public API */
int PictureFileCreatorInit(void)
{
	if (s_creatorInitialized)
		return PIC_CREATOR_ERROR_INVALID_STATE;
	s_creatorInitialized = true;
	return 0;
}

int PictureFileCreatorTerm(void)
{
	s_creatorInitialized = false;
	return 0;
}

int PhotoExportInit(void)
{
	s_photoExportInitialized = true;
	return 0;
}

int PhotoExportTerm(void)
{
	s_photoExportInitialized = false;
	return 0;
}

int PhotoExportRegisterFile(const char *filePath, uint64_t *outPhotoId)
{
	if (filePath == NULL || outPhotoId == NULL)
		return CAMERA_CORE_ERROR_INVALID_ARGUMENT;
	*outPhotoId = (uint64_t)-1;

	struct SwVersionInfo {
		uint32_t size;
		char versionString[28];
		uint32_t version;
		uint32_t extra;
	};
	SwVersionInfo swInfo;

	sce_paf_memset(&swInfo, 0, sizeof(swInfo));

	uint8_t *workBuf = new uint8_t[0x10000];
	uint8_t *exportParam = (uint8_t *)operator new(1096);
	uint8_t *exportResult = (uint8_t *)operator new(1032);
	int ret = 0;

	if (exportParam != NULL)
		sce_paf_memset(exportParam, 0, 1096);
	if (exportResult != NULL)
		sce_paf_memset(exportResult, 0, 1032);

	if (workBuf != NULL && exportParam != NULL && exportResult != NULL) {
		sce_paf_memset(exportParam, 0, 1096);
		sce_paf_memset(exportResult, 0, 1032);
		swInfo.size = sizeof(swInfo);
		ret = sceKernelGetSystemSwVersion(&swInfo);
		if (ret == 0) {
			sce_paf_strncpy((char *)exportParam, filePath, 1024);
			exportParam[1023] = '\0';
			uint32_t swVer = swInfo.version;
			uint32_t flag = 1U;

			sce_paf_memcpy(exportParam + 1024, &swVer, sizeof(swVer));
			sce_paf_memcpy(exportParam + 1040, &flag, sizeof(flag));
			ret = ScePhotoExport_2EFB7250(exportParam, 1, workBuf,
						      PhotoExportCancelCallback, NULL, NULL, 1,
						      exportResult);
			if (ret == (int)0x80101A0B) {
				ret = CAMERA_CORE_ERROR_EXPORT_NO_SPACE;
			} else if (ret == 0) {
				uint64_t registeredId = 0;

				sce_paf_memcpy(&registeredId, exportResult + 1024,
					       sizeof(registeredId));
				*outPhotoId = registeredId;
			}
		}
	} else {
		ret = CAMERA_CORE_ERROR_OUT_OF_MEMORY;
	}

	if (workBuf != NULL)
		delete[] workBuf;
	if (exportParam != NULL)
		operator delete(exportParam);
	if (exportResult != NULL)
		operator delete(exportResult);
	if (ret != 0)
		*outPhotoId = (uint64_t)-1;
	return ret;
}
