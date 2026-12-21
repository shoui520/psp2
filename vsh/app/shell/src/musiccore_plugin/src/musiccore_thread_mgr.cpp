/*
 * musiccore_thread_mgr.cpp: pooled worker thread manager for musiccore_plugin
 * (3.650.011-CEX: 0x811E9AF0..0x811E9ECF).
 */
#include "musiccore_thread_mgr.h"
#include "musiccore_thread.h"

#define MUSICCORE_TM_ERR_FAIL      ((int)0x8FFF0002u)
#define MUSICCORE_TM_ERR_BAD_PARAM ((int)0x8FFF0005u)
#define MUSICCORE_TM_ERR_EXISTS    ((int)0x8FFF0007u)

static const MusicCoreThreadSlot kEmptyThreadSlot = {
	4, NULL, 0, 0, -1, NULL, 0, NULL
};

static MusicCoreThreadMgr g_musicCoreThreadMgr;

/* 0x811E9AF0 */
MusicCoreThreadMgr::MusicCoreThreadMgr()
{
	for (int i = 0; i < 5; ++i)
		m_slots[i] = kEmptyThreadSlot;
}

/* 0x811E9B34 */
MusicCoreThreadMgr::~MusicCoreThreadMgr()
{
	for (int i = 0; i < 5; ++i) {
		if (m_slots[i].threadId != -1) {
			musicCoreDeleteThread(m_slots[i].threadId);
			m_slots[i].threadId = -1;
		}
	}
}

/* 0x811E9BA0 */
MusicCoreThreadMgr *MusicCoreThreadMgr::GetInstance()
{
	return &g_musicCoreThreadMgr;
}

/* 0x811E9E8A */
int MusicCoreThreadMgr::ThreadEntry(SceSize args, void *argp)
{
	MusicCoreThreadSlot *slot = static_cast<MusicCoreThreadSlot *>(argp);
	if (slot == NULL || args != sizeof(MusicCoreThreadSlot))
		return -1;
	MusicCoreThreadFn fn = slot->fn;
	if (fn == NULL)
		return -1;
	return fn(slot->argSize, slot->argPtr);
}

/* 0x811E9BAA */
int MusicCoreThreadMgr::InitSlots(const MusicCoreThreadSpec *specs, uint32_t count)
{
	if (count > 5)
		return MUSICCORE_TM_ERR_BAD_PARAM;

	SceUID created[5];
	for (int i = 0; i < 5; ++i)
		created[i] = -1;

	int ret = 0;
	for (int i = 0; i < 5; ++i) {
		if (ret == 0) {
			int kind;
			if (i < 4)
				kind = i;
			else if (i == 4)
				kind = 0;
			else
				return MUSICCORE_TM_ERR_FAIL;
			if (m_slots[i].threadId == -1) {
				ret = musicCoreCreateThread(
					specs[kind].name, &created[i],
					ThreadEntry, specs[kind].priority,
					specs[kind].stackSize);
			} else {
				ret = MUSICCORE_TM_ERR_EXISTS;
			}
		}
	}

	if (ret == 0) {
		for (int i = 0; i < 5; ++i) {
			int kind;
			if (i < 4)
				kind = i;
			else if (i == 4)
				kind = 0;
			else {
				ret = MUSICCORE_TM_ERR_FAIL;
				break;
			}
			if (created[i] != -1) {
				m_slots[i].kind = kind;
				m_slots[i].name = specs[kind].name;
				m_slots[i].priority = specs[kind].priority;
				m_slots[i].stackSize = specs[kind].stackSize;
				m_slots[i].threadId = created[i];
			}
		}
	}

	if (ret != 0) {
		for (int i = 0; i < 5; ++i) {
			if (created[i] != -1) {
				musicCoreDeleteThread(created[i]);
				created[i] = -1;
				m_slots[i].kind = kEmptyThreadSlot.kind;
				m_slots[i].name = kEmptyThreadSlot.name;
				m_slots[i].priority = kEmptyThreadSlot.priority;
				m_slots[i].stackSize = kEmptyThreadSlot.stackSize;
				m_slots[i].threadId = -1;
			}
		}
	}
	return ret;
}

/* 0x811E9CFA */
int MusicCoreThreadMgr::DestroySlots()
{
	for (int i = 0; i < 5; ++i) {
		if (m_slots[i].threadId != -1) {
			musicCoreDeleteThread(m_slots[i].threadId);
			m_slots[i] = kEmptyThreadSlot;
		}
	}
	return 0;
}

/* 0x811E9D4A */
int MusicCoreThreadMgr::StartWorker(int kind, MusicCoreThreadFn fn, uint32_t argSize,
				    void *argPtr, SceUID *outThid)
{
	if (fn == NULL || argPtr == NULL || argSize == 0)
		return MUSICCORE_TM_ERR_BAD_PARAM;
	if (outThid == NULL)
		return MUSICCORE_TM_ERR_BAD_PARAM;
	if (kind >= 4)
		return MUSICCORE_TM_ERR_BAD_PARAM;

	int ret = MUSICCORE_TM_ERR_FAIL;
	int createIdx = -1;
	if (kind == 0) {
		if (m_slots[0].threadId == -1)
			createIdx = 0;
		else if (m_slots[0].fn != NULL && m_slots[4].threadId == -1)
			createIdx = 4;
	} else if (m_slots[kind].threadId == -1 && kind < 5) {
		createIdx = kind;
	}
	if (createIdx >= 0 && m_slots[createIdx].kind == kind) {
		MusicCoreThreadSlot *slot = &m_slots[createIdx];
		ret = musicCoreCreateThread(slot->name, &slot->threadId,
					    ThreadEntry, slot->priority,
					    slot->stackSize);
		if (ret != 0 || slot->threadId == -1)
			return ret;
	}

	for (int i = 0; i < 5; ++i) {
		MusicCoreThreadSlot *slot = &m_slots[i];
		if (kind == slot->kind && slot->threadId != -1 && slot->fn == NULL) {
			slot->fn = fn;
			slot->argSize = argSize;
			slot->argPtr = argPtr;
			ret = musicCoreStartThread(slot->threadId, sizeof(MusicCoreThreadSlot), slot);
			if (ret != 0) {
				slot->fn = NULL;
				slot->argSize = 0;
				slot->argPtr = NULL;
			} else {
				*outThid = slot->threadId;
			}
			return ret;
		}
	}
	return ret;
}

/* 0x811E9E56 */
int MusicCoreThreadMgr::JoinWorker(SceUID thid)
{
	for (int i = 0; i < 5; ++i) {
		if (thid == m_slots[i].threadId && m_slots[i].fn != NULL) {
			musicCoreJoinThread(thid);
			m_slots[i].fn = NULL;
			m_slots[i].argSize = 0;
			m_slots[i].argPtr = NULL;
			return 0;
		}
	}
	return MUSICCORE_TM_ERR_FAIL;
}
