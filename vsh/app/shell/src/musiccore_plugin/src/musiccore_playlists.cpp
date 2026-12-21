/*
 * musiccore_playlists.cpp: MusicCorePlaylistBase, MusicCoreDbPlaylist,
 * MusicCoreUriPlaylist, MusicCoreRejTrackNode, MusicCoreRejUriNode,
 * MusicCoreShuffleRowidResult, blacklist, and path helpers
 * (3.650.011-CEX: 0x811EEC40..0x811F294C, 0x811F5DA8..0x811F60E4).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/string.h>
#include <std/stdio.h>
#include <std/string>
#include <dbutil/connection.h>
#include <dbutil/record.h>
#include <dbutil/rowid_result.h>
#include <dbutil/statement.h>
#include <dbutil/value.h>
#include <kernel/iofilemgr.h>
#include <kernel/threadmgr.h>
#include <rtc.h>
#include "musiccore_playlists.h"
#include "musiccore_order_list.h"
#include "musiccore_state_machine.h"
#include "musiccore_heap.h"

extern "C" int sce_paf_strncasecmp(const char *lhs, const char *rhs, SceSize n);
extern "C" int sce_paf_strncmp(const char *lhs, const char *rhs, SceSize n);
extern "C" int sce_paf_snprintf(char *buf, SceSize size, const char *fmt, ...);

#define MUSICCORE_ERR_INTERNAL	((int)0x8FFF0002u)
#define MUSICCORE_ERR_PARAM	((int)0x8FFF0005u)
#define MUSICCORE_ERR_NO_MEDIA	((int)0x8FFF0006u)
#define MUSICCORE_ERR_NOT_FOUND	((int)0x8FFF0008u)
#define MUSICCORE_ERR_END	((int)0x8FFF000Du)
#define MUSICCORE_ERR_PREV_END	((int)0x8FFF000Fu)
#define MUSICCORE_ERR_NEXT_END	((int)0x8FFF0010u)

/* ==================================================================
 * Blacklist globals (0x8156F1E0..0x8156F3EC)
 * 10 entries x 6 int64_t = 480 bytes (0x1E0), protected by Mutex
 * ================================================================== */

static int64_t g_musicCoreBlacklist[60];		/* 0x8156F1E0 */
static uint8_t g_musicCoreBlacklistInited = 0;		/* 0x8156F3C0 */
static paf::thread::Mutex g_musicCoreBlacklistMutex("SceShellMusicCoreRejListLock", 0); /* 0x8156F3C8 */
static int g_musicCorePlaylistNextId = 0;		/* 0x8156F3E8 */

/* 0x81513100: 15 tbl_Music column descriptors */
static const MusicCoreDbColSpec kMusicTableCols[15] = {
	{ "rowid",              1, 0, {0, 0, 0}, NULL, 8u },
	{ "mrid",               1, 0, {0, 0, 0}, NULL, 8u },
	{ "content_path",       0, 0, {0, 0, 0}, NULL, 0u },
	{ "codec_type",         2, 0, {0, 0, 0}, NULL, 4u },
	{ "container_type",     2, 0, {0, 0, 0}, NULL, 4u },
	{ "status",             2, 0, {0, 0, 0}, NULL, 4u },
	{ "size",               1, 0, {0, 0, 0}, NULL, 8u },
	{ "channel_type",       2, 0, {0, 0, 0}, NULL, 4u },
	{ "bitrate",            2, 0, {0, 0, 0}, NULL, 4u },
	{ "sampling_rate",      2, 0, {0, 0, 0}, NULL, 4u },
	{ "duration",           2, 0, {0, 0, 0}, NULL, 4u },
	{ "play_count",         2, 0, {0, 0, 0}, NULL, 4u },
	{ "content_type",       2, 0, {0, 0, 0}, NULL, 4u },
	{ "resume_position",    2, 0, {0, 0, 0}, NULL, 4u },
	{ "last_play_datetime", 0, 0, {0, 0, 0}, NULL, 0u }
};

/* 0x81513240: 2 playlist-item column descriptors */
static const MusicCoreDbColSpec kListItemCols[2] = {
	{ "list_id", 1, 0, {0, 0, 0}, NULL, 8u },
	{ "item_id", 1, 0, {0, 0, 0}, NULL, 8u }
};

/* 0x811F24FE */
int musicCoreBlacklistAdd(const int64_t *ids, uint32_t count, int extra)
{
	(void)extra;
	if (ids == NULL || count == 0 || count > 20u)
		return MUSICCORE_ERR_PARAM;

	g_musicCoreBlacklistMutex.Lock();
	for (uint32_t i = 0; i < count; ++i) {
		int64_t val = ids[i];
		if (val == -1)
			continue;
		bool exists = false;
		int freeIdx = -1;
		for (int j = 0; j < 60; ++j) {
			if (g_musicCoreBlacklist[j] == val) {
				exists = true;
				break;
			}
			if (freeIdx < 0 && g_musicCoreBlacklist[j] == -1)
				freeIdx = j;
		}
		if (!exists && freeIdx >= 0)
			g_musicCoreBlacklist[freeIdx] = val;
	}
	g_musicCoreBlacklistMutex.Unlock();
	return 0;
}

/* 0x811F261E */
int musicCoreIsTrackBlacklisted(int64_t id, uint32_t idType)
{
	if (id == -1)
		return 0;

	int found = 0;
	g_musicCoreBlacklistMutex.Lock();
	if (idType <= 2u) {
		for (uint32_t i = 0; i < 20u; i++) {
			if (g_musicCoreBlacklist[i * 3u + idType] == id) {
				found = 1;
				break;
			}
		}
	}
	g_musicCoreBlacklistMutex.Unlock();
	return found;
}

/* 0x811F2620 (helper used internally) */
bool musicCoreIsBlacklisted(int64_t id)
{
	if (id == -1)
		return false;
	g_musicCoreBlacklistMutex.Lock();
	bool found = false;
	for (int i = 0; i < 60; ++i) {
		if (g_musicCoreBlacklist[i] == id) {
			found = true;
			break;
		}
	}
	g_musicCoreBlacklistMutex.Unlock();
	return found;
}

/* 0x811F26DE */
int musicCoreBlacklistClear()
{
	g_musicCoreBlacklistMutex.Lock();
	for (int i = 0; i < 10; ++i) {
		int64_t *row = &g_musicCoreBlacklist[i * 6];
		row[0] = -1;
		row[1] = -1;
		row[2] = -1;
		row[3] = -1;
		row[4] = -1;
		row[5] = -1;
	}
	g_musicCoreBlacklistMutex.Unlock();
	return 0;
}

/* ==================================================================
 * Path conversion helpers (0x811F5F44, 0x811F60D8)
 * ================================================================== */

/* 0x811F5F44 */
int musicCoreConvertMusicPath(const char *src, char *dst, uint32_t dstSize,
			      uint8_t toMusic0)
{
	if (src == NULL || dst == NULL || dstSize == 0)
		return MUSICCORE_ERR_PARAM;

	const char *uxPrefix = "ux0:/music/";
	const char *m0Prefix = "music0:/";
	SceSize uxLen = sce_paf_strlen(uxPrefix);
	SceSize m0Len = sce_paf_strlen(m0Prefix);
	SceSize srcLen = sce_paf_strlen(src);

	if (toMusic0 == 1) {
		if (srcLen >= uxLen && sce_paf_strncmp(src, uxPrefix, uxLen) == 0) {
			SceSize remLen = srcLen - uxLen;
			if (m0Len + remLen + 1u > dstSize)
				return MUSICCORE_ERR_PARAM;
			sce_paf_memcpy(dst, m0Prefix, m0Len);
			sce_paf_memcpy(dst + m0Len, src + uxLen, remLen + 1u);
			return 0;
		}
	} else {
		if (srcLen >= m0Len && sce_paf_strncmp(src, m0Prefix, m0Len) == 0) {
			SceSize remLen = srcLen - m0Len;
			if (uxLen + remLen + 1u > dstSize)
				return MUSICCORE_ERR_PARAM;
			sce_paf_memcpy(dst, uxPrefix, uxLen);
			sce_paf_memcpy(dst + uxLen, src + m0Len, remLen + 1u);
			return 0;
		}
	}

	if (srcLen + 1u > dstSize)
		return MUSICCORE_ERR_PARAM;
	sce_paf_memcpy(dst, src, srcLen + 1u);
	return 0;
}

