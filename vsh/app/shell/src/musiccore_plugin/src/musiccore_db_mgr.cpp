/*
 * musiccore_db_mgr.cpp: command submission helpers for MusicCoreDbMgr
 * (3.650.011-CEX: 0x811E05E2, 0x811E096A..0x811E0F6C).
 */
#include <stddef.h>
#include <std/new>
#include <std/string.h>
#include <std/string>
#include <file/localfile.h>
#include <kernel/iofilemgr.h>
#include <kernel/regmgr.h>
#include "musiccore_db_mgr.h"
#include "musiccore_playlists.h"
#include "musiccore_pool.h"
#include "musiccore_order_list.h"
#include "musiccore_state_machine.h"
#include "musiccore_heap.h"
#include "musiccore_util.h"

extern "C" int sceKernelGetSystemTime(SceKernelSysClock *clock);
extern "C" int SceShellUtil_BB54D049(int mode, int error, int option);
extern "C" int SceThreadmgrCoredumpTime_sceKernelExitThread(int status);
void shellDbRecoveryNotify(int errorCode, const char *dbPath, unsigned int flags);
int shellUsageCounterAdd(int type, unsigned int value, int extra);

#define MUSICCORE_ERR_INTERNAL	((int)0x8FFF0002u)
#define MUSICCORE_ERR_NO_MEM	((int)0x8FFF0004u)
#define MUSICCORE_ERR_PARAM	((int)0x8FFF0005u)

#define MUSICCORE_DB_REQ_SIZE	0xB0u
#define MUSICCORE_DB_ERR_BUSY	((int)0x80103205u)

/* 0x811E20A8 */
static void musicCoreDbErrorHandler(void *userData, int errorCode)
{
	(void)userData;
	if (errorCode != 5)
		shellDbRecoveryNotify(errorCode, "ux0:/mms/music/AVContent.db", 1u);
}

/* ==================================================================
 * MusicCoreDbConn (vtable 0x815330C0, 0x811DFDF0..0x811E0203)
 * ================================================================== */

MusicCoreDbConn::MusicCoreDbConn()
	: m_conn(),
	  m_exclMutex("SceShellMusicCoreDbExclsv", 0),
	  m_open(0)
{
}

/* 0x811DFE2E / 0x811DFE78 */
MusicCoreDbConn::~MusicCoreDbConn()
{
	m_exclMutex.Lock();
	if (m_open == 1) {
		m_conn.Close();
		m_open = 0;
	}
	m_exclMutex.Unlock();
}

/* 0x811DFEC8 */
int MusicCoreDbConn::Open(const char *path, uint8_t *outOpened)
{
	int ret = 0;
	m_exclMutex.Lock();
	if (m_open == 1) {
		bool matched = false;
		{
			paf::string key(path);
			paf::string dbName = m_conn.GetDatabaseName(key);
			if (!dbName.empty())
				matched = true;
		}
		if (matched)
			*outOpened = 0;
		else
			ret = MUSICCORE_ERR_INTERNAL;
	} else {
		int openRet;
		{
			paf::string dbPath(path);
			openRet = m_conn.Open(dbPath, 6);
		}
		if (openRet == 0) {
			m_open = 1;
			*outOpened = 1;
			dbutil::Connection::ErrorHandler handler;
			handler.callback = &musicCoreDbErrorHandler;
			handler.arg = NULL;
			m_conn.SetErrorHandler(&handler);
		} else if (openRet != 1 && (openRet & 0xFFFFFF00u) == 0x80103200u) {
			if ((openRet & 0xFF) != 5)
				shellDbRecoveryNotify(openRet & 0xFF,
						      "ux0:/mms/music/AVContent.db", 1u);
			ret = MUSICCORE_ERR_INTERNAL;
		}
	}
	m_exclMutex.Unlock();
	return ret;
}

/* 0x811DFDF0 */
int MusicCoreDbConn::Close()
{
	int ret = 0;
	m_exclMutex.Lock();
	if (m_open == 1) {
		if (m_conn.Close() != 0)
			ret = MUSICCORE_ERR_INTERNAL;
		m_open = 0;
	}
	m_exclMutex.Unlock();
	return ret;
}

/* 0x811E0034 */
int MusicCoreDbConn::BeginTransaction(int writeMode, dbutil::Connection **outConn)
{
	int mode = (writeMode != 0) ? 1 : 0;
	m_exclMutex.Lock();
	if (m_open != 1) {
		*outConn = NULL;
		m_exclMutex.Unlock();
		return MUSICCORE_ERR_INTERNAL;
	}

	unsigned int waited = 0;
	int dbRet = MUSICCORE_DB_ERR_BUSY;
	while (dbRet == MUSICCORE_DB_ERR_BUSY && waited < 10000u) {
		dbRet = m_conn.Begin(mode);
		if (dbRet != MUSICCORE_DB_ERR_BUSY)
			break;
		waited += 50u;
		m_exclMutex.Unlock();
		sceKernelDelayThread(50000u);
		m_exclMutex.Lock();
	}
	int ret = (dbRet == 0) ? 0 : MUSICCORE_ERR_INTERNAL;
	if (ret != 0) {
		*outConn = NULL;
		m_exclMutex.Unlock();
		return ret;
	}
	*outConn = &m_conn;
	return 0;
}

