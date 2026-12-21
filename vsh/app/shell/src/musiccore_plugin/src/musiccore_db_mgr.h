/*
 * musiccore_db_mgr.h: command sender interface for the MusicCore DB/decoder
 * manager thread (3.650.011-CEX: 0x811E050A..0x811E0F6C).
 */
#ifndef MUSICCORE_DB_MGR_H
#define MUSICCORE_DB_MGR_H

#include <stdint.h>
#include <scetypes.h>
#include <dbutil/connection.h>
#include <thread/thread.h>
#include "musiccore_msgqueue.h"

struct MusicCoreDbTag {
	uint32_t handleId;
	union {
		uint32_t tagWord;
		struct {
			uint32_t seqId : 15;
			uint32_t urgent : 1;
			uint32_t cmdCode : 16;
		};
	};
} __attribute__((aligned(8)));

struct MusicCoreDbSlotEntry {
	uint32_t slotId;		/* +0x00 */
	uint8_t active;			/* +0x04 */
	uint8_t entryAlign[3];		/* +0x05 */
	uint64_t cookie;		/* +0x08 */
	uint32_t extra;			/* +0x10 */
	uint32_t tailAlign;		/* +0x14 */
};

class MusicCoreDbConn {
public:
	MusicCoreDbConn();
	virtual ~MusicCoreDbConn();
	virtual int Open(const char *path, uint8_t *outOpened);
	virtual int Close();
	virtual int BeginTransaction(int writeMode, dbutil::Connection **outConn);
	virtual void EndTransaction(int mode);

	uint32_t m_alignPad;			/* +0x04 */
	dbutil::Connection m_conn;		/* +0x08..+0xBF */
	paf::thread::Mutex m_exclMutex;		/* +0xC0..+0xDF */
	uint8_t m_open;				/* +0xE0 */
	uint8_t m_openAlign[7];			/* +0xE1..+0xE7 */
};

class MusicCoreRegistry {
public:
	MusicCoreRegistry();
	virtual ~MusicCoreRegistry();
	virtual int LoadMusicConfig(uint32_t *outConfig);
	virtual int ScheduleSaveKey(int keyIndex, int value);
	virtual int FlushPendingKeys();
	virtual int GetSuspendInterval(int *outSeconds);
	virtual int SetImposeAudioBalance(int keyIndex, int value);

	uint32_t m_alignPad;			/* +0x04 */
	MusicCoreDbSlotEntry m_slots[5];	/* +0x08..+0x7F */
};

struct MusicCoreDbMgrCallbacks {
	void (*respCb)(const void *resp, void *userArg);	/* +0x00 */
	void (*eventCb)(const void *ev, void *userArg);		/* +0x04 */
	void *userArg;						/* +0x08 */
};

class MusicCoreDbMgr {
public:
	MusicCoreDbMgr(int maxEntries);
	virtual ~MusicCoreDbMgr();

	int Start(const MusicCoreDbMgrCallbacks *cbs);
	int Stop();
	int SendCommand(uint32_t reqCap, MusicCoreDbTag tag,
			const void *reqData, uint32_t reqSize);

	int DispatchCommand(uint16_t cmdCode, const void *reqBuf, void *outResp);
	int HandleCmdOpenPlaylist(const int *req, void *outResp);
	int HandleCmdClosePlaylist(const int *req, void *outResp);
	int HandleCmdReadMeta(const int *req, void *outResp);
	int HandleCmdOpenDb(const char *path, uint8_t *outOpened);
	int HandleCmdCloseDb(const void *req, void *outResp);
	int HandleCmdSetLogPath(const void *req, void *outResp);
	int HandleCmdSetMute(const int *req, void *outResp);
	int DestroyPlaylistSlot(void *playlist);
	int EnsureDir(const paf::string &path);
	int RunLoop();
	static int ThreadEntry(SceSize args, void *argp);

	int PostCmdOpenTrack(int mode, int trackId, int startTime,
			     MusicCoreDbTag tag,
			     uint8_t urgent, int playFlag, void *orderList);
	int PostCmdCloseTrack(int trackId, MusicCoreDbTag tag, uint8_t urgent);
	int PostCmdSetTrackParams(int codecMode, int trackId, int seekParam,
				  int durationLo, int durationHi,
				  int positionLo, int positionHi,
				  int sampleRate, int volumeLevel, char hasOffset,
				  int seekFlags, int seekMode,
				  int extraFlags, MusicCoreDbTag tag,
				  uint8_t urgent);
	int PostCmdPause(int pauseFlag, MusicCoreDbTag tag, uint8_t urgent);
	int PostCmdResume(int resumeFlag, MusicCoreDbTag tag, uint8_t urgent);
	int PostCmdSetPlaylist(const uint64_t *items, int count, int extra,
			       MusicCoreDbTag tag, uint8_t urgent);
	int PostCmdSetLogPath(const void *buf, uint32_t size,
			      MusicCoreDbTag tag, uint8_t urgent);
	int PostCmdSeek(int targetValue, MusicCoreDbTag tag, uint8_t urgent);
	int PostCmdPrepare(int trackId, MusicCoreDbTag tag, uint8_t urgent);
	int PostCmdSetSpeed(int speedValue, MusicCoreDbTag tag, uint8_t urgent);
	int PostCmdSetEq(int eqBand0, int eqBand1, int eqBand2, int eqBand3,
			 MusicCoreDbTag tag, uint8_t urgent);
	int PostCmdSetMute(int trackId, char muteFlag,
			   MusicCoreDbTag tag, uint8_t urgent);
	int PostCmdSaveKey(int value, MusicCoreDbTag tag, uint8_t urgent);
	int PostCmdLoadConfig(MusicCoreDbTag tag, uint8_t urgent);

	SceUID m_waitSema;			/* +0x04 */
	SceUID m_threadId;			/* +0x08 */
	int m_initErr;				/* +0x0C */
	MusicCoreMsgQueue *m_cmdQueue;		/* +0x10 */
	int m_stateA;				/* +0x14 */
	int m_stateB;				/* +0x18 */
	int m_stateC;				/* +0x1C */
	void *m_bufMem;				/* +0x20 */
	int m_pendingCount;			/* +0x24 */
	int m_maxEntries;			/* +0x28 */
	const char *m_dbPath;			/* +0x2C */
	MusicCoreDbConn m_dbConn;		/* +0x30..+0x117 */
	MusicCoreRegistry m_registry;		/* +0x118..+0x197 */
};

#endif /* MUSICCORE_DB_MGR_H */