/* 0x811F60D8 */
bool musicCoreIsMusic0Path(const char *path)
{
	if (path == NULL)
		return false;
	return sce_paf_strncmp(path, "music0:/", 8u) == 0;
}

/* ==================================================================
 * MusicCoreShuffleRowidResult (vtable 0x815339D4, 0x811F5DA8..0x811F5F43)
 * ================================================================== */

/* 0x811F60D8 */
__attribute__((noinline)) int musicCoreConvertMusicPathToLocal(const char *src, char *dst,
							       uint32_t dstSize)
{
	return musicCoreConvertMusicPath(src, dst, dstSize, 2);
}

/* 0x811F5DA8 */
__attribute__((noinline)) MusicCoreShuffleRowidResult::MusicCoreShuffleRowidResult()
	: dbutil::RowidResult(),
	  m_rngState(1u)
{
}

/* 0x811F5DC4 / 0x811F5DE0 */
MusicCoreShuffleRowidResult::~MusicCoreShuffleRowidResult()
{
}

/* 0x811F5E00 */
int MusicCoreShuffleRowidResult::ShuffleOrder(int seed, int64_t pinRowid)
{
	m_rngState = static_cast<uint32_t>(seed);
	uint32_t count = static_cast<uint32_t>(m_rowids.size());
	if (count <= 1u)
		return 0;

	for (uint32_t i = count - 1u; i > 0; --i) {
		m_rngState = m_rngState * 0x41C64E6Du + 12345u;
		uint32_t r = (m_rngState >> 16) & 0x7FFFu;
		uint32_t j = r % (i + 1u);
		SceInt64 tmp = m_rowids[i];
		m_rowids[i] = m_rowids[j];
		m_rowids[j] = tmp;
	}

	if (pinRowid != -1) {
		for (uint32_t i = 0; i < count; ++i) {
			if (m_rowids[i] == pinRowid) {
				if (i != 0) {
					SceInt64 tmp = m_rowids[0];
					m_rowids[0] = m_rowids[i];
					m_rowids[i] = tmp;
				}
				break;
			}
		}
	}
	return 0;
}

/* 0x811F5EE0 */
int MusicCoreShuffleRowidResult::RestoreOrder()
{
	return Refresh(NULL, NULL);
}

/* ==================================================================
 * MusicCoreRejTrackNode & MusicCoreRejUriNode (0x811F1C6A, 0x811F2148)
 * ================================================================== */

/* 0x811F1C6A */
MusicCoreRejTrackNode::MusicCoreRejTrackNode(const char *sql, int idType, int startIdx,
					     uint32_t listIdLo, uint32_t listIdHi,
					     uint32_t allocSize, uint32_t reqSize,
					     int paramA, int repeatMode)
{
	m_prev = NULL;
	m_next = NULL;
	m_nodeId = 2u;
	m_idType = idType;
	m_startIdx = startIdx;
	m_listIdLo = listIdLo;
	m_listIdHi = listIdHi;
	m_paramA = paramA;
	m_repeatMode = repeatMode;
	uint32_t alignedReq = ((reqSize - 1u) & ~7u) + 8u;
	if (alignedReq <= allocSize && sql != NULL && allocSize >= alignedReq) {
		sce_paf_strncpy(m_sql, sql, 0x800u);
		m_sql[0x800] = '\0';
	}
}

/* 0x811F2148 */
MusicCoreRejUriNode::MusicCoreRejUriNode(const char *uri, int uriFlag,
					 uint32_t allocSize, uint32_t reqSize)
{
	m_flag = 0;
	m_prev = NULL;
	m_nodeId = 1u;
	m_next = NULL;
	m_uriPad = 0;
	m_status = 2;
	m_uriPtr = NULL;
	m_trackId = -1;
	m_trackIndex = -1;
	uint32_t alignedReq = ((reqSize - 1u) & ~7u) + 8u;
	m_extra[0] = 0;
	m_extra[1] = 0;
	m_extra[2] = 0;
	m_extra[3] = 0;
	m_extra[4] = 0;
	m_playCount = 0;
	m_resumePos = 0;
	m_uriFlag = uriFlag;
	if (alignedReq > allocSize || uri == NULL || allocSize < alignedReq)
		return;
	SceSize len = sce_paf_strlen(uri);
	if (allocSize < (len & ~7u) + alignedReq + 8u)
		return;
	char *dst = reinterpret_cast<char *>(this) + alignedReq;
	m_uriPtr = dst;
	if (dst != NULL) {
		sce_paf_strncpy(dst, uri, len);
		m_uriPtr[len] = '\0';
	}
	m_trackId = -2;
}

/* ==================================================================
 * MusicCorePlaylistBase (vtable 0x815336EC, 0x811F21EC..0x811F294C)
 * ================================================================== */

/* 0x811F27A2 / 0x811F293C */
MusicCorePlaylistBase::MusicCorePlaylistBase(MusicCoreRejList *rejList,
					     MusicCoreOrderListFactory *orderList)
	: m_rejList(rejList),
	  m_info(),
	  m_valid(0),
	  m_mutex("SceShellMusicCoreDbListLock", 0),
	  m_orderHandle(NULL),
	  m_orderExtra(0),
	  m_orderList(orderList),
	  m_playlistId(0)
{
	int id = g_musicCorePlaylistNextId;
	m_playlistId = id;
	int next = (id == 0x7FFFFFFF) ? 0 : id;
	g_musicCorePlaylistNextId = next + 1;
	if (g_musicCoreBlacklistInited == 0) {
		g_musicCoreBlacklistInited = 1;
		for (int i = 0; i < 10; ++i) {
			int64_t *row = &g_musicCoreBlacklist[i * 6];
			row[0] = -1;
			row[1] = -1;
			row[2] = -1;
			row[3] = -1;
			row[4] = -1;
			row[5] = -1;
		}
	}
}

/* 0x81426428 */
int MusicCorePlaylistBase::AcquireOrderList(uint32_t *outId, uint8_t *outAcquired)
{
	if (m_orderList == NULL)
		return 0;
	if (m_orderHandle != NULL) {
		*outId = static_cast<uint32_t>(GetPlaylistId());
		*outAcquired = 0;
		return 0;
	}
	m_orderHandle = m_orderList->Acquire(
		reinterpret_cast<MusicCoreOrderListOwner *>(this),
		reinterpret_cast<int *>(outId), NULL);
	m_orderExtra = static_cast<int>(reinterpret_cast<uintptr_t>(m_orderList->GetBase()));
	*outAcquired = 1;
	return 1;
}

/* 0x81426478 */
int MusicCorePlaylistBase::ReleaseOrderList(uint8_t flag)
{
	if (m_orderList == NULL)
		return 0;
	m_orderList->Release(m_orderHandle, flag);
	m_orderHandle = NULL;
	m_orderExtra = 0;
	return 0;
}

/* 0x814264A0 */
int MusicCorePlaylistBase::GetPlaylistId()
{
	return m_playlistId;
}

/* 0x8119982C */
void *MusicCorePlaylistBase::GetOrderHandle()
{
	return m_orderHandle;
}