/* 0x811E00D8 */
void MusicCoreDbConn::EndTransaction(int mode)
{
	if (m_open == 1) {
		unsigned int waited = 0;
		int dbRet = MUSICCORE_DB_ERR_BUSY;
		while (dbRet == MUSICCORE_DB_ERR_BUSY && waited < 10000u) {
			if (mode == 1) {
				dbRet = m_conn.Commit();
			} else if (mode == 2) {
				dbRet = m_conn.Rollback();
			} else {
				paf::string endSql("END;");
				dbRet = m_conn.Execute(endSql, 0, NULL, NULL, NULL, NULL);
			}
			waited += 50u;
			if (dbRet != MUSICCORE_DB_ERR_BUSY)
				break;
			sceKernelDelayThread(50000u);
		}
		if (dbRet != 0) {
			paf::string endSql("END;");
			m_conn.Execute(endSql, 0, NULL, NULL, NULL, NULL);
		}
	}
	m_exclMutex.Unlock();
}

static inline MusicCoreDbTag makeDbTag(uint16_t cmdCode, uint8_t urgent)
{
	MusicCoreDbTag out;
	out.handleId = 0;
	out.cmdCode = cmdCode;
	out.urgent = 0;
	out.tagWord |= (static_cast<uint32_t>(urgent) << 15) & 0x8000u;
	return out;
}

/* ==================================================================
 * MusicCoreRegistry (vtable 0x815330E0, 0x811E0204..0x811E0509)
 * ================================================================== */

MusicCoreRegistry::MusicCoreRegistry()
{
	for (int i = 0; i < 5; ++i) {
		m_slots[i].active = 0;
		m_slots[i].slotId = 255u;
		m_slots[i].cookie = 0;
		m_slots[i].extra = 0;
	}
}

/* 0x811E0204 / 0x811E0212 */
MusicCoreRegistry::~MusicCoreRegistry()
{
}

/* 0x811E0228 */
int MusicCoreRegistry::LoadMusicConfig(uint32_t *outConfig)
{
	RegMgrKeyInfo keys[5];
	for (int i = 0; i < 5; ++i) {
		keys[i].size = 16;
		keys[i].type = 0;
		keys[i].valueSize = 4;
	}
	keys[0].name = "repeat_mode";
	keys[1].name = "shuffle_mode";
	keys[2].name = "audio_normalizer";
	keys[3].name = "audio_equalize_type";
	keys[4].name = "audio_balance";

	int ret = sceRegMgrGetKeys("/CONFIG/MUSIC/MUSIC_APP", keys, 5);
	if (ret != 0) {
		if (sceRegMgrIsBlueScreen(ret) == 1)
			SceShellUtil_BB54D049(4, ret, 0);
		else
			SceShellUtil_BB54D049(5, ret, 0);
		return MUSICCORE_ERR_INTERNAL;
	}

	outConfig[19] = static_cast<uint32_t>(keys[0].value);
	outConfig[20] = static_cast<uint32_t>(keys[1].value);
	outConfig[29] = static_cast<uint32_t>(keys[2].value);
	outConfig[25] = static_cast<uint32_t>(keys[3].value);
	outConfig[24] = static_cast<uint32_t>(keys[4].value);
	return 0;
}

/* 0x811E02F0 */
int MusicCoreRegistry::ScheduleSaveKey(int keyIndex, int value)
{
	if (keyIndex >= 5)
		return MUSICCORE_ERR_PARAM;

	SceKernelSysClock now;
	sceKernelGetSystemTime(&now);
	m_slots[keyIndex].cookie = now.quad;
	m_slots[keyIndex].slotId = static_cast<uint32_t>(keyIndex);
	m_slots[keyIndex].extra = static_cast<uint32_t>(value);
	m_slots[keyIndex].active = 1;
	return 0;
}

/* 0x811E0344 */
int MusicCoreRegistry::FlushPendingKeys()
{
	for (int i = 0; i < 5; ++i) {
		if (m_slots[i].active != 1)
			continue;

		SceKernelSysClock now;
		sceKernelGetSystemTime(&now);
		if ((now.quad - m_slots[i].cookie) < 0x2DC6C0ULL)
			continue;

		const char *keyName = NULL;
		switch (static_cast<unsigned int>(i)) {
		case 0u:
			keyName = "repeat_mode";
			break;
		case 1u:
			keyName = "shuffle_mode";
			break;
		case 2u:
			keyName = "audio_normalizer";
			break;
		case 3u:
			keyName = "audio_equalize_type";
			break;
		case 4u:
			keyName = "audio_balance";
			break;
		}
		int ret = sceRegMgrSetKeyInt("/CONFIG/MUSIC/MUSIC_APP", keyName,
					     static_cast<int>(m_slots[i].extra));
		if (ret != 0) {
			if (sceRegMgrIsBlueScreen(ret) == 1)
				SceShellUtil_BB54D049(4, ret, 0);
			else
				SceShellUtil_BB54D049(5, ret, 0);
			return MUSICCORE_ERR_INTERNAL;
		}
		m_slots[i].active = 0;
		m_slots[i].slotId = 255u;
		m_slots[i].cookie = 0;
		m_slots[i].extra = 0;
	}
	return 0;
}

