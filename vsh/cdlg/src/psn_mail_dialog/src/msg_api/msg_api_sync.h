/*
 * String/path/time helpers, in-memory stream, mutex, semaphore, and scoped lock
 * for msg_api.
 */
#ifndef MSG_API_SYNC_H
#define MSG_API_SYNC_H

#include <stddef.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <std/string>
#include "msg_api_types.h"

namespace msg_api {

/* String, filesystem, encoding, and clock helpers */
paf::string FormatString(const char *fmt, ...);
int AssignFormat(paf::string &out, const char *fmt, ...);
int AssignFormat(paf::wstring &out, const wchar_t *fmt, ...);
bool CheckMessagesDbCorrupt();
bool FileExists(const paf::string &path, SceSize *outSize = NULL);
bool FileRemove(const paf::string &path);
paf::string Utf16ToUtf8(const paf::wstring &src);
paf::wstring Utf8ToUtf16(const paf::string &src);
SceUInt64 GetCurrentTick();
void DelayThread(SceUInt usec);

/* Growable in-memory byte stream (28 bytes) */
class MemoryStream : public IStream {
public:
	explicit MemoryStream(SceSize initialCapacity = 0);
	virtual ~MemoryStream();

	virtual SceInt32 Read(void *buf, SceSize size);
	virtual SceInt32 Write(const void *buf, SceSize size);
	virtual SceInt32 Seek(SceInt32 offset, SceInt32 whence);
	virtual SceInt32 GetSize();
	virtual SceInt32 CopyFromStream(IntrusivePtr<IStream> src);

	void *GetData() const { return m_buf; }

	void *m_buf;         /* +0x08 */
	SceSize m_capacity;  /* +0x0C */
	SceInt64 m_pos;      /* +0x10 */
	SceSize m_size;      /* +0x18 */
};

/* Synchronization object interface (vtable: Wait, TryWait, Signal, ~ISyncObject) */
class ISyncObject {
public:
	virtual SceInt32 Wait(SceUInt *timeout) = 0;
	virtual SceInt32 TryWait() = 0;
	virtual SceInt32 Signal() = 0;
	virtual ~ISyncObject() {}
};

/* Lightweight mutex wrapper (40 bytes) */
class Mutex : public ISyncObject {
public:
	Mutex();
	virtual ~Mutex();

	SceInt32 Create(const char *name);
	SceInt32 Destroy();

	virtual SceInt32 Wait(SceUInt *timeout);
	virtual SceInt32 TryWait();
	virtual SceInt32 Signal();

	bool IsCreated() const { return m_created; }

	bool m_created;                /* +0x04 */
	SceKernelLwMutexWork m_work;   /* +0x08 (32B) */
};

/* Kernel semaphore wrapper (12 bytes) */
class Semaphore : public ISyncObject {
public:
	Semaphore();
	virtual ~Semaphore();

	SceInt32 Create(const char *name, SceInt32 initVal, SceInt32 maxVal);
	SceInt32 Destroy();

	virtual SceInt32 Wait(SceUInt *timeout);
	virtual SceInt32 TryWait();
	virtual SceInt32 Signal();

	bool m_created;   /* +0x04 */
	SceUID m_semaId;  /* +0x08 */
};

/* RAII lock guard for any ISyncObject */
class ScopedLock {
public:
	explicit ScopedLock(ISyncObject *obj);
	~ScopedLock();

private:
	ISyncObject *m_obj;
};

} /* namespace msg_api */

#endif
