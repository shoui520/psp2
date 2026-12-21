/*
 * musiccore_playlists.h: MusicCore playlist hierarchy, rejection nodes,
 * shuffled RowidResult, blacklist, and path helpers
 * (3.650.011-CEX: 0x811EEC40..0x811F294C, 0x811F5DA8..0x811F60E4).
 */
#ifndef MUSICCORE_PLAYLISTS_H
#define MUSICCORE_PLAYLISTS_H

#include <stdint.h>
#include <std/string.h>
#include <dbutil/rowid_result.h>
#include <dbutil/record.h>
#include <thread/thread.h>
#include "musiccore_track_meta.h"
#include "musiccore_rejlist.h"
#include "musiccore_db_mgr.h"

class MusicCoreRejTrackNode : public MusicCoreRejNode {
public:
	MusicCoreRejTrackNode(const char *sql, int idType, int startIdx,
			      uint32_t listIdLo, uint32_t listIdHi,
			      uint32_t allocSize, uint32_t reqSize,
			      int paramA, int repeatMode);
	static void operator delete(void *p) {
		if (p != 0)
			static_cast<MusicCoreRejTrackNode *>(p)->~MusicCoreRejTrackNode();
	}
	virtual ~MusicCoreRejTrackNode() {}
	virtual uint32_t GetSize() const { return 0x830u; }

	char m_sql[0x804];		/* +0x10..+0x813 */
	int m_idType;			/* +0x814 */
	int m_startIdx;			/* +0x818 */
	int m_pad;			/* +0x81C */
	uint32_t m_listIdLo;		/* +0x820 */
	uint32_t m_listIdHi;		/* +0x824 */
	int m_paramA;			/* +0x828 */
	int m_repeatMode;		/* +0x82C */
};

class MusicCoreRejUriNode : public MusicCoreRejNode {
public:
	MusicCoreRejUriNode(const char *uri, int uriFlag, uint32_t allocSize, uint32_t reqSize);
	static void operator delete(void *p) {
		if (p != 0)
			static_cast<MusicCoreRejUriNode *>(p)->~MusicCoreRejUriNode();
	}
	virtual ~MusicCoreRejUriNode() {}
	virtual uint32_t GetSize() const {
		return (static_cast<uint32_t>(sce_paf_strlen(m_uriPtr)) & ~7u) + 0x58u;
	}

	int m_uriPad;			/* +0x10 */
	int m_status;			/* +0x14 */
	char *m_uriPtr;			/* +0x18 */
	int m_uriPtrPad;		/* +0x1C */
	int64_t m_trackId;		/* +0x20 */
	int m_trackIndex;		/* +0x28 */
	int m_extra[5];			/* +0x2C..+0x3F */
	uint8_t m_flag;			/* +0x40 */
	uint8_t m_flagPad[3];		/* +0x41..+0x43 */
	int m_playCount;		/* +0x44 */
	int m_resumePos;		/* +0x48 */
	int m_uriFlag;			/* +0x4C */
};

class MusicCoreShuffleRowidResult : public dbutil::RowidResult {
public:
	MusicCoreShuffleRowidResult();
	virtual ~MusicCoreShuffleRowidResult();

	int ShuffleOrder(int seed, int64_t pinRowid);
	int RestoreOrder();

	uint32_t m_rngState;		/* +0x64 */
};

struct MusicCoreDbColSpec {
	const char *name;		/* +0x00 */
	int type;			/* +0x04 */
	uint8_t dirty;			/* +0x08 */
	uint8_t pad[3];			/* +0x09..+0x0B */
	void *valuePtr;			/* +0x0C */
	uint32_t valueSize;		/* +0x10 */
};

class MusicCoreDbPlaylist : public MusicCorePlaylistBase {
public:
	MusicCoreDbPlaylist(MusicCoreRejList *rejList, MusicCoreDbConn *dbConn,
			    int unusedA, int unusedB, MusicCoreOrderListFactory *orderList);
	virtual ~MusicCoreDbPlaylist();