/* 0x811E044C */
int MusicCoreRegistry::GetSuspendInterval(int *outSeconds)
{
	int val;
	int ret = sceRegMgrGetKeyInt("/CONFIG/POWER_SAVING", "suspend_interval", &val);
	if (ret != 0) {
		if (sceRegMgrIsBlueScreen(ret) == 1)
			SceShellUtil_BB54D049(4, ret, 0);
		else
			SceShellUtil_BB54D049(5, ret, 0);
		return MUSICCORE_ERR_INTERNAL;
	}
	*outSeconds = val;
	return 0;
}

/* 0x811E04B8 */
int MusicCoreRegistry::SetImposeAudioBalance(int keyIndex, int value)
{
	const char *keyName = NULL;
	if (keyIndex == 0)
		keyName = "impose_audio_balance";
	if (keyName == NULL)
		return MUSICCORE_ERR_PARAM;

	int ret = sceRegMgrSetKeyInt("/CONFIG/MUSIC/MUSIC_APP", keyName, value);
	if (ret != 0) {
		if (sceRegMgrIsBlueScreen(ret) == 1)
			SceShellUtil_BB54D049(4, ret, 0);
		else
			SceShellUtil_BB54D049(5, ret, 0);
		return MUSICCORE_ERR_INTERNAL;
	}
	return 0;
}

/* 0x811E050A */
MusicCoreDbMgr::MusicCoreDbMgr(int maxEntries)
	: m_waitSema(-1),
	  m_threadId(-1),
	  m_initErr(MUSICCORE_ERR_INTERNAL),
	  m_cmdQueue(NULL),
	  m_bufMem(NULL),
	  m_pendingCount(0),
	  m_maxEntries(maxEntries),
	  m_dbPath("ux0:/mms/music/AVContent.db"),
	  m_dbConn(),
	  m_registry()
{
	for (int i = 0; i < 5; ++i) {
		m_registry.m_slots[i].active = 0;
		m_registry.m_slots[i].slotId = 255u;
		m_registry.m_slots[i].cookie = 0;
		m_registry.m_slots[i].extra = 0;
	}
	SceUID sema = sceKernelCreateSema("SceShellMusicCoreDbMgrWait", 0, 0, 1, NULL);
	if (sema >= 0) {
		m_waitSema = sema;
		m_stateA = 0;
		m_stateB = 0;
		m_stateC = 0;
	}
}

/* 0x811E06BE */
int MusicCoreDbMgr::Stop()
{
	int ret = 0;
	if (m_threadId != -1) {
		uint32_t stopPkt[44];
		MusicCoreDbTag tag;
		tag.handleId = 0;
		tag.cmdCode = 0x8100u;
		tag.urgent = 1;
		ret = SendCommand(0u, tag, stopPkt, MUSICCORE_DB_REQ_SIZE);
		int waitRet = sceKernelWaitThreadEnd(m_threadId, NULL, NULL);
		if (waitRet < 0)
			ret = waitRet;
		else
			sceKernelDeleteThread(m_threadId);
		m_threadId = -1;
	}
	if (m_cmdQueue != NULL) {
		m_cmdQueue->~MusicCoreMsgQueue();
		void *q = m_cmdQueue;
		m_cmdQueue = NULL;
		musicCoreFree(q);
	}
	if (m_bufMem != NULL) {
		musicCoreFree(m_bufMem);
		m_bufMem = NULL;
	}
	m_stateA = 0;
	m_stateB = 0;
	m_stateC = 0;
	return ret;
}

/* 0x811E0768 / 0x811E07DA */
__attribute__((noinline)) MusicCoreDbMgr::~MusicCoreDbMgr()
{
	Stop();
	sceKernelDeleteSema(m_waitSema);
}

/* 0x811E05E2 */
int MusicCoreDbMgr::SendCommand(uint32_t reqCap, MusicCoreDbTag tag,
				const void *reqData, uint32_t reqSize)
{
	(void)reqCap;
	if (m_threadId == -1)
		return MUSICCORE_ERR_INTERNAL;
	if (m_cmdQueue == NULL)
		return MUSICCORE_ERR_INTERNAL;
	if (reqSize != 0 && reqData == NULL)
		return MUSICCORE_ERR_PARAM;

	MusicCoreMsgItem *item = NULL;
	int ret = m_cmdQueue->AllocItem(&item, NULL);
	if (ret == 0) {
		if (item == NULL) {
			ret = MUSICCORE_ERR_INTERNAL;
		} else if (reqSize > item->reqCapacity) {
			ret = MUSICCORE_ERR_NO_MEM;
		} else {
			*reinterpret_cast<uint64_t *>(&item->cmdHandleId) =
				*reinterpret_cast<const uint64_t *>(&tag);
			item->reqSize = reqSize;
			sce_paf_memset(item->reqBuf, 0, item->reqCapacity);
			sce_paf_memcpy(item->reqBuf, reqData, item->reqSize);
			item->resSize = 0;
			ret = m_cmdQueue->EnqueueAndWait(item, NULL, NULL);
		}
	}
	if (ret != 0 && item != NULL)
		m_cmdQueue->FreeItem(item, NULL);
	return ret;
}

