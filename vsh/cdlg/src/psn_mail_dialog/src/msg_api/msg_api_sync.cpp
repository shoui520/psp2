/*
 * Implementation of msg_api string/file/time helpers, MemoryStream, Mutex,
 * Semaphore, and ScopedLock.
 */
#include <stdarg.h>
#include <stddef.h>
#include <scetypes.h>
#include <sceerror.h>
#include <kernel/iofilemgr.h>
#include <kernel/threadmgr.h>
#include <kernel/pfsmgr.h>
#include <kernel/appmgr.h>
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
	case SCE_ERROR_ERRNO_ETIMEDOUT:
		return -4;
	case SCE_ERROR_ERRNO_ECANCELED:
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
	char buf[len + 1];
	sce_paf_vsnprintf(buf, len + 1, fmt, ap);
	va_end(ap);
	return buf;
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
	char buf[len + 1];
	sce_paf_vsnprintf(buf, len + 1, fmt, ap);
	va_end(ap);
	out = buf;
	return len;
}

/* The messages database is flagged corrupt by a marker file in its app data. */
bool CheckMessagesDbCorrupt()
{
	ScePfsRndDriveId mountPoint;
	sce_paf_memset(&mountPoint, 0, sizeof(mountPoint));
	SceInt32 ret = sceAppMgrAppDataMount(102, &mountPoint);
	if (ret < 0 && ret != APPMGR_ERROR_ALREADY_MOUNTED)
		return false;

	paf::string path(mountPoint.drive_id);
	path += "/messages.db-corrupt";
	return FileExists(path);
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
	if (m_buf != NULL)
		Free(m_buf);
}

SceInt32 MemoryStream::Read(void *buf, SceSize size)
{
	if (m_buf == NULL)
		return -1;
	SceInt64 readSize = size;
	if (m_size - m_pos <= readSize)
		readSize = m_size - m_pos;
	sce_paf_memcpy(buf, static_cast<const char *>(m_buf) + m_pos, readSize);
	m_pos += readSize;
	return readSize;
}

SceInt32 MemoryStream::Write(const void *buf, SceSize size)
{
	SceSize oldSize = m_size;
	if (oldSize + size > m_capacity) {
		m_buf = Realloc(m_buf, oldSize + size);
		if (m_buf == NULL)
			return -1;
	}
	m_size += size;
	char *dst = static_cast<char *>(m_buf);
	if (m_pos < oldSize)
		sce_paf_memmove(dst + m_pos + size, dst + m_pos, size);
	sce_paf_memcpy(dst + m_pos, buf, size);
	m_pos += size;
	return size;
}

SceInt32 MemoryStream::Seek(SceInt32 offset, SceInt32 whence)
{
	switch (whence) {
	case 0:
		m_pos = offset;
		break;
	case 1:
		m_pos += offset;
		break;
	case 2:
		m_pos = static_cast<SceInt32>(m_capacity) + offset;
		break;
	default:
		break;
	}
	if (m_pos < 0)
		m_pos = 0;
	else if (m_pos > m_capacity)
		m_pos = m_capacity;
	return 0;
}

SceInt32 MemoryStream::GetSize()
{
	return m_capacity;
}

SceInt32 MemoryStream::CopyFromStream(IntrusivePtr<IStream> src)
{
	m_size = src->GetSize();
	m_capacity = m_size;
	m_buf = Alloc(m_capacity);
	if (m_buf == NULL)
		return -1;
	return (src->Read(m_buf, m_capacity) == static_cast<SceInt32>(m_capacity)) ? 0 : -7;
}


Mutex::Mutex()
	: m_created(false)
{
}

Mutex::~Mutex()
{
	Destroy();
}

SceInt32 Mutex::Create(const char *name)
{
	SceInt32 err = sceKernelCreateLwMutex(&m_work, name, 2, 0, NULL);
	m_created = (err == 0);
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

SceInt32 Semaphore::Destroy()
{
	if (!m_created)
		return 0;
	m_created = false;
	return mapSyncError(sceKernelDeleteSema(m_semaId));
}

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