/* 0x811F21EC */
int MusicCorePlaylistBase::MapRequestIndex(int req, int curIdx, uint8_t *outWrapped)
{
	int count = m_info.m_trackCount;
	if (count == 0)
		return -2;

	if (req == -5) {
		*outWrapped = 0;
		return 0;
	}
	if (req == -6) {
		*outWrapped = 0;
		return count - 1;
	}
	if (req == -1) {
		if (curIdx >= 0 && curIdx < count) {
			*outWrapped = 0;
			return curIdx;
		}
		return -2;
	}
	if (req == -3) {
		if (curIdx <= 0) {
			if (m_info.m_repeatMode == 2) {
				*outWrapped = 1;
				return count - 1;
			}
			return -2;
		}
		*outWrapped = 0;
		return curIdx - 1;
	}
	if (req == -4) {
		if (curIdx < 0 || curIdx + 1 >= count) {
			if (m_info.m_repeatMode == 2) {
				*outWrapped = 1;
				return 0;
			}
			return -2;
		}
		*outWrapped = 0;
		return curIdx + 1;
	}
	if (req >= 0 && req < count) {
		*outWrapped = 0;
		return req;
	}
	return -2;
}

/* 0x811F2328 */
int MusicCorePlaylistBase::ResolveTrackIndex(uint32_t mappedReq, uint8_t *outWrapped)
{
	m_mutex.Lock();
	if (m_valid == 0) {
		m_mutex.Unlock();
		return MUSICCORE_ERR_NO_MEDIA;
	}
	if (m_info.m_trackCount == 0) {
		m_mutex.Unlock();
		return MUSICCORE_ERR_END;
	}
	uint8_t wrapped = 0;
	int nextIdx = MapRequestIndex(static_cast<int>(mappedReq), m_info.m_curIndex, &wrapped);
	if (nextIdx == -2) {
		int err = MUSICCORE_ERR_PREV_END;
		if (mappedReq != 0xFFFFFFFDu)
			err = (mappedReq == 0xFFFFFFFCu) ? MUSICCORE_ERR_NEXT_END : MUSICCORE_ERR_NOT_FOUND;
		m_mutex.Unlock();
		return err;
	}
	m_info.m_curIndex = nextIdx;
	if (outWrapped != NULL)
		*outWrapped = wrapped;
	m_mutex.Unlock();
	return 0;
}

/* 0x811F241A */
uint32_t MusicCorePlaylistBase::AdvanceOnError(uint32_t mappedReq, int dirMode, int dirStep,
					       uint32_t *ioAttempts, int *ioErr,
					       uint8_t *outWrapped, uint8_t *outEndOfList)
{
	(void)dirMode;
	uint32_t count = static_cast<uint32_t>(m_info.m_trackCount);
	if (ioAttempts != NULL)
		++(*ioAttempts);
	if (count == 0 || (ioAttempts != NULL && *ioAttempts >= count)) {
		if (outEndOfList != NULL)
			*outEndOfList = 1;
		if (ioErr != NULL)
			*ioErr = MUSICCORE_ERR_END;
		return 0xFFFFFFFEu;
	}

	uint32_t nextReq = (dirStep < 0) ? 0xFFFFFFFDu : 0xFFFFFFFCu;
	uint8_t wrapped = 0;
	int err = ResolveTrackIndex(nextReq, &wrapped);
	if (err != 0) {
		if (outEndOfList != NULL)
			*outEndOfList = 1;
		if (ioErr != NULL)
			*ioErr = err;
		return 0xFFFFFFFEu;
	}
	if (outWrapped != NULL && wrapped != 0)
		*outWrapped = 1;
	(void)mappedReq;
	return 0xFFFFFFFFu;
}

/* 0x811F272C */
int MusicCorePlaylistBase::GetDirtyFlag(uint8_t *outDirty, uint8_t refresh)
{
	(void)refresh;
	*outDirty = 0;
	return 0;
}

/* 0x811F2732 */
int MusicCorePlaylistBase::CheckReady()
{
	int ret = 0;
	m_mutex.Lock();
	if (m_valid == 0)
		ret = MUSICCORE_ERR_NO_MEDIA;
	m_mutex.Unlock();
	return ret;
}

/* 0x814264AC */
int MusicCorePlaylistBase::GetStatus(MusicCoreSessionStatus *outStatus)
{
	outStatus->m_statusFlags = m_info.m_trackCount;
	outStatus->m_speed = m_info.m_curIndex;
	outStatus->m_repeatMode = m_info.m_startIndex;
	outStatus->m_shuffleMode = m_info.m_shuffleMode;
	outStatus->m_trackId = m_info.m_listId;
	outStatus->m_loopStartMs = m_info.m_repeatMode;
	outStatus->m_loopEndMs = m_info.m_idType;
	return 0;
}

/* 0x8118FD0C */
uint32_t MusicCorePlaylistBase::GetIdType()
{
	return static_cast<uint32_t>(m_info.m_idType);
}

/* 0x81409E68 */
int MusicCorePlaylistBase::HasShuffle()
{
	return m_info.m_shuffleMode;
}

/* 0x8113898C */
int MusicCorePlaylistBase::GetRepeatMode()
{
	return m_info.m_repeatMode;
}

/* 0x814264D4 */
int64_t MusicCorePlaylistBase::GetListId()
{
	return m_info.m_listId;
}

struct MusicCoreTagQueryOut {
	char *titleBuf;			/* +0x00 */
	uint32_t titleSize;		/* +0x04 */
	char *artistBuf;		/* +0x08 */
	uint32_t artistSize;		/* +0x0C */
	char *albumBuf;			/* +0x10 */
	uint32_t albumSize;		/* +0x14 */
	paf::thread::Mutex *mutex;	/* +0x18 */
};

/* 0x811F275C */
int MusicCorePlaylistBase::QueryTags(int64_t contentId, const char *path, void *outTags)
{
	(void)contentId;
	(void)path;
	MusicCoreTagQueryOut *out = static_cast<MusicCoreTagQueryOut *>(outTags);
	if (out != NULL) {
		if (out->mutex != NULL)
			out->mutex->Lock();
		if (out->titleBuf != NULL && out->titleSize >= 1u)
			out->titleBuf[0] = '\0';
		if (out->artistBuf != NULL && out->artistSize >= 1u)
			out->artistBuf[0] = '\0';
		if (out->albumBuf != NULL && out->albumSize >= 1u)
			out->albumBuf[0] = '\0';
		if (out->mutex != NULL)
			out->mutex->Unlock();
	}
	return 0;
}

/* ==================================================================
 * MusicCoreDbPlaylist (vtable 0x81533594, 0x811EEC40..0x811F1C69)
 * ================================================================== */

/* 0x811EEC40 */
int MusicCoreDbPlaylist::ExecuteQuery(const char *sql)
{
	if (sql == NULL)
		return MUSICCORE_ERR_END;
	if (sce_paf_strncasecmp(sql, "SELECT", sce_paf_strlen("SELECT")) != 0)
		return MUSICCORE_ERR_END;

	m_mutex.Lock();
	dbutil::Connection *conn = NULL;
	int ret = m_dbConn->BeginTransaction(0, &conn);
	if (ret != 0) {
		m_mutex.Unlock();
		return ret;
	}
	m_dirtyFlag = 0;
	paf::string queryStr;
	queryStr.assign(sql, sce_paf_strlen(sql));
	int execRet = conn->Execute(queryStr, 0, NULL, &m_mainResult, NULL, NULL);
	m_dbConn->EndTransaction(0);
	if (execRet != 0) {
		m_mutex.Unlock();
		return MUSICCORE_ERR_NO_MEDIA;
	}
	m_valid = 1;
	m_mutex.Unlock();
	return 0;
}