/* 0x811E096A */
int MusicCoreDbMgr::PostCmdOpenTrack(int mode, int trackId, int startTime,
				     MusicCoreDbTag tag,
				     uint8_t urgent, int playFlag, void *orderList)
{
	uint32_t pkt[44];
	pkt[0] = static_cast<uint32_t>(mode);
	pkt[1] = static_cast<uint32_t>(trackId);
	pkt[2] = static_cast<uint32_t>(startTime);
	pkt[3] = reinterpret_cast<uint32_t>(orderList);
	pkt[4] = static_cast<uint32_t>(playFlag);
	*reinterpret_cast<MusicCoreDbTag *>(&pkt[42]) = tag;
	return SendCommand(MUSICCORE_DB_REQ_SIZE, makeDbTag(0x2100u, urgent), pkt, MUSICCORE_DB_REQ_SIZE);
}

/* 0x811E09E2 */
int MusicCoreDbMgr::PostCmdCloseTrack(int trackId, MusicCoreDbTag tag, uint8_t urgent)
{
	uint32_t pkt[44];
	pkt[0] = static_cast<uint32_t>(trackId);
	*reinterpret_cast<MusicCoreDbTag *>(&pkt[42]) = tag;
	return SendCommand(MUSICCORE_DB_REQ_SIZE, makeDbTag(0x2101u, urgent), pkt, MUSICCORE_DB_REQ_SIZE);
}

/* 0x811E0A5E */
int MusicCoreDbMgr::PostCmdSetTrackParams(int codecMode, int trackId, int seekParam,
					  int durationLo, int durationHi,
					  int positionLo, int positionHi,
					  int sampleRate, int volumeLevel, char hasOffset,
					  int seekFlags, int seekMode,
					  int extraFlags, MusicCoreDbTag tag,
					  uint8_t urgent)
{
	uint32_t pkt[44];
	pkt[0] = static_cast<uint32_t>(trackId);
	pkt[2] = static_cast<uint32_t>(durationLo);
	pkt[3] = static_cast<uint32_t>(durationHi);
	pkt[4] = static_cast<uint32_t>(positionLo);
	pkt[5] = static_cast<uint32_t>(positionHi);
	pkt[6] = static_cast<uint32_t>(sampleRate);
	pkt[7] = static_cast<uint32_t>(volumeLevel);
	*reinterpret_cast<char *>(&pkt[8]) = hasOffset;
	pkt[9] = static_cast<uint32_t>(codecMode);
	pkt[10] = static_cast<uint32_t>(seekFlags);
	pkt[11] = static_cast<uint32_t>(seekMode);
	pkt[12] = static_cast<uint32_t>(seekParam);
	pkt[13] = static_cast<uint32_t>(extraFlags);
	*reinterpret_cast<MusicCoreDbTag *>(&pkt[42]) = tag;
	return SendCommand(MUSICCORE_DB_REQ_SIZE, makeDbTag(0x2102u, urgent), pkt, MUSICCORE_DB_REQ_SIZE);
}

/* 0x811E0B10 */
int MusicCoreDbMgr::PostCmdPause(int pauseFlag, MusicCoreDbTag tag, uint8_t urgent)
{
	uint32_t pkt[44];
	pkt[0] = static_cast<uint32_t>(pauseFlag);
	*reinterpret_cast<MusicCoreDbTag *>(&pkt[42]) = tag;
	return SendCommand(MUSICCORE_DB_REQ_SIZE, makeDbTag(0x2103u, urgent), pkt, MUSICCORE_DB_REQ_SIZE);
}

/* 0x811E0B84 */
int MusicCoreDbMgr::PostCmdResume(int resumeFlag, MusicCoreDbTag tag, uint8_t urgent)
{
	uint32_t pkt[44];
	pkt[0] = static_cast<uint32_t>(resumeFlag);
	*reinterpret_cast<MusicCoreDbTag *>(&pkt[42]) = tag;
	return SendCommand(MUSICCORE_DB_REQ_SIZE, makeDbTag(0x2104u, urgent), pkt, MUSICCORE_DB_REQ_SIZE);
}

/* 0x811E0BF8 */
int MusicCoreDbMgr::PostCmdSetPlaylist(const uint64_t *items, int count, int extra,
				       MusicCoreDbTag tag, uint8_t urgent)
{
	uint32_t pkt[44];
	for (int i = 0; i < count; ++i)
		reinterpret_cast<uint64_t *>(pkt)[i] = items[i];
	pkt[40] = static_cast<uint32_t>(count);
	pkt[41] = static_cast<uint32_t>(extra);
	*reinterpret_cast<MusicCoreDbTag *>(&pkt[42]) = tag;
	return SendCommand(MUSICCORE_DB_REQ_SIZE, makeDbTag(0x2105u, urgent), pkt, MUSICCORE_DB_REQ_SIZE);
}

/* 0x811E0C8A */
int MusicCoreDbMgr::PostCmdSetLogPath(const void *buf, uint32_t size,
				      MusicCoreDbTag tag, uint8_t urgent)
{
	uint32_t pkt[44];
	pkt[0] = reinterpret_cast<uint32_t>(buf);
	pkt[1] = size;
	*reinterpret_cast<MusicCoreDbTag *>(&pkt[42]) = tag;
	return SendCommand(MUSICCORE_DB_REQ_SIZE, makeDbTag(0x2180u, urgent), pkt, MUSICCORE_DB_REQ_SIZE);
}