	virtual int CheckTrackValid(int64_t primaryId, int64_t fallbackId, int64_t *outId);
	virtual int GetDirtyFlag(uint8_t *outDirty, uint8_t refresh);
	virtual int RefreshOrder();
	virtual int OpenShuffle(int seed, int64_t trackId, uint8_t *outOpened, int flag);
	virtual int CloseShuffle(int mode);
	virtual int ReseedShuffle(int seed, int64_t trackId);
	virtual int QueryTags(int64_t contentId, const char *path, void *outTags);
	virtual int GetTrackIndex(int index);
	virtual int FetchTrack(int index, MusicCoreTrackMeta *outSlot, int64_t reserved);
	virtual int CommitTrack(MusicCoreTrackMeta *slot, MusicCoreTrackMeta *meta);
	void SetTrackId(uint32_t index, int64_t trackId);

	int ExecuteQuery(const char *sql);
	paf::string BuildColumnList(uint32_t mask, int mode);
	int ReadTrackMeta(int index, int64_t reserved, MusicCoreTrackMeta *outMeta, uint32_t mask);
	int ReadTrackMetaFull(int64_t rowid, MusicCoreTrackMeta *outMeta);
	int64_t LookupRowid(uint32_t index, int64_t expectedRowid);
	bool FindRowidIndex(int64_t rowid, uint32_t lo, uint32_t hi, uint32_t *outIdx);
	int UpdateColumns(int64_t rowid, MusicCoreDbColSpec *specs, uint32_t count);

	MusicCoreShuffleRowidResult m_mainResult;	/* +0x2208..+0x226F */
	dbutil::RowidResult m_subResult;		/* +0x2270..+0x22D3 */
	uint32_t m_subAlign;				/* +0x22D4 */
	MusicCoreDbConn *m_dbConn;			/* +0x22D8 */
	uint8_t m_dirtyFlag;				/* +0x22DC */
	uint8_t m_dirtyPad[3];				/* +0x22DD..+0x22DF */
	int64_t m_cachedRowid;				/* +0x22E0 */
	dbutil::Record *m_cachedRecord;			/* +0x22E8 */
	uint32_t m_recAlign;				/* +0x22EC */
	paf::thread::Mutex m_recMutex;			/* +0x22F0..+0x230F */
	uint8_t m_extraA[8];				/* +0x2310..+0x2317 */
	uint8_t m_extraB[8];				/* +0x2318..+0x231F */
};

class MusicCoreUriPlaylist : public MusicCorePlaylistBase {
public:
	MusicCoreUriPlaylist(MusicCoreRejList *rejList, int shuffleMode,
			     int unusedA, int unusedB, MusicCoreOrderListFactory *orderList);
	virtual ~MusicCoreUriPlaylist() {}

	virtual int CheckTrackValid(int64_t primaryId, int64_t fallbackId, int64_t *outId);
	virtual void NotifyCurTrack(int curIdx, const int64_t *contentId);
	virtual int RefreshOrder();
	virtual int OpenShuffle(int seed, int64_t trackId, uint8_t *outOpened, int flag);
	virtual int CloseShuffle(int mode);
	virtual int ReseedShuffle(int seed, int64_t trackId);
	virtual int GetTrackIndex(int index);
	virtual int FetchTrack(int index, MusicCoreTrackMeta *outSlot, int64_t reserved);
	virtual int CommitTrack(MusicCoreTrackMeta *slot, MusicCoreTrackMeta *meta);
	void SetTrackId(uint32_t index, int64_t trackId);
};

int musicCoreBlacklistAdd(const int64_t *ids, uint32_t count, int extra);
int musicCoreBlacklistClear();
bool musicCoreIsBlacklisted(int64_t id);

int musicCoreConvertMusicPath(const char *src, char *dst, uint32_t dstSize,
			      uint8_t toMusic0);
int musicCoreConvertMusicPathToLocal(const char *src, char *dst, uint32_t dstSize);
int64_t musicCoreQueryMridByPath(const char *path, dbutil::Connection *conn);
bool musicCoreIsMusic0Path(const char *path);

#endif /* MUSICCORE_PLAYLISTS_H */