/* 0x811EED5A */
MusicCoreDbPlaylist::MusicCoreDbPlaylist(MusicCoreRejList *rejList, MusicCoreDbConn *dbConn,
					 int unusedA, int unusedB,
					 MusicCoreOrderListFactory *orderList)
	: MusicCorePlaylistBase(rejList, orderList),
	  m_mainResult(),
	  m_subResult(),
	  m_subAlign(0),
	  m_dbConn(dbConn),
	  m_dirtyFlag(0),
	  m_cachedRowid(-1),
	  m_cachedRecord(NULL),
	  m_recAlign(0),
	  m_recMutex("SceShellMusicCoreDbRecLock", 0)
{
	(void)unusedA;
	(void)unusedB;
	sce_paf_memset(m_extraA, 0, sizeof(m_extraA));
	sce_paf_memset(m_extraB, 0, sizeof(m_extraB));

	if (m_dbConn == NULL || m_rejList == NULL)
		return;
	MusicCoreRejNode *node = m_rejList->GetAt(0);
	if (node == NULL)
		return;
	while (node != NULL) {
		if (node->m_nodeId != 2u)
			return;
		node = node->m_next;
	}
	MusicCoreRejTrackNode *trackNode = static_cast<MusicCoreRejTrackNode *>(m_rejList->GetAt(0));
	if (trackNode == NULL)
		return;
	if (ExecuteQuery(trackNode->m_sql) != 0)
		return;

	m_mutex.Lock();
	if (m_valid != 1) {
		m_mutex.Unlock();
		return;
	}
	m_info.m_listId = (static_cast<int64_t>(trackNode->m_listIdHi) << 32) |
			  static_cast<uint64_t>(trackNode->m_listIdLo);
	m_info.m_startIndex = trackNode->m_startIdx;
	m_info.m_trackCount = m_mainResult.m_rowCount;
	m_info.m_curIndex = trackNode->m_startIdx;
	m_info.m_repeatMode = trackNode->m_repeatMode;
	m_info.m_idType = trackNode->m_idType;
	uint8_t wrapped = 0;
	m_info.m_curIndex = MapRequestIndex(trackNode->m_startIdx, trackNode->m_startIdx, &wrapped);
	m_mutex.Unlock();
}

/* 0x811EEEBC / 0x811EEF26 */
MusicCoreDbPlaylist::~MusicCoreDbPlaylist()
{
	ReleaseOrderList(1);
	if (m_cachedRecord != NULL)
		m_cachedRecord->Release();
}

/* 0x811EEF3C */
paf::string MusicCoreDbPlaylist::BuildColumnList(uint32_t mask, int mode)
{
	paf::string out;
	const MusicCoreDbColSpec *table = (mode == 1) ? kListItemCols : kMusicTableCols;
	uint32_t count = (mode == 1) ? 2u : 15u;
	bool first = true;
	for (uint32_t i = 0; i < count; ++i) {
		if ((mask & (1u << i)) == 0)
			continue;
		if (!first)
			out += ",";
		out += table[i].name;
		first = false;
	}
	return out;
}

/* 0x811EF260 */
/* 0x811EF1E8 */
static __attribute__((noinline)) int readRecordString(dbutil::RefPtr<dbutil::Record> *rec,
						      int colIdx, char *dst, SceSize dstSize)
{
	if (dst == NULL || dstSize == 0u)
		return -1;
	dbutil::Value val;
	int ret = rec->m_ptr->GetValue(colIdx, &val);
	if (ret == 0) {
		if (val.type == 3) {
			SceSize len = static_cast<SceSize>(val.size);
			if (dstSize <= 1u) {
				len = 0u;
			} else {
				if (dstSize <= len)
					len = dstSize - 1u;
				sce_paf_strncpy(dst, val.data.text, len);
			}
			dst[len] = '\0';
			dst[dstSize - 1u] = '\0';
		} else {
			return -1;
		}
	}
	return ret;
}

/* 0x811EF260 */
int MusicCoreDbPlaylist::ReadTrackMeta(int index, int64_t reserved,
				       MusicCoreTrackMeta *outMeta, uint32_t mask)
{
	if (outMeta == NULL || mask == 0u)
		return MUSICCORE_ERR_PARAM;
	if (m_rejList == NULL || m_rejList->GetAt(0) == NULL)
		return MUSICCORE_ERR_INTERNAL;

	if (musicCoreIsTrackBlacklisted(reserved, 0u) == 1)
		return MUSICCORE_ERR_NOT_FOUND;

	if (index < 0 || index >= m_mainResult.m_rowCount)
		return MUSICCORE_ERR_NOT_FOUND;
	int64_t rowid = m_mainResult.GetRowid(index);

	if (m_dbConn != NULL) {
		dbutil::Connection *conn = NULL;
		int txRet = m_dbConn->BeginTransaction(0, &conn);
		if (txRet != 0)
			return txRet;
		paf::string sql("SELECT rowid FROM ");
		sql += "tbl_Music";
		sql += " WHERE mrid=";
		char idBuf[24];
		sce_paf_memset(idBuf, 0, sizeof(idBuf));
		sce_paf_snprintf(idBuf, 20u, "%llu", static_cast<unsigned long long>(rowid));
		sql += idBuf;

		int elapsed = 0;
		int execRet = (int)0x80103205u;
		while (execRet == (int)0x80103205u && elapsed < 10000) {
			execRet = conn->Execute(sql, NULL, 0, &m_mainResult, NULL, NULL);
			if (execRet == 0)
				break;
			if (execRet != (int)0x80103205u) {
				m_dbConn->EndTransaction(0);
				return MUSICCORE_ERR_NOT_FOUND;
			}
			elapsed += 50;
			sceKernelDelayThread(50000);
		}
		m_dbConn->EndTransaction(0);
		if (elapsed >= 10000)
			return MUSICCORE_ERR_INTERNAL;
	}

	paf::string cols = BuildColumnList(mask, 0);
	dbutil::RefPtr<dbutil::Record> rec;
	if (m_mainResult.OpenRecord(rowid, cols, &rec) != 0 || rec.m_ptr == NULL)
		return MUSICCORE_ERR_NOT_FOUND;

	outMeta->Reset();
	outMeta->m_trackId = rowid;
	outMeta->m_ownerPlaylist = this;
	outMeta->m_sourceType = 2;

	int colIdx = 0;
	for (uint32_t bit = 0; bit < 15u; ++bit) {
		if ((mask & (1u << bit)) == 0)
			continue;
		dbutil::Value val;
		if (rec->GetValue(colIdx, &val) == 0) {
			switch (bit) {
			case 0:
				outMeta->m_trackId = val.data.integer;
				break;
			case 1:
				outMeta->m_contentId = val.data.integer;
				break;
			case 2: {
				char rawPath[2049];
				if (readRecordString(&rec, colIdx, rawPath, sizeof(rawPath)) == 0) {
					musicCoreConvertMusicPath(rawPath, outMeta->m_path,
								  sizeof(outMeta->m_path), 1);
				}
				break;
			}
			case 3:
				outMeta->m_codecType = static_cast<int>(val.data.integer);
				break;
			case 4:
				outMeta->m_extraParam = static_cast<int>(val.data.integer);
				break;
			case 5:
				outMeta->m_status = static_cast<int>(val.data.integer);
				break;
			case 6: {
				uint64_t sz = static_cast<uint64_t>(val.data.integer);
				outMeta->m_fileSizeLo = static_cast<uint32_t>(sz & 0xFFFFFFFFu);
				outMeta->m_fileSizeHi = static_cast<uint32_t>(sz >> 32);
				break;
			}
			case 7:
				outMeta->m_channels = static_cast<int>(val.data.integer);
				break;
			case 8:
				outMeta->m_bitRate = static_cast<int>(val.data.integer);
				break;
			case 9:
				outMeta->m_sampleRate = static_cast<int>(val.data.integer);
				break;
			case 10:
				outMeta->m_durationMs = static_cast<int>(val.data.integer);
				break;
			case 11:
				outMeta->m_playCount = static_cast<int>(val.data.integer);
				break;
			case 13:
				outMeta->m_trackNumber = static_cast<int>(val.data.integer);
				break;
			default:
				break;
			}
		}
		++colIdx;
	}

	if (musicCoreIsBlacklisted(outMeta->m_contentId))
		return MUSICCORE_ERR_NOT_FOUND;

	return 0;
}