/* 0x811E0CFC */
int MusicCoreDbMgr::PostCmdSeek(int targetValue, MusicCoreDbTag tag, uint8_t urgent)
{
	uint32_t pkt[44];
	pkt[0] = static_cast<uint32_t>(targetValue);
	*reinterpret_cast<MusicCoreDbTag *>(&pkt[42]) = tag;
	return SendCommand(MUSICCORE_DB_REQ_SIZE, makeDbTag(0x21A1u, urgent), pkt, MUSICCORE_DB_REQ_SIZE);
}

/* 0x811E0D78 */
int MusicCoreDbMgr::PostCmdPrepare(int trackId, MusicCoreDbTag tag, uint8_t urgent)
{
	uint32_t pkt[44];
	pkt[0] = static_cast<uint32_t>(trackId);
	*reinterpret_cast<MusicCoreDbTag *>(&pkt[42]) = tag;
	return SendCommand(MUSICCORE_DB_REQ_SIZE, makeDbTag(0x21A2u, urgent), pkt, MUSICCORE_DB_REQ_SIZE);
}

/* 0x811E0DF4 */
int MusicCoreDbMgr::PostCmdSetSpeed(int speedValue, MusicCoreDbTag tag, uint8_t urgent)
{
	uint32_t pkt[44];
	pkt[0] = static_cast<uint32_t>(speedValue);
	*reinterpret_cast<MusicCoreDbTag *>(&pkt[42]) = tag;
	return SendCommand(MUSICCORE_DB_REQ_SIZE, makeDbTag(0x21A3u, urgent), pkt, MUSICCORE_DB_REQ_SIZE);
}

/* 0x811E0E70 */
int MusicCoreDbMgr::PostCmdSetEq(int eqBand0, int eqBand1, int eqBand2, int eqBand3,
				 MusicCoreDbTag tag, uint8_t urgent)
{
	uint32_t pkt[44];
	pkt[0] = static_cast<uint32_t>(eqBand0);
	pkt[1] = static_cast<uint32_t>(eqBand1);
	pkt[2] = static_cast<uint32_t>(eqBand2);
	pkt[3] = static_cast<uint32_t>(eqBand3);
	*reinterpret_cast<MusicCoreDbTag *>(&pkt[42]) = tag;
	return SendCommand(MUSICCORE_DB_REQ_SIZE, makeDbTag(0x21A4u, urgent), pkt, MUSICCORE_DB_REQ_SIZE);
}

/* 0x811E0EF8 */
int MusicCoreDbMgr::PostCmdSetMute(int trackId, char muteFlag,
				   MusicCoreDbTag tag, uint8_t urgent)
{
	uint32_t pkt[44];
	pkt[0] = static_cast<uint32_t>(trackId);
	*reinterpret_cast<char *>(&pkt[1]) = muteFlag;
	*reinterpret_cast<MusicCoreDbTag *>(&pkt[42]) = tag;
	return SendCommand(MUSICCORE_DB_REQ_SIZE, makeDbTag(0x21A5u, urgent), pkt, MUSICCORE_DB_REQ_SIZE);
}

/* 0x811E0F6C */
int MusicCoreDbMgr::PostCmdSaveKey(int value, MusicCoreDbTag tag, uint8_t urgent)
{
	uint32_t pkt[44];
	pkt[0] = static_cast<uint32_t>(value);
	*reinterpret_cast<MusicCoreDbTag *>(&pkt[42]) = tag;
	return SendCommand(MUSICCORE_DB_REQ_SIZE, makeDbTag(0x21B0u, urgent), pkt, MUSICCORE_DB_REQ_SIZE);
}

/* 0x811E0FE8 */
int MusicCoreDbMgr::PostCmdLoadConfig(MusicCoreDbTag tag, uint8_t urgent)
{
	uint32_t pkt[44];
	*reinterpret_cast<MusicCoreDbTag *>(&pkt[42]) = tag;
	return SendCommand(MUSICCORE_DB_REQ_SIZE, makeDbTag(0x21A0u, urgent), pkt, MUSICCORE_DB_REQ_SIZE);
}

/* ==================================================================
 * MusicCoreDbMgr::Start + Worker Loop & Handlers (0x811E07EC, 0x811E105E..0x811E20A8)
 * ================================================================== */

