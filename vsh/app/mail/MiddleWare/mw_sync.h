/* The synchronization objects of the message middleware. */
#ifndef MAIL_MIDDLEWARE_MW_SYNC_H
#define MAIL_MIDDLEWARE_MW_SYNC_H

#include <stddef.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>

namespace msgmw {

/* what the synchronization objects return */
enum {
	SYNC_ERROR_NOT_CREATED	= -3,
	SYNC_ERROR_TIMEOUT	= -4,
	SYNC_ERROR_CANCELED	= -5,
	SYNC_ERROR_KERNEL	= -7
};

class SyncObject {
public:
	virtual int Wait(SceUInt32 *timeout) = 0;
	virtual int TryWait() = 0;
	virtual int Signal() = 0;
	virtual ~SyncObject() {}
};

/* a recursive lightweight mutex */
class Mutex : public SyncObject {
public:
	Mutex();
	virtual ~Mutex();

	int Create(const char *name);

	virtual int Wait(SceUInt32 *timeout);
	virtual int TryWait();
	virtual int Signal();

	bool m_created;			/* +0x04 */
	SceKernelLwMutexWork m_work;	/* +0x08 */
};

class Semaphore : public SyncObject {
public:
	Semaphore();
	virtual ~Semaphore();

	int Create(const char *name, int initCount, int maxCount);

	virtual int Wait(SceUInt32 *timeout);
	virtual int TryWait();
	virtual int Signal();

	bool m_created;			/* +0x04 */
	SceUID m_semaId;		/* +0x08 */
};

/* waits for a synchronization object and signals it at the end of the scope */
class ScopedLock {
public:
	explicit ScopedLock(SyncObject *object);
	~ScopedLock();

private:
	SyncObject *m_object;
};

class EventFlag {
public:
	EventFlag();
	~EventFlag();

	int Open(const char *name);
	int Set(SceUInt32 bits);
	int Close();

	bool m_created;			/* +0x00: deleted, not closed, by Close() */
	SceUID m_evfId;			/* +0x04 */
};

}

#endif
