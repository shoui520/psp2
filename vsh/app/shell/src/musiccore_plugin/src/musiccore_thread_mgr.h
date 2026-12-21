/*
 * musiccore_thread_mgr.h: pooled worker thread manager for musiccore_plugin
 * (3.650.011-CEX: 0x811E9AF0..0x811E9ECF).
 */
#ifndef MUSICCORE_THREAD_MGR_H
#define MUSICCORE_THREAD_MGR_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>

typedef int (*MusicCoreThreadFn)(uint32_t argSize, void *arg);

struct MusicCoreThreadSpec {
	const char *name;
	int priority;
	SceSize stackSize;
};

struct MusicCoreThreadSlot {
	int kind;		/* +0x00 */
	const char *name;	/* +0x04 */
	int priority;		/* +0x08 */
	SceSize stackSize;	/* +0x0C */
	SceUID threadId;	/* +0x10 */
	MusicCoreThreadFn fn;	/* +0x14 */
	uint32_t argSize;	/* +0x18 */
	void *argPtr;		/* +0x1C */
};

class MusicCoreThreadMgr {
public:
	MusicCoreThreadMgr();
	virtual ~MusicCoreThreadMgr();

	static MusicCoreThreadMgr *GetInstance();

	int InitSlots(const MusicCoreThreadSpec *specs, uint32_t count);
	int DestroySlots();
	int StartWorker(int kind, MusicCoreThreadFn fn, uint32_t argSize,
			void *argPtr, SceUID *outThid);
	int JoinWorker(SceUID thid);

private:
	static int ThreadEntry(SceSize args, void *argp);

	MusicCoreThreadSlot m_slots[5];	/* +0x04..+0xA3 */
};

#endif /* MUSICCORE_THREAD_MGR_H */