/* 0x811E07EC */
int MusicCoreDbMgr::Start(const MusicCoreDbMgrCallbacks *cbs)
{
	if (cbs->respCb == NULL || cbs->eventCb == NULL || cbs->userArg == NULL)
		return MUSICCORE_ERR_INTERNAL;

	m_stateA = static_cast<int>(reinterpret_cast<uintptr_t>(cbs->respCb));
	m_stateB = static_cast<int>(reinterpret_cast<uintptr_t>(cbs->eventCb));
	m_stateC = static_cast<int>(reinterpret_cast<uintptr_t>(cbs->userArg));

	int err = 0;
	uint8_t *slotMem = static_cast<uint8_t *>(
		musicCoreMalloc(9008u * static_cast<uint32_t>(m_maxEntries)));
	if (slotMem != NULL) {
		m_bufMem = slotMem;
		uint8_t *cur = slotMem;
		for (int i = 0; i < m_maxEntries; ++i) {
			MusicCorePoolEntry *entry = new (cur) MusicCorePoolEntry(8992u, 9008u, 16u);
			cur += entry->GetStride();
		}
	}

	uint32_t qSize = MusicCoreMsgQueue::CalcBufferSize(MUSICCORE_DB_REQ_SIZE, 0u, 16u);
	void *qMem = musicCoreMalloc(qSize);
	if (qMem == NULL) {
		err = MUSICCORE_ERR_NO_MEM;
	} else {
		MusicCoreMsgQueue *q = new (qMem) MusicCoreMsgQueue(
			"SceShellMusicCoreDbThr", MUSICCORE_DB_REQ_SIZE, 0u, 16u, &err, qSize);
		if (q == NULL) {
			err = MUSICCORE_ERR_NO_MEM;
		} else if (err == 0) {
			m_cmdQueue = q;
			SceUID thid = sceKernelCreateThread(
				"SceShellMusicCoreDbManager",
				&MusicCoreDbMgr::ThreadEntry,
				0x100000F1,
				0x5000u,
				0u,
				0,
				NULL);
			if (thid < 0) {
				err = thid;
			} else {
				MusicCoreDbMgr *argp = this;
				int startRet = sceKernelStartThread(thid, sizeof(argp), &argp);
				if (startRet != 0) {
					err = startRet;
				} else {
					int waitRet = sceKernelWaitSema(m_waitSema, 1, NULL);
					if (waitRet < 0) {
						err = waitRet;
					} else {
						err = m_initErr;
						if (err == 0)
							m_threadId = thid;
					}
				}
			}
		}
	}

	if (err != 0 && m_bufMem != NULL) {
		musicCoreFree(m_bufMem);
		m_bufMem = NULL;
	}
	return err;
}

/* 0x811E105E */
int MusicCoreDbMgr::HandleCmdSetMute(const int *req, void *outResp)
{
	(void)outResp;
	if (req == NULL)
		return MUSICCORE_ERR_PARAM;
	int keyIdx = req[0];
	int val = *reinterpret_cast<const char *>(&req[1]);
	return m_registry.SetImposeAudioBalance(keyIdx, val);
}

/* 0x811E10FC */
int MusicCoreDbMgr::HandleCmdSetLogPath(const void *req, void *outResp)
{
	(void)outResp;
	if (req == NULL)
		return MUSICCORE_ERR_PARAM;
	const uint32_t *words = static_cast<const uint32_t *>(req);
	const char *path = reinterpret_cast<const char *>(static_cast<uintptr_t>(words[0]));
	uint32_t len = words[1];
	if (path == NULL || len == 0)
		return MUSICCORE_ERR_PARAM;
	m_dbPath = path;
	return 0;
}

/* 0x811E13AE */
int MusicCoreDbMgr::HandleCmdCloseDb(const void *req, void *outResp)
{
	(void)req;
	(void)outResp;
	musicCoreBlacklistClear();
	return m_dbConn.Close();
}

/* 0x811E1464 */
int MusicCoreDbMgr::DestroyPlaylistSlot(void *playlist)
{
	if (playlist == NULL || m_bufMem == NULL)
		return 0;

	uint8_t *cur = static_cast<uint8_t *>(m_bufMem);
	for (int i = 0; i < m_maxEntries; ++i) {
		MusicCorePoolEntry *entry = reinterpret_cast<MusicCorePoolEntry *>(cur);
		if (entry->m_inUse != 0 && entry->m_payload == playlist) {
			MusicCorePlaylistBase *pl = static_cast<MusicCorePlaylistBase *>(playlist);
			pl->~MusicCorePlaylistBase();
			entry->m_inUse = 0;
			if (m_pendingCount > 0)
				--m_pendingCount;
			break;
		}
		cur += entry->GetStride();
	}
	return 0;
}

/* 0x811E152E */
int MusicCoreDbMgr::HandleCmdOpenDb(const char *path, uint8_t *outOpened)
{
	if (path == NULL)
		return MUSICCORE_ERR_PARAM;
	uint8_t opened = 0;
	int ret = m_dbConn.Open(path, &opened);
	if (outOpened != NULL)
		*outOpened = opened;
	if (ret == 0 && opened == 1 && m_bufMem != NULL) {
		uint8_t *cur = static_cast<uint8_t *>(m_bufMem);
		for (int i = 0; i < m_maxEntries; ++i) {
			MusicCorePoolEntry *entry = reinterpret_cast<MusicCorePoolEntry *>(cur);
			if (entry->m_inUse != 0 && entry->m_payload != NULL)
				DestroyPlaylistSlot(entry->m_payload);
			cur += entry->GetStride();
		}
	}
	return ret;
}

/* 0x811E159E */
int MusicCoreDbMgr::HandleCmdReadMeta(const int *req, void *outResp)
{
	if (req == NULL || outResp == NULL)
		return MUSICCORE_ERR_PARAM;

	MusicCorePlaylistBase *pl = reinterpret_cast<MusicCorePlaylistBase *>(
		static_cast<uintptr_t>(req[0]));
	if (pl == NULL)
		return MUSICCORE_ERR_PARAM;

	uint8_t *respBytes = static_cast<uint8_t *>(outResp);
	MusicCoreTrackMeta *outMeta = reinterpret_cast<MusicCoreTrackMeta *>(respBytes + 0x28);
	int ret = pl->FetchTrack(req[1], outMeta, -1);
	if (ret == 0)
		pl->ReleaseMetaSlot(outMeta);
	return ret;
}