/* 0x811EFC0C */
__attribute__((noinline)) bool MusicCoreDbPlaylist::FindRowidIndex(int64_t rowid, uint32_t lo,
								   uint32_t hi, uint32_t *outIdx)
{
	if (m_mainResult.m_rowCount <= 0)
		return false;
	uint32_t maxIdx = static_cast<uint32_t>(m_mainResult.m_rowCount - 1);
	if (hi > maxIdx)
		hi = maxIdx;
	bool found = false;
	for (uint32_t i = lo; i <= hi; ++i) {
		int64_t cur = m_mainResult.GetRowid(static_cast<int>(i));
		if (cur < 0)
			return false;
		if (cur == rowid) {
			if (outIdx != NULL)
				*outIdx = i;
			return true;
		}
	}
	return found;
}

/* 0x811EFCD6 */
__attribute__((noinline)) int64_t MusicCoreDbPlaylist::LookupRowid(uint32_t index,
								   int64_t expectedRowid)
{
	if (index >= 0xFFFFFFFAu)
		return -1;
	if (m_info.m_trackCount == 0 || index >= static_cast<uint32_t>(m_mainResult.m_rowCount))
		return -1;

	int64_t rowid = m_mainResult.GetRowid(static_cast<int>(index));
	if (rowid < 0)
		rowid = -1;
	if (expectedRowid != -1) {
		bool matched = (rowid != -1 && rowid == expectedRowid);
		if (rowid != -1 && !matched) {
			uint32_t lo = (index >= 15u) ? (index - 15u) : 0u;
			uint32_t hi = (index + 16u > static_cast<uint32_t>(m_info.m_trackCount))
				? static_cast<uint32_t>(m_info.m_trackCount - 1)
				: (index + 15u);
			uint32_t foundIdx = 0;
			matched = FindRowidIndex(expectedRowid, lo, hi, &foundIdx);
			if (matched)
				m_info.m_curIndex = static_cast<int>(foundIdx);
		}
		if (!matched) {
			uint32_t foundIdx = 0;
			matched = FindRowidIndex(expectedRowid, 0u,
						 static_cast<uint32_t>(m_info.m_trackCount - 1),
						 &foundIdx);
			if (matched)
				m_info.m_curIndex = static_cast<int>(foundIdx);
		}
		if (!matched)
			rowid = -1;
	}
	return rowid;
}

/* 0x811EFA26 */
__attribute__((noinline)) int MusicCoreDbPlaylist::ReadTrackMetaFull(int64_t rowid,
								     MusicCoreTrackMeta *outMeta)
{
	if (m_dbConn == NULL)
		return MUSICCORE_ERR_PARAM;

	int ret = ReadTrackMeta(m_info.m_curIndex, rowid, outMeta, 0x7FFFu);
	if (ret == 0) {
		if (musicCoreConvertMusicPathToLocal(outMeta->m_path, outMeta->m_path, 2049u) != 0)
			return MUSICCORE_ERR_INTERNAL;
		int64_t contentId = -1;
		MusicCoreRejTrackNode *node =
			static_cast<MusicCoreRejTrackNode *>(m_rejList->GetAt(0));
		if (node == NULL)
			return MUSICCORE_ERR_INTERNAL;
		if (node->m_idType == 2) {
			paf::string cols = BuildColumnList(2u, 0);
			dbutil::RefPtr<dbutil::Record> rec;
			if (m_mainResult.OpenRecord(rowid, cols, &rec) != 0) {
				ret = MUSICCORE_ERR_NOT_FOUND;
			} else {
				dbutil::Value val;
				if (rec.m_ptr != NULL && rec->GetValue(0, &val) == 0 && val.type == 1)
					contentId = val.data.integer;
			}
		}
		outMeta->m_trackId = rowid;
		outMeta->m_contentId = contentId;
	}
	return ret;
}

/* 0x811EFF36 */
__attribute__((noinline)) int64_t musicCoreQueryMridByPath(const char *path,
							   dbutil::Connection *conn)
{
	int64_t mrid = -1;
	if (path == NULL || conn == NULL || sce_paf_strlen(path) == 0u)
		return mrid;

	paf::string sql("SELECT mrid FROM tbl_Music WHERE content_path='");
	sql += path;
	sql += "';";

	dbutil::RowidResult res;
	if (conn->Execute(sql, NULL, 0, &res, NULL, NULL) == 0 && res.m_rowCount != 0) {
		paf::string col("mrid");
		dbutil::RefPtr<dbutil::Record> rec;
		if (res.OpenRecord(0, col, &rec) == 0 && rec.m_ptr != NULL) {
			dbutil::Value val;
			if (rec->GetValue(0, &val) == 0 && val.type == 1)
				mrid = val.data.integer;
		}
	}
	return mrid;
}

/* 0x811EFE48 */
int MusicCoreDbPlaylist::RefreshOrder()
{
	m_mutex.Lock();
	if (m_valid != 1) {
		m_mutex.Unlock();
		return MUSICCORE_ERR_NO_MEDIA;
	}
	if (m_mainResult.Refresh(NULL, NULL) != 0) {
		m_mutex.Unlock();
		return MUSICCORE_ERR_NO_MEDIA;
	}
	m_info.m_trackCount = m_mainResult.m_rowCount;
	m_mutex.Unlock();
	return 0;
}

/* 0x811F01BC */
int MusicCoreDbPlaylist::OpenShuffle(int seed, int64_t trackId, uint8_t *outOpened, int flag)
{
	uint32_t orderId = 0;
	AcquireOrderList(&orderId, outOpened);
	if (m_valid == 0)
		return MUSICCORE_ERR_NO_MEDIA;

	int ret = 0;
	if (!(orderId == static_cast<uint32_t>(GetPlaylistId()) &&
	      flag == 0 && m_info.m_shuffleMode == seed)) {
		ret = ReseedShuffle(seed, trackId);
	}
	if (ret == 0) {
		int cnt = m_mainResult.m_rowCount;
		m_info.m_trackCount = cnt;
		m_info.m_shuffleMode = seed;
		if (cnt != 0) {
			if (trackId == -1) {
				if (m_info.m_curIndex == -2)
					m_info.m_curIndex = 0;
			} else {
				uint32_t foundIdx = 0;
				if (FindRowidIndex(trackId, 0u, static_cast<uint32_t>(cnt - 1), &foundIdx))
					m_info.m_curIndex = static_cast<int>(foundIdx);
				else
					m_info.m_curIndex = -2;
			}
		} else {
			m_info.m_curIndex = -2;
		}
	}
	return ret;
}

/* 0x811EEEAE */
int MusicCoreDbPlaylist::CloseShuffle(int mode)
{
	(void)mode;
	m_info.m_shuffleMode = 0;
	return 0;
}

/* 0x811F02CA */
int MusicCoreDbPlaylist::ReseedShuffle(int seed, int64_t trackId)
{
	m_mutex.Lock();
	if (m_valid != 1) {
		m_mutex.Unlock();
		return MUSICCORE_ERR_NO_MEDIA;
	}
	m_info.m_shuffleMode = seed;
	m_mainResult.ShuffleOrder(seed, trackId);
	m_mutex.Unlock();
	return 0;
}

