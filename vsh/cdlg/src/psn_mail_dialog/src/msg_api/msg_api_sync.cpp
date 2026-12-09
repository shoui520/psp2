/*
 * Implementation of msg_api string/file/time helpers, MemoryStream, Mutex,
 * Semaphore, and ScopedLock.
 */
#include <stdarg.h>
#include <stddef.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <kernel/threadmgr.h>
#include <rtc.h>
#include <std/stdio.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include "msg_api_sync.h"

namespace msg_api {

static SceInt32 mapSyncError(SceInt32 err)
{
	switch (err) {
	case 0:
		return 0;
	case (SceInt32)0x80010074u:
		return -4;
	case (SceInt32)0x8001008Cu:
		return -5;
	default:
		return -7;
	}
}

paf::string FormatString(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int len = sce_paf_vsnprintf(NULL, 0, fmt, ap);
	va_end(ap);

	if (len <= 0)
		return paf::string("");

	char *buf = static_cast<char *>(Alloc(static_cast<SceSize>(len + 1)));
	if (buf == NULL)
		return paf::string("");

	va_start(ap, fmt);
	sce_paf_vsnprintf(buf, static_cast<size_t>(len + 1), fmt, ap);
	va_end(ap);

	paf::string result(buf);
	Free(buf);
	return result;
}

int AssignFormat(paf::wstring &out, const wchar_t *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int len = sce_paf_vswprintf(NULL, 0, fmt, ap);
	va_end(ap);

	wchar_t buf[len + 1];
	va_start(ap, fmt);
	sce_paf_vswprintf(buf, static_cast<size_t>(len + 1), fmt, ap);
	va_end(ap);

	out.assign(buf, sce_paf_wcslen(buf));
	return len;
}

int AssignFormat(paf::string &out, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int len = sce_paf_vsnprintf(NULL, 0, fmt, ap);
	va_end(ap);

	if (len < 0)
		return len;

	char *buf = static_cast<char *>(Alloc(static_cast<SceSize>(len + 1)));
	if (buf == NULL)
		return 0;

	va_start(ap, fmt);
	sce_paf_vsnprintf(buf, static_cast<size_t>(len + 1), fmt, ap);
	va_end(ap);

	out = buf;
	Free(buf);
	return len;
}

bool FileExists(const paf::string &path, SceSize *outSize)
{
	bool exists = true;
	SceIoStat *stat = static_cast<SceIoStat *>(Alloc(sizeof(SceIoStat)));
	if (stat != NULL) {
		if (sceIoGetstat(path.c_str(), stat) != 0) {
			exists = false;
		} else if (outSize != NULL) {
			*outSize = static_cast<SceSize>(stat->st_size);
		}
		Free(stat);
	}
	return exists;
}

bool FileRemove(const paf::string &path)
{
	return sceIoRemove(path.c_str()) == 0;
}

paf::string Utf16ToUtf8(const paf::wstring &src)
{
	paf::string dst;
	paf::common::Utf16ToUtf8(src, &dst);
	return dst;
}

paf::wstring Utf8ToUtf16(const paf::string &src)
{
	paf::wstring dst;
	paf::common::Utf8ToUtf16(src, &dst, 0);
	return dst;
}

SceUInt64 GetCurrentTick()
{
	SceRtcTick tick;
	if (sceRtcGetCurrentNetworkTick(&tick) == 0)
		return tick.tick;
	if (sceRtcGetCurrentTick(&tick) == 0)
		return tick.tick;
	return 0;
}

void DelayThread(SceUInt usec)
{
	sceKernelDelayThread(usec);
}

MemoryStream::MemoryStream(SceSize initialCapacity)
	: m_buf(NULL)
	, m_capacity(0)
	, m_pos(0)
	, m_size(0)
{
	if (initialCapacity != 0) {
		m_buf = Alloc(initialCapacity);
		if (m_buf != NULL)
			m_capacity = initialCapacity;
	}
}

MemoryStream::~MemoryStream()
{
	if (m_buf != NULL) {
		Free(m_buf);
		m_buf = NULL;
	}
}

SceInt32 MemoryStream::Read(void *buf, SceSize size)
{
	if (m_buf == NULL)
		return -1;

	SceInt64 remain = static_cast<SceInt64>(m_size) - m_pos;
	if (remain < 0)
		remain = 0;

	SceSize toRead = size;
	if (remain <= static_cast<SceInt64>(size))
		toRead = static_cast<SceSize>(remain);

	sce_paf_memcpy(buf, static_cast<const char *>(m_buf) + m_pos, toRead);
	m_pos += toRead;
	return static_cast<SceInt32>(toRead);
}

SceInt32 MemoryStream::Write(const void *buf, SceSize size)
{
	SceSize curSize = m_size;
	void *mem = m_buf;

	if (curSize + size > m_capacity) {
		SceSize newCap = curSize + size;
		mem = Realloc(mem, newCap);
		m_buf = mem;
		if (mem == NULL)
			return -1;
		m_capacity = newCap;
	}

	SceInt64 pos = m_pos;
	m_size = curSize + size;
	char *dst = static_cast<char *>(mem) + pos;
	if (pos < static_cast<SceInt64>(curSize)) {
		sce_paf_memmove(dst + size, dst, static_cast<size_t>(curSize - pos));
		dst = static_cast<char *>(mem) + m_pos;
	}
	sce_paf_memcpy(dst, buf, size);
	m_pos += size;
	return static_cast<SceInt32>(size);
}

SceInt32 MemoryStream::Seek(SceInt32 offset, SceInt32 whence)
{
	if (whence == 0) {
		m_pos = offset;
	} else if (whence == 1) {
		m_pos += offset;
	} else if (whence == 2) {
		m_pos = static_cast<SceInt64>(m_size) + offset;
	}

	if (m_pos < 0)
		m_pos = 0;
	else if (m_pos > static_cast<SceInt64>(m_capacity))
		m_pos = static_cast<SceInt64>(m_capacity);

	return static_cast<SceInt32>(m_pos);
}

SceInt32 MemoryStream::GetSize()
{
	return static_cast<SceInt32>(m_size);
}

SceInt32 MemoryStream::CopyFromStream(IStream *src)
{
	if (src == NULL)
		return -1;

	SceInt32 total = src->GetSize();
	if (total <= 0)
		return 0;

	void *tmp = Alloc(static_cast<SceSize>(total));
	if (tmp == NULL)
		return -1;

	SceInt32 nread = src->Read(tmp, static_cast<SceSize>(total));
	SceInt32 ret = -1;
	if (nread > 0)
		ret = Write(tmp, static_cast<SceSize>(nread));
	else if (nread == 0)
		ret = 0;

	Free(tmp);
	return ret;
}

Mutex::Mutex()
	: m_created(false)
{
	sce_paf_memset(&m_work, 0, sizeof(m_work));
}

Mutex::~Mutex()
{
	Destroy();
}

SceInt32 Mutex::Create(const char *name)
{
	SceInt32 err = sceKernelCreateLwMutex(&m_work, name, 2, 0, NULL);
	if (err == 0) {
		m_created = true;
		return 0;
	}
	return mapSyncError(err);
}

SceInt32 Mutex::Destroy()
{
	if (!m_created)
		return 0;
	m_created = false;
	return mapSyncError(sceKernelDeleteLwMutex(&m_work));
}

SceInt32 Mutex::Wait(SceUInt *timeout)
{
	if (!m_created)
		return -3;
	return mapSyncError(sceKernelLockLwMutex(&m_work, 1, timeout));
}

SceInt32 Mutex::TryWait()
{
	if (!m_created)
		return -3;
	return mapSyncError(sceKernelTryLockLwMutex(&m_work, 1));
}

SceInt32 Mutex::Signal()
{
	if (!m_created)
		return -3;
	return mapSyncError(sceKernelUnlockLwMutex(&m_work, 1));
}

Semaphore::Semaphore()
	: m_created(false)
	, m_semaId(-1)
{
}

#pragma control autoinlinesize=0
Semaphore::~Semaphore()
{
	if (m_created) {
		m_created = false;
		sceKernelDeleteSema(m_semaId);
	}
}
#pragma control autoinlinesize=20

SceInt32 Semaphore::Create(const char *name, SceInt32 initVal, SceInt32 maxVal)
{
	SceUID uid = sceKernelCreateSema(name, 0, initVal, maxVal, NULL);
	if (uid < 0)
		return mapSyncError(uid);
	m_semaId = uid;
	m_created = true;
	return 0;
}

SceInt32 Semaphore::Wait(SceUInt *timeout)
{
	if (!m_created)
		return -3;
	return mapSyncError(sceKernelWaitSemaCB(m_semaId, 1, timeout));
}

SceInt32 Semaphore::TryWait()
{
	if (!m_created)
		return -3;
	return mapSyncError(sceKernelPollSema(m_semaId, 1));
}

SceInt32 Semaphore::Signal()
{
	if (!m_created)
		return -3;
	return mapSyncError(sceKernelSignalSema(m_semaId, 1));
}

ScopedLock::ScopedLock(ISyncObject *obj)
	: m_obj(obj)
{
	if (m_obj != NULL && m_obj->Wait(NULL) != 0)
		m_obj = NULL;
}

ScopedLock::~ScopedLock()
{
	if (m_obj != NULL)
		m_obj->Signal();
}

} /* namespace msg_api */