/* 0x811E1944 */
int MusicCoreDbMgr::HandleCmdClosePlaylist(const int *req, void *outResp)
{
	(void)outResp;
	if (req == NULL)
		return MUSICCORE_ERR_PARAM;
	void *pl = reinterpret_cast<void *>(static_cast<uintptr_t>(req[0]));
	if (pl != NULL)
		DestroyPlaylistSlot(pl);
	return 0;
}

/* 0x811E19A8 */
int MusicCoreDbMgr::HandleCmdOpenPlaylist(const int *req, void *outResp)
{
	if (req == NULL || outResp == NULL || m_bufMem == NULL)
		return MUSICCORE_ERR_PARAM;

	int mode = req[0];
	MusicCoreRejList *rejList = reinterpret_cast<MusicCoreRejList *>(
		static_cast<uintptr_t>(req[1]));
	int shuffleMode = req[2];
	MusicCoreOrderListFactory *orderList = reinterpret_cast<MusicCoreOrderListFactory *>(
		static_cast<uintptr_t>(req[4]));

	MusicCorePoolEntry *freeEntry = NULL;
	uint8_t *cur = static_cast<uint8_t *>(m_bufMem);
	for (int i = 0; i < m_maxEntries; ++i) {
		MusicCorePoolEntry *entry = reinterpret_cast<MusicCorePoolEntry *>(cur);
		if (entry->m_inUse == 0) {
			freeEntry = entry;
			break;
		}
		cur += entry->GetStride();
	}
	if (freeEntry == NULL)
		return MUSICCORE_ERR_NO_MEM;

	MusicCorePlaylistBase *pl = NULL;
	if (mode == 2) {
		uint8_t opened = 0;
		int dbRet = HandleCmdOpenDb(m_dbPath, &opened);
		if (dbRet != 0)
			return dbRet;
		pl = new (freeEntry->m_payload) MusicCoreDbPlaylist(
			rejList, &m_dbConn, 0, 0, orderList);
	} else if (mode == 1) {
		pl = new (freeEntry->m_payload) MusicCoreUriPlaylist(
			rejList, shuffleMode, 0, 0, orderList);
	} else {
		return MUSICCORE_ERR_PARAM;
	}

	if (pl == NULL || pl->CheckReady() != 0) {
		if (pl != NULL)
			pl->~MusicCorePlaylistBase();
		return MUSICCORE_ERR_INTERNAL;
	}

	freeEntry->m_inUse = 1;
	++m_pendingCount;
	uint32_t *respWords = static_cast<uint32_t *>(outResp);
	respWords[6] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pl));
	return 0;
}

/* 0x811E1B1C */
int MusicCoreDbMgr::DispatchCommand(uint16_t cmdCode, const void *reqBuf, void *outResp)
{
	const int *req = static_cast<const int *>(reqBuf);
	uint8_t *respBytes = static_cast<uint8_t *>(outResp);
	int ret = 0;

	if (cmdCode <= 0x219Fu) {
		if (cmdCode >= 0x2100u && cmdCode <= 0x2105u) {
			switch (cmdCode) {
			case 0x2100u:
				ret = HandleCmdOpenPlaylist(req, outResp);
				break;
			case 0x2101u:
				ret = HandleCmdClosePlaylist(req, outResp);
				break;
			case 0x2102u:
				ret = HandleCmdReadMeta(req, outResp);
				break;
			case 0x2103u: {
				uint8_t opened = 0;
				ret = HandleCmdOpenDb(m_dbPath, &opened);
				if (ret == 0)
					respBytes[0x20] = 0;
				break;
			}
			case 0x2104u:
				ret = HandleCmdCloseDb(reqBuf, outResp);
				break;
			case 0x2105u: {
				const int64_t *ids = reinterpret_cast<const int64_t *>(reqBuf);
				uint32_t count = static_cast<uint32_t>(req[40]);
				int extra = req[41];
				ret = musicCoreBlacklistAdd(ids, count, extra);
				respBytes[0x20] = (ret == 0) ? 1 : 0;
				break;
			}
			default:
				break;
			}
		} else if (cmdCode == 0x2180u) {
			ret = HandleCmdSetLogPath(reqBuf, outResp);
		}
		return ret;
	}

	if (cmdCode <= 0x21B0u) {
		switch (cmdCode) {
		case 0x21A0u: {
			uint32_t cfg[36];
			sce_paf_memset(cfg, 0, sizeof(cfg));
			cfg[2] = 0xFFFFFFFFu;
			cfg[3] = 0xFFFFFFFFu;
			cfg[4] = 0xFFFFFFFFu;
			cfg[5] = 0xFFFFFFFFu;
			cfg[6] = 0xFFFFFFFFu;
			cfg[7] = 0xFFFFFFFFu;
			cfg[8] = 0xFFFFFFFEu;
			cfg[10] = 0xFFFFFFFFu;
			cfg[11] = 0xFFFFFFFFu;
			cfg[12] = 0xFFFFFFFFu;
			cfg[21] = 0xFFFFFFFFu;
			cfg[22] = 0xFFFFFFFFu;
			cfg[23] = 1u;
			cfg[24] = 0x8000u;
			ret = m_registry.LoadMusicConfig(cfg);
			if (ret == 0) {
				uint32_t *outCfg = reinterpret_cast<uint32_t *>(respBytes + 0x8AC);
				outCfg[0] = cfg[19];
				outCfg[3] = cfg[20];
				outCfg[5] = cfg[29];
				outCfg[6] = cfg[25];
				outCfg[10] = cfg[24];
			}
			break;
		}
		case 0x21A1u:
			m_registry.ScheduleSaveKey(0, req[0]);
			break;
		case 0x21A2u:
			m_registry.ScheduleSaveKey(1, req[0]);
			break;
		case 0x21A3u:
			m_registry.ScheduleSaveKey(2, req[0]);
			break;
		case 0x21A4u:
			m_registry.ScheduleSaveKey(3, req[0]);
			break;
		case 0x21A5u:
			ret = HandleCmdSetMute(req, outResp);
			break;
		case 0x21B0u:
			shellUsageCounterAdd(8, static_cast<unsigned int>(req[0]), 0);
			break;
		default:
			break;
		}
	}
	return ret;
}