/* 0x811F034C: MusicCoreDbTagCache::LockAndQuery */
struct MusicCoreDbTagCache {
	int64_t cachedMrid;			/* +0x00 */
	dbutil::RefPtr<dbutil::Record> record;	/* +0x08 */
	paf::thread::Mutex mutex;		/* +0x10 */
	SceRtcTick ctimeTick;			/* +0x30 */
	SceRtcTick mtimeTick;			/* +0x38 */

	MusicCoreDbTagCache()
		: cachedMrid(-1),
		  record(),
		  mutex("SceShellMusicCoreDbTagCache", 0)
	{
		ctimeTick.tick = 0;
		mtimeTick.tick = 0;
	}

	__attribute__((noinline)) int LockAndQuery(int64_t mrid, const char *filePath,
						   MusicCoreDbConn *dbConn,
						   dbutil::RowidResult *outResult)
	{
		mutex.Lock();
		if (cachedMrid != -1 && mrid == -1)
			return 0;

		if (cachedMrid != -1 && mrid == cachedMrid) {
			SceIoStat st;
			if (filePath != NULL && sceIoGetstat(filePath, &st) == 0) {
				SceRtcTick ct;
				SceRtcTick mt;
				sceRtcGetTick(&st.st_ctime, &ct);
				sceRtcGetTick(&st.st_mtime, &mt);
				if (ct.tick == ctimeTick.tick && mt.tick == mtimeTick.tick)
					return 0;
			}
			if (cachedMrid != -1) {
				if (record.m_ptr != NULL) {
					record.m_ptr->Release();
					record.m_ptr = NULL;
				}
				cachedMrid = -1;
			}
		} else {
			if (mrid == -1) {
				mutex.Unlock();
				return MUSICCORE_ERR_NOT_FOUND;
			}
			if (cachedMrid != -1) {
				if (record.m_ptr != NULL) {
					record.m_ptr->Release();
					record.m_ptr = NULL;
				}
				cachedMrid = -1;
			}
		}

		if (dbConn == NULL || outResult == NULL) {
			mutex.Unlock();
			return MUSICCORE_ERR_PARAM;
		}

		dbutil::Connection *conn = NULL;
		int err = dbConn->BeginTransaction(0, &conn);
		if (err != 0) {
			mutex.Unlock();
			return err;
		}
		mutex.Unlock();

		paf::string sql("SELECT rowid FROM ");
		paf::string tbl("");
		tbl += "tbl_Music";
		sql.append(tbl);
		char idBuf[21];
		sce_paf_memset(idBuf, 0, sizeof(idBuf));
		sce_paf_snprintf(idBuf, 20u, "%lld", static_cast<long long>(mrid));
		sql += " WHERE mrid=";
		sql += idBuf;

		int execRet = (int)0x80103205u;
		int waitedMs = 0;
		while (execRet == (int)0x80103205u && waitedMs < 10000) {
			execRet = conn->Execute(sql, 0, 0, outResult, 0, 0);
			if (execRet == 0)
				break;
			if (execRet != (int)0x80103205u) {
				err = MUSICCORE_ERR_NOT_FOUND;
				break;
			}
			waitedMs += 50;
			sceKernelDelayThread(50000);
		}

		paf::string cols("");
		cols += "album_name";
		cols += ", ";
		cols += "title";
		cols += ", ";
		cols += "artist";
		if (outResult->OpenRecord(0, cols, &record) != 0)
			err = MUSICCORE_ERR_NOT_FOUND;

		dbConn->EndTransaction(0);
		mutex.Lock();
		cachedMrid = mrid;
		SceIoStat st2;
		sceIoGetstat(filePath, &st2);
		if (err == 0) {
			sceRtcGetTick(&st2.st_ctime, &ctimeTick);
			sceRtcGetTick(&st2.st_mtime, &mtimeTick);
		}
		return err;
	}
};

/* 0x811F0A26 */
int MusicCoreDbPlaylist::QueryTags(int64_t contentId, const char *path, void *outTags)
{
	MusicCoreTagQueryOut *out = static_cast<MusicCoreTagQueryOut *>(outTags);
	if (out == NULL)
		return 0;

	if (contentId == -2) {
		MusicCoreDbTagCache tmpCache;
		dbutil::RowidResult tmpRes;
		int qret = tmpCache.LockAndQuery(contentId, path, m_dbConn, &tmpRes);
		tmpCache.mutex.Unlock();
		return qret;
	}

	m_mutex.Lock();
	if (m_valid != 1 || m_dbConn == NULL) {
		m_mutex.Unlock();
		return MusicCorePlaylistBase::QueryTags(contentId, path, outTags);
	}

	dbutil::Connection *conn = NULL;
	if (m_dbConn->BeginTransaction(0, &conn) != 0) {
		m_mutex.Unlock();
		return MusicCorePlaylistBase::QueryTags(contentId, path, outTags);
	}

	char sqlBuf[256];
	sce_paf_snprintf(sqlBuf, sizeof(sqlBuf),
			 "SELECT title,artist,album FROM tbl_Music WHERE mrid=%lld",
			 static_cast<long long>(contentId));
	paf::string queryStr;
	queryStr.assign(sqlBuf, sce_paf_strlen(sqlBuf));

	dbutil::RefPtr<dbutil::Statement> stmt;
	if (conn->Prepare(queryStr, &stmt) == 0 && stmt.m_ptr != NULL) {
		stmt->Reset();
		if (stmt->Step(0) == 0) {
			if (out->mutex != NULL)
				out->mutex->Lock();
			dbutil::Value titleVal, artistVal, albumVal;
			if (out->titleBuf != NULL && out->titleSize > 0 &&
			    stmt->GetValue(0, &titleVal) == 0 && titleVal.data.text != NULL) {
				sce_paf_strncpy(out->titleBuf, titleVal.data.text, out->titleSize - 1u);
				out->titleBuf[out->titleSize - 1u] = '\0';
			}
			if (out->artistBuf != NULL && out->artistSize > 0 &&
			    stmt->GetValue(1, &artistVal) == 0 && artistVal.data.text != NULL) {
				sce_paf_strncpy(out->artistBuf, artistVal.data.text, out->artistSize - 1u);
				out->artistBuf[out->artistSize - 1u] = '\0';
			}
			if (out->albumBuf != NULL && out->albumSize > 0 &&
			    stmt->GetValue(2, &albumVal) == 0 && albumVal.data.text != NULL) {
				sce_paf_strncpy(out->albumBuf, albumVal.data.text, out->albumSize - 1u);
				out->albumBuf[out->albumSize - 1u] = '\0';
			}
			if (out->mutex != NULL)
				out->mutex->Unlock();
		}
	}
	m_dbConn->EndTransaction(0);
	m_mutex.Unlock();
	return 0;
}

/* 0x811F0C02 */
int MusicCoreDbPlaylist::GetTrackIndex(int index)
{
	return index;
}

