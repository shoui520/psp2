/*
 * musiccore_player_types.h: concrete MusicCore player slot subclasses
 * (BGM, MusicApp, Exclusive)
 * (3.650.011-CEX: 0x811DFD10..0x811DFDF0, 0x811F51FC..0x811F5DA8).
 */
#ifndef MUSICCORE_PLAYER_TYPES_H
#define MUSICCORE_PLAYER_TYPES_H

#include <stdint.h>
#include "musiccore_engine.h"

extern "C" uint32_t musicCorePlayerBaseCalcOrderListSize(int maxCap);
extern "C" uint32_t musicCorePlayerType0CalcSize(int maxCap);
extern "C" uint32_t musicCorePlayerType1CalcSize(int maxCap);
extern "C" uint32_t musicCorePlayerType2CalcSize(int maxCap);

/* 0x81532FAC */
class MusicCoreBgmPlayer : public MusicCorePlayerBase {
public:
	MusicCoreBgmPlayer(MusicCoreEnginePool *owner, int maxCap, int *outErr,
			   uint32_t bufSize, uint32_t headerSize);
	virtual ~MusicCoreBgmPlayer();
	virtual uint32_t GetTotalSize() const;
	virtual bool CheckCanStart(MusicCoreSlotPriorityInfo info) const;
	virtual bool CheckPlayable(MusicCoreSlotPriorityInfo info) const;
};

/* 0x815337F8 */
class MusicCoreExclusivePlayer : public MusicCorePlayerBase {
public:
	MusicCoreExclusivePlayer(MusicCoreEnginePool *owner, int maxCap, int *outErr,
				 uint32_t bufSize, uint32_t headerSize);
	virtual ~MusicCoreExclusivePlayer();
	virtual uint32_t GetTotalSize() const;
	virtual int OpenSlot(const MusicCoreOpenSlotReq *req, uint8_t *ioFlags);
	virtual bool CheckCanStart(MusicCoreSlotPriorityInfo info) const;
	virtual bool CheckPlayable(MusicCoreSlotPriorityInfo info) const;

	int m_ownerInfo[6];		/* +0x1D8..+0x1EF */
};

/* 0x815338E8 */
class MusicCoreAppPlayer : public MusicCorePlayerBase {
public:
	MusicCoreAppPlayer(MusicCoreEnginePool *owner, int maxCap, int *outErr,
			   uint32_t bufSize, uint32_t headerSize);
	virtual ~MusicCoreAppPlayer();
	virtual uint32_t GetTotalSize() const;
	virtual int UnbindCallbacks();
	virtual int OpenSlot(const MusicCoreOpenSlotReq *req, uint8_t *ioFlags);
	virtual bool CheckCanStart(MusicCoreSlotPriorityInfo info) const;
	virtual bool CheckPlayable(MusicCoreSlotPriorityInfo info) const;
	virtual int GetMeta(MusicCoreMetaBufDesc *desc);
	virtual void OnTickActive();
	virtual void OnTickIdle();
	virtual int HandleCmdSetRepeat(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleCmdSetShuffle(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleCmdResetTrack(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleCmdSetVolume(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleCmdSetEffect(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleCmdSetEq(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleCmdReleaseAudio(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleSessionEvent(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleSessionNotify3(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleSessionNotify4(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleSessionNotify6(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);

	uint64_t m_activeTickTime;		/* +0x1D8 */
	int m_suspendInterval;			/* +0x1E0 */
	int m_suspendPad;			/* +0x1E4 */
	uint64_t m_idleStartTime;		/* +0x1E8 */
	uint64_t m_idleTickTime;		/* +0x1F0 */
	char m_titleBuf[0x800];			/* +0x1F8..+0x9F7 */
	char m_artistBuf[0x800];		/* +0x9F8..+0x11F7 */
	char m_albumBuf[0x800];			/* +0x11F8..+0x19F7 */
};

#endif /* MUSICCORE_PLAYER_TYPES_H */