/* 0x811E1D5E */
int MusicCoreDbMgr::EnsureDir(const paf::string &path)
{
	int ret = 0;
	paf::string copy(path);
	SceSize pos = copy.rfind("/", path.size(), sce_paf_strlen("/"));
	if (pos != static_cast<SceSize>(-1)) {
		paf::string parent = path.substr(0, pos);
		if (!paf::LocalFile::Exists(parent.c_str()))
			ret = EnsureDir(parent);
		int mkRet = sceIoMkdir(path.c_str(), 6);
		if (mkRet != (int)0x80010011u && mkRet != 0)
			ret = MUSICCORE_ERR_INTERNAL;
	}
	return ret;
}

struct MusicCoreDbResponsePacket {
	MusicCoreDbTag cmdTag;		/* +0x00..+0x07 */
	int resultCode;			/* +0x08 */
	uint32_t reserved;		/* +0x0C */
	MusicCoreDbTag userTag;		/* +0x10..+0x17 */
	uint32_t playlistPtr;		/* +0x18 */
	uint32_t padWord;		/* +0x1C */
	uint8_t flagByte;		/* +0x20 */
	uint8_t flagPad[7];		/* +0x21..+0x27 */
	MusicCoreTrackMeta meta;	/* +0x28..+0x88F */
	uint32_t tailWords[24];		/* +0x890..+0x8EF */
};

/* 0x811E1E2E */
int MusicCoreDbMgr::RunLoop()
{
	m_initErr = 0;
	int ret = sceKernelSignalSema(m_waitSema, 1);
	if (ret < 0)
		return ret;

	musicCoreLoadAudioCodec();
	if (paf::LocalFile::Exists("ux0:")) {
		paf::string musicDir;
		musicDir.assign("ux0:/music/", sce_paf_strlen("ux0:/music/"));
		EnsureDir(musicDir);
	}

	uint8_t reqCopy[MUSICCORE_DB_REQ_SIZE];
	while (true) {
		MusicCoreMsgItem *item = NULL;
		SceUInt timeoutVal = 200000u;
		SceUInt *timeoutPtr = (m_pendingCount != 0) ? &timeoutVal : NULL;
		int deqRet = m_cmdQueue->DequeueItem(&item, timeoutPtr);
		if (deqRet != 0) {
			if (deqRet == (int)0x8FFF0003u)
				continue;
			if (deqRet == (int)0x8FFF000Eu) {
				m_registry.FlushPendingKeys();
				continue;
			}
			break;
		}
		if (item == NULL)
			continue;
		if (item->reqSize > MUSICCORE_DB_REQ_SIZE) {
			m_cmdQueue->CompleteItem(item);
			continue;
		}

		MusicCoreDbTag tag;
		tag.handleId = item->cmdHandleId;
		tag.tagWord = static_cast<uint32_t>(item->cmdChannel);
		sce_paf_memset(reqCopy, 0, sizeof(reqCopy));
		sce_paf_memcpy(reqCopy, item->reqBuf, sizeof(reqCopy));
		m_cmdQueue->CompleteItem(item);

		uint16_t cmdCode = static_cast<uint16_t>(tag.tagWord >> 16);
		if ((cmdCode & 0x8000u) != 0) {
			if (cmdCode == 0x8100u)
				break;
			continue;
		}

		MusicCoreDbResponsePacket resp;
		resp.flagByte = 0;
		int cmdRet = DispatchCommand(cmdCode, reqCopy, &resp);
		resp.cmdTag = tag;
		resp.resultCode = cmdRet;
		sce_paf_memcpy(&resp.userTag, reqCopy + 0xA8, sizeof(resp.userTag));
		void (*respCb)(const void *, void *) =
			reinterpret_cast<void (*)(const void *, void *)>(
				static_cast<uintptr_t>(m_stateA));
		void *userArg = reinterpret_cast<void *>(static_cast<uintptr_t>(m_stateC));
		respCb(&resp, userArg);
	}

	m_dbConn.Close();
	musicCoreUnloadAudioCodec();
	m_initErr = MUSICCORE_ERR_INTERNAL;
	return 0;
}

/* 0x811E2090 */
int MusicCoreDbMgr::ThreadEntry(SceSize args, void *argp)
{
	(void)args;
	MusicCoreDbMgr *self = *static_cast<MusicCoreDbMgr **>(argp);
	int ret = 0;
	if (self != NULL)
		ret = self->RunLoop();
	SceThreadmgrCoredumpTime_sceKernelExitThread(1);
	return ret;
}