/* 0x811F0C20 */
int MusicCoreDbPlaylist::UpdateColumns(int64_t rowid, MusicCoreDbColSpec *specs, uint32_t count)
{
	if (specs == NULL || count == 0)
		return 0;

	uint32_t firstDirty = 0;
	while (firstDirty < count && specs[firstDirty].dirty != 1)
		++firstDirty;
	if (firstDirty >= count)
		return 0;

	MusicCoreRejTrackNode *trackNode = static_cast<MusicCoreRejTrackNode *>(m_rejList->GetAt(0));
	if (trackNode == NULL)
		return 0;

	int64_t mrid = 0;
	if (trackNode->m_idType == 0) {
		mrid = rowid;
	} else if (trackNode->m_idType == 2) {
		paf::string cols = BuildColumnList(1u, 1);
		dbutil::RefPtr<dbutil::Record> rec;
		if (m_mainResult.OpenRecord(rowid, cols, &rec) != 0 || rec.m_ptr == NULL)
			return 0;
		dbutil::Value val;
		if (rec->GetValue(0, &val) == 0 && val.type == 1)
			mrid = val.data.integer;
	} else {
		return 0;
	}

	char idBuf[21];
	sce_paf_memset(idBuf, 0, sizeof(idBuf));
	sce_paf_snprintf(idBuf, 20u, "%llu", static_cast<unsigned long long>(mrid));

	paf::string sql;
	sql += "UPDATE ";
	sql += "tbl_Music";
	sql += " ";
	sql += "SET";

	bool isFirst = true;
	for (uint32_t i = 0; i < count; ++i) {
		if (specs[i].dirty != 1)
			continue;
		if (isFirst)
			isFirst = false;
		else
			sql += ",";
		sql += " ";
		sql += specs[i].name;
		sql += "=";

		char valBuf[21];
		if (specs[i].type == 1) {
			int64_t v = *static_cast<const int64_t *>(specs[i].valuePtr);
			sce_paf_snprintf(valBuf, 20u, "%lld", static_cast<long long>(v));
			sql += valBuf;
		} else if (specs[i].type == 2) {
			int v = *static_cast<const int *>(specs[i].valuePtr);
			sce_paf_snprintf(valBuf, 20u, "%d", v);
			sql += valBuf;
		} else {
			sql += "'";
			sql += static_cast<const char *>(specs[i].valuePtr);
			sql += "'";
		}
	}

	sql += " ";
	sql += "WHERE mrid=";
	sql += idBuf;

	dbutil::Connection *conn = NULL;
	if (m_dbConn->BeginTransaction(1, &conn) == 0) {
		conn->Execute(sql, 0, NULL, NULL, NULL, NULL);
		m_dbConn->EndTransaction(1);
	}
	return 0;
}

/* 0x811F1428 */
int MusicCoreDbPlaylist::FetchTrack(int index, MusicCoreTrackMeta *outSlot, int64_t reserved)
{
	m_mutex.Lock();
	if (m_valid == 0) {
		m_mutex.Unlock();
		return MUSICCORE_ERR_NO_MEDIA;
	}
	if (m_info.m_trackCount == 0) {
		m_mutex.Unlock();
		return MUSICCORE_ERR_END;
	}

	uint8_t wrapped = 0;
	int mappedIdx = MapRequestIndex(index, m_info.m_curIndex, &wrapped);
	if (mappedIdx == -2) {
		int err = MUSICCORE_ERR_PREV_END;
		if (index != -3)
			err = (index == -4) ? MUSICCORE_ERR_NEXT_END : MUSICCORE_ERR_NOT_FOUND;
		m_mutex.Unlock();
		return err;
	}
	if (mappedIdx >= m_info.m_trackCount) {
		m_mutex.Unlock();
		return MUSICCORE_ERR_INTERNAL;
	}

	int slotIdx = -1;
	for (int i = 0; i < 4; ++i) {
		if (m_slots[i].m_slotToken == -1) {
			slotIdx = i;
			break;
		}
	}
	if (slotIdx < 0) {
		m_mutex.Unlock();
		return MUSICCORE_ERR_INTERNAL;
	}

	int64_t rowid = LookupRowid(static_cast<uint32_t>(mappedIdx), reserved);
	int ret = (rowid >= 0)
		? ReadTrackMetaFull(rowid, &m_slots[slotIdx])
		: MUSICCORE_ERR_NOT_FOUND;
	if (ret != 0) {
		m_slots[slotIdx].Reset();
		m_mutex.Unlock();
		return ret;
	}
	m_slots[slotIdx].m_slotToken = slotIdx;
	if (outSlot != NULL)
		outSlot->CopyFieldsFrom(m_slots[slotIdx]);
	m_mutex.Unlock();
	return 0;
}

/* 0x811F1728 */
int MusicCoreDbPlaylist::CommitTrack(MusicCoreTrackMeta *slot, MusicCoreTrackMeta *meta)
{
	if (meta == NULL)
		return MUSICCORE_ERR_PARAM;

	m_mutex.Lock();
	if (m_valid == 0) {
		m_mutex.Unlock();
		return MUSICCORE_ERR_NO_MEDIA;
	}

	MusicCoreDbColSpec specs[15];
	sce_paf_memcpy(specs, kMusicTableCols, sizeof(specs));

	int playCount = meta->m_playCount;
	int resumePos = meta->m_trackNumber;
	if (slot == NULL || slot->m_playCount != playCount) {
		specs[11].dirty = 1;
		specs[11].valuePtr = &playCount;
	}
	if (slot == NULL || slot->m_trackNumber != resumePos) {
		specs[13].dirty = 1;
		specs[13].valuePtr = &resumePos;
	}

	paf::string nowStr;
	dbutil::Connection *conn = NULL;
	if (m_dbConn->BeginTransaction(0, &conn) == 0) {
		paf::string timeSql;
		const char *q = "select strftime(\"%Y-%m-%dT%H:%M:%f\",\"now\");";
		timeSql.assign(q, sce_paf_strlen(q));
		dbutil::RefPtr<dbutil::Statement> stmt;
		if (conn->Prepare(timeSql, &stmt) == 0 && stmt.m_ptr != NULL) {
			stmt->Reset();
			if (stmt->Step(0) == 0) {
				dbutil::Value val;
				if (stmt->GetValue(0, &val) == 0 && val.data.text != NULL) {
					const char *s = val.data.text;
					nowStr.assign(s, sce_paf_strlen(s));
					specs[14].dirty = 1;
					specs[14].valuePtr = const_cast<char *>(nowStr.c_str());
				}
			}
		}
		m_dbConn->EndTransaction(0);
	}

	UpdateColumns(meta->m_trackId, specs, 15u);
	m_mutex.Unlock();
	return 0;
}

/* 0x811F1A94 */
int MusicCoreDbPlaylist::CheckTrackValid(int64_t primaryId, int64_t fallbackId, int64_t *outId)
{
	int64_t candidates[2];
	candidates[0] = primaryId;
	candidates[1] = fallbackId;

	m_mutex.Lock();
	if (m_valid != 1 || (m_dirtyFlag = 0, m_mainResult.Refresh(NULL, NULL) != 0)) {
		m_mutex.Unlock();
		return MUSICCORE_ERR_NO_MEDIA;
	}

	int savedShuffle = m_info.m_shuffleMode;
	uint8_t opened = 1;
	int ret = OpenShuffle(0, -1, &opened, 1);
	if (ret != 0) {
		m_mutex.Unlock();
		return ret;
	}

	int err = MUSICCORE_ERR_END;
	for (int i = 0; i < 2; ++i) {
		uint32_t count = static_cast<uint32_t>(m_mainResult.m_rowCount);
		m_info.m_trackCount = static_cast<int>(count);
		if (count == 0) {
			err = MUSICCORE_ERR_END;
			m_info.m_curIndex = -2;
			break;
		}
		uint32_t foundIdx = 0xFFFFFFFEu;
		if (FindRowidIndex(candidates[i], 0, count - 1u, &foundIdx)) {
			*outId = candidates[i];
			m_info.m_curIndex = static_cast<int>(foundIdx);
			err = 0;
			break;
		}
		err = MUSICCORE_ERR_NOT_FOUND;
		m_info.m_curIndex = -2;
	}

	if (savedShuffle != 0 && err == 0) {
		if (OpenShuffle(savedShuffle, *outId, &opened, 0) != 0) {
			m_mutex.Unlock();
			return MUSICCORE_ERR_INTERNAL;
		}
	}
	m_mutex.Unlock();
	return err;
}

/* 0x811F1C00 */
int MusicCoreDbPlaylist::GetDirtyFlag(uint8_t *outDirty, uint8_t refresh)
{
	m_mutex.Lock();
	if (m_valid == 0) {
		m_mutex.Unlock();
		return MUSICCORE_ERR_NO_MEDIA;
	}
	if (refresh == 1) {
		m_mainResult.m_lock.Lock();
		uint8_t dirty = m_mainResult.m_changed ? 1 : 0;
		m_mainResult.m_lock.Unlock();
		m_dirtyFlag = dirty;
		*outDirty = dirty;
	} else {
		*outDirty = m_dirtyFlag;
	}
	m_mutex.Unlock();
	return 0;
}

/* ==================================================================
 * MusicCoreUriPlaylist (vtable 0x81533654, 0x811F1CE0..0x811F2147)
 * ================================================================== */

/* 0x811F1CE0 */
MusicCoreUriPlaylist::MusicCoreUriPlaylist(MusicCoreRejList *rejList, int shuffleMode,
					   int unusedA, int unusedB,
					   MusicCoreOrderListFactory *orderList)
	: MusicCorePlaylistBase(rejList, orderList)
{
	(void)unusedA;
	(void)unusedB;
	if (m_rejList == NULL)
		return;
	MusicCoreRejNode *node = m_rejList->GetAt(0);
	while (node != NULL) {
		if (node->m_nodeId != 1u)
			return;
		node = node->m_next;
	}

	m_info.m_trackCount = static_cast<int>(m_rejList->m_count);
	m_info.m_shuffleMode = shuffleMode;
	uint8_t wrapped = 0;
	m_info.m_curIndex = MapRequestIndex(-5, m_info.m_curIndex, &wrapped);

	MusicCoreRejNode *cur = m_rejList->GetAt(0);
	for (uint32_t i = 0; i < static_cast<uint32_t>(m_info.m_trackCount) && cur != NULL; ++i) {
		MusicCoreRejUriNode *u = static_cast<MusicCoreRejUriNode *>(cur);
		u->m_status = 2;
		u->m_flag = 0;
		u->m_playCount = 0;
		u->m_resumePos = 0;
		cur = cur->m_next;
	}

	m_mutex.Lock();
	m_valid = 1;
	m_mutex.Unlock();
}

/* 0x814265A4 */
int MusicCoreUriPlaylist::CheckTrackValid(int64_t primaryId, int64_t fallbackId, int64_t *outId)
{
	(void)fallbackId;
	*outId = primaryId;
	return 0;
}

/* 0x811F1DF8 */
void MusicCoreUriPlaylist::NotifyCurTrack(int curIdx, const int64_t *contentId)
{
	(void)contentId;
	m_mutex.Lock();
	if (m_valid == 1 && curIdx >= 0 && curIdx < m_info.m_trackCount)
		m_info.m_curIndex = curIdx;
	m_mutex.Unlock();
}

/* 0x811F1E48 */
__attribute__((noinline)) void MusicCoreUriPlaylist::SetTrackId(uint32_t index, int64_t trackId)
{
	if (m_rejList != NULL) {
		MusicCoreRejUriNode *u =
			static_cast<MusicCoreRejUriNode *>(m_rejList->GetAt(index));
		if (u != NULL)
			u->m_trackId = trackId;
	}
}

/* 0x811F1DAC */
int MusicCoreUriPlaylist::RefreshOrder()
{
	m_mutex.Lock();
	if (m_valid != 1) {
		m_mutex.Unlock();
		return MUSICCORE_ERR_NO_MEDIA;
	}
	m_mutex.Unlock();
	return 0;
}

/* 0x814265B0 */
int MusicCoreUriPlaylist::OpenShuffle(int seed, int64_t trackId, uint8_t *outOpened, int flag)
{
	(void)outOpened;
	(void)flag;
	return ReseedShuffle(seed, trackId);
}

/* 0x81409E2C */
int MusicCoreUriPlaylist::CloseShuffle(int mode)
{
	(void)mode;
	return 0;
}

/* 0x81409E2C */
int MusicCoreUriPlaylist::ReseedShuffle(int seed, int64_t trackId)
{
	(void)seed;
	(void)trackId;
	return 0;
}

/* 0x81409544 */
int MusicCoreUriPlaylist::GetTrackIndex(int index)
{
	return index;
}

/* 0x811F1E60 */
int MusicCoreUriPlaylist::FetchTrack(int index, MusicCoreTrackMeta *outSlot, int64_t reserved)
{
	(void)reserved;
	m_mutex.Lock();
	if (m_valid == 0) {
		m_mutex.Unlock();
		return MUSICCORE_ERR_NO_MEDIA;
	}
	if (m_info.m_trackCount == 0) {
		m_mutex.Unlock();
		return MUSICCORE_ERR_END;
	}

	uint8_t wrapped = 0;
	int mappedIdx = MapRequestIndex(index, m_info.m_curIndex, &wrapped);
	if (mappedIdx == -2) {
		int err = MUSICCORE_ERR_PREV_END;
		if (index != -3)
			err = (index == -4) ? MUSICCORE_ERR_NEXT_END : MUSICCORE_ERR_NOT_FOUND;
		m_mutex.Unlock();
		return err;
	}
	if (mappedIdx >= m_info.m_trackCount) {
		m_mutex.Unlock();
		return MUSICCORE_ERR_INTERNAL;
	}

	MusicCoreRejUriNode *u = static_cast<MusicCoreRejUriNode *>(
		m_rejList->GetAt(static_cast<uint32_t>(mappedIdx)));
	if (u == NULL) {
		m_mutex.Unlock();
		return MUSICCORE_ERR_NOT_FOUND;
	}

	int slotIdx = -1;
	for (int i = 0; i < 4; ++i) {
		if (m_slots[i].m_slotToken == -1) {
			slotIdx = i;
			break;
		}
	}
	if (slotIdx < 0) {
		m_mutex.Unlock();
		return MUSICCORE_ERR_INTERNAL;
	}

	MusicCoreTrackMeta *dst = &m_slots[slotIdx];
	dst->Reset();
	dst->m_trackId = mappedIdx;
	dst->m_contentId = mappedIdx;
	dst->m_ownerPlaylist = this;
	dst->m_sourceType = 1;
	dst->m_status = u->m_status;
	dst->m_playCount = u->m_playCount;
	dst->m_trackNumber = u->m_resumePos;
	if (u->m_uriPtr != NULL)
		sce_paf_strncpy(dst->m_path, u->m_uriPtr, sizeof(dst->m_path) - 1u);
	dst->m_path[sizeof(dst->m_path) - 1u] = '\0';
	dst->m_slotToken = slotIdx;

	if (outSlot != NULL)
		outSlot->CopyFieldsFrom(*dst);
	m_mutex.Unlock();
	return 0;
}

/* 0x811F2072 */
int MusicCoreUriPlaylist::CommitTrack(MusicCoreTrackMeta *slot, MusicCoreTrackMeta *meta)
{
	(void)slot;
	if (meta == NULL)
		return MUSICCORE_ERR_PARAM;

	m_mutex.Lock();
	if (m_valid == 0) {
		m_mutex.Unlock();
		return MUSICCORE_ERR_NO_MEDIA;
	}
	MusicCoreRejUriNode *u = static_cast<MusicCoreRejUriNode *>(
		m_rejList->GetAt(static_cast<uint32_t>(meta->m_trackId)));
	if (u != NULL) {
		u->m_status = meta->m_status;
		u->m_playCount = meta->m_playCount;
		u->m_resumePos = meta->m_trackNumber;
	}
	m_mutex.Unlock();
	return 0;
}
