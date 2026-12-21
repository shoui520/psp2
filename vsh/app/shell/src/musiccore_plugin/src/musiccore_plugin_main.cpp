/*
 * musiccore_plugin_main.cpp: plugin lifecycle, public API, volume table,
 * and interface table for musiccore_plugin
 * (3.650.011-CEX: 0x811CA5A2..0x811CD18D).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <string.h>
#include <std/string>
#include <plugin.h>
#include <framework.h>
#include <versatileparam/idparam.h>
#include <widget/core/widget.h>
#include <widget/core/handler.h>
#include <widget/core/event.h>
#include <widget/core/environment.h>
#include <widget/core/uiinputlistener.h>
#include <thread/thread.h>
#include <std/list>
#include <inputdevice/inputdevice.h>
#include <system/system.h>
#include <driver/bt.h>
#include <ipmi/session.h>
#include "musiccore_heap.h"
#include "musiccore_msgqueue.h"
#include "musiccore_engine.h"

extern "C" void *sce_paf_memset(void *dst, int c, SceSize n);
extern "C" void *sce_paf_memcpy(void *dst, const void *src, SceSize n);
extern "C" char *sce_paf_strncpy(char *dst, const char *src, SceSize n);
extern "C" SceSize sce_paf_strlen(const char *s);
extern "C" int sce_paf_strncmp(const char *lhs, const char *rhs, SceSize n);

extern "C" int sceAppMgrGetStatusByName(const char *name, void *status);
extern "C" int sceAppMgrGetStatusByAppId(int appId, void *status);
extern "C" int sceAppMgrGetAppIdByAppId(int appId);
extern "C" int SceThreadmgrCoredumpTime_sceKernelExitThread(int status);
int shellAppEventServerAddListener(int code, void (*cb)(int, const void *, SceSize, void *), void *arg);
int shellAppEventServerRemoveListener(int code, void (*cb)(int, const void *, SceSize, void *), void *arg);
extern "C" int SceShell_83D16CA8(int code, void (*cb)(int, const void *, SceSize, void *), void *arg);
extern "C" int SceShell_E3D3A162(int code, void (*cb)(int, const void *, SceSize, void *), void *arg);
extern "C" int SceShell_7FE4E732(int code, void (*cb)(int, const void *, SceSize, void *), void *arg);
extern "C" int SceShell_D4C7D2B7(int code, void (*cb)(int, const void *, SceSize, void *), void *arg);

struct MusicCorePublicStatus {
	int state;
	int durationMs;
	int positionMs;
	unsigned char mode;
	unsigned char raw[0x83];
};

struct MusicCoreImposeInfo {
	int volumeRaw;			/* +0x0000 */
	unsigned char playState;	/* +0x0004 */
	unsigned char repeatMode;	/* +0x0005 */
	unsigned char alignBeforeMediaType[2];	/* +0x0006 */
	int mediaType;			/* +0x0008 */
	unsigned char titleMeta[0x800];	/* +0x000C */
	unsigned char artistMeta[0x800];/* +0x080C */
	unsigned char albumMeta[0x800];	/* +0x100C */
	unsigned char hasActiveApp;	/* +0x180C */
	unsigned char alignBeforeTrackIndex[3];	/* +0x180D */
	int trackIndex;			/* +0x1810 */
	int trackCount;			/* +0x1814 */
	int durationMs;			/* +0x1818 */
	int volumeStep;			/* +0x181C */
};

/* IPMI::Session, DataInfo, BufferInfo included via <ipmi/session.h> */

enum MusicCoreErr {
	MUSICCORE_ERR_INVALID_ARG   = (int)0x80101300u,
	MUSICCORE_ERR_NOT_INIT      = (int)0x80101301u,
	MUSICCORE_ERR_ALREADY_OPEN  = (int)0x80101302u,
	MUSICCORE_ERR_NOT_LOADED    = (int)0x80101303u,
	MUSICCORE_ERR_CTRL_PARAM    = (int)0x80100D01u,
	MUSICCORE_ERR_CTRL_INTERNAL = (int)0x8FFF0002u,
	MUSICCORE_ERR_CTRL_NO_MEM   = (int)0x8FFF0004u,
	MUSICCORE_ERR_CTRL_BAD_BUF  = (int)0x8FFF0005u
};

/* 0x815129b0: Sony's 17-step music volume curve */
static const int kMusicVolumeSteps[17] = {
	0x00000000, 0x00002027, 0x00002341, 0x000026a8,
	0x00002a63, 0x00002e79, 0x000032f5, 0x000037e0,
	0x00003d44, 0x0000432d, 0x000049a8, 0x000050c3,
	0x0000588e, 0x00006119, 0x00006a77, 0x000074bd,
	0x00008000
};

struct MusicCoreHandle {
	int handleId;
	unsigned char channel;
	unsigned char flags;
	unsigned char reserved[2];
	int pid;
	int appId;
};

struct MusicCoreAppMgrStatus {
	SceUID launchSourceProcessId;	/* +0x00 */
	uint32_t launchMode;		/* +0x04 */
	uint32_t protectionMode;	/* +0x08 */
	char appName[32];		/* +0x0C */
	uint32_t paramDeliveryHandled;	/* +0x2C */
	int appId;			/* +0x30 */
	SceUID processId;		/* +0x34 */
	int activated;			/* +0x38 */
	int processRunRequested;	/* +0x3C */
	uint32_t netWarnEnabled;	/* +0x40 */
	int launchSourceAppId;		/* +0x44 */
	uint32_t infobar[2];		/* +0x48 */
	char bgmProxyAppName[32];	/* +0x50 */
	uint8_t tail[0x10];		/* +0x70..+0x7F */
};

struct MusicCoreActiveSlot {
	int ownerHandleId;		/* +0x00 */
	unsigned char activeState;	/* +0x04 */
	unsigned char slotId;		/* +0x05 */
	unsigned char slotPad[2];	/* +0x06 */
	int appId;			/* +0x08 */
	char titleId[0x20];		/* +0x0C */
	unsigned char registered;	/* +0x2C */
	unsigned char muted;		/* +0x2D */
	unsigned char playState;	/* +0x2E */
	unsigned char endPad;		/* +0x2F */
};

static MusicCoreActiveSlot g_musicExInfo;
static MusicCoreActiveSlot g_musicActiveList[8];
static unsigned char g_musicImposeFlags[0x48];
static unsigned char g_musicBgmTitleMeta[0x800];
static unsigned char g_musicBgmArtistMeta[0x800];
static unsigned char g_musicBgmAlbumMeta[0x800];
static unsigned char g_musicBgmErrRing[0x30];
static unsigned char g_musicSlot2Tag = 0;
static int g_musicExAppId = -1;
static int g_musicExOwnerIds[5];
static int g_musicLastCmdTag = 0;
static unsigned char g_musicBgmReady = 0;
static int g_musicBgmErrors[12];
static int g_musicLastErrSaved = 0;
static int g_musicExErrors[12];
static int g_musicAppErrors[8][12];
static unsigned char g_musicBgmTrackMeta[0x828];
static char g_musicBgmUri[0x401];
static char g_musicAppUri[0x401];
static char g_musicExUri[0x401];
static unsigned char g_musicBgmRawStatus[0x90];
static unsigned char g_musicExRawStatus[0x90];
static unsigned char g_musicAppRawStatus[0x90];
static int g_musicBgmVolume = 0;
static int g_musicExVolume = 0;
static int g_musicAppVolume = 0;
static unsigned char g_musicAppVolSlot = 0;
static unsigned char g_musicBgmMuteActive = 0;
static unsigned char g_musicExMuteActive = 0;
static unsigned char g_musicBgmErrSuppress = 0;
static unsigned char g_musicBgmErrFreeze = 0;
static unsigned char g_musicBgmTitleDirty = 0;
static unsigned char g_musicBgmAutoPaused = 0;
static int g_musicBgmSavedId0 = -1;
static int g_musicBgmSavedId1 = -1;
static int g_musicBgmLastEvent[3];
static int g_musicBgmLastEventAlt[3];
static int g_musicAppLastEvent[8][3];
static int g_musicExLastEvent[3];
static MusicCoreMetaBuf g_musicBgmMetaBufs[3];
static unsigned char g_musicVolState[3][8];
static unsigned char g_musicAppPosBuf[16];
static char g_musicAppTitleId[0x20];
static char g_musicExTitleId[0x20];
static char g_musicCurParentTitleId[0x20];
static char g_musicPrevParentTitleId[0x20];
static int64_t g_musicBgmTrackId = -1;
static int g_musicAvrcpPlayStatus = 0;
static unsigned char g_musicBtrmOwned = 0;
typedef void (*MusicCoreNotifyListener)(int, int, int, int);
typedef int (*MusicCoreNotifyDispatchCb)(int, int, int, int);
static MusicCoreNotifyDispatchCb g_musicNotifyCb = NULL;
static paf::list<MusicCoreNotifyListener> g_notifyListeners;

static __attribute__((noinline)) int musicCoreConvertEngineStatus(
	const unsigned char *rawStatus, int *outStatus, int volume,
	const unsigned char *imposeFlags);

struct MusicCoreImposeFlagsPayload {
	unsigned char raw[0x48];
};

struct MusicCoreVolCbPayload {
	unsigned char slotId;
	signed char channel;
	unsigned char pad[2];
	int volume;
};

struct MusicCoreImposeToastIface {
	int (*show)(const void *param);
	int (*hide)(const char *id);
	const wchar_t *(*getString)(const paf::IDParam *idParam);
};

struct MusicCoreImposeToastParam {
	const char *id;
	uint32_t priority;
	uint32_t style;
	uint32_t duration;
	paf::IDParam iconParam;
	uint32_t iconFlags;
	const char *appName;
	uint32_t showFlags;
	const wchar_t *text;
	uint32_t cbArg;
	void *callback;
	uint32_t userFlags;
};

/* 0x811D16FE */
static __attribute__((noinline)) int musicCoreOnImposeFlagsCb(MusicCoreImposeFlagsPayload payload)
{
	sce_paf_memcpy(g_musicImposeFlags, &payload, sizeof(payload));
	return 0;
}

/* 0x811D1740 */
static __attribute__((noinline)) int musicCoreOnPauseCb(
	int channel, const char *appName, unsigned char paused)
{
	paf::Plugin *impose = paf::Plugin::Find("impose_plugin");
	if (impose == NULL)
		return (int)0x80100D00u;
	MusicCoreImposeToastIface *iface =
		static_cast<MusicCoreImposeToastIface *>(impose->GetInterface(1));
	if (iface == NULL)
		return (int)0x80100D00u;
	if (channel != 0)
		return MUSICCORE_ERR_CTRL_PARAM;

	MusicCoreImposeToastParam param;
	sce_paf_memset(&param, 0, 16u);
	param.iconParam = paf::IDParam("", 0u);
	param.iconFlags = 0;
	param.appName = NULL;
	param.showFlags = 0;
	param.text = NULL;
	param.cbArg = 0;
	param.callback = NULL;
	param.userFlags = 0;

	if (appName == NULL)
		return MUSICCORE_ERR_CTRL_PARAM;

	int ok;
	if (paused == 1) {
		param.id = "SceShellMusicCorePaused";
		paf::IDParam msgId("", 0xA11603D2u);
		param.text = iface->getString(&msgId);
		param.appName = appName;
		param.showFlags = 1;
		ok = iface->show(&param);
	} else {
		param.id = "SceShellMusicCorePaused";
		ok = iface->hide(param.id);
	}
	return (ok == 1) ? 0 : (int)0x80100D00u;
}

/* 0x811D1E06 */
static __attribute__((noinline)) int musicCoreOnVolumeCb(MusicCoreVolCbPayload payload)
{
	if (payload.channel == 0) {
		sce_paf_memcpy(g_musicVolState[0], &payload, 8u);
		return 0;
	}
	if (payload.channel == 1) {
		sce_paf_memcpy(g_musicVolState[1], &payload, 8u);
		return 0;
	}
	if (payload.channel == 2) {
		sce_paf_memcpy(g_musicVolState[2], &payload, 8u);
		return 0;
	}
	return MUSICCORE_ERR_CTRL_PARAM;
}

/* 0x811D1E82 */
static __attribute__((noinline)) int musicCoreOnPosCb(MusicCorePosCbPayload payload)
{
	if (payload.channel == 0) {
		sce_paf_memcpy(g_musicAppPosBuf, &payload, 0x10u);
		return 0;
	}
	if (payload.channel == 1) {
		int64_t curTrack;
		sce_paf_memcpy(&curTrack, g_musicBgmRawStatus + 0x28, sizeof(curTrack));
		if (payload.trackId == curTrack)
			g_musicBgmVolume = payload.position;
		return 0;
	}
	if (payload.channel == 2) {
		g_musicExVolume = payload.position;
		return 0;
	}
	return MUSICCORE_ERR_CTRL_PARAM;
}

/* 0x811D1F18 */
static __attribute__((noinline)) int musicCoreOnMetaCb(
	int kind, MusicCoreMetaCbPayload metaPayload, MusicCoreRawStatusPayload statusPayload)
{
	signed char ch = static_cast<signed char>(statusPayload.raw[1]);
	if (ch == 0) {
		if (kind == 1)
			sce_paf_memcpy(g_musicAppUri, &metaPayload, 0x401u);
		return 0;
	}
	if (ch == 1) {
		if (kind == 2) {
			sce_paf_memcpy(g_musicBgmTrackMeta, &metaPayload, 0x828u);
			sce_paf_memcpy(g_musicBgmTrackMeta + 0x810, statusPayload.raw + 0x28, 8u);
			sce_paf_memcpy(g_musicBgmTrackMeta + 0x808, statusPayload.raw + 0x40, 4u);
		} else if (kind == 1) {
			sce_paf_memcpy(g_musicBgmUri, &metaPayload, 0x401u);
		}
		return 0;
	}
	if (ch == 2) {
		if (kind == 1)
			sce_paf_memcpy(g_musicExUri, &metaPayload, 0x401u);
		return 0;
	}
	return MUSICCORE_ERR_CTRL_PARAM;
}

/* 0x811D18B0 */
static __attribute__((noinline)) int musicCoreOnStatusCb(MusicCoreRawStatusPayload payload)
{
	signed char ch = static_cast<signed char>(payload.raw[1]);
	uint16_t notifyMask;
	unsigned int eventCode;
	int errCode;
	sce_paf_memcpy(&notifyMask, payload.raw + 0x10, sizeof(notifyMask));
	sce_paf_memcpy(&eventCode, payload.raw + 0x14, sizeof(eventCode));
	sce_paf_memcpy(&errCode, payload.raw + 0x18, sizeof(errCode));

	if (ch == 0) {
		int slotIdx = -1;
		for (int i = 0; i < 8; ++i) {
			if (g_musicActiveList[i].slotId == payload.raw[0]) {
				slotIdx = i;
				break;
			}
		}
		if (slotIdx < 0)
			return MUSICCORE_ERR_CTRL_PARAM;

		int savedEvent = 0;
		int savedErr = 0;
		if (eventCode == 0) {
			sce_paf_memcpy(&savedEvent, g_musicAppRawStatus + 0x14, sizeof(savedEvent));
			sce_paf_memcpy(&savedErr, g_musicAppRawStatus + 0x18, sizeof(savedErr));
			int *ring = g_musicAppErrors[slotIdx];
			int w = ring[0];
			if (errCode != 0 &&
			    ((w == 0 && ring[11] != errCode) ||
			     (w != 0 && ring[w + 1] != errCode))) {
				ring[w + 2] = errCode;
				ring[0] = ++w;
			}
			if (static_cast<unsigned int>(w) >= 10u)
				ring[0] = 0;
		}
		if ((eventCode >> 16) == 2 || (eventCode >> 16) == 3) {
			g_musicAppLastEvent[slotIdx][0] = static_cast<int>(eventCode);
			g_musicAppLastEvent[slotIdx][1] = errCode;
		}
		sce_paf_memcpy(g_musicAppRawStatus, &payload, 0x90u);
		if (eventCode == 0) {
			sce_paf_memcpy(g_musicAppRawStatus + 0x14, &savedEvent, sizeof(savedEvent));
			sce_paf_memcpy(g_musicAppRawStatus + 0x18, &savedErr, sizeof(savedErr));
		}
		int appVol;
		sce_paf_memcpy(&appVol, g_musicAppPosBuf + 4, sizeof(appVol));
		int notifyHdr[4];
		sce_paf_memset(notifyHdr, 0, sizeof(notifyHdr));
		notifyHdr[0] = static_cast<int>(eventCode);
		reinterpret_cast<unsigned char *>(notifyHdr)[4] = payload.raw[1];
		int errOut = errCode;
		int outStatus[36];
		sce_paf_memset(outStatus, 0, sizeof(outStatus));
		int ret = musicCoreConvertEngineStatus(
			g_musicAppRawStatus, outStatus, appVol, g_musicImposeFlags);
		if (ret == 0 && g_musicNotifyCb != NULL) {
			g_musicNotifyCb(
				reinterpret_cast<int>(notifyHdr),
				static_cast<int>(notifyMask),
				reinterpret_cast<int>(&errOut),
				reinterpret_cast<int>(outStatus));
		}
		return ret;
	}

	if (ch == 1) {
		int savedEvent = 1;
		int savedErr = 1;
		int64_t prevTrackId;
		int64_t newTrackId;
		sce_paf_memcpy(&prevTrackId, g_musicBgmRawStatus + 0x28, sizeof(prevTrackId));
		sce_paf_memcpy(&newTrackId, payload.raw + 0x28, sizeof(newTrackId));

		if (eventCode == 0) {
			sce_paf_memcpy(&savedEvent, g_musicBgmRawStatus + 0x14, sizeof(savedEvent));
			sce_paf_memcpy(&savedErr, g_musicBgmRawStatus + 0x18, sizeof(savedErr));
			if (g_musicBgmErrFreeze == 0) {
				int w = g_musicBgmErrors[0];
				if (errCode != 0 &&
				    (g_musicBgmErrSuppress == 0 ||
				     errCode == (int)0x80100D06u ||
				     errCode == (int)0x80100D07u) &&
				    ((w == 0 && g_musicBgmErrors[11] != errCode) ||
				     (w != 0 && g_musicBgmErrors[w + 1] != errCode))) {
					g_musicBgmErrors[w + 2] = errCode;
					g_musicBgmErrors[0] = ++w;
				}
				if (static_cast<unsigned int>(w) >= 10u)
					g_musicBgmErrors[0] = 0;
			}
		}
		if ((eventCode >> 16) == 1) {
			g_musicBgmLastEvent[0] = static_cast<int>(eventCode);
			if (g_musicBgmLastEventAlt[1] != errCode)
				g_musicBgmLastEvent[1] = errCode;
		}
		if (newTrackId != prevTrackId) {
			sce_paf_memset(g_musicBgmMetaBufs, 0, sizeof(g_musicBgmMetaBufs));
			sce_paf_memset(g_musicBgmTitleMeta, 0, 0x800u);
			sce_paf_memset(g_musicBgmArtistMeta, 0, 0x800u);
			sce_paf_memset(g_musicBgmAlbumMeta, 0, 0x800u);
			g_musicBgmMetaBufs[0].ptr = g_musicBgmTitleMeta;
			g_musicBgmMetaBufs[0].size = 2048u;
			g_musicBgmMetaBufs[1].ptr = g_musicBgmArtistMeta;
			g_musicBgmMetaBufs[1].size = 2048u;
			g_musicBgmMetaBufs[2].ptr = g_musicBgmAlbumMeta;
			g_musicBgmMetaBufs[2].size = 2048u;
			int metaRet = musicCoreEngineGetMeta(payload.raw[1], g_musicBgmMetaBufs);
			if (metaRet != 0)
				return metaRet;
			sce_paf_memcpy(&prevTrackId, g_musicBgmRawStatus + 0x28, sizeof(prevTrackId));
		}

		signed char playState = static_cast<signed char>(payload.raw[2]);
		if (playState == 1) {
			g_musicAvrcpPlayStatus = 0;
		} else if (playState == 2) {
			g_musicAvrcpPlayStatus = 2;
		} else if (playState == 3) {
			int speed;
			sce_paf_memcpy(&speed, payload.raw + 0x6C, sizeof(speed));
			if (speed == 1)
				g_musicAvrcpPlayStatus = 1;
			else if (speed == 10 || speed == 30 || speed == 100)
				g_musicAvrcpPlayStatus = 3;
			else if (speed == -10 || speed == -30 || speed == -100)
				g_musicAvrcpPlayStatus = 4;
		}

		if (newTrackId != prevTrackId)
			g_musicBgmTitleDirty = 1;
		if (newTrackId == -1 && g_musicBgmTitleDirty != 0) {
			char blank[4];
			sce_paf_strncpy(blank, " ", 1u);
			sceBtAvrcpSetTitle(blank, 1);
			g_musicBgmTitleDirty = 0;
		}

		sce_paf_memcpy(g_musicBgmRawStatus, &payload, 0x90u);
		if (eventCode == 0) {
			sce_paf_memcpy(g_musicBgmRawStatus + 0x14, &savedEvent, sizeof(savedEvent));
			sce_paf_memcpy(g_musicBgmRawStatus + 0x18, &savedErr, sizeof(savedErr));
		}
		int bgmVol = g_musicBgmVolume;
		int notifyHdr[4];
		sce_paf_memset(notifyHdr, 0, sizeof(notifyHdr));
		notifyHdr[0] = static_cast<int>(eventCode);
		reinterpret_cast<unsigned char *>(notifyHdr)[4] = payload.raw[1];
		int errOut = errCode;
		int outStatus[36];
		sce_paf_memset(outStatus, 0, sizeof(outStatus));
		int ret = musicCoreConvertEngineStatus(
			g_musicBgmRawStatus, outStatus, bgmVol, g_musicImposeFlags);
		if (ret == 0 && g_musicNotifyCb != NULL) {
			g_musicNotifyCb(
				reinterpret_cast<int>(notifyHdr),
				static_cast<int>(notifyMask),
				reinterpret_cast<int>(&errOut),
				reinterpret_cast<int>(outStatus));
		}
		return ret;
	}

	if (ch == 2) {
		int savedEvent = 0;
		int savedErr = 0;
		if (eventCode == 0) {
			sce_paf_memcpy(&savedEvent, g_musicExRawStatus + 0x14, sizeof(savedEvent));
			sce_paf_memcpy(&savedErr, g_musicExRawStatus + 0x18, sizeof(savedErr));
			int w = g_musicExErrors[0];
			if (errCode != 0 &&
			    ((w == 0 && g_musicExErrors[11] != errCode) ||
			     (w != 0 && g_musicExErrors[w + 1] != errCode))) {
				g_musicExErrors[w + 2] = errCode;
				g_musicExErrors[0] = ++w;
			}
			if (static_cast<unsigned int>(w) >= 10u)
				g_musicExErrors[0] = 0;
		}
		if ((eventCode >> 16) == 2 || (eventCode >> 16) == 3) {
			g_musicExLastEvent[0] = static_cast<int>(eventCode);
			g_musicExLastEvent[1] = errCode;
		}
		sce_paf_memcpy(g_musicExRawStatus, &payload, 0x90u);
		if (eventCode == 0) {
			sce_paf_memcpy(g_musicExRawStatus + 0x14, &savedEvent, sizeof(savedEvent));
			sce_paf_memcpy(g_musicExRawStatus + 0x18, &savedErr, sizeof(savedErr));
		}
		int exVol = g_musicExVolume;
		int notifyHdr[4];
		sce_paf_memset(notifyHdr, 0, sizeof(notifyHdr));
		notifyHdr[0] = static_cast<int>(eventCode);
		reinterpret_cast<unsigned char *>(notifyHdr)[4] = payload.raw[1];
		int errOut = errCode;
		int outStatus[36];
		sce_paf_memset(outStatus, 0, sizeof(outStatus));
		int ret = musicCoreConvertEngineStatus(
			g_musicExRawStatus, outStatus, exVol, g_musicImposeFlags);
		if (ret == 0 && g_musicNotifyCb != NULL) {
			g_musicNotifyCb(
				reinterpret_cast<int>(notifyHdr),
				static_cast<int>(notifyMask),
				reinterpret_cast<int>(&errOut),
				reinterpret_cast<int>(outStatus));
		}
		return ret;
	}

	return MUSICCORE_ERR_CTRL_PARAM;
}

struct MusicCoreCtrlTag {
	uint32_t handleId;
	uint32_t tagWord;
} __attribute__((aligned(8)));

struct MusicCoreController {
	SceUID threadId;		/* +0x00 */
	SceUID initSemaId;		/* +0x04 */
	int initResult;			/* +0x08 */
	int initStatus;			/* +0x0C */
	int lastError;			/* +0x10 */
	int lastStatus;			/* +0x14 */
	paf::thread::Mutex ackMutex;	/* +0x18 (0x20) */
	paf::thread::Cond ackCond;	/* +0x38 (0x14) */
	MusicCoreAckNotifier ackNotifier; /* +0x4C (0x10) */
	MusicCoreMsgQueue *cmdQueue;	/* +0x5C */
	unsigned char running;		/* +0x60 */
	unsigned char stopRequested;	/* +0x61 */

	static int ThreadEntry(SceSize args, void *argp)
	{
		(void)args;
		if (argp != NULL) {
			MusicCoreController *self =
				*reinterpret_cast<MusicCoreController **>(argp);
			self->RunLoop();
		}
		SceThreadmgrCoredumpTime_sceKernelExitThread(1);
		return 0;
	}

	__attribute__((noinline)) MusicCoreController(int *outResult)
		: threadId(-1),
		  initSemaId(-1),
		  initResult(MUSICCORE_ERR_CTRL_INTERNAL),
		  lastError(MUSICCORE_ERR_CTRL_INTERNAL),
		  ackMutex("SceShellMusicCorePluginMainAckWait", 0),
		  ackCond(ackMutex, "SceShellMusicCorePluginMainAckWait", 0),
		  ackNotifier(&ackCond, &ackMutex),
		  cmdQueue(0),
		  running(0)
	{
		g_musicNotifyCb = NULL;
		*outResult = MUSICCORE_ERR_CTRL_INTERNAL;
		g_musicBgmTrackId = -1;
		SceUID sema = sceKernelCreateSema("SceShellMusicCorePluginMainWait", 0, 0, 1, NULL);
		if (sema < 0) {
			*outResult = sema;
			return;
		}
		initSemaId = sema;
		uint32_t queueBytes = MusicCoreMsgQueue::CalcBufferSize(0x900u, 4u, 1u);
		void *queueMem = musicCoreMalloc(queueBytes);
		if (queueMem == NULL) {
			*outResult = MUSICCORE_ERR_CTRL_NO_MEM;
			return;
		}
		MusicCoreMsgQueue *mq = new (queueMem) MusicCoreMsgQueue(
			"SceShellMusicCorePluginMainThr", 0x900u, 4u, 1u, outResult, queueBytes);
		if (mq == NULL) {
			*outResult = MUSICCORE_ERR_CTRL_NO_MEM;
			return;
		}
		if (*outResult != 0)
			return;
		cmdQueue = mq;
		SceUID thid = sceKernelCreateThread(
			"SceShellMusicCorePluginMain",
			&MusicCoreController::ThreadEntry,
			0x100000E6,
			0x4000u,
			0,
			0,
			NULL);
		if (thid < 0) {
			*outResult = thid;
			return;
		}
		threadId = thid;
		MusicCoreController *self = this;
		int started = sceKernelStartThread(thid, 4u, &self);
		if (started != 0) {
			*outResult = started;
		} else if (*outResult == 0) {
			int w = sceKernelWaitSema(initSemaId, 1, NULL);
			*outResult = (w >= 0) ? initResult : w;
		}
	}

	__attribute__((noinline)) ~MusicCoreController()
	{
		if (threadId != -1) {
			int stopPayload[5];
			MusicCoreCtrlTag tag;
			tag.handleId = 0xFFFFFFFFu;
			tag.tagWord = 0x80008000u;
			SendCommandTag(0u, tag, stopPayload, 20u);
			if (sceKernelWaitThreadEnd(threadId, NULL, NULL) >= 0)
				sceKernelDeleteThread(threadId);
			threadId = -1;
		}
		if (cmdQueue != NULL) {
			cmdQueue->~MusicCoreMsgQueue();
			void *p = cmdQueue;
			cmdQueue = NULL;
			musicCoreFree(p);
		}
		g_musicNotifyCb = NULL;
		sceKernelDeleteSema(initSemaId);
	}

	/* 0x811CE940 */
	__attribute__((noinline)) int InitGlobals()
	{
		sce_paf_memset(g_musicBgmErrors, 0, sizeof(g_musicBgmErrors));
		sce_paf_memset(g_musicAppErrors, 0, sizeof(g_musicAppErrors));
		sce_paf_memset(g_musicExErrors, 0, sizeof(g_musicExErrors));
		sce_paf_memset(&g_musicExInfo, 0, sizeof(g_musicExInfo));
		sce_paf_memset(g_musicActiveList, 0, sizeof(g_musicActiveList));
		int negOne = -1;
		g_musicExInfo.appId = negOne;
		for (int i = 0; i < 8; ++i) {
			g_musicActiveList[i].appId = -1;
			g_musicActiveList[i].playState = 1;
		}
		sce_paf_memset(g_musicBgmLastEvent, 0, sizeof(g_musicBgmLastEvent));
		sce_paf_memset(g_musicBgmLastEventAlt, 0, sizeof(g_musicBgmLastEventAlt));
		sce_paf_memset(g_musicAppLastEvent, 0, sizeof(g_musicAppLastEvent));
		sce_paf_memset(g_musicExLastEvent, 0, sizeof(g_musicExLastEvent));
		g_musicBgmSavedId0 = -1;
		g_musicBgmSavedId1 = -1;
		g_musicBgmErrSuppress = 0;
		g_musicBgmErrFreeze = 0;
		g_musicBgmMuteActive = 0;
		g_musicExMuteActive = 0;
		g_musicBgmAutoPaused = 0;
		g_musicBgmTitleDirty = 0;
		sce_paf_memset(g_musicBgmTrackMeta, 0, sizeof(g_musicBgmTrackMeta));
		sce_paf_memcpy(g_musicBgmTrackMeta + 0x818, &negOne, sizeof(negOne));
		sce_paf_memcpy(g_musicBgmTrackMeta + 0x81C, &negOne, sizeof(negOne));
		sce_paf_memset(g_musicAppTitleId, 0, sizeof(g_musicAppTitleId));
		sce_paf_memset(g_musicExTitleId, 0, sizeof(g_musicExTitleId));
		SceSize len1 = sce_paf_strlen("NPXS19999");
		sce_paf_strncpy(g_musicAppTitleId, "NPXS19999", len1);
		SceSize len2 = sce_paf_strlen("NPXS19999");
		sce_paf_strncpy(g_musicExTitleId, "NPXS19999", len2);

		int ret = musicCoreEngineInit();
		if (ret != 0)
			return ret;
		ret = musicCoreEngineSetPauseCb(0, reinterpret_cast<void *>(&musicCoreOnPauseCb));
		if (ret != 0)
			return ret;
		ret = musicCoreEngineSetImposeCb(0, reinterpret_cast<void *>(&musicCoreOnImposeFlagsCb));
		if (ret != 0)
			return ret;
		ret = musicCoreEngineSetStatusCb(0, reinterpret_cast<void *>(&musicCoreOnStatusCb));
		if (ret != 0)
			return ret;
		ret = musicCoreEngineSetVolumeCb(0, reinterpret_cast<void *>(&musicCoreOnVolumeCb));
		if (ret != 0)
			return ret;
		ret = musicCoreEngineSetMetaCb(0, reinterpret_cast<void *>(&musicCoreOnMetaCb));
		if (ret != 0)
			return ret;
		ret = musicCoreEngineSetPosCb(0, reinterpret_cast<void *>(&musicCoreOnPosCb), 90000u);
		if (ret != 0)
			return ret;
		running = 1;
		uint8_t slotId = 0xFFu;
		return musicCoreEngineOpenSlot(0, 1u, 128, &slotId);
	}

	__attribute__((noinline)) int RunLoop()
	{
		MusicCoreMsgItem *item = NULL;
		int64_t prevTrackId = -1;
		initResult = InitGlobals();
		if (sceKernelSignalSema(initSemaId, 1) >= 0) {
			stopRequested = 0;
			do {
				int64_t curTrackId = g_musicBgmTrackId;
				if (curTrackId == -1 || curTrackId == -2) {
					if (g_musicBtrmOwned != 0) {
						paf::inputdevice::ReleaseBtrmOwnership();
						curTrackId = g_musicBgmTrackId;
					}
					g_musicBtrmOwned = 0;
				} else {
					sceBtAvrcpSetPlayStatus(g_musicAvrcpPlayStatus);
					curTrackId = g_musicBgmTrackId;
					if (curTrackId != prevTrackId || g_musicBtrmOwned == 0) {
						paf::inputdevice::GetBtrmOwnership();
						SceSize titleLen = sce_paf_strlen(
							reinterpret_cast<const char *>(g_musicBgmTitleMeta));
						sceBtAvrcpSetTitle(g_musicBgmTitleMeta, titleLen);
						curTrackId = g_musicBgmTrackId;
					}
					g_musicBtrmOwned = 1;
				}
				item = NULL;
				SceUInt timeout = 100000u;
				prevTrackId = curTrackId;
				int ret = cmdQueue->DequeueItem(&item, &timeout);
				if (ret != 0 && ret != MUSICCORE_MQ_TIMEOUT &&
				    ret != MUSICCORE_MQ_WAIT_TIMEOUT)
					break;
				if (item != NULL) {
					if ((item->cmdCode & 0x8000u) == 0) {
						int cmdRet = DispatchCommand(item);
						if (item->resBuf != NULL && item->resSize >= 4u)
							*reinterpret_cast<int *>(item->resBuf) = cmdRet;
						cmdQueue->CompleteItem(item);
						item = NULL;
					} else if (item->cmdCode == 0x8000u) {
						stopRequested = 1;
						cmdQueue->CompleteItem(item);
						item = NULL;
					}
				}
			} while (stopRequested != 1);
		}
		musicCoreEngineTerm();
		running = 0;
		initResult = MUSICCORE_ERR_CTRL_INTERNAL;
		return 0;
	}

	__attribute__((noinline)) int SendCommandTag(uint32_t cmdWord, MusicCoreCtrlTag tag,
						     const void *payload, SceSize size)
	{
		(void)cmdWord;
		if (threadId == -1)
			return MUSICCORE_ERR_CTRL_INTERNAL;
		if (cmdQueue == 0)
			return MUSICCORE_ERR_CTRL_INTERNAL;
		if (size != 0 && payload == NULL)
			return MUSICCORE_ERR_CTRL_BAD_BUF;

		MusicCoreMsgItem *item = 0;
		int ret = cmdQueue->AllocItem(&item, NULL);
		if (ret == 0) {
			if (item == 0) {
				ret = MUSICCORE_ERR_CTRL_INTERNAL;
			} else if (size > item->reqCapacity) {
				ret = MUSICCORE_ERR_CTRL_NO_MEM;
			} else {
				*reinterpret_cast<uint64_t *>(&item->cmdHandleId) =
					*reinterpret_cast<const uint64_t *>(&tag);
				item->reqSize = size;
				sce_paf_memset(item->reqBuf, 0, item->reqCapacity);
				sce_paf_memcpy(item->reqBuf, payload, item->reqSize);
				item->resSize = 4u;
				sce_paf_memset(item->resBuf, 0, item->resCapacity);
				ret = cmdQueue->EnqueueAndWait(item, &ackNotifier, NULL);
				if (ret == 0)
					ret = *reinterpret_cast<int *>(item->resBuf);
			}
		}
		if (item != 0)
			cmdQueue->FreeItem(item, NULL);
		return ret;
	}

	inline int SendCommand(unsigned int cmd, unsigned int handleId,
			       const void *payload, SceSize size)
	{
		MusicCoreCtrlTag tag;
		tag.handleId = handleId;
		tag.tagWord = cmd;
		return SendCommandTag(cmd, tag, payload, size);
	}

	__attribute__((noinline)) int GetExInfo(const MusicCoreHandle *handle, unsigned char *outBuf)
	{
		(void)handle;
		sce_paf_memcpy(outBuf, &g_musicExInfo, 0x30);
		return 0;
	}

	__attribute__((noinline)) int DecodeHandleSlot(const MusicCoreMsgItem *item,
						       int *outHandleId, unsigned char *outChannel)
	{
		*outHandleId = static_cast<int>(item->cmdHandleId);
		uint64_t ch = item->cmdChannel;
		if (ch <= 1) {
			*outChannel = (ch == 0) ? 1 : 0;
			return 0;
		}
		if (ch <= 2) {
			*outChannel = 2;
			return 0;
		}
		return MUSICCORE_ERR_CTRL_PARAM;
	}

	__attribute__((noinline)) int SetSlotMuted(unsigned int channel, int appId, unsigned char flag)
	{
		if (channel > 1) {
			if (channel > 2)
				return MUSICCORE_ERR_CTRL_PARAM;
			return 0;
		}
		if (channel != 0)
			return 0;
		int idx = 0;
		while (idx < 8) {
			if (g_musicActiveList[idx].appId == appId) {
				g_musicActiveList[idx].muted = flag;
				break;
			}
			++idx;
		}
		if (idx >= 7)
			return MUSICCORE_ERR_CTRL_PARAM;
		return 0;
	}

	__attribute__((noinline)) int SetSlotPlayState(unsigned int channel, int appId, unsigned char state)
	{
		if (channel > 1) {
			if (channel > 2)
				return MUSICCORE_ERR_CTRL_PARAM;
			return 0;
		}
		if (channel != 0)
			return 0;
		int idx = 0;
		while (idx < 8) {
			if (g_musicActiveList[idx].appId == appId) {
				g_musicActiveList[idx].playState = state;
				break;
			}
			++idx;
		}
		if (idx >= 7)
			return MUSICCORE_ERR_CTRL_PARAM;
		return 0;
	}

	__attribute__((noinline)) int GetSlotEffectiveFlag(unsigned int channel, int appId, unsigned char *outFlag)
	{
		*outFlag = 18;
		if (channel > 1) {
			if (channel > 2)
				return MUSICCORE_ERR_CTRL_PARAM;
			return 0;
		}
		if (channel != 0)
			return 0;
		int idx = 0;
		while (idx < 8) {
			if (g_musicActiveList[idx].appId == appId) {
				if (g_musicActiveList[idx].muted == 0) {
					unsigned char st = g_musicActiveList[idx].playState;
					if (st == 0 || (st >= 11 && st <= 16)) {
						*outFlag = (g_musicBgmMuteActive != 0) ? 1 : 0;
						if (g_musicExMuteActive != 0)
							*outFlag = 1;
					}
				}
				break;
			}
			++idx;
		}
		if (idx >= 7)
			return MUSICCORE_ERR_CTRL_PARAM;
		return 0;
	}

	/* 0x811CEDC4 */
	__attribute__((noinline)) int HandleLoadTrack(const MusicCoreMsgItem *item)
	{
		int handleId = 0;
		unsigned char channel = 0;
		int ret = DecodeHandleSlot(item, &handleId, &channel);
		if (ret != 0)
			return ret;

		struct LoadTrackReq {
			char uri[0x804];
			int mediaType;
			int flags;
			int64_t trackId;
			uint32_t modeA;
			uint32_t modeB;
			uint32_t modeC;
			int pad[2];
			int appId;
		};
		struct EngineTrackDesc {
			char uri[0x804];
			int mediaType;
			int flags;
			int64_t trackId;
			int modeA;
			int modeB;
			int modeC;
		};

		LoadTrackReq req;
		sce_paf_memset(&req, 0, sizeof(req));
		sce_paf_memcpy(&req, item->reqBuf, item->reqSize);

		EngineTrackDesc desc;
		desc.trackId = req.trackId;
		desc.flags = req.flags;
		g_musicLastCmdTag = 117;
		sce_paf_strncpy(desc.uri, req.uri, 0x800u);
		desc.uri[0x800] = '\0';
		desc.mediaType = req.mediaType;

		if (req.modeA <= 1u)
			desc.modeA = (req.modeA != 0u) ? 1 : 0;
		else if (req.modeA <= 2u)
			desc.modeA = -1;
		else
			return MUSICCORE_ERR_CTRL_PARAM;

		if (req.modeB == 0u)
			desc.modeB = 1;
		else if (req.modeB == 2u)
			desc.modeB = 2;
		else if (req.modeB == 18u)
			desc.modeB = -1;
		else
			return MUSICCORE_ERR_CTRL_PARAM;

		if (req.modeC <= 1u)
			desc.modeC = (req.modeC != 0u) ? 1 : 0;
		else if (req.modeC <= 2u)
			desc.modeC = -1;
		else
			return MUSICCORE_ERR_CTRL_PARAM;

		unsigned char slotId = 0;
		ret = ResolveSlotId(static_cast<unsigned int>(channel), req.appId, &slotId);
		if (ret != 0)
			return ret;
		return musicCoreEngineLoadTrack(handleId, slotId, &desc);
	}

	/* 0x811CEF6C */
	__attribute__((noinline)) int HandleControl(const MusicCoreMsgItem *item)
	{
		int playParams[5];
		playParams[0] = -1;
		playParams[1] = static_cast<int>(0x80000000u);
		playParams[2] = -2;
		playParams[3] = -2;
		playParams[4] = -2;

		int handleId = 0;
		unsigned char channel = 0;
		int ret = DecodeHandleSlot(item, &handleId, &channel);
		if (ret != 0)
			return ret;

		int params[5];
		sce_paf_memset(params, 0, sizeof(params));
		sce_paf_memcpy(params, item->reqBuf, item->reqSize);

		int appId = params[4];
		ret = SetSlotPlayState(static_cast<unsigned int>(channel), appId,
				       static_cast<unsigned char>(params[0]));
		if (ret != 0)
			return ret;

		unsigned char effFlag = 0;
		GetSlotEffectiveFlag(static_cast<unsigned int>(channel), appId, &effFlag);

		unsigned char slotId = 0;
		ret = ResolveSlotId(static_cast<unsigned int>(channel), appId, &slotId);
		if (ret != 0)
			return ret;

		if (handleId == 156) {
			if (g_musicBgmReady != 1)
				return 0;
			if (g_musicImposeFlags[0x20] == 0 && params[0] != 17) {
				paf::Plugin *impose = paf::Plugin::Find("impose_plugin");
				if (impose != NULL) {
					MusicCoreImposeToastIface *iface =
						static_cast<MusicCoreImposeToastIface *>(
							impose->GetInterface(1));
					if (iface != NULL) {
						MusicCoreImposeToastParam toast;
						sce_paf_memset(&toast, 0, 16u);
						toast.iconParam = paf::IDParam("", 0u);
						toast.iconFlags = 0;
						toast.appName = NULL;
						toast.showFlags = 0;
						toast.text = NULL;
						toast.cbArg = 0;
						toast.callback = NULL;
						toast.userFlags = 0;
						paf::IDParam msgId("", 0xA8CC07F6u);
						toast.text = iface->getString(&msgId);
						toast.iconFlags = 0x2617A32Du;
						iface->show(&toast);
					}
				}
				return 0;
			}
			int64_t curTrackId;
			sce_paf_memcpy(&curTrackId, g_musicBgmRawStatus + 0x28, sizeof(curTrackId));
			if (curTrackId == -1 || curTrackId == -2)
				return 0;
		}

		int arg = params[1];
		switch (params[0]) {
		case 0:
			playParams[1] = 1;
			ret = musicCoreEngineSetPlayParam(handleId, slotId, playParams);
			if (ret == 0) {
				ret = musicCoreEnginePlay(handleId, slotId, arg);
				if (effFlag == 1)
					ret = musicCoreEnginePause(handleId, slotId, 1, 0);
			}
			break;
		case 1:
			ret = musicCoreEnginePause(handleId, slotId, 1, arg);
			break;
		case 2:
			ret = musicCoreEnginePause(handleId, slotId, 0, 0);
			break;
		case 3:
			playParams[0] = -3;
			playParams[4] = -1;
			ret = musicCoreEngineSetPlayParam(handleId, slotId, playParams);
			break;
		case 4:
			if (handleId == 156) {
				int target = 0;
				if (static_cast<uint32_t>(g_musicBgmVolume) <= 1000u) {
					playParams[0] = -4;
					target = -1;
				}
				playParams[4] = target;
			} else {
				playParams[0] = -4;
				playParams[4] = -1;
			}
			ret = musicCoreEngineSetPlayParam(handleId, slotId, playParams);
			break;
		case 5:
			playParams[1] = 10;
			ret = musicCoreEngineSetPlayParam(handleId, slotId, playParams);
			break;
		case 6:
			playParams[1] = 30;
			ret = musicCoreEngineSetPlayParam(handleId, slotId, playParams);
			break;
		case 7:
			playParams[1] = 100;
			ret = musicCoreEngineSetPlayParam(handleId, slotId, playParams);
			break;
		case 8:
			playParams[1] = -10;
			ret = musicCoreEngineSetPlayParam(handleId, slotId, playParams);
			break;
		case 9:
			playParams[1] = -30;
			ret = musicCoreEngineSetPlayParam(handleId, slotId, playParams);
			break;
		case 10:
			playParams[1] = -100;
			ret = musicCoreEngineSetPlayParam(handleId, slotId, playParams);
			break;
		case 11:
			playParams[1] = 10;
			ret = musicCoreEngineTrickPlay(handleId, slotId, playParams, arg);
			if (effFlag == 1)
				ret = musicCoreEnginePause(handleId, slotId, 1, 0);
			break;
		case 12:
			playParams[1] = 30;
			ret = musicCoreEngineTrickPlay(handleId, slotId, playParams, arg);
			if (effFlag == 1)
				ret = musicCoreEnginePause(handleId, slotId, 1, 0);
			break;
		case 13:
			playParams[1] = 100;
			ret = musicCoreEngineTrickPlay(handleId, slotId, playParams, arg);
			if (effFlag == 1)
				ret = musicCoreEnginePause(handleId, slotId, 1, 0);
			break;
		case 14:
			playParams[1] = -10;
			ret = musicCoreEngineTrickPlay(handleId, slotId, playParams, arg);
			if (effFlag == 1)
				ret = musicCoreEnginePause(handleId, slotId, 1, 0);
			break;
		case 15:
			playParams[1] = -30;
			ret = musicCoreEngineTrickPlay(handleId, slotId, playParams, arg);
			if (effFlag == 1)
				ret = musicCoreEnginePause(handleId, slotId, 1, 0);
			break;
		case 16:
			playParams[1] = -100;
			ret = musicCoreEngineTrickPlay(handleId, slotId, playParams, arg);
			if (effFlag == 1)
				ret = musicCoreEnginePause(handleId, slotId, 1, 0);
			break;
		case 17:
			ret = musicCoreEngineReleaseAudio(handleId, slotId);
			break;
		default:
			return MUSICCORE_ERR_CTRL_PARAM;
		}

		if (g_musicImposeFlags[9] != 0)
			ret = 0;
		return ret;
	}

	/* 0x811CF548 */
	__attribute__((noinline)) int HandleAcquireSlot(const MusicCoreMsgItem *item)
	{
		int handleId = 0;
		unsigned char channel = 0;
		int ret = DecodeHandleSlot(item, &handleId, &channel);
		if (ret != 0)
			return ret;

		int params[5];
		sce_paf_memset(params, 0, sizeof(params));
		sce_paf_memcpy(params, item->reqBuf, item->reqSize);

		int appId = params[4];
		unsigned char slotId = 0xFFu;
		int priority;
		switch (static_cast<signed char>(channel)) {
		case 0:
			priority = 0;
			break;
		case 2:
			priority = 0x7FFFFFFF;
			break;
		default:
			return MUSICCORE_ERR_CTRL_PARAM;
		}

		int idx = 0;
		while (idx < 8) {
			if (g_musicActiveList[idx].appId == -1) {
				ret = musicCoreEngineOpenSlot(handleId, channel, priority, &slotId);
				if (ret != 0)
					return ret;
				g_musicActiveList[idx].appId = appId;
				g_musicActiveList[idx].slotId = slotId;
				int fgAppId = sceAppMgrGetAppIdByAppId(-4);
				int bgAppId = sceAppMgrGetAppIdByAppId(-2);
				MusicCoreAppMgrStatus status;
				sce_paf_memset(&status, 0, sizeof(status));
				ret = sceAppMgrGetStatusByAppId(appId, &status);
				if (ret != 0)
					return ret;
				sce_paf_memcpy(g_musicActiveList[idx].titleId, status.appName, 0x20u);
				g_musicActiveList[idx].registered = 1;
				if (appId == fgAppId || (fgAppId == -1 && appId == bgAppId)) {
					g_musicActiveList[idx].activeState = 1;
					if (channel == 0) {
						ret = musicCoreEngineStopSlot(handleId, slotId);
						if (ret != 0)
							return ret;
					}
				} else {
					g_musicActiveList[idx].activeState = 2;
				}
				break;
			}
			++idx;
		}
		if (idx >= 7)
			return MUSICCORE_ERR_CTRL_PARAM;
		return ret;
	}

	/* 0x811CF6A8 */
	__attribute__((noinline)) int HandleReleaseSlot(const MusicCoreMsgItem *item)
	{
		int handleId = 0;
		unsigned char channel = 0;
		int ret = DecodeHandleSlot(item, &handleId, &channel);
		if (ret != 0)
			return ret;

		int params[5];
		sce_paf_memset(params, 0, sizeof(params));
		sce_paf_memcpy(params, item->reqBuf, item->reqSize);

		int appId = params[4];
		if (channel != 0 && channel != 2)
			return MUSICCORE_ERR_CTRL_PARAM;

		unsigned char slotId = 0;
		ret = ResolveSlotId(static_cast<unsigned int>(channel), appId, &slotId);
		if (ret != 0)
			return ret;

		int idx = 0;
		while (idx < 8) {
			if (g_musicActiveList[idx].appId == appId) {
				ret = musicCoreEngineCloseSlot(handleId, slotId);
				if (ret != 0)
					return ret;
				g_musicActiveList[idx].appId = -1;
				g_musicActiveList[idx].ownerHandleId = 0;
				g_musicActiveList[idx].slotId = 0xFFu;
				g_musicActiveList[idx].activeState = 0;
				sce_paf_memset(g_musicActiveList[idx].titleId, 0, 0x20u);
				g_musicActiveList[idx].registered = 0;
				g_musicActiveList[idx].muted = 0;
				g_musicActiveList[idx].playState = 1;
				break;
			}
			++idx;
		}
		if (idx >= 7)
			return MUSICCORE_ERR_CTRL_PARAM;
		return ret;
	}

	/* 0x811CF7AC */
	__attribute__((noinline)) int HandleSetEffect(const MusicCoreMsgItem *item)
	{
		int handleId = 0;
		unsigned char channel = 0;
		int ret = DecodeHandleSlot(item, &handleId, &channel);
		if (ret != 0)
			return ret;

		int params[5];
		sce_paf_memset(params, 0, sizeof(params));
		sce_paf_memcpy(params, item->reqBuf, item->reqSize);

		int mode;
		switch (params[0]) {
		case 0: mode = 0; break;
		case 1: mode = 1; break;
		case 2: mode = 2; break;
		case 3: mode = 3; break;
		case 4: mode = 4; break;
		default:
			return MUSICCORE_ERR_CTRL_PARAM;
		}

		unsigned char slotId = 0;
		ret = ResolveSlotId(static_cast<unsigned int>(channel), params[4], &slotId);
		if (ret != 0)
			return ret;
		return musicCoreEngineSetEffect(handleId, slotId, mode, 0, 0, 0);
	}

	/* 0x811CF850 */
	__attribute__((noinline)) int HandleSetConfig(const MusicCoreMsgItem *item)
	{
		int handleId = 0;
		unsigned char channel = 0;
		int ret = DecodeHandleSlot(item, &handleId, &channel);
		if (ret != 0)
			return ret;

		struct SetConfigReq {
			int category;
			int flags;
			unsigned char configData[0xA0];
			uint32_t mode;
			int reserved;
			int pid;
			int appId;
		};
		SetConfigReq req;
		sce_paf_memset(&req, 0, sizeof(req));
		sce_paf_memcpy(&req, item->reqBuf, item->reqSize);

		unsigned char cfgCopy[0xA0];
		sce_paf_memset(cfgCopy, 0, sizeof(cfgCopy));
		sce_paf_memcpy(cfgCopy, req.configData, sizeof(cfgCopy));

		int mode;
		if (req.mode <= 1u)
			mode = (req.mode != 0u) ? 1 : 0;
		else if (req.mode <= 2u)
			mode = 2;
		else
			return MUSICCORE_ERR_CTRL_PARAM;

		return musicCoreEngineSetConfig(handleId, cfgCopy, req.category, mode);
	}

	/* 0x811CF8E2 */
	__attribute__((noinline)) int HandleAppFocusChange(const MusicCoreMsgItem *item)
	{
		int ret = 0;
		struct FocusChangeReq {
			int eventType;
			char titleId[0x20];
		};
		FocusChangeReq req;
		sce_paf_memset(&req, 0, sizeof(req));
		sce_paf_memcpy(&req, item->reqBuf, item->reqSize);

		char queryName[0x20];
		sce_paf_memset(queryName, 0, sizeof(queryName));
		sce_paf_memcpy(queryName, req.titleId, 0x20u);

		MusicCoreAppMgrStatus status;
		sce_paf_memset(&status, 0, sizeof(status));

		if (req.eventType == 2) {
			sce_paf_memset(status.bgmProxyAppName, 0, 0x20u);
		} else if (req.eventType == 3) {
			SceSize n = sce_paf_strlen("NPXS19999");
			sce_paf_strncpy(status.bgmProxyAppName, "NPXS19999", n);
		} else {
			int st = sceAppMgrGetStatusByName(queryName, &status);
			if (st != 0)
				return st;
		}

		sce_paf_memset(g_musicExTitleId, 0, 0x20u);
		sce_paf_memcpy(g_musicExTitleId, g_musicAppTitleId, 0x20u);
		sce_paf_memset(g_musicAppTitleId, 0, 0x20u);
		sce_paf_memcpy(g_musicAppTitleId, req.titleId, 0x20u);
		sce_paf_memset(g_musicPrevParentTitleId, 0, 0x20u);
		sce_paf_memcpy(g_musicPrevParentTitleId, g_musicCurParentTitleId, 0x20u);
		sce_paf_memset(g_musicCurParentTitleId, 0, 0x20u);
		sce_paf_memcpy(g_musicCurParentTitleId, status.bgmProxyAppName, 0x20u);

		if (sce_paf_strncmp(g_musicExTitleId, "NPXS10009", sce_paf_strlen(g_musicExTitleId)) == 0 &&
		    sce_paf_strncmp(g_musicAppTitleId, "NPXS19999", sce_paf_strlen(g_musicAppTitleId)) == 0) {
			int64_t curTrackId;
			sce_paf_memcpy(&curTrackId, g_musicBgmRawStatus + 0x28, sizeof(curTrackId));
			if (curTrackId == -1 || curTrackId == -2)
				musicCoreEnginePause(0, 1, 0, 0);
		}

		char curOwner[0x20];
		char prevOwner[0x20];
		char curWalk[0x20];
		char childWalk[0x20];

		sce_paf_memset(curOwner, 0, 0x20u);
		sce_paf_memset(curWalk, 0, 0x20u);
		sce_paf_memset(childWalk, 0, 0x20u);
		if (sce_paf_strncmp(g_musicCurParentTitleId, "", sce_paf_strlen(g_musicCurParentTitleId)) != 0) {
			sce_paf_memcpy(curWalk, g_musicCurParentTitleId, 0x20u);
			sce_paf_memcpy(childWalk, g_musicAppTitleId, 0x20u);
			for (int depth = 0; depth < 7; ++depth) {
				int found = -1;
				for (int i = 0; i < 8; ++i) {
					if (sce_paf_strncmp(g_musicActiveList[i].titleId, curWalk,
							    sce_paf_strlen(curWalk)) == 0) {
						found = i;
						break;
					}
				}
				if (found < 0) {
					sce_paf_memcpy(curOwner, g_musicAppTitleId, 0x20u);
					break;
				}
				sce_paf_memcpy(curOwner, g_musicActiveList[found].titleId, 0x20u);
				if (sce_paf_strncmp(curOwner, "NPXS19999", sce_paf_strlen(curOwner)) == 0) {
					for (int i = 0; i < 8; ++i) {
						if (sce_paf_strncmp(g_musicActiveList[i].titleId, childWalk,
								    sce_paf_strlen(childWalk)) == 0) {
							if (g_musicActiveList[i].registered == 1 &&
							    req.eventType != 3)
								sce_paf_memcpy(curOwner, childWalk, 0x20u);
							break;
						}
					}
					break;
				}
				int st = sceAppMgrGetStatusByName(curOwner, &status);
				if (st != 0)
					return st;
				sce_paf_memcpy(childWalk, curWalk, 0x20u);
				sce_paf_memcpy(curWalk, status.bgmProxyAppName, 0x20u);
			}
		} else {
			sce_paf_memcpy(curOwner, g_musicAppTitleId, 0x20u);
		}

		sce_paf_memset(prevOwner, 0, 0x20u);
		sce_paf_memset(curWalk, 0, 0x20u);
		sce_paf_memset(childWalk, 0, 0x20u);
		if (sce_paf_strncmp(g_musicPrevParentTitleId, "", sce_paf_strlen(g_musicPrevParentTitleId)) != 0) {
			sce_paf_memcpy(curWalk, g_musicPrevParentTitleId, 0x20u);
			sce_paf_memcpy(childWalk, g_musicExTitleId, 0x20u);
			for (int depth = 0; depth < 7; ++depth) {
				int found = -1;
				for (int i = 0; i < 8; ++i) {
					if (sce_paf_strncmp(g_musicActiveList[i].titleId, curWalk,
							    sce_paf_strlen(curWalk)) == 0) {
						sce_paf_memcpy(prevOwner, g_musicActiveList[i].titleId, 0x20u);
						sce_paf_memcpy(prevOwner, g_musicExTitleId, 0x20u);
						found = i;
						break;
					}
				}
				if (found >= 0)
					break;
				if (sce_paf_strncmp(prevOwner, "NPXS19999", sce_paf_strlen(prevOwner)) == 0) {
					for (int i = 0; i < 8; ++i) {
						if (sce_paf_strncmp(g_musicActiveList[i].titleId, childWalk,
								    sce_paf_strlen(childWalk)) == 0) {
							if (g_musicActiveList[i].registered == 1 &&
							    req.eventType != 3)
								sce_paf_memcpy(prevOwner, childWalk, 0x20u);
							break;
						}
					}
					break;
				}
				int st = sceAppMgrGetStatusByName(prevOwner, &status);
				if (st != 0)
					return st;
				sce_paf_memcpy(childWalk, curWalk, 0x20u);
				sce_paf_memcpy(curWalk, status.bgmProxyAppName, 0x20u);
			}
		} else {
			sce_paf_memcpy(prevOwner, g_musicExTitleId, 0x20u);
		}

		if (sce_paf_strncmp(g_musicExTitleId, g_musicExInfo.titleId,
				    sce_paf_strlen(g_musicExTitleId)) == 0)
			ret = musicCoreEngineSuspend(512, 1);

		if (sce_paf_strncmp(prevOwner, curOwner, sce_paf_strlen(curOwner)) != 0) {
			for (int i = 0; i < 8; ++i) {
				if (sce_paf_strncmp(prevOwner, g_musicActiveList[i].titleId,
						    sce_paf_strlen(prevOwner)) == 0) {
					g_musicActiveList[i].activeState = 2;
					unsigned char slotId = 0xFFu;
					ret = ResolveSlotId(0, g_musicActiveList[i].appId, &slotId);
					if (ret == 0)
						ret = musicCoreEngineStopSlot(257, 255);
					break;
				}
			}
			for (int i = 0; i < 8; ++i) {
				if (sce_paf_strncmp(curOwner, g_musicActiveList[i].titleId,
						    sce_paf_strlen(curOwner)) == 0) {
					unsigned char effFlag = 0;
					GetSlotEffectiveFlag(0, g_musicActiveList[i].appId, &effFlag);
					if (effFlag == 0)
						musicCoreEnginePlay(g_musicActiveList[i].ownerHandleId,
								    g_musicActiveList[i].slotId, 0);
					if (effFlag == 1)
						musicCoreEnginePause(g_musicActiveList[i].ownerHandleId,
								     g_musicActiveList[i].slotId, 0, 0);
					g_musicActiveList[i].activeState = 1;
					unsigned char slotId = 0;
					int r = ResolveSlotId(0, g_musicActiveList[i].appId, &slotId);
					if (r == 0)
						return musicCoreEngineStopSlot(256, slotId);
					return r;
				}
			}
		}
		return ret;
	}

	/* 0x811CFE7C */
	__attribute__((noinline)) int HandleSystemMute(const MusicCoreMsgItem *item)
	{
		int ret = 0;
		int params[5];
		sce_paf_memset(params, 0, sizeof(params));
		sce_paf_memcpy(params, item->reqBuf, item->reqSize);

		if (params[0] == 0)
			g_musicBgmMuteActive = 0;
		else if (static_cast<uint32_t>(params[0]) <= 1u)
			g_musicBgmMuteActive = 1;
		else
			return MUSICCORE_ERR_CTRL_PARAM;

		int idx = 0;
		for (; idx < 8; ++idx) {
			if (sce_paf_strncmp(g_musicAppTitleId, g_musicActiveList[idx].titleId,
					    sce_paf_strlen(g_musicAppTitleId)) == 0) {
				unsigned char effFlag = 0;
				ret = GetSlotEffectiveFlag(0, g_musicActiveList[idx].appId, &effFlag);
				if (effFlag == 0)
					ret = musicCoreEnginePlay(g_musicActiveList[idx].ownerHandleId,
								  g_musicActiveList[idx].slotId, 0);
				if (effFlag == 1)
					ret = musicCoreEnginePause(g_musicActiveList[idx].ownerHandleId,
								   g_musicActiveList[idx].slotId, 1, 0);
				break;
			}
		}
		if (idx >= 7) {
			for (int j = 0; j < 8; ++j) {
				if (sce_paf_strncmp(g_musicCurParentTitleId, g_musicActiveList[j].titleId,
						    sce_paf_strlen(g_musicCurParentTitleId)) == 0) {
					unsigned char effFlag = 0;
					ret = GetSlotEffectiveFlag(0, g_musicActiveList[j].appId, &effFlag);
					if (effFlag == 0)
						ret = musicCoreEnginePlay(g_musicActiveList[j].ownerHandleId,
									  g_musicActiveList[j].slotId, 0);
					if (effFlag == 1)
						ret = musicCoreEnginePause(g_musicActiveList[j].ownerHandleId,
									   g_musicActiveList[j].slotId, 1, 0);
					break;
				}
			}
		}
		return ret;
	}

	/* 0x811D0016 */
	__attribute__((noinline)) int HandleEvent2Pause(const MusicCoreMsgItem *item)
	{
		int ret = 0;
		int params[5];
		sce_paf_memset(params, 0, sizeof(params));
		sce_paf_memcpy(params, item->reqBuf, item->reqSize);

		g_musicExMuteActive = 1;
		int idx = 0;
		for (; idx < 8; ++idx) {
			if (sce_paf_strncmp(g_musicAppTitleId, g_musicActiveList[idx].titleId,
					    sce_paf_strlen(g_musicAppTitleId)) == 0) {
				unsigned char effFlag = 0;
				ret = GetSlotEffectiveFlag(0, g_musicActiveList[idx].appId, &effFlag);
				if (effFlag == 0 || effFlag == 1)
					ret = musicCoreEnginePause(g_musicActiveList[idx].ownerHandleId,
								   g_musicActiveList[idx].slotId, 0, 0);
				break;
			}
		}
		if (idx >= 7) {
			for (int j = 0; j < 8; ++j) {
				if (sce_paf_strncmp(g_musicCurParentTitleId, g_musicActiveList[j].titleId,
						    sce_paf_strlen(g_musicCurParentTitleId)) == 0) {
					unsigned char effFlag = 0;
					ret = GetSlotEffectiveFlag(0, g_musicActiveList[j].appId, &effFlag);
					if (effFlag == 0 || effFlag == 1)
						ret = musicCoreEnginePause(g_musicActiveList[j].ownerHandleId,
									   g_musicActiveList[j].slotId, 0, 0);
					break;
				}
			}
		}
		return ret;
	}

	/* 0x811D015C */
	__attribute__((noinline)) int HandleEvent3Resume(const MusicCoreMsgItem *item)
	{
		int ret = 0;
		int params[5];
		sce_paf_memset(params, 0, sizeof(params));
		sce_paf_memcpy(params, item->reqBuf, item->reqSize);

		g_musicExMuteActive = 0;
		int idx = 0;
		for (; idx < 8; ++idx) {
			if (sce_paf_strncmp(g_musicAppTitleId, g_musicActiveList[idx].titleId,
					    sce_paf_strlen(g_musicAppTitleId)) == 0) {
				unsigned char effFlag = 0;
				ret = GetSlotEffectiveFlag(0, g_musicActiveList[idx].appId, &effFlag);
				if (effFlag == 0)
					ret = musicCoreEnginePlay(g_musicActiveList[idx].ownerHandleId,
								  g_musicActiveList[idx].slotId, 0);
				if (effFlag == 1)
					ret = musicCoreEnginePause(g_musicActiveList[idx].ownerHandleId,
								   g_musicActiveList[idx].slotId, 1, 0);
				break;
			}
		}
		if (idx >= 7) {
			for (int j = 0; j < 8; ++j) {
				if (sce_paf_strncmp(g_musicCurParentTitleId, g_musicActiveList[j].titleId,
						    sce_paf_strlen(g_musicCurParentTitleId)) == 0) {
					unsigned char effFlag = 0;
					ret = GetSlotEffectiveFlag(0, g_musicActiveList[j].appId, &effFlag);
					if (effFlag == 0)
						ret = musicCoreEnginePlay(g_musicActiveList[j].ownerHandleId,
									  g_musicActiveList[j].slotId, 0);
					if (effFlag == 1)
						ret = musicCoreEnginePause(g_musicActiveList[j].ownerHandleId,
									   g_musicActiveList[j].slotId, 1, 0);
					break;
				}
			}
		}
		return ret;
	}

	/* 0x811D08CE */
	__attribute__((noinline)) int DispatchCommand(const MusicCoreMsgItem *item)
	{
		int ret = 0;
		g_musicLastCmdTag = 0;
		switch (item->cmdCode) {
		case 1:
			ret = HandleLoadTrack(item);
			break;
		case 2:
			ret = HandleControl(item);
			break;
		case 3: {
			int handleId = 0;
			unsigned char channel = 0;
			ret = DecodeHandleSlot(item, &handleId, &channel);
			if (ret == 0) {
				int params[5];
				sce_paf_memset(params, 0, sizeof(params));
				sce_paf_memcpy(params, item->reqBuf, item->reqSize);
				unsigned char slotId = 0;
				ret = ResolveSlotId(static_cast<unsigned int>(channel), params[4], &slotId);
				if (ret == 0)
					ret = musicCoreEngineSeek(handleId, slotId, params[0]);
			}
			break;
		}
		case 4:
			ret = HandleSetRepeatMode(item);
			break;
		case 5:
			ret = HandleSetShuffleMode(item);
			break;
		case 6: {
			int playParams[5] = { -1, static_cast<int>(0x80000000u), -2, -2, -2 };
			int handleId = 0;
			unsigned char channel = 0;
			ret = DecodeHandleSlot(item, &handleId, &channel);
			if (ret == 0) {
				int params[5];
				sce_paf_memset(params, 0, sizeof(params));
				sce_paf_memcpy(params, item->reqBuf, item->reqSize);
				playParams[4] = params[0];
				unsigned char slotId = 0;
				ret = ResolveSlotId(static_cast<unsigned int>(channel), params[4], &slotId);
				if (ret == 0)
					ret = musicCoreEngineSetPlayParam(handleId, slotId, playParams);
			}
			break;
		}
		case 7: {
			int playParams[5] = { -1, static_cast<int>(0x80000000u), -2, -2, -2 };
			int handleId = 0;
			unsigned char channel = 0;
			ret = DecodeHandleSlot(item, &handleId, &channel);
			if (ret == 0) {
				int params[5];
				sce_paf_memset(params, 0, sizeof(params));
				sce_paf_memcpy(params, item->reqBuf, item->reqSize);
				playParams[2] = params[0];
				unsigned char slotId = 0;
				ret = ResolveSlotId(static_cast<unsigned int>(channel), params[4], &slotId);
				if (ret == 0)
					ret = musicCoreEngineSetPlayParam(handleId, slotId, playParams);
			}
			break;
		}
		case 8: {
			int playParams[5] = { -1, static_cast<int>(0x80000000u), -2, -2, -2 };
			int handleId = 0;
			unsigned char channel = 0;
			ret = DecodeHandleSlot(item, &handleId, &channel);
			if (ret == 0) {
				int params[5];
				sce_paf_memset(params, 0, sizeof(params));
				sce_paf_memcpy(params, item->reqBuf, item->reqSize);
				playParams[3] = params[0];
				unsigned char slotId = 0;
				ret = ResolveSlotId(static_cast<unsigned int>(channel), params[4], &slotId);
				if (ret == 0)
					ret = musicCoreEngineSetPlayParam(handleId, slotId, playParams);
			}
			break;
		}
		case 9:
			ret = HandleSetEqMode(item);
			break;
		case 10:
			ret = HandleAcquireSlot(item);
			break;
		case 11:
			ret = HandleReleaseSlot(item);
			break;
		case 12: {
			int handleId = 0;
			unsigned char channel = 0;
			ret = DecodeHandleSlot(item, &handleId, &channel);
			if (ret == 0) {
				struct LoadUriReq {
					char uri[0x404];
					int uriFlags;
					unsigned char mutedFlag;
					unsigned char pad[15];
					int appId;
				};
				LoadUriReq req;
				sce_paf_memset(&req, 0, sizeof(req));
				sce_paf_memcpy(&req, item->reqBuf, item->reqSize);
				char uriBuf[0x401];
				sce_paf_strncpy(uriBuf, req.uri, 0x400u);
				uriBuf[0x400] = '\0';
				g_musicLastCmdTag = 119;
				ret = SetSlotMuted(static_cast<unsigned int>(channel), req.appId, req.mutedFlag);
				if (ret == 0) {
					unsigned char slotId = 0;
					ret = ResolveSlotId(static_cast<unsigned int>(channel), req.appId, &slotId);
					if (ret == 0)
						ret = musicCoreEngineLoadUri(handleId, slotId, uriBuf, req.uriFlags);
				}
			}
			break;
		}
		case 13:
			ret = HandleSetEffect(item);
			break;
		case 14: {
			int playParams[5] = { -1, static_cast<int>(0x80000000u), -2, -2, -2 };
			int handleId = 0;
			unsigned char channel = 0;
			ret = DecodeHandleSlot(item, &handleId, &channel);
			if (ret == 0) {
				int params[5];
				sce_paf_memset(params, 0, sizeof(params));
				sce_paf_memcpy(params, item->reqBuf, item->reqSize);
				if (params[0] != -1)
					playParams[4] = params[0];
				if (params[1] != -1)
					playParams[2] = params[1];
				if (params[2] != -1)
					playParams[3] = params[2];
				unsigned char slotId = 0;
				ret = ResolveSlotId(static_cast<unsigned int>(channel), params[4], &slotId);
				if (ret == 0)
					ret = musicCoreEngineSetPlayParam(handleId, slotId, playParams);
			}
			break;
		}
		case 15: {
			int handleId = 0;
			unsigned char channel = 0;
			ret = DecodeHandleSlot(item, &handleId, &channel);
			if (ret == 0) {
				int params[5];
				sce_paf_memset(params, 0, sizeof(params));
				sce_paf_memcpy(params, item->reqBuf, item->reqSize);
				ret = musicCoreEngineSetDefaultMuteFlag(handleId);
			}
			break;
		}
		case 16: {
			int handleId = 0;
			unsigned char channel = 0;
			ret = DecodeHandleSlot(item, &handleId, &channel);
			if (ret == 0) {
				int params[5];
				sce_paf_memset(params, 0, sizeof(params));
				sce_paf_memcpy(params, item->reqBuf, item->reqSize);
				ret = musicCoreEngineSetMuteFlag(handleId, (params[0] != 0) ? 1 : 0);
			}
			break;
		}
		case 17:
		case 18: {
			int handleId = 0;
			unsigned char channel = 0;
			ret = DecodeHandleSlot(item, &handleId, &channel);
			if (ret == 0) {
				int params[5];
				sce_paf_memset(params, 0, sizeof(params));
				sce_paf_memcpy(params, item->reqBuf, item->reqSize);
				ret = musicCoreEngineClearMuteFlag(handleId);
			}
			break;
		}
		case 19:
			ret = HandleSetConfig(item);
			break;
		case 20: {
			int handleId = 0;
			unsigned char channel = 0;
			ret = DecodeHandleSlot(item, &handleId, &channel);
			if (ret == 0) {
				int params[5];
				sce_paf_memset(params, 0, sizeof(params));
				sce_paf_memcpy(params, item->reqBuf, item->reqSize);
				int appId = params[4];
				MusicCoreAppMgrStatus status;
				sce_paf_memset(&status, 0, sizeof(status));
				ret = sceAppMgrGetStatusByAppId(appId, &status);
				if (ret == 0) {
					sce_paf_memcpy(g_musicExInfo.titleId, status.appName, 0x20u);
					g_musicExInfo.appId = appId;
					g_musicExInfo.ownerHandleId = params[0];
					g_musicExInfo.activeState = 1;
				}
			}
			break;
		}
		case 21: {
			int handleId = 0;
			unsigned char channel = 0;
			ret = DecodeHandleSlot(item, &handleId, &channel);
			if (ret == 0) {
				int params[5];
				sce_paf_memset(params, 0, sizeof(params));
				sce_paf_memcpy(params, item->reqBuf, item->reqSize);
				sce_paf_memset(g_musicExInfo.titleId, 0, 0x20u);
				g_musicExInfo.ownerHandleId = 0;
				g_musicExInfo.activeState = 0;
				g_musicExInfo.appId = -1;
			}
			break;
		}
		case 22: {
			int handleId = 0;
			unsigned char channel = 0;
			ret = DecodeHandleSlot(item, &handleId, &channel);
			if (ret == 0) {
				int params[7];
				sce_paf_memset(params, 0, sizeof(params));
				sce_paf_memcpy(params, item->reqBuf, item->reqSize);
				sce_paf_memcpy(g_musicExOwnerIds, params, sizeof(g_musicExOwnerIds));
				unsigned char slotId = 0xFFu;
				ret = musicCoreEngineOpenSlotWithOwner(
					handleId, 2u, 0x7FFFFFFF, &slotId, g_musicExOwnerIds);
				if (ret == 0) {
					g_musicExAppId = params[6];
					g_musicSlot2Tag = slotId;
				}
			}
			break;
		}
		case 23: {
			int handleId = 0;
			unsigned char channel = 0;
			ret = DecodeHandleSlot(item, &handleId, &channel);
			if (ret == 0) {
				int params[7];
				sce_paf_memset(params, 0, sizeof(params));
				sce_paf_memcpy(params, item->reqBuf, item->reqSize);
				unsigned char slotId = 0;
				ret = ResolveSlotId(static_cast<unsigned int>(channel), params[6], &slotId);
				if (ret == 0)
					ret = musicCoreEngineCloseSlot(handleId, slotId);
			}
			break;
		}
		case 24:
			ret = HandleAppFocusChange(item);
			break;
		case 25:
			ret = musicCoreEngineSuspend(512, 1);
			break;
		case 26:
			ret = HandleSystemMute(item);
			break;
		case 27:
			ret = HandleEvent2Pause(item);
			break;
		case 28:
			ret = HandleEvent3Resume(item);
			break;
		case 29:
			ret = musicCoreEngineStopPlayback(512, 1);
			break;
		case 30: {
			int64_t curTrackId;
			sce_paf_memcpy(&curTrackId, g_musicBgmRawStatus + 0x28, sizeof(curTrackId));
			if (paf::system::Model::GetType() == 1 || curTrackId == -1 || curTrackId == -2)
				ret = HandleControl(item);
			break;
		}
		case 31:
			ret = musicCoreEngineResume(512, 1);
			break;
		default:
			break;
		}
		return ret;
	}

	__attribute__((noinline)) int HandleSetRepeatMode(const MusicCoreMsgItem *item)
	{
		int handleId = 0;
		unsigned char channel = 0;
		int ret = DecodeHandleSlot(item, &handleId, &channel);
		if (ret != 0)
			return ret;

		int params[5];
		sce_paf_memset(params, 0, sizeof(params));
		sce_paf_memcpy(params, item->reqBuf, item->reqSize);

		int mode;
		if (static_cast<unsigned int>(params[0]) <= 1u)
			mode = (params[0] == 0) ? 1 : 2;
		else if (static_cast<unsigned int>(params[0]) <= 2u)
			mode = 0;
		else
			return MUSICCORE_ERR_CTRL_PARAM;

		unsigned char slotId = 0;
		ret = ResolveSlotId(static_cast<unsigned int>(channel), params[4], &slotId);
		if (ret != 0)
			return ret;
		return musicCoreEngineSetRepeatMode(handleId, slotId, mode);
	}

	__attribute__((noinline)) int HandleSetShuffleMode(const MusicCoreMsgItem *item)
	{
		int handleId = 0;
		unsigned char channel = 0;
		int ret = DecodeHandleSlot(item, &handleId, &channel);
		if (ret != 0)
			return ret;

		int params[5];
		sce_paf_memset(params, 0, sizeof(params));
		sce_paf_memcpy(params, item->reqBuf, item->reqSize);

		int enable;
		if (static_cast<unsigned int>(params[0]) == 0u)
			enable = 0;
		else if (static_cast<unsigned int>(params[0]) <= 1u)
			enable = 1;
		else
			return MUSICCORE_ERR_CTRL_PARAM;

		unsigned char slotId = 0;
		ret = ResolveSlotId(static_cast<unsigned int>(channel), params[4], &slotId);
		if (ret != 0)
			return ret;
		return musicCoreEngineSetShuffleMode(handleId, slotId, enable);
	}

	__attribute__((noinline)) int HandleSetEqMode(const MusicCoreMsgItem *item)
	{
		int handleId = 0;
		unsigned char channel = 0;
		int ret = DecodeHandleSlot(item, &handleId, &channel);
		if (ret != 0)
			return ret;

		int params[5];
		sce_paf_memset(params, 0, sizeof(params));
		sce_paf_memcpy(params, item->reqBuf, item->reqSize);

		int mode;
		if (static_cast<unsigned int>(params[0]) == 0u)
			mode = 0;
		else if (static_cast<unsigned int>(params[0]) <= 1u)
			mode = 1;
		else
			return MUSICCORE_ERR_CTRL_PARAM;

		unsigned char slotId = 0;
		ret = ResolveSlotId(static_cast<unsigned int>(channel), params[4], &slotId);
		if (ret != 0)
			return ret;
		return musicCoreEngineSetEqMode(handleId, slotId, mode);
	}

	__attribute__((noinline)) int GetActiveList(const MusicCoreHandle *handle, unsigned char *outBuf)
	{
		(void)handle;
		sce_paf_memcpy(outBuf, g_musicActiveList, 0x180);
		return 0;
	}

	__attribute__((noinline)) int RegisterNotifyCallback(MusicCoreNotifyDispatchCb cb)
	{
		if (g_musicNotifyCb == NULL)
			g_musicNotifyCb = cb;
		return 0;
	}

	__attribute__((noinline)) int UnregisterNotifyCallback(MusicCoreNotifyDispatchCb cb)
	{
		(void)cb;
		g_musicNotifyCb = NULL;
		return 0;
	}

	__attribute__((noinline)) int GetImposeFlags(const MusicCoreHandle *handle, unsigned char *outBuf)
	{
		(void)handle;
		sce_paf_memcpy(outBuf, g_musicImposeFlags, 0x48);
		return 0;
	}

	__attribute__((noinline)) int SetMuteFlag(const MusicCoreHandle *handle, unsigned char which)
	{
		(void)handle;
		switch (which) {
		case 0:
			g_musicBgmMuteActive = 1;
			break;
		case 1:
			g_musicExMuteActive = 1;
			break;
		default:
			return MUSICCORE_ERR_CTRL_PARAM;
		}
		sce_paf_memset(g_musicBgmErrRing, 0, sizeof(g_musicBgmErrRing));
		return 0;
	}

	__attribute__((noinline)) int ResolveSlotId(unsigned int mode, int appId,
						    unsigned char *outSlotId)
	{
		switch (mode) {
		case 0: {
			int idx = 0;
			while (idx < 8) {
				if (g_musicActiveList[idx].appId == appId) {
					*outSlotId = g_musicActiveList[idx].slotId;
					break;
				}
				++idx;
			}
			if (idx >= 7)
				return MUSICCORE_ERR_CTRL_PARAM;
			return 0;
		}
		case 1:
			*outSlotId = 1;
			return 0;
		case 2:
			*outSlotId = g_musicSlot2Tag;
			return 0;
		default:
			return MUSICCORE_ERR_CTRL_PARAM;
		}
	}

	__attribute__((noinline)) int GetImposeMetadata(const MusicCoreHandle *handle,
							unsigned char *outBuf)
	{
		unsigned char ch = handle->channel;
		if (ch == 0) {
			sce_paf_memcpy(outBuf, g_musicBgmTitleMeta, 0x800);
			sce_paf_memcpy(outBuf + 0x800, g_musicBgmArtistMeta, 0x800);
			sce_paf_memcpy(outBuf + 0x1000, g_musicBgmAlbumMeta, 0x800);
			return 0;
		}
		if (ch == 1 || ch == 2)
			return 0;
		return MUSICCORE_ERR_CTRL_PARAM;
	}

	__attribute__((noinline)) int GetRawStatus(const MusicCoreHandle *handle, unsigned char *outBuf)
	{
		switch (handle->channel) {
		case 0:
			sce_paf_memcpy(outBuf, g_musicBgmRawStatus, 0x90);
			return 0;
		case 1:
			sce_paf_memcpy(outBuf, g_musicAppRawStatus, 0x90);
			return 0;
		case 2:
			sce_paf_memcpy(outBuf, g_musicExRawStatus, 0x90);
			return 0;
		default:
			return MUSICCORE_ERR_CTRL_PARAM;
		}
	}

	__attribute__((noinline)) int PopError(const MusicCoreHandle *handle, int *outError)
	{
		int *ring = NULL;
		switch (handle->channel) {
		case 0:
			ring = g_musicBgmErrors;
			break;
		case 1: {
			unsigned char slotId = 0;
			int ret = ResolveSlotId(0, handle->appId, &slotId);
			if (ret != 0)
				return ret;
			int idx = 0;
			while (idx < 8) {
				if (g_musicActiveList[idx].slotId == slotId) {
					ring = g_musicAppErrors[idx];
					break;
				}
				++idx;
			}
			if (idx >= 8)
				return MUSICCORE_ERR_CTRL_PARAM;
			break;
		}
		case 2:
			ring = g_musicExErrors;
			break;
		default:
			return MUSICCORE_ERR_CTRL_PARAM;
		}
		int idx = ring[1];
		*outError = ring[idx + 2];
		ring[idx + 2] = 0;
		int nextIdx = idx + 1;
		if (static_cast<unsigned int>(nextIdx) >= 10u)
			nextIdx = 0;
		ring[1] = nextIdx;
		return 0;
	}

	__attribute__((noinline)) int GetVolume(const MusicCoreHandle *handle, int *outVolume)
	{
		int ret = 0;
		switch (handle->channel) {
		case 0:
			*outVolume = g_musicBgmVolume;
			return 0;
		case 1: {
			unsigned char slotId = 0;
			ret = ResolveSlotId(0, handle->appId, &slotId);
			if (ret == 0) {
				if (slotId == g_musicAppVolSlot) {
					*outVolume = g_musicAppVolume;
				} else {
					MusicCorePublicSlotInfo info;
					int volume = 0;
					uint8_t hasVolume = 0;
					ret = musicCoreEngineQuerySlotInfo(
						slotId, &info, &volume, &hasVolume);
					if (ret == 0)
						*outVolume = (hasVolume != 0) ? volume : 0;
				}
			}
			return ret;
		}
		case 2:
			*outVolume = g_musicExVolume;
			return 0;
		default:
			return MUSICCORE_ERR_CTRL_PARAM;
		}
	}

	__attribute__((noinline)) int GetUri(const MusicCoreHandle *handle, char *outUri)
	{
		if (handle->channel == 0) {
			sce_paf_memcpy(outUri, g_musicBgmUri, sizeof(g_musicBgmUri));
			return 0;
		}
		if (handle->channel == 1) {
			unsigned char slotId = 0;
			int ret = ResolveSlotId(0, handle->appId, &slotId);
			if (ret != 0)
				return ret;
			if (slotId == g_musicAppVolSlot) {
				sce_paf_memcpy(outUri, g_musicAppUri, sizeof(g_musicAppUri));
				return 0;
			}
			MusicCorePublicSlotInfo info;
			int volume = 0;
			uint8_t hasVolume = 0;
			ret = musicCoreEngineQuerySlotInfo(slotId, &info, &volume, &hasVolume);
			(void)volume;
			(void)hasVolume;
			if (ret == 0 && info.statusA == 1)
				sce_paf_memcpy(outUri, g_musicAppUri, sizeof(g_musicAppUri));
			return ret;
		}
		if (handle->channel == 2) {
			sce_paf_memcpy(outUri, g_musicExUri, sizeof(g_musicExUri));
			return 0;
		}
		return MUSICCORE_ERR_CTRL_PARAM;
	}

	__attribute__((noinline)) int GetTrackMeta(const MusicCoreHandle *handle,
						   unsigned char *outMeta,
						   unsigned char *outStatus)
	{
		if (handle->channel == 0) {
			sce_paf_memcpy(outMeta, g_musicBgmTrackMeta, sizeof(g_musicBgmTrackMeta));
			return GetRawStatus(handle, outStatus);
		}
		if (handle->channel > 2)
			return MUSICCORE_ERR_CTRL_PARAM;
		return 0;
	}

	__attribute__((noinline)) int GetErrorInfo(const MusicCoreHandle *handle, int *outErr3)
	{
		if (handle->channel == 0) {
			sce_paf_memcpy(outErr3, g_musicBgmErrors, 0xCu);
			int last = g_musicBgmErrors[1];
			g_musicBgmErrors[1] = 0;
			g_musicLastErrSaved = last;
			return 0;
		}
		if (handle->channel == 1) {
			unsigned char slotId = 0;
			int ret = ResolveSlotId(0, handle->appId, &slotId);
			if (ret != 0)
				return ret;
			for (int i = 0; i < 8; ++i) {
				if (g_musicActiveList[i].slotId == slotId) {
					sce_paf_memcpy(outErr3, g_musicAppErrors[i], 0xCu);
					return 0;
				}
			}
			return MUSICCORE_ERR_CTRL_PARAM;
		}
		if (handle->channel == 2) {
			sce_paf_memcpy(outErr3, g_musicExErrors, 0xCu);
			return 0;
		}
		return MUSICCORE_ERR_CTRL_PARAM;
	}

	__attribute__((noinline)) int SetAudioMute(const MusicCoreHandle *handle, unsigned char muted)
	{
		(void)handle;
		uint32_t delayMs = 0;
		return musicCoreEngineSetAudioMute(muted, &delayMs);
	}

	__attribute__((noinline)) int ClearMuteFlag(const MusicCoreHandle *handle, unsigned char which)
	{
		(void)handle;
		sce_paf_memset(g_musicBgmErrRing, 0, sizeof(g_musicBgmErrRing));
		switch (which) {
		case 0:
			g_musicBgmMuteActive = 0;
			break;
		case 1:
			g_musicExMuteActive = 0;
			break;
		default:
			return MUSICCORE_ERR_CTRL_PARAM;
		}
		return 0;
	}
};

/* Module-local globals (0x81544E30..0x8156B8DB) */
static paf::Plugin *g_musicPlugin = NULL;
static MusicCoreController *g_musicController = NULL;
static MusicCoreHandle g_bgmHandle;
static unsigned char g_bgmOpened = 0;
static unsigned char g_bgmLoaded = 0;
static unsigned char g_exOpened = 0;
static unsigned char g_exLoaded = 0;
static int g_currentVolume = 0x00008000;
static int g_currentRepeat = 0;
static unsigned char g_mute1 = 0;
static unsigned char g_mute2 = 0;
static unsigned char g_systemPause = 0;
static unsigned char g_avrcpEnabled = 0;
static int g_lastControllerError = 0;

/* 0x811CE3AE */
static void musicCoreOnAppEvent(int eventId, const void *eventData, SceSize size, void *arg)
{
	(void)size;
	(void)arg;
	if (eventId == 1) {
		SceSize len = sce_paf_strlen("NPXS19999");
		if (sce_paf_strncmp((const char *)eventData, "NPXS19999", len) == 0) {
			unsigned char payload[0x24];
			sce_paf_memset(payload, 0, sizeof(payload));
			sce_paf_memcpy(payload + 4, eventData, 0x20);
			if (g_musicController != NULL)
				g_musicController->SendCommand(0x00180000u, 0, payload, sizeof(payload));
		}
	}
}

/* 0x811CE316 */
static void musicCoreOnShellEvent(int eventId, const void *eventData, SceSize size, void *arg)
{
	(void)size;
	(void)arg;
	unsigned char payload[0x24];
	sce_paf_memset(payload, 0, sizeof(payload));
	int kind;
	if (eventId == 5) {
		kind = 1;
	} else if (eventId == 7) {
		kind = 2;
	} else if (eventId == 8) {
		kind = 3;
	} else {
		return;
	}
	sce_paf_memcpy(payload, &kind, sizeof(kind));
	const unsigned char *const *ptr = (const unsigned char *const *)eventData;
	sce_paf_memcpy(payload + 4, ptr[2], 0x20);
	if (g_musicController != NULL)
		g_musicController->SendCommand(0x00180000u, 0, payload, sizeof(payload));
}

/* 0x811CE45A */
static void musicCoreOnEvent2(int eventId, const void *eventData, SceSize size, void *arg)
{
	(void)eventData;
	(void)size;
	(void)arg;
	if (eventId == 2) {
		unsigned char payload[0x14];
		sce_paf_memset(payload, 0, sizeof(payload));
		if (g_musicController != NULL)
			g_musicController->SendCommand(0x001B0001u, 0, payload, sizeof(payload));
	}
}

/* 0x811CE4D2 */
static void musicCoreOnEvent3(int eventId, const void *eventData, SceSize size, void *arg)
{
	(void)eventData;
	(void)size;
	(void)arg;
	if (eventId == 3) {
		unsigned char payload[0x14];
		sce_paf_memset(payload, 0, sizeof(payload));
		if (g_musicController != NULL)
			g_musicController->SendCommand(0x001C0001u, 0, payload, sizeof(payload));
	}
}

/* 0x811CAF32 */
__attribute__((noinline)) static int musicCoreSendControl(const MusicCoreHandle *handle,
							  unsigned int ctrlCode, int param)
{
	if (handle == NULL || handle->channel > 2 || ctrlCode > 0x11)
		return MUSICCORE_ERR_CTRL_PARAM;
	int payload[5];
	sce_paf_memset(payload, 0, sizeof(payload));
	payload[0] = static_cast<int>(ctrlCode);
	payload[1] = param;
	payload[3] = handle->pid;
	payload[4] = handle->appId;
	if (g_musicController == NULL)
		return 0;
	unsigned int tag = (2u << 16) | handle->channel;
	return g_musicController->SendCommand(tag, static_cast<unsigned int>(handle->handleId),
					      payload, sizeof(payload));
}

/* 0x811CAD60 */
static int musicCoreSendLoadUri(const MusicCoreHandle *handle, const char *uri, const void *extra)
{
	unsigned char ch = handle->channel;
	if (ch != 0 && ch != 1 && ch != 2)
		return MUSICCORE_ERR_CTRL_PARAM;
	unsigned int handleId = static_cast<unsigned int>(handle->handleId);
	unsigned int tag = (12u << 16) | ch;
	unsigned char payload[0x41C];
	sce_paf_memset(payload, 0, sizeof(payload));
	sce_paf_memcpy(payload, uri, 0x401);
	sce_paf_memcpy(payload + 0x404, extra, 0x10);
	int *tail = reinterpret_cast<int *>(payload + 0x414);
	tail[0] = handle->pid;
	tail[1] = handle->appId;
	if (g_musicController == NULL)
		return 0;
	return g_musicController->SendCommand(tag, handleId, payload, sizeof(payload));
}

/* 0x811CB736 */
static int musicCoreSetOption(const MusicCoreHandle *handle, int optionId, const int *value)
{
	int hdr[2];
	int payload[5];
	sce_paf_memset(hdr, 0, sizeof(hdr));
	sce_paf_memset(payload, 0, sizeof(payload));

	unsigned char ch = handle->channel;
	switch (optionId) {
	case 0:
		if (ch > 2 || value[0] < 0 || value[0] > 0x8000)
			return MUSICCORE_ERR_CTRL_PARAM;
		hdr[0] = handle->handleId;
		hdr[1] = (int)(0x30000u | ch);
		if (g_musicController == NULL)
			return 0;
		payload[0] = value[0];
		payload[3] = handle->pid;
		payload[4] = handle->appId;
		return g_musicController->SendCommand((unsigned int)hdr[1], (unsigned int)hdr[0],
						      payload, sizeof(payload));
	case 1:
		if (ch > 2 || (value[0] != 0 && value[0] != 1 && value[0] != 2))
			return MUSICCORE_ERR_CTRL_PARAM;
		hdr[0] = handle->handleId;
		hdr[1] = (int)(0x40000u | ch);
		if (g_musicController == NULL)
			return 0;
		payload[0] = value[0];
		payload[3] = handle->pid;
		payload[4] = handle->appId;
		return g_musicController->SendCommand((unsigned int)hdr[1], (unsigned int)hdr[0],
						      payload, sizeof(payload));
	case 2:
		if (ch > 2 || (value[0] != 0 && value[0] != 1))
			return MUSICCORE_ERR_CTRL_PARAM;
		hdr[0] = handle->handleId;
		hdr[1] = (int)(0x50000u | ch);
		if (g_musicController == NULL)
			return 0;
		payload[0] = value[0];
		payload[3] = handle->pid;
		payload[4] = handle->appId;
		return g_musicController->SendCommand((unsigned int)hdr[1], (unsigned int)hdr[0],
						      payload, sizeof(payload));
	case 3:
		if (ch > 2)
			return MUSICCORE_ERR_CTRL_PARAM;
		hdr[0] = handle->handleId;
		hdr[1] = (int)(0x60000u | ch);
		if (g_musicController == NULL)
			return 0;
		payload[0] = value[0];
		payload[3] = handle->pid;
		payload[4] = handle->appId;
		return g_musicController->SendCommand((unsigned int)hdr[1], (unsigned int)hdr[0],
						      payload, sizeof(payload));
	case 4:
		if (ch > 2)
			return MUSICCORE_ERR_CTRL_PARAM;
		hdr[0] = handle->handleId;
		hdr[1] = (int)(0x70000u | ch);
		if (g_musicController == NULL)
			return 0;
		payload[0] = value[0];
		payload[3] = handle->pid;
		payload[4] = handle->appId;
		return g_musicController->SendCommand((unsigned int)hdr[1], (unsigned int)hdr[0],
						      payload, sizeof(payload));
	case 5:
		if (ch > 2)
			return MUSICCORE_ERR_CTRL_PARAM;
		hdr[0] = handle->handleId;
		hdr[1] = (int)(0x80000u | ch);
		if (g_musicController == NULL)
			return 0;
		payload[0] = value[0];
		payload[3] = handle->pid;
		payload[4] = handle->appId;
		return g_musicController->SendCommand((unsigned int)hdr[1], (unsigned int)hdr[0],
						      payload, sizeof(payload));
	case 6:
		if (ch > 2 || (value[0] != 0 && value[0] != 1))
			return MUSICCORE_ERR_CTRL_PARAM;
		hdr[0] = handle->handleId;
		hdr[1] = (int)(0x90000u | ch);
		if (g_musicController == NULL)
			return 0;
		payload[0] = value[0];
		payload[3] = handle->pid;
		payload[4] = handle->appId;
		return g_musicController->SendCommand((unsigned int)hdr[1], (unsigned int)hdr[0],
						      payload, sizeof(payload));
	case 7:
		if (ch > 2 || (value[0] != 0 && value[0] != 1 && value[0] != 2 &&
			       value[0] != 3 && value[0] != 4))
			return MUSICCORE_ERR_CTRL_PARAM;
		hdr[0] = handle->handleId;
		hdr[1] = (int)(0xD0000u | ch);
		if (g_musicController == NULL)
			return 0;
		payload[0] = value[0];
		payload[3] = handle->pid;
		payload[4] = handle->appId;
		return g_musicController->SendCommand((unsigned int)hdr[1], (unsigned int)hdr[0],
						      payload, sizeof(payload));
	case 8:
		if (ch > 2)
			return MUSICCORE_ERR_CTRL_PARAM;
		hdr[0] = handle->handleId;
		hdr[1] = (int)(0xE0000u | ch);
		if (g_musicController == NULL)
			return 0;
		payload[0] = value[0];
		payload[1] = value[1];
		payload[2] = value[2];
		payload[3] = handle->pid;
		payload[4] = handle->appId;
		return g_musicController->SendCommand((unsigned int)hdr[1], (unsigned int)hdr[0],
						      payload, sizeof(payload));
	default:
		return MUSICCORE_ERR_CTRL_PARAM;
	}
}

/* 0x811CB1F6 */
/* 0x811D1188 */
static __attribute__((noinline)) int musicCoreMapPriorityState(signed char state, int *outVal)
{
	switch (state) {
	case 0:
		*outVal = 3;
		return 0;
	case 1:
		*outVal = 2;
		return 0;
	case 2:
		*outVal = 1;
		return 0;
	case 3:
		*outVal = 0;
		return 0;
	default:
		return MUSICCORE_ERR_CTRL_PARAM;
	}
}

/* 0x811D11C6 */
static __attribute__((noinline)) int musicCoreMapCodecType(int codec, int *outVal)
{
	switch (codec) {
	case 8:
		*outVal = 1;
		break;
	case 9:
		*outVal = 2;
		break;
	case 12:
		*outVal = 3;
		break;
	case 13:
		*outVal = 4;
		break;
	case 14:
		*outVal = 5;
		break;
	case 29:
		*outVal = 6;
		break;
	default:
		*outVal = 0;
		break;
	}
	return 0;
}

/* 0x811D12E2 */
static __attribute__((noinline)) int musicCoreMapSourceMode(unsigned int mode, int *outVal)
{
	switch (mode) {
	case 0u:
		*outVal = 0;
		return 0;
	case 1u:
		*outVal = 1;
		return 0;
	case 2u:
		*outVal = 2;
		return 0;
	case 0xFFFFFFFFu:
		*outVal = 0;
		return 0;
	default:
		return MUSICCORE_ERR_CTRL_PARAM;
	}
}

/* 0x811D1320 */
static __attribute__((noinline)) int musicCoreConvertEngineStatus(
	const unsigned char *rawStatus, int *outStatus, int volume,
	const unsigned char *imposeFlags)
{
	signed char playerType = static_cast<signed char>(rawStatus[1]);
	if (playerType == 0)
		outStatus[0] = 1;
	else if (playerType == 1)
		outStatus[0] = 0;
	else if (playerType == 2)
		outStatus[0] = 2;
	else
		return MUSICCORE_ERR_CTRL_PARAM;

	const int *inWords = reinterpret_cast<const int *>(rawStatus);
	outStatus[1] = inWords[5];
	outStatus[2] = inWords[6];
	outStatus[5] = 0;

	if (outStatus[0] == 0) {
		for (int i = 0; i < 10; ++i) {
			if (g_musicBgmErrors[i + 2] != 0) {
				outStatus[5] = 1;
				break;
			}
		}
	} else if (outStatus[0] == 1) {
		int foundIdx = -1;
		for (int i = 0; i < 8; ++i) {
			if (g_musicActiveList[i].slotId == rawStatus[0]) {
				foundIdx = i;
				break;
			}
		}
		if (foundIdx < 0)
			return MUSICCORE_ERR_CTRL_PARAM;
		for (int i = 0; i < 10; ++i) {
			if (g_musicAppErrors[foundIdx][i + 2] != 0) {
				outStatus[5] = 1;
				break;
			}
		}
	} else if (outStatus[0] == 2) {
		for (int i = 0; i < 10; ++i) {
			if (g_musicExErrors[i + 2] != 0) {
				outStatus[5] = 1;
				break;
			}
		}
	} else {
		return MUSICCORE_ERR_CTRL_PARAM;
	}

	int ret = musicCoreMapPriorityState(static_cast<signed char>(rawStatus[2]), &outStatus[8]);
	if (ret != 0)
		return ret;

	outStatus[9] = static_cast<signed char>(rawStatus[3]);
	outStatus[10] = inWords[1];
	outStatus[11] = rawStatus[8];
	*reinterpret_cast<int64_t *>(&outStatus[12]) =
		*reinterpret_cast<const int64_t *>(&inWords[10]);
	outStatus[14] = inWords[16];
	outStatus[15] = volume;
	outStatus[16] = inWords[19];
	outStatus[17] = inWords[20];
	outStatus[18] = inWords[21];
	outStatus[19] = inWords[22];
	outStatus[20] = inWords[23];
	outStatus[21] = inWords[24];
	outStatus[22] = inWords[18];
	outStatus[23] = inWords[17];
	outStatus[24] = inWords[28];

	ret = musicCoreMapCodecType(inWords[20], &outStatus[17]);
	if (ret != 0)
		return ret;

	int rep = inWords[25];
	if (rep == 0)
		outStatus[26] = 2;
	else if (rep == 1)
		outStatus[26] = 0;
	else if (rep == 2)
		outStatus[26] = 1;
	else
		return MUSICCORE_ERR_CTRL_PARAM;

	unsigned int shuf = static_cast<unsigned int>(inWords[26]);
	if (shuf == 0u)
		outStatus[25] = 0;
	else if (shuf == 1u)
		outStatus[25] = 1;
	else
		return MUSICCORE_ERR_CTRL_PARAM;

	int norm = inWords[33];
	if (norm == 0)
		outStatus[27] = 0;
	else if (norm == 1)
		outStatus[27] = 1;
	else
		return MUSICCORE_ERR_CTRL_PARAM;

	switch (inWords[29]) {
	case 0:
		outStatus[28] = 0;
		break;
	case 1:
		outStatus[28] = 1;
		break;
	case 2:
		outStatus[28] = 2;
		break;
	case 3:
		outStatus[28] = 3;
		break;
	case 4:
		outStatus[28] = 4;
		break;
	default:
		return MUSICCORE_ERR_CTRL_PARAM;
	}

	ret = musicCoreMapSourceMode(static_cast<unsigned int>(inWords[8]), &outStatus[29]);
	if (ret != 0)
		return ret;

	*reinterpret_cast<int64_t *>(&outStatus[30]) =
		*reinterpret_cast<const int64_t *>(&inWords[12]);
	*reinterpret_cast<int64_t *>(&outStatus[32]) =
		*reinterpret_cast<const int64_t *>(&inWords[14]);
	outStatus[35] = inWords[3];

	switch (outStatus[0]) {
	case 0:
		outStatus[34] = (imposeFlags[50] != 0) ? 1 : 0;
		return 0;
	case 1:
		outStatus[34] = (imposeFlags[30] != 0) ? 1 : 0;
		return 0;
	case 2:
		outStatus[34] = (imposeFlags[70] != 0) ? 1 : 0;
		return 0;
	default:
		return MUSICCORE_ERR_CTRL_PARAM;
	}
}

/* 0x811CD952 */
static int musicCoreQueryStatus(const MusicCoreHandle *handle, unsigned char *outRaw)
{
	if (handle == NULL || handle->channel > 2)
		return MUSICCORE_ERR_CTRL_PARAM;
	unsigned char statusBuf[0x90];
	unsigned char flags[0x48];
	int volume = 0;
	sce_paf_memset(statusBuf, 0, sizeof(statusBuf));
	sce_paf_memset(flags, 0, sizeof(flags));
	if (g_musicController != NULL) {
		int ret = g_musicController->GetRawStatus(handle, statusBuf);
		if (ret != 0)
			return ret;
		ret = g_musicController->GetVolume(handle, &volume);
		if (ret != 0)
			return ret;
		ret = g_musicController->GetImposeFlags(handle, flags);
		if (ret != 0)
			return ret;
	}
	if (outRaw != NULL)
		return musicCoreConvertEngineStatus(
			statusBuf, reinterpret_cast<int *>(outRaw), volume, flags);
	return 0;
}

/* 0x811CD0E0 */
static int musicCoreIfaceOpen(const MusicCoreHandle *handle)
{
	unsigned char ch = handle->channel;
	if (ch != 0 && ch != 1 && ch != 2)
		return MUSICCORE_ERR_CTRL_PARAM;
	unsigned int handleId = static_cast<unsigned int>(handle->handleId);
	unsigned int tag = (10u << 16) | ch;
	int payload[5];
	sce_paf_memset(payload, 0, sizeof(payload));
	int pid = handle->pid;
	int appId = handle->appId;
	if (g_musicController == NULL)
		return 0;
	payload[3] = pid;
	payload[4] = appId;
	return g_musicController->SendCommand(tag, handleId, payload, sizeof(payload));
}

/* Interface table (0x81544E38, 28 slots) */
static int musicCoreIfaceNoop() { return 0; }
/* 0x811CE1BA */
static int musicCoreIfaceGetActiveList(const MusicCoreHandle *handle, unsigned char *outBuf)
{
	return g_musicController->GetActiveList(handle, outBuf);
}
/* 0x811CE1A2 */
static int musicCoreIfaceGetExInfo(const MusicCoreHandle *handle, unsigned char *outBuf)
{
	return g_musicController->GetExInfo(handle, outBuf);
}
/* 0x811CD18E */
static int musicCoreIfaceClose(const MusicCoreHandle *handle)
{
	unsigned char ch = handle->channel;
	if (ch != 0 && ch != 1 && ch != 2)
		return MUSICCORE_ERR_CTRL_PARAM;
	unsigned int handleId = static_cast<unsigned int>(handle->handleId);
	unsigned int tag = (11u << 16) | ch;
	int payload[5];
	sce_paf_memset(payload, 0, sizeof(payload));
	int pid = handle->pid;
	int appId = handle->appId;
	if (g_musicController == NULL)
		return 0;
	payload[3] = pid;
	payload[4] = appId;
	return g_musicController->SendCommand(tag, handleId, payload, sizeof(payload));
}

/* 0x811CD2A6 */
static int musicCoreIfacePopError(const MusicCoreHandle *handle, unsigned int *outErr)
{
	int ret = 0;
	unsigned char ch = handle->channel;
	if (ch != 0 && ch != 1 && ch != 2)
		ret = MUSICCORE_ERR_CTRL_PARAM;
	if (ret == 0 && g_musicController != NULL) {
		int errCode;
		ret = g_musicController->PopError(handle, &errCode);
		if (ret == 0) {
			outErr[0] = handle->channel;
			outErr[1] = static_cast<unsigned int>(errCode);
			outErr[2] = 0;
		}
	}
	return ret;
}

/* 0x811CD384 */
static int musicCoreIfaceGetImposeMetadata(const MusicCoreHandle *handle, unsigned char *outBuf)
{
	int ret = 0;
	unsigned char ch = handle->channel;
	if (ch != 0 && ch != 1 && ch != 2)
		ret = MUSICCORE_ERR_CTRL_PARAM;
	if (ret == 0 && g_musicController != NULL)
		return g_musicController->GetImposeMetadata(handle, outBuf);
	return ret;
}

/* 0x811CD3B8 */
static int musicCoreIfaceAcquireSlot(const MusicCoreHandle *handle, const void *param)
{
	unsigned char ch = handle->channel;
	if (ch != 0 && ch != 1 && ch != 2)
		return MUSICCORE_ERR_CTRL_PARAM;
	unsigned int handleId = static_cast<unsigned int>(handle->handleId);
	unsigned int tag = (22u << 16) | ch;
	unsigned char payload[0x1C];
	sce_paf_memset(payload, 0, sizeof(payload));
	sce_paf_memcpy(payload, param, 0x14);
	int *ints = reinterpret_cast<int *>(payload);
	ints[5] = handle->pid;
	ints[6] = handle->appId;
	if (g_musicController == NULL)
		return 0;
	return g_musicController->SendCommand(tag, handleId, payload, sizeof(payload));
}

/* 0x811CD480 */
static int musicCoreIfaceReleaseSlot(const MusicCoreHandle *handle)
{
	unsigned char ch = handle->channel;
	if (ch != 0 && ch != 1 && ch != 2)
		return MUSICCORE_ERR_CTRL_PARAM;
	unsigned int handleId = static_cast<unsigned int>(handle->handleId);
	unsigned int tag = (23u << 16) | ch;
	int payload[5];
	sce_paf_memset(payload, 0, sizeof(payload));
	int pid = handle->pid;
	int appId = handle->appId;
	if (g_musicController == NULL)
		return 0;
	payload[3] = pid;
	payload[4] = appId;
	return g_musicController->SendCommand(tag, handleId, payload, sizeof(payload));
}

/* 0x811CD52E */
static int musicCoreIfaceSetAudioMute(const MusicCoreHandle *handle, unsigned char flag)
{
	if (g_musicController != NULL)
		return g_musicController->SetAudioMute(handle, (flag == 1) ? 1 : 0);
	return 0;
}

/* 0x811CD556 */
static int musicCoreIfaceSetMute(const MusicCoreHandle *handle, unsigned char which)
{
	if (which != 0 && which != 1)
		return MUSICCORE_ERR_CTRL_PARAM;
	unsigned int handleId = static_cast<unsigned int>(handle->handleId);
	int payload[5];
	sce_paf_memset(payload, 0, sizeof(payload));
	if (g_musicController == NULL)
		return 0;
	int ret = g_musicController->SetMuteFlag(handle, which);
	if (ret == 0) {
		MusicCoreCtrlTag tag;
		tag.handleId = handleId;
		tag.tagWord = 0x00190000u;
		return g_musicController->SendCommandTag(handleId, tag, payload, sizeof(payload));
	}
	return ret;
}

/* 0x811CD610 */
static int musicCoreIfaceClearMute(const MusicCoreHandle *handle, unsigned char which)
{
	if (which != 0 && which != 1)
		return MUSICCORE_ERR_CTRL_PARAM;
	unsigned int handleId = static_cast<unsigned int>(handle->handleId);
	int payload[5];
	sce_paf_memset(payload, 0, sizeof(payload));
	if (g_musicController == NULL)
		return 0;
	int ret = g_musicController->ClearMuteFlag(handle, which);
	if (ret == 0) {
		MusicCoreCtrlTag tag;
		tag.handleId = handleId;
		tag.tagWord = 0x00190000u;
		return g_musicController->SendCommandTag(handleId, tag, payload, sizeof(payload));
	}
	return ret;
}

/* 0x811CD6CA */
static int musicCoreIfaceSendSystemCmd(const MusicCoreHandle *handle, unsigned char kind)
{
	if (kind != 0 && kind != 1 && kind != 2 && kind != 3)
		return MUSICCORE_ERR_CTRL_PARAM;
	int payload[5];
	sce_paf_memset(payload, 0, sizeof(payload));
	MusicCoreCtrlTag tag;
	if (kind <= 1) {
		tag.handleId = static_cast<unsigned int>(handle->handleId);
		tag.tagWord = (kind == 0) ? 0x00190000u : 0x001D0000u;
	} else if (kind == 2) {
		tag.handleId = static_cast<unsigned int>(handle->handleId);
		tag.tagWord = 0x001E0000u;
		payload[0] = 2;
		payload[1] = 0;
		payload[3] = handle->pid;
		payload[4] = handle->appId;
	} else {
		tag.handleId = static_cast<unsigned int>(handle->handleId);
		tag.tagWord = 0x001F0000u;
	}
	if (g_musicController != NULL)
		return g_musicController->SendCommandTag(
			reinterpret_cast<uint32_t>(payload), tag, payload, sizeof(payload));
	return 0;
}

/* 0x811CD84E */
static int musicCoreIfaceSetAudioState(const MusicCoreHandle *handle, unsigned char state)
{
	if (state != 0 && state != 1)
		return MUSICCORE_ERR_CTRL_PARAM;
	unsigned int handleId = static_cast<unsigned int>(handle->handleId);
	int payload[5];
	sce_paf_memset(payload, 0, sizeof(payload));
	if (g_musicController == NULL)
		return 0;
	payload[0] = state;
	return g_musicController->SendCommand(0x001A0001u, handleId, payload, sizeof(payload));
}

/* 0x811CD9D8 */
static int musicCoreIfaceOpenTrack(const MusicCoreHandle *handle, const void *param)
{
	unsigned char ch = handle->channel;
	if (ch != 0 && ch != 1 && ch != 2)
		return MUSICCORE_ERR_CTRL_PARAM;
	unsigned int handleId = static_cast<unsigned int>(handle->handleId);
	unsigned int tag = (1u << 16) | ch;
	unsigned char payload[0x830];
	sce_paf_memset(payload, 0, sizeof(payload));
	sce_paf_memcpy(payload, param, 0x828);
	int *tail = reinterpret_cast<int *>(payload + 0x828);
	tail[0] = handle->pid;
	tail[1] = handle->appId;
	if (g_musicController == NULL)
		return 0;
	return g_musicController->SendCommand(tag, handleId, payload, sizeof(payload));
}

/* 0x811CDC54 */
static int musicCoreIfaceRegisterApp(const MusicCoreHandle *handle)
{
	unsigned char ch = handle->channel;
	if (ch != 0 && ch != 1 && ch != 2)
		return MUSICCORE_ERR_CTRL_PARAM;
	unsigned int handleId = static_cast<unsigned int>(handle->handleId);
	unsigned int tag = (20u << 16) | ch;
	int payload[5];
	sce_paf_memset(payload, 0, sizeof(payload));
	int pid = handle->pid;
	int appId = handle->appId;
	if (g_musicController == NULL)
		return 0;
	payload[3] = pid;
	payload[4] = appId;
	return g_musicController->SendCommand(tag, handleId, payload, sizeof(payload));
}

/* 0x811CDD02 */
static int musicCoreIfaceDisableFlag(const MusicCoreHandle *handle)
{
	unsigned char ch = handle->channel;
	if (ch != 0 && ch != 1 && ch != 2)
		return MUSICCORE_ERR_CTRL_PARAM;
	unsigned int handleId = static_cast<unsigned int>(handle->handleId);
	unsigned int tag = (15u << 16) | ch;
	int payload[5];
	sce_paf_memset(payload, 0, sizeof(payload));
	int pid = handle->pid;
	int appId = handle->appId;
	if (g_musicController == NULL)
		return 0;
	payload[3] = pid;
	payload[4] = appId;
	return g_musicController->SendCommand(tag, handleId, payload, sizeof(payload));
}

/* 0x811CDDB0 */
static int musicCoreIfaceSetFlag(const MusicCoreHandle *handle, unsigned char value)
{
	unsigned char ch = handle->channel;
	if (ch != 0 && ch != 1 && ch != 2)
		return MUSICCORE_ERR_CTRL_PARAM;
	unsigned int handleId = static_cast<unsigned int>(handle->handleId);
	unsigned int tag = (16u << 16) | ch;
	int payload[5];
	sce_paf_memset(payload, 0, sizeof(payload));
	int pid = handle->pid;
	int appId = handle->appId;
	if (g_musicController == NULL)
		return 0;
	payload[0] = value;
	payload[3] = pid;
	payload[4] = appId;
	return g_musicController->SendCommand(tag, handleId, payload, sizeof(payload));
}

/* 0x811CDE6C */
static int musicCoreIfaceResetSlot(const MusicCoreHandle *handle)
{
	unsigned char ch = handle->channel;
	if (ch != 0 && ch != 1 && ch != 2)
		return MUSICCORE_ERR_CTRL_PARAM;
	unsigned int handleId = static_cast<unsigned int>(handle->handleId);
	unsigned int tag = (17u << 16) | ch;
	int payload[5];
	sce_paf_memset(payload, 0, sizeof(payload));
	int pid = handle->pid;
	int appId = handle->appId;
	if (g_musicController == NULL)
		return 0;
	payload[3] = pid;
	payload[4] = appId;
	return g_musicController->SendCommand(tag, handleId, payload, sizeof(payload));
}

/* 0x811CDF1A */
static int musicCoreIfaceResetSlotAlt(const MusicCoreHandle *handle)
{
	unsigned char ch = handle->channel;
	if (ch != 0 && ch != 1 && ch != 2)
		return MUSICCORE_ERR_CTRL_PARAM;
	unsigned int handleId = static_cast<unsigned int>(handle->handleId);
	unsigned int tag = (18u << 16) | ch;
	int payload[5];
	sce_paf_memset(payload, 0, sizeof(payload));
	int pid = handle->pid;
	int appId = handle->appId;
	if (g_musicController == NULL)
		return 0;
	payload[3] = pid;
	payload[4] = appId;
	return g_musicController->SendCommand(tag, handleId, payload, sizeof(payload));
}

/* 0x811CDFC8 */
static int musicCoreIfaceSetConfig(const MusicCoreHandle *handle, const void *param)
{
	unsigned char ch = handle->channel;
	if (ch != 0 && ch != 1 && ch != 2)
		return MUSICCORE_ERR_CTRL_PARAM;
	unsigned int handleId = static_cast<unsigned int>(handle->handleId);
	unsigned int tag = (19u << 16) | ch;
	unsigned char payload[0xB8];
	sce_paf_memset(payload, 0, sizeof(payload));
	sce_paf_memcpy(payload, param, 0xB0);
	int pid = handle->pid;
	int appId = handle->appId;
	if (g_musicController == NULL)
		return 0;
	int *tail = reinterpret_cast<int *>(payload + 0xB0);
	tail[0] = pid;
	tail[1] = appId;
	return g_musicController->SendCommand(tag, handleId, payload, sizeof(payload));
}

/* 0x811CE1D2 */
static int musicCoreIfaceResetAndUnregisterApp(const MusicCoreHandle *handle)
{
	MusicCoreHandle localHandle;
	sce_paf_memset(&localHandle, 0, sizeof(localHandle));
	localHandle = *handle;
	if (localHandle.channel > 2)
		return MUSICCORE_ERR_CTRL_PARAM;
	int payload[5];
	sce_paf_memset(payload, 0, sizeof(payload));
	int ret = 0;
	if (g_musicController != NULL) {
		payload[3] = localHandle.pid;
		payload[4] = localHandle.appId;
		unsigned int tag11 = (17u << 16) | localHandle.channel;
		ret = g_musicController->SendCommand(
			tag11, static_cast<unsigned int>(localHandle.handleId),
			payload, sizeof(payload));
		if (ret != 0)
			return ret;
	}
	sce_paf_memset(payload, 0, sizeof(payload));
	if (g_musicController != NULL) {
		payload[3] = handle->pid;
		payload[4] = handle->appId;
		unsigned int tag15 = (21u << 16) | handle->channel;
		return g_musicController->SendCommand(
			tag15, static_cast<unsigned int>(handle->handleId),
			payload, sizeof(payload));
	}
	return ret;
}

/* 0x811D16C6 */
__attribute__((noinline)) static int musicCoreMapPlayState(signed char state, unsigned int *outState)
{
	switch (state) {
	case 0:
	case 4:
		*outState = 0;
		return 0;
	case 1:
		*outState = 1;
		return 0;
	case 2:
		*outState = 3;
		return 0;
	case 3:
		*outState = 2;
		return 0;
	default:
		return MUSICCORE_ERR_CTRL_PARAM;
	}
}

/* 0x811D1214 */
__attribute__((noinline)) static int musicCoreMapShuffleMode(int mode, unsigned int *outMode)
{
	if (mode <= 0) {
		if (mode < 0)
			return MUSICCORE_ERR_CTRL_PARAM;
		*outMode = 2;
		return 0;
	}
	if (mode <= 1) {
		*outMode = 0;
		return 0;
	}
	if (mode <= 2) {
		*outMode = 1;
		return 0;
	}
	return MUSICCORE_ERR_CTRL_PARAM;
}

/* 0x811D1248 */
__attribute__((noinline)) static int musicCoreMapBoolFlag(unsigned int flag, int *outFlag)
{
	if (flag == 0) {
		*outFlag = 0;
		return 0;
	}
	if (flag <= 1) {
		*outFlag = 1;
		return 0;
	}
	return MUSICCORE_ERR_CTRL_PARAM;
}

/* 0x811D126C */
__attribute__((noinline)) static int musicCoreMapRepeatFlag(int flag, int *outFlag)
{
	if (flag <= 0) {
		if (flag < 0)
			return MUSICCORE_ERR_CTRL_PARAM;
		*outFlag = 0;
		return 0;
	}
	if (flag <= 1) {
		*outFlag = 1;
		return 0;
	}
	return MUSICCORE_ERR_CTRL_PARAM;
}

/* 0x811D1298 */
struct MusicCoreAudioTypeParam {
	int type;
	int words[3];
};

__attribute__((noinline)) static int musicCoreMapAudioType(MusicCoreAudioTypeParam param, unsigned int *outType)
{
	switch (param.type) {
	case 0:
		*outType = 0;
		return 0;
	case 1:
		*outType = 1;
		return 0;
	case 2:
		*outType = 2;
		return 0;
	case 3:
		*outType = 3;
		return 0;
	case 4:
		*outType = 4;
		return 0;
	default:
		return MUSICCORE_ERR_CTRL_PARAM;
	}
}

/* 0x811D16B2 */
__attribute__((noinline)) static int musicCoreCopyUri(const char *src, char *dst)
{
	sce_paf_strncpy(dst, src, 0x401u);
	return 0;
}

/* 0x811D1608 */
__attribute__((noinline)) static int musicCoreCopyTrackInfo(const char *src, const unsigned char *rawStatus, char *dst)
{
	sce_paf_strncpy(dst, src, 0x801u);
	const unsigned int *srcWords = reinterpret_cast<const unsigned int *>(src);
	unsigned int *dstWords = reinterpret_cast<unsigned int *>(dst);
	const unsigned int *statusWords = reinterpret_cast<const unsigned int *>(rawStatus);

	dstWords[513] = srcWords[513];
	dstWords[514] = statusWords[16];

	unsigned int flagA = srcWords[518];
	*reinterpret_cast<uint64_t *>(dst + 0x810) =
		*reinterpret_cast<const uint64_t *>(rawStatus + 0x28);

	if (flagA <= 1u) {
		dstWords[518] = (flagA != 0) ? 1u : 0u;
	} else if (flagA == 0xFFFFFFFFu) {
		dstWords[518] = 2u;
	} else {
		return MUSICCORE_ERR_CTRL_PARAM;
	}

	unsigned int flagB = srcWords[519];
	if (flagB <= 1u) {
		if (flagB == 0u)
			return MUSICCORE_ERR_CTRL_PARAM;
		dstWords[519] = 0u;
		return 0;
	}
	if (flagB <= 2u) {
		dstWords[519] = 2u;
		return 0;
	}
	if (flagB == 0xFFFFFFFFu) {
		dstWords[519] = 18u;
		return 0;
	}
	return MUSICCORE_ERR_CTRL_PARAM;
}

/* 0x811CD23C */
static int musicCoreIfaceGetUri(const MusicCoreHandle *handle, char *outUri)
{
	char uriBuf[0x401];
	int ret = 0;
	sce_paf_memset(uriBuf, 0, sizeof(uriBuf));
	if (g_musicController != NULL) {
		ret = g_musicController->GetUri(handle, uriBuf);
		if (ret == 0)
			return musicCoreCopyUri(uriBuf, outUri);
	}
	return ret;
}

/* 0x811CD310 */
static int musicCoreIfaceGetErrorInfo(const MusicCoreHandle *handle, int *outErr3)
{
	int ret = 0;
	unsigned char ch = handle->channel;
	if (ch != 0 && ch != 1 && ch != 2)
		ret = MUSICCORE_ERR_CTRL_PARAM;
	if (ret != 0)
		return ret;
	int errBuf[3];
	sce_paf_memset(errBuf, 0, sizeof(errBuf));
	if (g_musicController == NULL)
		return ret;
	ret = g_musicController->GetErrorInfo(handle, errBuf);
	if (ret != 0)
		return ret;
	outErr3[0] = errBuf[0];
	outErr3[1] = errBuf[1];
	outErr3[2] = errBuf[2];
	return 0;
}

/* 0x811CDAAE */
static int musicCoreIfaceGetMetadata(const MusicCoreHandle *handle, char *outMeta)
{
	unsigned char rawMeta[0x828];
	unsigned char rawStatus[0x90];
	int ret = 0;
	sce_paf_memset(rawMeta, 0, sizeof(rawMeta));
	sce_paf_memset(rawStatus, 0, sizeof(rawStatus));
	if (g_musicController != NULL) {
		ret = g_musicController->GetTrackMeta(handle, rawMeta, rawStatus);
		if (ret == 0)
			return musicCoreCopyTrackInfo(
				reinterpret_cast<const char *>(rawMeta), rawStatus, outMeta);
	}
	return ret;
}

/* 0x811CE090 */
static int musicCoreIfaceGetImposeFlags(const MusicCoreHandle *handle, unsigned int *outState)
{
	unsigned char ch = handle->channel;
	if (ch != 0 && ch != 1 && ch != 2)
		return MUSICCORE_ERR_CTRL_PARAM;
	unsigned char flags[0x48];
	sce_paf_memset(flags, 0, sizeof(flags));
	if (g_musicController == NULL)
		return 0;
	int ret = g_musicController->GetImposeFlags(handle, flags);
	if (ret == 0)
		return musicCoreMapPlayState(static_cast<signed char>(flags[8]), outState);
	return ret;
}

/* 0x811CDB26 */
static int musicCoreIfaceGetStatusField(const MusicCoreHandle *handle, int field, unsigned int *outVal)
{
	unsigned char rawStatus[0x90];
	sce_paf_memset(rawStatus, 0, sizeof(rawStatus));
	if (field < 0 || field > 4)
		return MUSICCORE_ERR_CTRL_PARAM;
	if (g_musicController == NULL)
		return 0;
	int ret = g_musicController->GetRawStatus(handle, rawStatus);
	if (ret != 0)
		return ret;
	const unsigned int *words = reinterpret_cast<const unsigned int *>(rawStatus);
	switch (field) {
	case 0:
		*outVal = words[27];
		return 0;
	case 1: {
		unsigned int val = 0;
		ret = musicCoreMapShuffleMode(static_cast<int>(words[24]), &val);
		if (ret == 0)
			*outVal = val;
		return ret;
	}
	case 2: {
		int val = 0;
		ret = musicCoreMapBoolFlag(words[25], &val);
		if (ret == 0)
			*outVal = static_cast<unsigned int>(val);
		return ret;
	}
	case 3: {
		int val = 0;
		ret = musicCoreMapRepeatFlag(static_cast<int>(words[32]), &val);
		if (ret == 0)
			*outVal = static_cast<unsigned int>(val);
		return ret;
	}
	case 4: {
		MusicCoreAudioTypeParam param;
		param.type = static_cast<int>(words[28]);
		param.words[0] = static_cast<int>(words[29]);
		param.words[1] = static_cast<int>(words[30]);
		param.words[2] = static_cast<int>(words[31]);
		unsigned int val = 0;
		ret = musicCoreMapAudioType(param, &val);
		if (ret == 0)
			*outVal = val;
		return ret;
	}
	default:
		return MUSICCORE_ERR_CTRL_PARAM;
	}
}

static int musicCoreIfaceRegisterListener(int unused, MusicCoreNotifyListener listener)
{
	(void)unused;
	if (listener != NULL)
		g_notifyListeners.push_back(listener);
	return 0;
}

static int musicCoreIfaceUnregisterListener(int unused, MusicCoreNotifyListener listener)
{
	(void)unused;
	for (paf::list<MusicCoreNotifyListener>::iterator it = g_notifyListeners.begin();
	     it != g_notifyListeners.end(); ++it) {
		if (*it == listener)
			it = g_notifyListeners.erase(it);
	}
	return 0;
}

static void *const g_musicCoreInterface[33] = {
	(void *)musicCoreIfaceRegisterListener,   /* [0]  +0x00 */
	(void *)musicCoreIfaceUnregisterListener, /* [1]  +0x04 */
	(void *)musicCoreIfaceOpenTrack,          /* [2]  +0x08 */
	(void *)musicCoreIfaceGetMetadata,        /* [3]  +0x0C */
	(void *)musicCoreSendControl,             /* [4]  +0x10 */
	(void *)musicCoreQueryStatus,             /* [5]  +0x14 */
	(void *)musicCoreSetOption,               /* [6]  +0x18 */
	(void *)musicCoreIfaceGetStatusField,     /* [7]  +0x1C */
	(void *)musicCoreIfaceRegisterApp,        /* [8]  +0x20 */
	(void *)musicCoreIfaceNoop,               /* [9]  +0x24 */
	(void *)musicCoreIfaceOpen,               /* [10] +0x28 */
	(void *)musicCoreIfaceClose,              /* [11] +0x2C */
	(void *)musicCoreSendLoadUri,             /* [12] +0x30 */
	(void *)musicCoreIfaceGetUri,             /* [13] +0x34 */
	(void *)musicCoreIfacePopError,           /* [14] +0x38 */
	(void *)musicCoreIfaceDisableFlag,        /* [15] +0x3C */
	(void *)musicCoreIfaceSetFlag,            /* [16] +0x40 */
	(void *)musicCoreIfaceResetSlot,          /* [17] +0x44 */
	(void *)musicCoreIfaceResetSlotAlt,       /* [18] +0x48 */
	(void *)musicCoreIfaceSetConfig,          /* [19] +0x4C */
	(void *)musicCoreIfaceGetImposeFlags,     /* [20] +0x50 */
	(void *)musicCoreIfaceGetImposeMetadata,  /* [21] +0x54 */
	(void *)musicCoreIfaceGetExInfo,          /* [22] +0x58 */
	(void *)musicCoreIfaceGetActiveList,      /* [23] +0x5C */
	(void *)musicCoreIfaceResetAndUnregisterApp, /* [24] +0x60 */
	(void *)musicCoreIfaceGetErrorInfo,       /* [25] +0x64 */
	(void *)musicCoreIfaceAcquireSlot,        /* [26] +0x68 */
	(void *)musicCoreIfaceReleaseSlot,        /* [27] +0x6C */
	(void *)musicCoreIfaceSetAudioMute,       /* [28] +0x70 */
	(void *)musicCoreIfaceSetMute,            /* [29] +0x74 */
	(void *)musicCoreIfaceClearMute,          /* [30] +0x78 */
	(void *)musicCoreIfaceSendSystemCmd,      /* [31] +0x7C */
	(void *)musicCoreIfaceSetAudioState       /* [32] +0x80 */
};

/* 0x811CD8EA */
static int musicCoreNotifyDispatch(int eventType, int handleId, int paramA, int paramB)
{
	for (paf::list<MusicCoreNotifyListener>::iterator it = g_notifyListeners.begin();
	     it != g_notifyListeners.end(); ++it) {
		if (*it != NULL)
			(*it)(eventType, handleId, paramA, paramB);
	}
	return 0;
}

/* 0x811CA5A2 */
void musiccorePluginInit(paf::Plugin *plugin)
{
	g_musicPlugin = plugin;
	plugin->SetInterface(1, (void *)g_musicCoreInterface);
	musicCoreHeapInit();
	int initResult = 0;
	g_musicController = new MusicCoreController(&initResult);
	if (g_musicController != NULL) {
		initResult = g_musicController->RegisterNotifyCallback(musicCoreNotifyDispatch);
		if (initResult == 0)
			return;
	}
	if (g_musicController != NULL) {
		g_musicController->UnregisterNotifyCallback(musicCoreNotifyDispatch);
		if (g_musicController != NULL) {
			delete g_musicController;
		}
		g_musicController = NULL;
	}
}

/* 0x811CE54A */
static void musicCoreOnPageEvent(int32_t type, paf::ui::Handler *handler,
				 paf::ui::Event *event, void *arg)
{
	(void)type;
	(void)handler;
	(void)arg;
	MusicCoreHandle handle;
	sce_paf_memset(&handle, 0, sizeof(handle));
	handle.handleId = 156;
	handle.channel = 0;
	handle.flags = 0;
	unsigned int keyCode = 0;
	unsigned char keyByte = static_cast<unsigned char>(event->m_detail);
	switch (keyByte) {
	case 0:  keyCode = 0;  break;
	case 1:  keyCode = 1;  break;
	case 2:  keyCode = 2;  break;
	case 3:  keyCode = 3;  break;
	case 4:  keyCode = 4;  break;
	case 5:  keyCode = 11; break;
	case 6:
	case 7:
	case 9:
	case 10:
		keyCode = 17;
		break;
	case 8:  keyCode = 14; break;
	default:
		return;
	}
	musicCoreSendControl(&handle, keyCode, 0);
}

/* 0x811CA68A */
void musiccorePluginStart(paf::Plugin *plugin)
{
	SceShell_83D16CA8(5, musicCoreOnShellEvent, NULL);
	SceShell_83D16CA8(8, musicCoreOnShellEvent, NULL);
	SceShell_83D16CA8(7, musicCoreOnShellEvent, NULL);
	shellAppEventServerAddListener(1, musicCoreOnAppEvent, NULL);
	SceShell_7FE4E732(2, musicCoreOnEvent2, NULL);
	SceShell_7FE4E732(3, musicCoreOnEvent3, NULL);
	paf::Framework *fw = paf::Framework::Instance();
	paf::ui::Environment *env = fw->GetEnvironmentInstance();
	paf::common::SharedPtr<paf::inputdevice::InputListener> btrmListener = env->m_btrm_gesture_listener;
	paf::inputdevice::AddInputListener(btrmListener);
	paf::common::SharedPtr<paf::inputdevice::InputListener> hidrmListener = env->m_hidrm_gesture_listener;
	paf::inputdevice::AddInputListener(hidrmListener);
	paf::Plugin::PageOpenParam param;
	plugin->PageOpen(paf::IDParam("", 0x5FCD170Eu), param);
	paf::ui::Widget *pageRoot = (paf::ui::Widget *)plugin->PageRoot(paf::IDParam("", 0x5FCD170Eu));
	if (pageRoot != NULL) {
		pageRoot->AddEventListener(65555,
					   new paf::ui::EventCBListener(musicCoreOnPageEvent, NULL),
					   false);
		static_cast<paf::ui::UIBtrmListener *>(btrmListener.get())->m_target = pageRoot;
		static_cast<paf::ui::UIHidrmListener *>(hidrmListener.get())->m_target = pageRoot;
	}
}

/* 0x811CAB12 */
void musiccorePluginStop(paf::Plugin *plugin)
{
	SceShell_E3D3A162(5, musicCoreOnShellEvent, NULL);
	SceShell_E3D3A162(8, musicCoreOnShellEvent, NULL);
	SceShell_E3D3A162(7, musicCoreOnShellEvent, NULL);
	shellAppEventServerRemoveListener(1, musicCoreOnAppEvent, NULL);
	SceShell_D4C7D2B7(2, musicCoreOnEvent2, NULL);
	SceShell_D4C7D2B7(3, musicCoreOnEvent3, NULL);
	plugin->PageCloseAll();
}

/* 0x811CAB74 */
void musiccorePluginExit(paf::Plugin *plugin)
{
	(void)plugin;
	if (g_musicController != NULL) {
		g_musicController->UnregisterNotifyCallback(musicCoreNotifyDispatch);
		if (g_musicController != NULL)
			delete g_musicController;
		g_musicController = NULL;
	}
	musicCoreHeapTerm();
	g_musicPlugin = NULL;
}

static bool musicCoreIsReady()
{
	return (g_musicPlugin != NULL && g_musicPlugin->GetInterface(1) != NULL);
}

/* 0x811CABEA */
int musicCoreBgmOpen(unsigned char mode)
{
	if (g_bgmOpened == 1)
		return MUSICCORE_ERR_ALREADY_OPEN;
	if (!musicCoreIsReady())
		return MUSICCORE_ERR_NOT_INIT;

	sce_paf_memset(&g_bgmHandle, 0, sizeof(g_bgmHandle));
	g_bgmHandle.handleId = 2;
	if (mode == 2)
		g_bgmHandle.channel = 1;
	else if (mode == 3)
		g_bgmHandle.channel = 2;
	else
		return MUSICCORE_ERR_INVALID_ARG;
	g_bgmHandle.flags = 0;

	unsigned char statusBuf[0x30];
	sce_paf_memset(statusBuf, 0, sizeof(statusBuf));
	int ret = sceAppMgrGetStatusByName(NULL, statusBuf);
	if (ret != 0)
		return ret;

	int payload[5];
	sce_paf_memset(payload, 0, sizeof(payload));
	payload[3] = g_bgmHandle.pid;
	payload[4] = g_bgmHandle.appId;
	if (g_musicController != NULL) {
		unsigned int tag = (10u << 16) | g_bgmHandle.channel;
		ret = g_musicController->SendCommand(tag, static_cast<unsigned int>(g_bgmHandle.handleId),
						     payload, sizeof(payload));
		if (ret != 0)
			return ret;
	}
	g_bgmOpened = 1;
	return 0;
}

/* 0x811CAE46 */
int musicCoreBgmLoadUri(const char *uri, const unsigned char *extra)
{
	if (!g_bgmOpened)
		return MUSICCORE_ERR_NOT_INIT;
	if (uri == NULL || (extra != NULL && extra[4] != 0 && extra[4] != 1))
		return MUSICCORE_ERR_INVALID_ARG;
	if (!musicCoreIsReady())
		return MUSICCORE_ERR_NOT_INIT;

	g_bgmHandle.handleId = 4;
	char uriBuf[0x401];
	sce_paf_memset(uriBuf, 0, sizeof(uriBuf));
	sce_paf_strncpy(uriBuf, uri, sizeof(uriBuf));
	unsigned char extraBuf[0x10];
	sce_paf_memset(extraBuf, 0, sizeof(extraBuf));
	if (extra != NULL)
		sce_paf_memcpy(extraBuf, extra, sizeof(extraBuf));

	int ret = musicCoreSendLoadUri(&g_bgmHandle, uriBuf, extraBuf);
	if (ret == 0)
		g_bgmLoaded = 1;
	return ret;
}

/* 0x811CB03A */
int musicCoreBgmControl(unsigned char cmd, int param)
{
	if (!g_bgmOpened)
		return MUSICCORE_ERR_NOT_INIT;
	if (!g_bgmLoaded)
		return MUSICCORE_ERR_NOT_LOADED;
	if (!musicCoreIsReady())
		return MUSICCORE_ERR_NOT_INIT;
	if (cmd > 0x11)
		return MUSICCORE_ERR_INVALID_ARG;

	static const unsigned char kBgmCtrlMap[18] = {
		0, 2, 1, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17
	};
	g_bgmHandle.handleId = 6 + cmd;
	return musicCoreSendControl(&g_bgmHandle, kBgmCtrlMap[cmd], param);
}

static inline __attribute__((always_inline)) int musicCoreTranslateStatus(
	const unsigned char *raw, MusicCorePublicStatus *outStatus)
{
	int rawState = 0;
	sce_paf_memcpy(&rawState, raw + 0x00, sizeof(int));
	switch (rawState) {
	case 0:
	case 1:
	case 86:
	case 88:
		outStatus->state = 0;
		break;
	case 2:  outStatus->state = 1;  break;
	case 3:  outStatus->state = 2;  break;
	case 4:  outStatus->state = 3;  break;
	case 6:  outStatus->state = 4;  break;
	case 7:  outStatus->state = 5;  break;
	case 8:  outStatus->state = 6;  break;
	case 9:  outStatus->state = 7;  break;
	case 10: outStatus->state = 8;  break;
	case 11: outStatus->state = 9;  break;
	case 12: outStatus->state = 10; break;
	case 13: outStatus->state = 11; break;
	case 14: outStatus->state = 12; break;
	case 15: outStatus->state = 13; break;
	case 16: outStatus->state = 14; break;
	case 17: outStatus->state = 21; break;
	case 18: outStatus->state = 22; break;
	case 19: outStatus->state = 23; break;
	case 20: outStatus->state = 24; break;
	case 21: outStatus->state = 25; break;
	case 22: outStatus->state = 26; break;
	case 23: outStatus->state = 27; break;
	case 25: outStatus->state = 15; break;
	case 26: outStatus->state = 16; break;
	case 27: outStatus->state = 17; break;
	case 28: outStatus->state = 18; break;
	case 29: outStatus->state = 19; break;
	case 30: outStatus->state = 20; break;
	default:
		return MUSICCORE_ERR_INVALID_ARG;
	}
	sce_paf_memcpy(&outStatus->durationMs, raw + 0x04, sizeof(int));
	sce_paf_memcpy(&outStatus->positionMs, raw + 0x08, sizeof(int));
	unsigned char chMode = raw[0x0C];
	if (chMode > 3)
		return MUSICCORE_ERR_INVALID_ARG;
	outStatus->mode = chMode;
	sce_paf_memcpy(outStatus->raw, raw + 0x0D, 0x37);
	int repeatVal = 0;
	sce_paf_memcpy(&repeatVal, raw + 0x20, sizeof(int));
	if (repeatVal < 0 || repeatVal > 6)
		repeatVal = 0;
	sce_paf_memcpy(outStatus->raw + 0x13, &repeatVal, sizeof(int));
	unsigned char eqPreset = raw[0x40];
	if (eqPreset > 2)
		return MUSICCORE_ERR_INVALID_ARG;
	outStatus->raw[0x33] = eqPreset;
	unsigned char avlsMode = raw[0x41];
	if (avlsMode > 1)
		return MUSICCORE_ERR_INVALID_ARG;
	outStatus->raw[0x34] = avlsMode;
	unsigned char shuffleMode = raw[0x42];
	if (shuffleMode > 4)
		return MUSICCORE_ERR_INVALID_ARG;
	outStatus->raw[0x35] = shuffleMode;
	unsigned char muteActive = raw[0x43];
	if (muteActive > 1)
		return MUSICCORE_ERR_INVALID_ARG;
	outStatus->raw[0x36] = muteActive;
	return 0;
}

/* 0x811CB342 */
int musicCoreBgmGetStatus(MusicCorePublicStatus *outStatus)
{
	if (!g_bgmOpened)
		return MUSICCORE_ERR_NOT_INIT;
	if (outStatus == NULL)
		return MUSICCORE_ERR_INVALID_ARG;
	if (!musicCoreIsReady())
		return MUSICCORE_ERR_NOT_INIT;
	g_bgmHandle.handleId = 0x18;
	unsigned char raw[0x90];
	sce_paf_memset(raw, 0, sizeof(raw));
	int ret = musicCoreQueryStatus(&g_bgmHandle, raw);
	if (ret == 0)
		return musicCoreTranslateStatus(raw, outStatus);
	return ret;
}

/* 0x811CBCD6 */
int musicCoreSetVolumeStep(int step)
{
	if (step <= 0 || step > 16)
		return MUSICCORE_ERR_INVALID_ARG;
	if (!musicCoreIsReady())
		return MUSICCORE_ERR_NOT_INIT;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	h.handleId = 32;
	int vol = kMusicVolumeSteps[step];
	return musicCoreSetOption(&h, 0, &vol);
}

/* 0x811CBD5E */
int musicPlayerSeek(int mode, int offsetMs, int origin)
{
	if (!musicCoreIsReady())
		return MUSICCORE_ERR_NOT_INIT;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	h.handleId = 32;
	int vals[3];
	vals[0] = mode;
	vals[1] = offsetMs;
	vals[2] = origin;
	return musicCoreSetOption(&h, 8, vals);
}

/* 0x811CBDE6 */
int musicCorePlayerControl(unsigned char cmd, int param)
{
	if (!musicCoreIsReady())
		return MUSICCORE_ERR_NOT_INIT;
	if (cmd > 0x11)
		return MUSICCORE_ERR_INVALID_ARG;
	static const unsigned char kPlayerCtrlMap[18] = {
		0, 2, 1, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17
	};
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	h.handleId = 33 + cmd;
	return musicCoreSendControl(&h, kPlayerCtrlMap[cmd], param);
}

/* 0x811CBF10 */
int musicCoreGetImposeInfo(MusicCoreImposeInfo *outInfo)
{
	if (outInfo == NULL)
		return MUSICCORE_ERR_INVALID_ARG;
	if (!musicCoreIsReady())
		return MUSICCORE_ERR_NOT_INIT;

	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	h.handleId = 51;

	unsigned char rawStatus[0x90];
	sce_paf_memset(rawStatus, 0, sizeof(rawStatus));
	int ret = musicCoreQueryStatus(&h, rawStatus);
	if (ret != 0)
		return ret;

	unsigned char appStatus[0x38];
	sce_paf_memset(appStatus, 0, sizeof(appStatus));
	int appQueryRet = sceAppMgrGetStatusByName("NPXS10009", appStatus);
	if (appQueryRet == 0) {
		int isRunning = 0;
		sce_paf_memcpy(&isRunning, appStatus + 0x04, sizeof(isRunning));
		if (isRunning != 0)
			rawStatus[0x80] = 0;
	}

	unsigned char metaBuf[0x1800];
	sce_paf_memset(metaBuf, 0, sizeof(metaBuf));
	if (g_musicController != NULL) {
		ret = g_musicController->GetImposeMetadata(&h, metaBuf);
		if (ret != 0)
			return ret;
	}

	int volRaw = 0;
	sce_paf_memcpy(&volRaw, rawStatus + 0x7C, sizeof(volRaw));
	outInfo->volumeRaw = volRaw;
	if (rawStatus[0x0C] <= 3)
		outInfo->playState = rawStatus[0x0C];
	else
		return MUSICCORE_ERR_INVALID_ARG;
	outInfo->repeatMode = rawStatus[0x0D];
	sce_paf_memcpy(&outInfo->mediaType, rawStatus + 0x10, sizeof(int));
	sce_paf_memcpy(outInfo->titleMeta, metaBuf, 0x800);
	sce_paf_memcpy(outInfo->artistMeta, metaBuf + 0x800, 0x800);
	sce_paf_memcpy(outInfo->albumMeta, metaBuf + 0x1000, 0x800);
	outInfo->hasActiveApp = rawStatus[0x80];
	sce_paf_memcpy(&outInfo->trackIndex, rawStatus + 0x18, sizeof(int));
	sce_paf_memcpy(&outInfo->trackCount, rawStatus + 0x1C, sizeof(int));
	sce_paf_memcpy(&outInfo->durationMs, rawStatus + 0x20, sizeof(int));

	int step = 0;
	for (int i = 0; i < 16; ++i) {
		int lo = kMusicVolumeSteps[i];
		int hi = kMusicVolumeSteps[i + 1];
		if (lo == volRaw) {
			step = i;
			break;
		}
		if (hi == volRaw) {
			step = i + 1;
			break;
		}
		if (lo < volRaw && hi > volRaw) {
			step = (volRaw - lo < hi - volRaw) ? i : (i + 1);
			break;
		}
	}
	if (step == 0)
		step = 1;
	outInfo->volumeStep = step;
	return 0;
}

/* 0x811CC17C */
int musicCoreGetLastError(int *outErrors)
{
	if (outErrors == NULL)
		return MUSICCORE_ERR_INVALID_ARG;
	if (!musicCoreIsReady())
		return MUSICCORE_ERR_NOT_INIT;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	h.handleId = 0x34;
	int err = 0;
	if (g_musicController != NULL) {
		int ret = g_musicController->PopError(&h, &err);
		if (ret != 0)
			return ret;
	}
	if (err > (int)0x80100D0Au) {
		if (err == 0) {
			outErrors[0] = 0;
			outErrors[1] = 0;
			return 0;
		}
	} else if (err > (int)0x80100D01u) {
		switch (err) {
		case (int)0x80100D02u:
			outErrors[0] = (int)0x80101304u;
			outErrors[1] = (int)0x80101304u;
			break;
		case (int)0x80100D03u:
			outErrors[0] = (int)0x80101305u;
			outErrors[1] = (int)0x80101305u;
			break;
		case (int)0x80100D04u:
			outErrors[0] = (int)0x80101306u;
			outErrors[1] = (int)0x80101306u;
			break;
		case (int)0x80100D05u:
			outErrors[0] = (int)0x80101307u;
			outErrors[1] = (int)0x80101307u;
			break;
		case (int)0x80100D06u:
			outErrors[0] = (int)0x80101308u;
			outErrors[1] = (int)0x80101308u;
			break;
		case (int)0x80100D07u:
			outErrors[0] = (int)0x80101309u;
			outErrors[1] = (int)0x80101309u;
			break;
		case (int)0x80100D08u:
			outErrors[0] = (int)0x8010130Au;
			outErrors[1] = (int)0x8010130Au;
			break;
		case (int)0x80100D09u:
			outErrors[0] = (int)0x8010130Bu;
			outErrors[1] = (int)0x8010130Bu;
			break;
		case (int)0x80100D0Au:
			outErrors[0] = (int)0x8010130Cu;
			outErrors[1] = (int)0x8010130Cu;
			break;
		}
		return 0;
	}
	outErrors[0] = (int)0x801013FFu;
	outErrors[1] = err;
	return 0;
}

/* 0x811CC2F8 */
int musicCoreExOpen(const int *openParam)
{
	if (g_exOpened == 1)
		return MUSICCORE_ERR_ALREADY_OPEN;
	if (openParam == NULL)
		return MUSICCORE_ERR_INVALID_ARG;
	if (!musicCoreIsReady())
		return MUSICCORE_ERR_NOT_INIT;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	h.handleId = 53;
	h.channel = 2;
	unsigned char payload[0x1C];
	sce_paf_memset(payload, 0, sizeof(payload));
	sce_paf_memcpy(payload, openParam, 0x14);
	int ret = 0;
	if (g_musicController != NULL) {
		ret = g_musicController->SendCommand(0x00160002u, 53, payload, sizeof(payload));
		if (ret != 0)
			return ret;
	}
	g_exOpened = 1;
	return 0;
}

/* 0x811CC420 */
int musicCoreExClose(void)
{
	if (!g_exOpened)
		return MUSICCORE_ERR_NOT_INIT;
	if (!musicCoreIsReady())
		return MUSICCORE_ERR_NOT_INIT;
	unsigned char payload[0x14];
	sce_paf_memset(payload, 0, sizeof(payload));
	if (g_musicController != NULL) {
		int ret = g_musicController->SendCommand(0x00170002u, 54, payload, sizeof(payload));
		if (ret != 0)
			return ret;
	}
	g_exLoaded = 0;
	g_exOpened = 0;
	return 0;
}

/* 0x811CC51A */
int musicCoreExLoadUri(const char *uri, const void *extra)
{
	if (!g_exOpened)
		return MUSICCORE_ERR_NOT_INIT;
	if (uri == NULL)
		return MUSICCORE_ERR_INVALID_ARG;
	if (!musicCoreIsReady())
		return MUSICCORE_ERR_NOT_INIT;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	h.handleId = 55;
	h.channel = 2;
	char uriBuf[0x401];
	sce_paf_memset(uriBuf, 0, sizeof(uriBuf));
	sce_paf_strncpy(uriBuf, uri, sizeof(uriBuf));
	unsigned char extraBuf[0x10];
	sce_paf_memset(extraBuf, 0, sizeof(extraBuf));
	if (extra != NULL)
		sce_paf_memcpy(extraBuf, extra, sizeof(extraBuf));
	int ret = musicCoreSendLoadUri(&h, uriBuf, extraBuf);
	if (ret == 0)
		g_exLoaded = 1;
	return ret;
}

/* 0x811CC5FC */
int musicCoreExControl(unsigned char cmd, int param)
{
	if (!g_exOpened)
		return MUSICCORE_ERR_NOT_INIT;
	if (!g_exLoaded)
		return MUSICCORE_ERR_NOT_LOADED;
	if (!musicCoreIsReady())
		return MUSICCORE_ERR_NOT_INIT;
	if (cmd > 0x11)
		return MUSICCORE_ERR_INVALID_ARG;
	static const unsigned char kExCtrlMap[18] = {
		0, 2, 1, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17
	};
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	h.handleId = 57 + cmd;
	h.channel = 2;
	return musicCoreSendControl(&h, kExCtrlMap[cmd], param);
}

/* 0x811CC754 */
int musicCoreExGetStatus(MusicCorePublicStatus *outStatus)
{
	if (!g_exOpened)
		return MUSICCORE_ERR_NOT_INIT;
	if (outStatus == NULL)
		return MUSICCORE_ERR_INVALID_ARG;
	if (!musicCoreIsReady())
		return MUSICCORE_ERR_NOT_INIT;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	h.handleId = 75;
	h.channel = 2;
	unsigned char raw[0x90];
	sce_paf_memset(raw, 0, sizeof(raw));
	int ret = musicCoreQueryStatus(&h, raw);
	if (ret == 0)
		return musicCoreTranslateStatus(raw, outStatus);
	return ret;
}

/* 0x811CCABC */
int musicCoreExSetRepeat(unsigned char repeatMode)
{
	if (!g_exOpened)
		return MUSICCORE_ERR_NOT_INIT;
	if (!musicCoreIsReady())
		return MUSICCORE_ERR_NOT_INIT;
	if (repeatMode > 2)
		return MUSICCORE_ERR_INVALID_ARG;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	h.handleId = 77;
	h.channel = 2;
	int val = static_cast<int>(repeatMode);
	return musicCoreSetOption(&h, 1, &val);
}

/* 0x811CCB70 */
int musicCoreEnableAvrcp(void)
{
	if (!musicCoreIsReady())
		return MUSICCORE_ERR_NOT_INIT;
	g_avrcpEnabled = 1;
	return 0;
}

/* 0x811CCBD8 */
int musicCoreDisableAvrcp(void)
{
	if (!musicCoreIsReady())
		return MUSICCORE_ERR_NOT_INIT;
	g_avrcpEnabled = 0;
	return 0;
}

/* 0x811CCC40 */
int musicCoreSetMute1(unsigned char mute)
{
	if (!musicCoreIsReady())
		return MUSICCORE_ERR_NOT_INIT;
	if (mute > 1)
		return MUSICCORE_ERR_INVALID_ARG;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	h.handleId = 90;
	int ret = g_musicController->SetMuteFlag(&h, mute);
	if (ret != 0)
		return ret;
	unsigned char payload[0x14];
	sce_paf_memset(payload, 0, sizeof(payload));
	if (g_musicController != NULL)
		return g_musicController->SendCommand(0x00190000u, 90, payload, sizeof(payload));
	return 0;
}

/* 0x811CCD36 */
int musicCoreSetMute2(unsigned char mute)
{
	if (!musicCoreIsReady())
		return MUSICCORE_ERR_NOT_INIT;
	if (mute > 1)
		return MUSICCORE_ERR_INVALID_ARG;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	h.handleId = 91;
	int ret = g_musicController->ClearMuteFlag(&h, mute);
	if (ret != 0)
		return ret;
	unsigned char payload[0x14];
	sce_paf_memset(payload, 0, sizeof(payload));
	if (g_musicController != NULL)
		return g_musicController->SendCommand(0x00190000u, 91, payload, sizeof(payload));
	return 0;
}

/* 0x811CCE2C */
int shellHomeUpdateRequest(unsigned char req)
{
	if (!musicCoreIsReady())
		return MUSICCORE_ERR_NOT_INIT;
	if (req > 3)
		return MUSICCORE_ERR_INVALID_ARG;
	unsigned char payload[0x14];
	sce_paf_memset(payload, 0, sizeof(payload));
	unsigned int tag = 0;
	if (req == 0)
		tag = (25u << 16);
	else if (req == 1)
		tag = (29u << 16);
	else if (req == 2)
		tag = (30u << 16);
	else
		tag = (31u << 16);
	if (g_musicController != NULL)
		return g_musicController->SendCommand(tag, 0, payload, sizeof(payload));
	return 0;
}

/* 0x811CD000 */
int musicCoreSetSystemPause(unsigned char pause)
{
	if (!musicCoreIsReady())
		return MUSICCORE_ERR_NOT_INIT;
	if (pause > 1)
		return MUSICCORE_ERR_INVALID_ARG;
	g_systemPause = pause;
	int payload[5];
	sce_paf_memset(payload, 0, sizeof(payload));
	payload[0] = static_cast<int>(pause);
	if (g_musicController != NULL)
		return g_musicController->SendCommand(0x001A0001u, 0, payload, sizeof(payload));
	return 0;
}

/* 0x81209B58..0x8120B038: Service 0x0D (SceMusicPlayerService) IPC server */
struct Svc0dHandleIn {
	int handleId;
	unsigned char category;
	unsigned char reserved[3];
	int subSlot;
};

struct Svc0dErrInfo {
	int eventType;
	int errCode;
	int detail;
};

struct Svc0dErrOut {
	int primaryErr;
	int rawErr;
};

struct Svc0dStatusIn {
	unsigned int channel;		/* +0x00 */
	int playState;			/* +0x04 */
	int playSpeed;			/* +0x08 */
	int reservedSpeed[2];		/* +0x0C..0x13 */
	int volume;			/* +0x14 */
	int reservedVol[2];		/* +0x18..0x1F */
	unsigned int codecType;		/* +0x20 */
	int reservedCodec[3];		/* +0x24..0x2F */
	uint64_t trackId;		/* +0x30 */
	int trackIndex;			/* +0x38 */
	int trackCount;			/* +0x3C */
	int durationMs;			/* +0x40 */
	int reservedTiming[5];		/* +0x44..0x57 */
	int elapsedMs;			/* +0x58 */
	int sampleRate;			/* +0x5C */
	int bitRate;			/* +0x60 */
	unsigned int shuffleMode;	/* +0x64 */
	unsigned int repeatMode;	/* +0x68 */
	unsigned int muteEnabled;	/* +0x6C */
	unsigned int eqMode;		/* +0x70 */
	int reservedTail[7];		/* +0x74..0x8F */
};

struct Svc0dStatusOut {
	unsigned char channel;		/* +0x00 */
	unsigned char reservedChan[3];	/* +0x01 */
	int playState;			/* +0x04 */
	int playSpeed;			/* +0x08 */
	int volume;			/* +0x0C */
	unsigned char codecType;	/* +0x10 */
	unsigned char reservedCodec[7];	/* +0x11 */
	uint64_t trackId;		/* +0x18 */
	int trackIndex;			/* +0x20 */
	int trackCount;			/* +0x24 */
	int durationMs;			/* +0x28 */
	int elapsedMs;			/* +0x2C */
	int sampleRate;			/* +0x30 */
	int bitRate;			/* +0x34 */
	unsigned char repeatMode;	/* +0x38 */
	unsigned char shuffleMode;	/* +0x39 */
	unsigned char eqMode;		/* +0x3A */
	unsigned char muteEnabled;	/* +0x3B */
	int reservedTail;		/* +0x3C */
};

struct Svc0dControlIn {
	unsigned char op;
	unsigned char pad[3];
	int arg;
};

struct Svc0dEqualizerIn {
	int a;
	int b;
	int c;
};

static unsigned char s_svc0dLastCategory = 0xFF;

static inline int svc0dInitHandle(MusicCoreHandle *h, const Svc0dHandleIn *in)
{
	sce_paf_memset(h, 0, sizeof(*h));
	h->handleId = in->handleId;
	if (in->category == 0) {
		h->channel = 1;
	} else if (in->category == 1) {
		h->channel = 2;
	} else {
		return (int)0x80101900u;
	}
	h->flags = (unsigned char)in->subSlot;
	return 0;
}

/* 0x81209B58 */
static __attribute__((noinline)) int svc0dMapControlOp(int op, int *outCtrl, int *outHandleId)
{
	int result = 0;
	switch (op) {
	case 0:  *outCtrl = 0;  *outHandleId = 88;  break;
	case 1:  *outCtrl = 2;  *outHandleId = 89;  break;
	case 2:  *outCtrl = 1;  *outHandleId = 90;  break;
	case 3:  *outCtrl = 3;  *outHandleId = 91;  break;
	case 4:  *outCtrl = 4;  *outHandleId = 92;  break;
	case 5:  *outCtrl = 5;  *outHandleId = 93;  break;
	case 6:  *outCtrl = 6;  *outHandleId = 94;  break;
	case 7:  *outCtrl = 7;  *outHandleId = 95;  break;
	case 8:  *outCtrl = 8;  *outHandleId = 96;  break;
	case 9:  *outCtrl = 9;  *outHandleId = 97;  break;
	case 10: *outCtrl = 10; *outHandleId = 98;  break;
	case 11: *outCtrl = 11; *outHandleId = 99;  break;
	case 12: *outCtrl = 12; *outHandleId = 100; break;
	case 13: *outCtrl = 13; *outHandleId = 101; break;
	case 14: *outCtrl = 14; *outHandleId = 102; break;
	case 15: *outCtrl = 15; *outHandleId = 103; break;
	case 16: *outCtrl = 16; *outHandleId = 104; break;
	case 17: *outCtrl = 17; *outHandleId = 105; break;
	default: result = (int)0x80101900u; break;
	}
	return result;
}

/* 0x81209C48 */
static __attribute__((noinline)) int svc0dMapPlayMode(unsigned int mode, unsigned char *outMode)
{
	if (mode == 0) {
		*outMode = 0;
		return 0;
	}
	if (mode == 1) {
		*outMode = 1;
		return 0;
	}
	if (mode == 2) {
		*outMode = 2;
		return 0;
	}
	if (mode == 3) {
		*outMode = 3;
		return 0;
	}
	return (int)0x80101900u;
}

/* 0x81209C84 */
static __attribute__((noinline)) int svc0dMapPlayState(int state, int *outState)
{
	switch (state) {
	case 0x53: *outState = 0;  break;
	case 0x54: *outState = 1;  break;
	case 0x55: *outState = 2;  break;
	case 0x56: *outState = 3;  break;
	case 0x58: *outState = 4;  break;
	case 0x59: *outState = 5;  break;
	case 0x5A: *outState = 6;  break;
	case 0x5B: *outState = 7;  break;
	case 0x5C: *outState = 8;  break;
	case 0x5D: *outState = 9;  break;
	case 0x5E: *outState = 10; break;
	case 0x5F: *outState = 11; break;
	case 0x60: *outState = 12; break;
	case 0x61: *outState = 13; break;
	case 0x62: *outState = 14; break;
	case 0x63: *outState = 21; break;
	case 0x64: *outState = 22; break;
	case 0x65: *outState = 23; break;
	case 0x66: *outState = 24; break;
	case 0x67: *outState = 25; break;
	case 0x68: *outState = 26; break;
	case 0x69: *outState = 27; break;
	case 0x6B: *outState = 15; break;
	case 0x6C: *outState = 16; break;
	case 0x6D: *outState = 17; break;
	case 0x6E: *outState = 18; break;
	case 0x6F: *outState = 19; break;
	case 0x70: *outState = 20; break;
	default:   break;
	}
	return 0;
}

/* 0x81209D74 */
static __attribute__((noinline)) int svc0dMapLastError(Svc0dErrInfo info, Svc0dErrOut *out)
{
	switch (info.errCode) {
	case 0:
		out->primaryErr = 0;
		out->rawErr = 0;
		break;
	case (int)0x80100D02u:
		out->primaryErr = (int)0x80101904u;
		out->rawErr = (int)0x80101904u;
		break;
	case (int)0x80100D03u:
		out->primaryErr = (int)0x80101905u;
		out->rawErr = (int)0x80101905u;
		break;
	case (int)0x80100D04u:
		out->primaryErr = (int)0x80101906u;
		out->rawErr = (int)0x80101906u;
		break;
	case (int)0x80100D05u:
		out->primaryErr = (int)0x80101907u;
		out->rawErr = (int)0x80101907u;
		break;
	case (int)0x80100D06u:
		out->primaryErr = (int)0x80101908u;
		out->rawErr = (int)0x80101908u;
		break;
	case (int)0x80100D07u:
		out->primaryErr = (int)0x80101909u;
		out->rawErr = (int)0x80101909u;
		break;
	case (int)0x80100D08u:
		out->primaryErr = (int)0x8010190Au;
		out->rawErr = (int)0x8010190Au;
		break;
	case (int)0x80100D09u:
		out->primaryErr = (int)0x8010190Bu;
		out->rawErr = (int)0x8010190Bu;
		break;
	case (int)0x80100D0Au:
		out->primaryErr = (int)0x8010190Cu;
		out->rawErr = (int)0x8010190Cu;
		break;
	default:
		out->primaryErr = (int)0x801019FFu;
		out->rawErr = info.errCode;
		break;
	}
	return 0;
}

/* 0x81209E54 */
static __attribute__((noinline)) int svc0dMapEventError(Svc0dErrInfo info, Svc0dErrOut *out)
{
	switch (info.errCode) {
	case 0:
		out->rawErr = 0;
		break;
	case (int)0x80100D00u:
	case (int)0x80100D01u:
		out->rawErr = (int)0x801019FFu;
		break;
	case (int)0x80100D02u:
		out->rawErr = (int)0x80101904u;
		break;
	case (int)0x80100D03u:
		out->rawErr = (int)0x80101905u;
		break;
	case (int)0x80100D04u:
		out->rawErr = (int)0x80101906u;
		break;
	case (int)0x80100D05u:
		out->rawErr = (int)0x80101907u;
		break;
	case (int)0x80100D06u:
		out->rawErr = (int)0x80101908u;
		break;
	case (int)0x80100D07u:
		out->rawErr = (int)0x80101909u;
		break;
	case (int)0x80100D08u:
		out->rawErr = (int)0x8010190Au;
		break;
	case (int)0x80100D09u:
		out->rawErr = (int)0x8010190Bu;
		break;
	case (int)0x80100D0Au:
		out->rawErr = (int)0x8010190Cu;
		break;
	default:
		out->rawErr = info.errCode;
		break;
	}
	return 0;
}

/* 0x81209F24 */
static __attribute__((noinline)) int svc0dOpen(IPMI::Session *session, const Svc0dHandleIn *in)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80101901u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80101901u;
	MusicCoreHandle h;
	int ret = svc0dInitHandle(&h, in);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	s_svc0dLastCategory = h.channel;
	h.handleId = 84;
	typedef int (*OpenFn)(const MusicCoreHandle *);
	return ((OpenFn)iface[10])(&h);
}

/* 0x81209FE0 */
static __attribute__((noinline)) int svc0dClose(IPMI::Session *session, const Svc0dHandleIn *in)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80101901u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80101901u;
	MusicCoreHandle h;
	int ret = svc0dInitHandle(&h, in);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	h.handleId = 85;
	typedef int (*CloseFn)(const MusicCoreHandle *);
	return ((CloseFn)iface[11])(&h);
}

/* 0x8120A08E */
static __attribute__((noinline)) int svc0dOpenUri(IPMI::Session *session, const Svc0dHandleIn *in,
						  const char *uri, const void *authInfo)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80101901u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80101901u;
	MusicCoreHandle h;
	int ret = svc0dInitHandle(&h, in);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	h.handleId = 86;
	char uriBuf[0x401];
	unsigned char authBuf[0x10];
	sce_paf_memset(uriBuf, 0, sizeof(uriBuf));
	sce_paf_strncpy(uriBuf, uri, sizeof(uriBuf));
	sce_paf_memset(authBuf, 0, sizeof(authBuf));
	sce_paf_memcpy(authBuf, authInfo, sizeof(authBuf));
	typedef int (*OpenUriFn)(const MusicCoreHandle *, const char *, const void *);
	return ((OpenUriFn)iface[12])(&h, uriBuf, authBuf);
}

/* 0x8120A18C */
static __attribute__((noinline)) int svc0dGetUri(IPMI::Session *session, const Svc0dHandleIn *in,
						 char *outUri)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80101901u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80101901u;
	MusicCoreHandle h;
	int ret = svc0dInitHandle(&h, in);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	h.handleId = 87;
	char uriBuf[0x401];
	sce_paf_memset(uriBuf, 0, sizeof(uriBuf));
	typedef int (*GetUriFn)(const MusicCoreHandle *, char *);
	ret = ((GetUriFn)iface[13])(&h, uriBuf);
	if (ret != 0)
		return ret;
	sce_paf_strncpy(outUri, uriBuf, sizeof(uriBuf));
	return 0;
}

/* 0x8120A272 */
static __attribute__((noinline)) int svc0dControl(IPMI::Session *session, const Svc0dHandleIn *in,
						  unsigned char op, int arg)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80101901u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80101901u;
	MusicCoreHandle h;
	int ret = svc0dInitHandle(&h, in);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	int ctrlOp = 1;
	ret = svc0dMapControlOp(op, &ctrlOp, &h.handleId);
	if (ret != 0)
		return ret;
	typedef int (*ControlFn)(const MusicCoreHandle *, int, int);
	return ((ControlFn)iface[4])(&h, ctrlOp, arg);
}

/* 0x8120A33E */
static __attribute__((noinline)) int svc0dGetStatus(IPMI::Session *session, const Svc0dHandleIn *in,
						    Svc0dStatusOut *out)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80101901u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80101901u;
	MusicCoreHandle h;
	int ret = svc0dInitHandle(&h, in);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	h.handleId = 106;
	Svc0dStatusIn st;
	sce_paf_memset(&st, 0, sizeof(st));
	typedef int (*GetStatusFn)(const MusicCoreHandle *, Svc0dStatusIn *);
	ret = ((GetStatusFn)iface[5])(&h, &st);
	if (ret != 0)
		return ret;
	if (st.channel == 1)
		out->channel = 0;
	else if (st.channel == 2)
		out->channel = 1;
	else
		return (int)0x80101900u;
	ret = svc0dMapPlayState(st.playState, &out->playState);
	if (ret != 0)
		return ret;
	out->playSpeed = st.playSpeed;
	out->volume = st.volume;
	ret = svc0dMapPlayMode(st.codecType, &out->codecType);
	if (ret != 0)
		return ret;
	out->trackId = st.trackId;
	out->trackIndex = st.trackIndex;
	out->trackCount = st.trackCount;
	out->durationMs = st.durationMs;
	out->elapsedMs = st.elapsedMs;
	out->sampleRate = st.sampleRate;
	out->bitRate = st.bitRate;
	if (st.repeatMode <= 2)
		out->repeatMode = (unsigned char)st.repeatMode;
	else
		return (int)0x80101900u;
	if (st.shuffleMode <= 1)
		out->shuffleMode = (unsigned char)st.shuffleMode;
	else
		return (int)0x80101900u;
	if (st.muteEnabled <= 1)
		out->muteEnabled = (unsigned char)st.muteEnabled;
	else
		return (int)0x80101900u;
	if (st.eqMode <= 4)
		out->eqMode = (unsigned char)st.eqMode;
	else
		return (int)0x80101900u;
	return 0;
}

/* 0x8120A54A */
static __attribute__((noinline)) int svc0dSetVolume(IPMI::Session *session, const Svc0dHandleIn *in,
						    int volume)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80101901u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80101901u;
	MusicCoreHandle h;
	int ret = svc0dInitHandle(&h, in);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	int val = volume;
	h.handleId = 107;
	typedef int (*SetParamFn)(const MusicCoreHandle *, int, const void *);
	return ((SetParamFn)iface[6])(&h, 0, &val);
}

/* 0x8120A608 */
static __attribute__((noinline)) int svc0dSetRepeat(IPMI::Session *session, const Svc0dHandleIn *in,
						    unsigned char repeat)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80101901u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80101901u;
	MusicCoreHandle h;
	int ret = svc0dInitHandle(&h, in);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	int val = 0;
	if (repeat > 2)
		return (int)0x80101900u;
	val = (int)repeat;
	h.handleId = 108;
	typedef int (*SetParamFn)(const MusicCoreHandle *, int, const void *);
	return ((SetParamFn)iface[6])(&h, 1, &val);
}

/* 0x8120A6FE */
static __attribute__((noinline)) int svc0dSetShuffle(IPMI::Session *session, const Svc0dHandleIn *in,
						     unsigned char shuffle)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80101901u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80101901u;
	MusicCoreHandle h;
	int ret = svc0dInitHandle(&h, in);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	int val = 0;
	if (shuffle > 1)
		return (int)0x80101900u;
	val = (int)shuffle;
	h.handleId = 109;
	typedef int (*SetParamFn)(const MusicCoreHandle *, int, const void *);
	return ((SetParamFn)iface[6])(&h, 2, &val);
}

/* 0x8120A7E4 */
static __attribute__((noinline)) int svc0dSetAudioMute(IPMI::Session *session, const Svc0dHandleIn *in,
						       unsigned char mute)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80101901u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80101901u;
	MusicCoreHandle h;
	int ret = svc0dInitHandle(&h, in);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	if (mute > 1)
		return (int)0x80101900u;
	int val = (int)mute;
	h.handleId = 111;
	typedef int (*SetParamFn)(const MusicCoreHandle *, int, const void *);
	return ((SetParamFn)iface[6])(&h, 6, &val);
}

/* 0x8120A8C6 */
static __attribute__((noinline)) int svc0dSetEqMode(IPMI::Session *session, const Svc0dHandleIn *in,
						    unsigned char eqMode)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80101901u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80101901u;
	MusicCoreHandle h;
	int ret = svc0dInitHandle(&h, in);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	if (eqMode > 4)
		return (int)0x80101900u;
	int val = (int)eqMode;
	h.handleId = 110;
	typedef int (*SetParamFn)(const MusicCoreHandle *, int, const void *);
	return ((SetParamFn)iface[6])(&h, 7, &val);
}

/* 0x8120A9C2 */
static __attribute__((noinline)) int svc0dSetEqualizer(IPMI::Session *session, const Svc0dHandleIn *in,
						       int a, int b, int c)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80101901u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80101901u;
	MusicCoreHandle h;
	int ret = svc0dInitHandle(&h, in);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	h.handleId = 112;
	int params[3];
	sce_paf_memset(params, 0, sizeof(params));
	params[0] = a;
	params[1] = b;
	params[2] = c;
	typedef int (*SetParamFn)(const MusicCoreHandle *, int, const void *);
	return ((SetParamFn)iface[6])(&h, 8, params);
}

/* 0x8120AAA0 */
static __attribute__((noinline)) int svc0dGetLastError(IPMI::Session *session, const Svc0dHandleIn *in,
						       Svc0dErrOut *out)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80101901u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80101901u;
	MusicCoreHandle h;
	int ret = svc0dInitHandle(&h, in);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	h.handleId = 113;
	Svc0dErrInfo info;
	sce_paf_memset(&info, 0, sizeof(info));
	typedef int (*GetErrFn)(const MusicCoreHandle *, Svc0dErrInfo *);
	ret = ((GetErrFn)iface[14])(&h, &info);
	if (ret != 0)
		return ret;
	return svc0dMapLastError(info, out);
}

/* 0x8120AB76 */
static __attribute__((noinline)) int svc0dOpenUriEx(IPMI::Session *session, const Svc0dHandleIn *in,
						    const char *uri, const void *authInfo,
						    unsigned short flags)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80101901u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80101901u;
	MusicCoreHandle h;
	int ret = svc0dInitHandle(&h, in);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	h.handleId = (int)((2u << 16) | flags);
	char uriBuf[0x401];
	unsigned char authBuf[0x10];
	sce_paf_memset(uriBuf, 0, sizeof(uriBuf));
	sce_paf_strncpy(uriBuf, uri, sizeof(uriBuf));
	sce_paf_memset(authBuf, 0, sizeof(authBuf));
	sce_paf_memcpy(authBuf, authInfo, sizeof(authBuf));
	typedef int (*OpenUriFn)(const MusicCoreHandle *, const char *, const void *);
	return ((OpenUriFn)iface[12])(&h, uriBuf, authBuf);
}

/* 0x8120AC7E */
static __attribute__((noinline)) int svc0dGetEventError(IPMI::Session *session, const Svc0dHandleIn *in,
							Svc0dErrOut *out)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80101901u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80101901u;
	MusicCoreHandle h;
	int ret = svc0dInitHandle(&h, in);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	h.handleId = 113;
	Svc0dErrInfo info;
	sce_paf_memset(&info, 0, sizeof(info));
	typedef int (*GetEventErrFn)(const MusicCoreHandle *, Svc0dErrInfo *);
	ret = ((GetEventErrFn)iface[25])(&h, &info);
	if (ret != 0)
		return ret;
	out->primaryErr = info.eventType;
	return svc0dMapEventError(info, out);
}

/* 0x8120AE32 */
static __attribute__((noinline)) int svc0dDispatchSync(IPMI::Session *session, unsigned int cmd,
						       const IPMI::DataInfo *inData, unsigned int inCount,
						       IPMI::BufferInfo *outBuf, unsigned int outCount)
{
	(void)inCount;
	switch (cmd) {
	case 0x0D0000u: {
		int ret = svc0dOpen(session, (const Svc0dHandleIn *)inData[0].pData);
		return session->respondToSyncMethodRequest(ret, outBuf, outCount);
	}
	case 0x0D0001u: {
		int ret = svc0dClose(session, (const Svc0dHandleIn *)inData[0].pData);
		return session->respondToSyncMethodRequest(ret, outBuf, outCount);
	}
	case 0x0D0002u: {
		int ret = svc0dOpenUri(session, (const Svc0dHandleIn *)inData[0].pData,
				       (const char *)inData[1].pData, inData[2].pData);
		return session->respondToSyncMethodRequest(ret, outBuf, outCount);
	}
	case 0x0D0003u: {
		int ret = svc0dGetUri(session, (const Svc0dHandleIn *)inData[0].pData,
				      (char *)outBuf[0].pBuffer);
		outBuf[0].outSize = 0x401u;
		return session->respondToSyncMethodRequest(ret, outBuf, outCount);
	}
	case 0x0D0004u: {
		const Svc0dControlIn *ctrl = (const Svc0dControlIn *)inData[0].pData;
		int ret = svc0dControl(session, (const Svc0dHandleIn *)inData[1].pData,
				       ctrl->op, ctrl->arg);
		return session->respondToSyncMethodRequest(ret, outBuf, outCount);
	}
	case 0x0D0005u: {
		int ret = svc0dGetStatus(session, (const Svc0dHandleIn *)inData[0].pData,
					 (Svc0dStatusOut *)outBuf[0].pBuffer);
		outBuf[0].outSize = 0x40u;
		return session->respondToSyncMethodRequest(ret, outBuf, outCount);
	}
	case 0x0D0006u: {
		int ret = svc0dSetVolume(session, (const Svc0dHandleIn *)inData[1].pData,
					 *(const int *)inData[0].pData);
		return session->respondToSyncMethodRequest(ret, outBuf, outCount);
	}
	case 0x0D0007u: {
		int ret = svc0dSetRepeat(session, (const Svc0dHandleIn *)inData[1].pData,
					 *(const unsigned char *)inData[0].pData);
		return session->respondToSyncMethodRequest(ret, outBuf, outCount);
	}
	case 0x0D0008u: {
		int ret = svc0dSetShuffle(session, (const Svc0dHandleIn *)inData[1].pData,
					  *(const unsigned char *)inData[0].pData);
		return session->respondToSyncMethodRequest(ret, outBuf, outCount);
	}
	case 0x0D0009u: {
		int ret = svc0dSetEqMode(session, (const Svc0dHandleIn *)inData[1].pData,
					 *(const unsigned char *)inData[0].pData);
		return session->respondToSyncMethodRequest(ret, outBuf, outCount);
	}
	case 0x0D000Au: {
		int ret = svc0dSetAudioMute(session, (const Svc0dHandleIn *)inData[1].pData,
					    *(const unsigned char *)inData[0].pData);
		return session->respondToSyncMethodRequest(ret, outBuf, outCount);
	}
	case 0x0D000Bu: {
		const Svc0dEqualizerIn *eq = (const Svc0dEqualizerIn *)inData[0].pData;
		int ret = svc0dSetEqualizer(session, (const Svc0dHandleIn *)inData[1].pData,
					    eq->a, eq->b, eq->c);
		return session->respondToSyncMethodRequest(ret, outBuf, outCount);
	}
	case 0x0D000Cu: {
		int ret = svc0dGetLastError(session, (const Svc0dHandleIn *)inData[0].pData,
					    (Svc0dErrOut *)outBuf[0].pBuffer);
		outBuf[0].outSize = 8u;
		return session->respondToSyncMethodRequest(ret, outBuf, outCount);
	}
	case 0x0D000Du: {
		int ret = svc0dOpenUriEx(session, (const Svc0dHandleIn *)inData[1].pData,
					 (const char *)inData[2].pData, inData[3].pData,
					 *(const unsigned short *)inData[0].pData);
		return session->respondToSyncMethodRequest(ret, outBuf, outCount);
	}
	case 0x0D000Eu: {
		int ret = svc0dGetEventError(session, (const Svc0dHandleIn *)inData[0].pData,
					     (Svc0dErrOut *)outBuf[0].pBuffer);
		outBuf[0].outSize = 8u;
		return session->respondToSyncMethodRequest(ret, outBuf, outCount);
	}
	default:
		return (int)0x800205C1u;
	}
}

/* 0x8120AD56..0x8120AD7A, 0x8120CA64..0x8120CA88: MusicCore IPC service dispatchers */
extern int shellIncomingDialogServerAsyncDispatch(IPMI::Session *session, unsigned int cmd,
						  unsigned int id, const IPMI::DataInfo *inData,
						  unsigned int inCount);

int shellSvcDisp_0D_Sync(IPMI::Session *session, unsigned int cmd,
			 const IPMI::DataInfo *inData, unsigned int inCount,
			 IPMI::BufferInfo *outBuf, unsigned int outCount)
{
	return svc0dDispatchSync(session, cmd, inData, inCount, outBuf, outCount);
}

int shellSvcDisp_0D_Async(IPMI::Session *session, unsigned int cmd, unsigned int id,
			  const IPMI::DataInfo *inData, unsigned int inCount)
{
	return shellIncomingDialogServerAsyncDispatch(session, cmd, id, inData, inCount);
}

void shellSvcDisp_0D_Disconn(IPMI::Session *session)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return;
	struct Svc0dSlotInfo {
		int reserved[3];
		int appId;
		unsigned char pad[0x20];
	};
	typedef int (*GetListFn)(const MusicCoreHandle *, Svc0dSlotInfo *);
	typedef int (*CloseFn)(const MusicCoreHandle *);
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	h.handleId = 0xFF;
	h.channel = s_svc0dLastCategory;
	h.flags = 0;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	Svc0dSlotInfo listBuf[8];
	sce_paf_memset(listBuf, 0, sizeof(listBuf));
	GetListFn getList = (GetListFn)iface[23];
	CloseFn closeFn = (CloseFn)iface[11];
	if (getList(&h, listBuf) == 0) {
		int idx = 0;
		for (; idx < 8; ++idx) {
			if (h.appId == listBuf[idx].appId)
				break;
		}
		if (idx < 8)
			closeFn(&h);
	}
}

/* 0x8120B038..0x8120CEB4: Service 0x03 (SceMusicPlayerBgmService) IPC server */
struct Svc03PlaylistSpec {
	char query[0x801];		/* +0x000 */
	unsigned char reservedQuery[3];	/* +0x801 */
	int trackOffset;		/* +0x804 */
	int trackLimit;			/* +0x808 */
	int reservedRange;		/* +0x80C */
	int startIndex;			/* +0x810 */
	int sortOrder;			/* +0x814 */
	unsigned int shuffleMode;	/* +0x818 */
	unsigned int playlistType;	/* +0x81C */
	unsigned int repeatMode;	/* +0x820 */
	int reservedTail;		/* +0x824 */
};

struct Svc03StatusIn {
	unsigned int channel;		/* +0x00 */
	int playState;			/* +0x04 */
	int playSpeed;			/* +0x08 */
	int reservedSpeed[2];		/* +0x0C..0x13 */
	int volume;			/* +0x14 */
	int reservedVol[2];		/* +0x18..0x1F */
	unsigned int codecType;		/* +0x20 */
	int sampleRateIn;		/* +0x24 */
	int bitRateIn;			/* +0x28 */
	int reservedCodec;		/* +0x2C */
	uint64_t trackId;		/* +0x30 */
	int trackIndex;			/* +0x38 */
	int trackCount;			/* +0x3C */
	int durationMs;			/* +0x40 */
	int reservedMeta[5];		/* +0x44..0x57 */
	int elapsedMs;			/* +0x58 */
	int sampleRate;			/* +0x5C */
	int bitRate;			/* +0x60 */
	unsigned int shuffleMode;	/* +0x64 */
	unsigned int repeatMode;	/* +0x68 */
	unsigned int muteEnabled;	/* +0x6C */
	unsigned int eqMode;		/* +0x70 */
	unsigned int playbackAttr;	/* +0x74 */
	uint64_t playlistId;		/* +0x78 */
	uint64_t contentId;		/* +0x80 */
	unsigned int bgmFlag;		/* +0x88 */
	int extraState;			/* +0x8C */
};

struct Svc03StatusOut {
	int reservedHead[2];		/* +0x00 */
	int volume;			/* +0x08 */
	int reservedVol;		/* +0x0C */
	int codecType;			/* +0x10 */
	int sampleRateIn;		/* +0x14 */
	int bitRateIn;			/* +0x18 */
	int reservedRate;		/* +0x1C */
	uint64_t trackId;		/* +0x20 */
	int trackIndex;			/* +0x28 */
	int trackCount;			/* +0x2C */
	int durationMs;			/* +0x30 */
	int elapsedMs;			/* +0x34 */
	int sampleRate;			/* +0x38 */
	int bitRate;			/* +0x3C */
	int shuffleMode;		/* +0x40 */
	int repeatMode;			/* +0x44 */
	int eqMode;			/* +0x48 */
	int muteEnabled;		/* +0x4C */
	int playbackAttr;		/* +0x50 */
	int reservedAttr;		/* +0x54 */
	uint64_t playlistId;		/* +0x58 */
	uint64_t contentId;		/* +0x60 */
	int bgmFlag;			/* +0x68 */
	int extraState;			/* +0x6C */
};

struct Svc03ControlIn {
	int op;
	int arg;
};

struct Svc03RejectList {
	unsigned int count;		/* +0x00 */
	unsigned int reservedHead;	/* +0x04 */
	uint64_t trackIds[20];		/* +0x08..0xA7 */
	unsigned int mode;		/* +0xA8 */
	unsigned int reservedTail;	/* +0xAC */
};

struct Svc03EventErrOut {
	int eventType;
	int mappedErr;
	int rawEventType;
};

struct Svc03TrackMetaBuf {
	unsigned char artist[0x800];
	unsigned char title[0x800];
	unsigned char album[0x800];
};

struct Svc03TrackInfoOut {
	int trackIndex;
	int trackCount;
	int reservedInfo;
	unsigned char title[0x800];
	unsigned char artist[0x800];
	unsigned char album[0x800];
};

/* 0x8120B038 */
static __attribute__((noinline)) int svc03InitHandle(const Svc0dHandleIn *in, MusicCoreHandle *out)
{
	out->handleId = in->handleId;
	if (in->category != 1)
		return (int)0x80100E00u;
	out->channel = 0;
	switch (in->subSlot) {
	case 8:   out->flags = 4; break;
	case 16:  out->flags = 5; break;
	case 32:  out->flags = 6; break;
	case 64:  out->flags = 7; break;
	case 128: out->flags = 8; break;
	default:  return (int)0x80100E00u;
	}
	return 0;
}

/* 0x8120B092 */
static __attribute__((noinline)) int svc03MapControlOp(int op, int *outCtrl, int *outHandleId)
{
	int result = 0;
	switch (op) {
	case 1:  *outCtrl = 0;  *outHandleId = 121; break;
	case 2:  *outCtrl = 2;  *outHandleId = 122; break;
	case 3:  *outCtrl = 3;  *outHandleId = 124; break;
	case 4:  *outCtrl = 4;  *outHandleId = 125; break;
	case 5:  *outCtrl = 5;  *outHandleId = 126; break;
	case 6:  *outCtrl = 6;  *outHandleId = 127; break;
	case 7:  *outCtrl = 7;  *outHandleId = 128; break;
	case 8:  *outCtrl = 8;  *outHandleId = 129; break;
	case 9:  *outCtrl = 9;  *outHandleId = 130; break;
	case 10: *outCtrl = 10; *outHandleId = 131; break;
	case 11: *outCtrl = 11; *outHandleId = 132; break;
	case 12: *outCtrl = 12; *outHandleId = 133; break;
	case 13: *outCtrl = 13; *outHandleId = 134; break;
	case 14: *outCtrl = 14; *outHandleId = 135; break;
	case 15: *outCtrl = 15; *outHandleId = 136; break;
	case 16: *outCtrl = 16; *outHandleId = 137; break;
	case 17: *outCtrl = 17; *outHandleId = 138; break;
	default: result = (int)0x80100E00u; break;
	}
	return result;
}

/* 0x8120B178 */
static __attribute__((noinline)) int svc03MapCodecType(unsigned int codec, int *outCodec)
{
	if (codec == 0) {
		*outCodec = 1;
		return 0;
	}
	if (codec == 1) {
		*outCodec = 2;
		return 0;
	}
	if (codec == 2) {
		*outCodec = 0;
		return 0;
	}
	if (codec == 3) {
		*outCodec = 10;
		return 0;
	}
	return (int)0x80100E00u;
}

/* 0x8120B1B4 */
static __attribute__((noinline)) int svc03MapLastError(Svc0dErrInfo info, Svc0dErrOut *out)
{
	switch (info.errCode) {
	case 0:
		out->primaryErr = 0;
		out->rawErr = 0;
		break;
	case (int)0x80100D02u:
		out->primaryErr = (int)0x80100E02u;
		out->rawErr = (int)0x80100E02u;
		break;
	case (int)0x80100D03u:
		out->primaryErr = (int)0x80100E03u;
		out->rawErr = (int)0x80100E03u;
		break;
	case (int)0x80100D04u:
		out->primaryErr = (int)0x80100E04u;
		out->rawErr = (int)0x80100E04u;
		break;
	case (int)0x80100D05u:
		out->primaryErr = (int)0x80100E05u;
		out->rawErr = (int)0x80100E05u;
		break;
	case (int)0x80100D06u:
		out->primaryErr = (int)0x80100E06u;
		out->rawErr = (int)0x80100E06u;
		break;
	case (int)0x80100D07u:
		out->primaryErr = (int)0x80100E07u;
		out->rawErr = (int)0x80100E07u;
		break;
	case (int)0x80100D08u:
		out->primaryErr = (int)0x80100E08u;
		out->rawErr = (int)0x80100E08u;
		break;
	case (int)0x80100D09u:
		out->primaryErr = (int)0x80100E09u;
		out->rawErr = (int)0x80100E09u;
		break;
	case (int)0x80100D0Au:
		out->primaryErr = (int)0x80100E0Au;
		out->rawErr = (int)0x80100E0Au;
		break;
	default:
		out->primaryErr = (int)0x80100EFFu;
		out->rawErr = info.errCode;
		break;
	}
	return 0;
}

/* 0x8120B296 */
static __attribute__((noinline)) int svc03MapAudioType(unsigned int audioType, int *outType)
{
	if (audioType == 1) {
		*outType = 2;
		return 0;
	}
	if (audioType == 2) {
		*outType = 0;
		return 0;
	}
	if (audioType == 3) {
		*outType = 1;
		return 0;
	}
	return (int)0x80100E00u;
}

/* 0x8120B2CA */
static __attribute__((noinline)) int svc03MapEventError(Svc0dErrInfo info, Svc03EventErrOut *out)
{
	switch (info.errCode) {
	case 0:
		out->mappedErr = 0;
		break;
	case (int)0x80100D00u:
	case (int)0x80100D01u:
		out->mappedErr = (int)0x80100EFFu;
		break;
	case (int)0x80100D02u:
		out->mappedErr = (int)0x80100E02u;
		break;
	case (int)0x80100D03u:
		out->mappedErr = (int)0x80100E03u;
		break;
	case (int)0x80100D04u:
		out->mappedErr = (int)0x80100E04u;
		break;
	case (int)0x80100D05u:
		out->mappedErr = (int)0x80100E05u;
		break;
	case (int)0x80100D06u:
		out->mappedErr = (int)0x80100E06u;
		break;
	case (int)0x80100D07u:
		out->mappedErr = (int)0x80100E07u;
		break;
	case (int)0x80100D08u:
		out->mappedErr = (int)0x80100E08u;
		break;
	case (int)0x80100D09u:
		out->mappedErr = (int)0x80100E09u;
		break;
	case (int)0x80100D0Au:
		out->mappedErr = (int)0x80100E0Au;
		break;
	default:
		out->mappedErr = info.errCode;
		break;
	}
	return 0;
}

/* 0x8120B39A */
static __attribute__((noinline)) int svc03MapPlaylistTypeOut(unsigned int type, unsigned int *outType)
{
	if (type == 0) {
		*outType = 1;
		return 0;
	}
	if (type == 2) {
		*outType = 2;
		return 0;
	}
	if (type == 18) {
		*outType = 0;
		return 0;
	}
	return (int)0x80100E00u;
}

/* 0x8120B3CC */
static __attribute__((noinline)) int svc03Open(IPMI::Session *session, const Svc0dHandleIn *in)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80100E01u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80100E01u;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	int ret = svc03InitHandle(in, &h);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	h.handleId = 115;
	typedef int (*Fn)(const MusicCoreHandle *);
	return ((Fn)iface[8])(&h);
}

/* 0x8120B454 */
static __attribute__((noinline)) int svc03Close(IPMI::Session *session, const Svc0dHandleIn *in)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80100E01u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80100E01u;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	int ret = svc03InitHandle(in, &h);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	h.handleId = 116;
	typedef int (*Fn)(const MusicCoreHandle *);
	return ((Fn)iface[9])(&h);
}

/* 0x8120B4DC */
static __attribute__((noinline)) int svc03OpenPlaylist(IPMI::Session *session, const Svc0dHandleIn *in,
						       const Svc03PlaylistSpec *spec)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80100E01u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80100E01u;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	int ret = svc03InitHandle(in, &h);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	h.handleId = 117;
	Svc03PlaylistSpec outSpec;
	sce_paf_memset(&outSpec, 0, sizeof(outSpec));
	sce_paf_strncpy(outSpec.query, spec->query, sizeof(outSpec.query));
	outSpec.trackOffset = spec->trackOffset;
	outSpec.trackLimit = spec->trackLimit;
	outSpec.startIndex = spec->startIndex;
	outSpec.sortOrder = spec->sortOrder;
	if (spec->shuffleMode == 0)
		outSpec.shuffleMode = 2;
	else if (spec->shuffleMode == 1)
		outSpec.shuffleMode = 0;
	else if (spec->shuffleMode == 2)
		outSpec.shuffleMode = 1;
	else
		return (int)0x80100E00u;
	if (spec->playlistType == 0)
		outSpec.playlistType = 18;
	else if (spec->playlistType == 1)
		outSpec.playlistType = 0;
	else if (spec->playlistType == 2)
		outSpec.playlistType = 2;
	else
		return (int)0x80100E00u;
	if (spec->repeatMode == 0)
		outSpec.repeatMode = 2;
	else if (spec->repeatMode == 1)
		outSpec.repeatMode = 0;
	else if (spec->repeatMode == 2)
		outSpec.repeatMode = 1;
	else
		return (int)0x80100E00u;
	typedef int (*Fn)(const MusicCoreHandle *, const Svc03PlaylistSpec *);
	return ((Fn)iface[2])(&h, &outSpec);
}

/* 0x8120B65A */
static __attribute__((noinline)) int svc03GetPlaylist(IPMI::Session *session, const Svc0dHandleIn *in,
						      Svc03PlaylistSpec *outSpec)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80100E01u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80100E01u;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	int ret = svc03InitHandle(in, &h);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	h.handleId = 118;
	Svc03PlaylistSpec tmp;
	sce_paf_memset(&tmp, 0, sizeof(tmp));
	typedef int (*Fn)(const MusicCoreHandle *, Svc03PlaylistSpec *);
	ret = ((Fn)iface[3])(&h, &tmp);
	if (ret != 0)
		return ret;
	sce_paf_strncpy(outSpec->query, tmp.query, sizeof(outSpec->query));
	outSpec->trackOffset = tmp.trackOffset;
	outSpec->trackLimit = tmp.trackLimit;
	outSpec->startIndex = tmp.startIndex;
	outSpec->sortOrder = tmp.sortOrder;
	if (tmp.shuffleMode == 0)
		outSpec->shuffleMode = 1;
	else if (tmp.shuffleMode == 1)
		outSpec->shuffleMode = 2;
	else if (tmp.shuffleMode == 2)
		outSpec->shuffleMode = 0;
	else
		return (int)0x80100E00u;
	return svc03MapPlaylistTypeOut(tmp.playlistType, &outSpec->playlistType);
}

/* 0x8120B778 */
static __attribute__((noinline)) int svc03OpenUri(IPMI::Session *session, const Svc0dHandleIn *in,
						  const char *uri, const void *authInfo)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80100E01u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80100E01u;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	int ret = svc03InitHandle(in, &h);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	h.handleId = 119;
	char uriBuf[0x401];
	unsigned char authBuf[0x10];
	sce_paf_memset(uriBuf, 0, sizeof(uriBuf));
	sce_paf_strncpy(uriBuf, uri, sizeof(uriBuf));
	sce_paf_memset(authBuf, 0, sizeof(authBuf));
	sce_paf_memcpy(authBuf, authInfo, sizeof(authBuf));
	typedef int (*Fn)(const MusicCoreHandle *, const char *, const void *);
	return ((Fn)iface[12])(&h, uriBuf, authBuf);
}

/* 0x8120B846 */
static __attribute__((noinline)) int svc03GetUri(IPMI::Session *session, const Svc0dHandleIn *in,
						 char *outUri)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80100E01u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80100E01u;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	int ret = svc03InitHandle(in, &h);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	h.handleId = 120;
	char uriBuf[0x401];
	sce_paf_memset(uriBuf, 0, sizeof(uriBuf));
	typedef int (*Fn)(const MusicCoreHandle *, char *);
	ret = ((Fn)iface[13])(&h, uriBuf);
	if (ret != 0)
		return ret;
	sce_paf_strncpy(outUri, uriBuf, sizeof(uriBuf));
	return 0;
}

/* 0x8120B900 */
static __attribute__((noinline)) int svc03Control(IPMI::Session *session, const Svc0dHandleIn *in,
						  int op, int arg)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80100E01u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80100E01u;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	int ret = svc03InitHandle(in, &h);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	int ctrlOp = 1;
	ret = svc03MapControlOp(op, &ctrlOp, &h.handleId);
	if (ret != 0)
		return ret;
	typedef int (*Fn)(const MusicCoreHandle *, int, int);
	return ((Fn)iface[4])(&h, ctrlOp, arg);
}

/* 0x8120B9A4 */
static __attribute__((noinline)) int svc03GetStatus(IPMI::Session *session, const Svc0dHandleIn *in,
						    Svc03StatusOut *out)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80100E01u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80100E01u;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	int ret = svc03InitHandle(in, &h);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	h.handleId = 139;
	Svc03StatusIn st;
	sce_paf_memset(&st, 0, sizeof(st));
	typedef int (*Fn)(const MusicCoreHandle *, Svc03StatusIn *);
	ret = ((Fn)iface[5])(&h, &st);
	if (ret != 0)
		return ret;
	out->volume = st.volume;
	ret = svc03MapCodecType(st.codecType, &out->codecType);
	if (ret != 0)
		return ret;
	out->sampleRateIn = st.sampleRateIn;
	out->bitRateIn = st.bitRateIn;
	out->trackId = st.trackId;
	out->trackIndex = st.trackIndex;
	out->trackCount = st.trackCount;
	out->durationMs = st.durationMs;
	out->elapsedMs = st.elapsedMs;
	out->sampleRate = st.sampleRate;
	out->bitRate = st.bitRate;
	if (st.repeatMode == 0)
		out->repeatMode = 0;
	else if (st.repeatMode == 1)
		out->repeatMode = 1;
	else if (st.repeatMode == 2)
		out->repeatMode = 3;
	else
		return (int)0x80100E00u;
	if (st.shuffleMode == 0)
		out->shuffleMode = 1;
	else if (st.shuffleMode == 1)
		out->shuffleMode = 2;
	else if (st.shuffleMode == 2)
		out->shuffleMode = 0;
	else
		return (int)0x80100E00u;
	if (st.muteEnabled <= 1)
		out->muteEnabled = (int)st.muteEnabled;
	else
		return (int)0x80100E00u;
	if (st.eqMode <= 4)
		out->eqMode = (int)st.eqMode;
	else
		return (int)0x80100E00u;
	if (st.playbackAttr <= 2)
		out->playbackAttr = (int)st.playbackAttr;
	else
		return (int)0x80100E00u;
	out->playlistId = st.playlistId;
	out->contentId = st.contentId;
	out->extraState = st.extraState;
	if (st.bgmFlag <= 1)
		out->bgmFlag = (int)st.bgmFlag;
	else
		return (int)0x80100E00u;
	return 0;
}

/* 0x8120BBB6 */
static __attribute__((noinline)) int svc03SetVolume(IPMI::Session *session, const Svc0dHandleIn *in,
						    int volume)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80100E01u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80100E01u;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	int ret = svc03InitHandle(in, &h);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	int val = volume;
	h.handleId = 140;
	typedef int (*Fn)(const MusicCoreHandle *, int, const void *);
	return ((Fn)iface[6])(&h, 0, &val);
}

/* 0x8120BC48 */
static __attribute__((noinline)) int svc03SetRepeat(IPMI::Session *session, const Svc0dHandleIn *in,
						    unsigned int repeat)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80100E01u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80100E01u;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	int ret = svc03InitHandle(in, &h);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	int val = 0;
	if (repeat == 0)
		val = 0;
	else if (repeat == 1)
		val = 1;
	else if (repeat == 3)
		val = 2;
	else
		return (int)0x80100E00u;
	h.handleId = 141;
	typedef int (*Fn)(const MusicCoreHandle *, int, const void *);
	return ((Fn)iface[6])(&h, 1, &val);
}

/* 0x8120BD0E */
static __attribute__((noinline)) int svc03SetShuffle(IPMI::Session *session, const Svc0dHandleIn *in,
						     unsigned int shuffle)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80100E01u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80100E01u;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	int ret = svc03InitHandle(in, &h);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	int val = 0;
	if (shuffle == 0)
		val = 2;
	else if (shuffle == 1)
		val = 0;
	else if (shuffle == 2)
		val = 1;
	else
		return (int)0x80100E00u;
	h.handleId = 142;
	typedef int (*Fn)(const MusicCoreHandle *, int, const void *);
	return ((Fn)iface[6])(&h, 2, &val);
}

/* 0x8120BDD4 */
static __attribute__((noinline)) int svc03SetParam3(IPMI::Session *session, const Svc0dHandleIn *in,
						    int valIn)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80100E01u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80100E01u;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	int ret = svc03InitHandle(in, &h);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	int val = valIn;
	h.handleId = 145;
	typedef int (*Fn)(const MusicCoreHandle *, int, const void *);
	return ((Fn)iface[6])(&h, 3, &val);
}

/* 0x8120BE66 */
static __attribute__((noinline)) int svc03SetParam4(IPMI::Session *session, const Svc0dHandleIn *in,
						    int valIn)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80100E01u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80100E01u;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	int ret = svc03InitHandle(in, &h);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	int val = valIn;
	h.handleId = 146;
	typedef int (*Fn)(const MusicCoreHandle *, int, const void *);
	return ((Fn)iface[6])(&h, 4, &val);
}

/* 0x8120BEF8 */
static __attribute__((noinline)) int svc03SetParam5(IPMI::Session *session, const Svc0dHandleIn *in,
						    int valIn)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80100E01u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80100E01u;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	int ret = svc03InitHandle(in, &h);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	int val = valIn;
	h.handleId = 147;
	typedef int (*Fn)(const MusicCoreHandle *, int, const void *);
	return ((Fn)iface[6])(&h, 5, &val);
}

/* 0x8120BF8A */
static __attribute__((noinline)) int svc03SetEqualizer(IPMI::Session *session, const Svc0dHandleIn *in,
						       int a, int b, int c)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80100E01u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80100E01u;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	int ret = svc03InitHandle(in, &h);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	h.handleId = 148;
	int params[3];
	sce_paf_memset(params, 0, sizeof(params));
	params[0] = a;
	params[1] = b;
	params[2] = c;
	typedef int (*Fn)(const MusicCoreHandle *, int, const void *);
	return ((Fn)iface[6])(&h, 8, params);
}

/* 0x8120C03C */
static __attribute__((noinline)) int svc03SetAudioMute(IPMI::Session *session, const Svc0dHandleIn *in,
						       unsigned int mute)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80100E01u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80100E01u;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	int ret = svc03InitHandle(in, &h);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	if (mute > 1)
		return (int)0x80100E00u;
	int val = (int)mute;
	h.handleId = 144;
	typedef int (*Fn)(const MusicCoreHandle *, int, const void *);
	return ((Fn)iface[6])(&h, 6, &val);
}

/* 0x8120C0F2 */
static __attribute__((noinline)) int svc03SetEqMode(IPMI::Session *session, const Svc0dHandleIn *in,
						    int eqMode)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80100E01u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80100E01u;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	int ret = svc03InitHandle(in, &h);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	if (eqMode < 0 || eqMode > 4)
		return (int)0x80100E00u;
	int val = eqMode;
	h.handleId = 143;
	typedef int (*Fn)(const MusicCoreHandle *, int, const void *);
	return ((Fn)iface[6])(&h, 7, &val);
}

/* 0x8120C1C0 */
static __attribute__((noinline)) int svc03GetLastError(IPMI::Session *session, const Svc0dHandleIn *in,
						       Svc0dErrOut *out)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80100E01u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80100E01u;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	int ret = svc03InitHandle(in, &h);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	h.handleId = 149;
	Svc0dErrInfo info;
	sce_paf_memset(&info, 0, sizeof(info));
	typedef int (*Fn)(const MusicCoreHandle *, Svc0dErrInfo *);
	ret = ((Fn)iface[14])(&h, &info);
	if (ret != 0)
		return ret;
	return svc03MapLastError(info, out);
}

/* 0x8120C26A */
static __attribute__((noinline)) int svc03ResetBlacklist(IPMI::Session *session, const Svc0dHandleIn *in)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80100E01u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80100E01u;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	int ret = svc03InitHandle(in, &h);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	h.handleId = 150;
	typedef int (*Fn)(const MusicCoreHandle *);
	return ((Fn)iface[15])(&h);
}

/* 0x8120C2F2 */
static __attribute__((noinline)) int svc03SetBgmMode(IPMI::Session *session, const Svc0dHandleIn *in,
						     unsigned char mode)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80100E01u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80100E01u;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	int ret = svc03InitHandle(in, &h);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	h.handleId = 151;
	typedef int (*Fn)(const MusicCoreHandle *, unsigned int);
	return ((Fn)iface[16])(&h, mode);
}

/* 0x8120C380 */
static __attribute__((noinline)) int svc03ResumeBgm(IPMI::Session *session, const Svc0dHandleIn *in)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80100E01u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80100E01u;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	int ret = svc03InitHandle(in, &h);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	h.handleId = 152;
	typedef int (*Fn)(const MusicCoreHandle *);
	return ((Fn)iface[17])(&h);
}

/* 0x8120C408 */
static __attribute__((noinline)) int svc03SuspendBgm(IPMI::Session *session, const Svc0dHandleIn *in)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80100E01u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80100E01u;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	int ret = svc03InitHandle(in, &h);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	h.handleId = 153;
	typedef int (*Fn)(const MusicCoreHandle *);
	return ((Fn)iface[18])(&h);
}

/* 0x8120C490 */
static __attribute__((noinline)) int svc03SetRejectList(IPMI::Session *session, const Svc0dHandleIn *in,
							const Svc03RejectList *listIn)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80100E01u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80100E01u;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	int ret = svc03InitHandle(in, &h);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	Svc03RejectList outList;
	sce_paf_memset(&outList, 0, sizeof(outList));
	outList.count = listIn->count;
	for (unsigned int i = 0; i < listIn->count; ++i)
		outList.trackIds[i] = listIn->trackIds[i];
	if (listIn->mode > 2)
		return (int)0x80100E00u;
	outList.mode = listIn->mode;
	h.handleId = 154;
	typedef int (*Fn)(const MusicCoreHandle *, const Svc03RejectList *);
	return ((Fn)iface[19])(&h, &outList);
}

/* 0x8120C582 */
static __attribute__((noinline)) int svc03GetAudioType(IPMI::Session *session, const Svc0dHandleIn *in,
						       int *outType)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80100E01u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80100E01u;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	int ret = svc03InitHandle(in, &h);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	h.handleId = 155;
	unsigned int rawType = 0;
	typedef int (*Fn)(const MusicCoreHandle *, unsigned int *);
	ret = ((Fn)iface[20])(&h, &rawType);
	if (ret != 0)
		return ret;
	return svc03MapAudioType(rawType, outType);
}

/* 0x8120C61C */
static __attribute__((noinline)) int svc03OpenPlaylistEx(IPMI::Session *session, const Svc0dHandleIn *in,
							 const Svc03PlaylistSpec *spec, unsigned short flags)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80100E01u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80100E01u;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	int ret = svc03InitHandle(in, &h);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	h.handleId = (int)((1u << 16) | flags);
	Svc03PlaylistSpec outSpec;
	sce_paf_memset(&outSpec, 0, sizeof(outSpec));
	sce_paf_strncpy(outSpec.query, spec->query, sizeof(outSpec.query));
	outSpec.trackOffset = spec->trackOffset;
	outSpec.trackLimit = spec->trackLimit;
	outSpec.startIndex = spec->startIndex;
	outSpec.sortOrder = spec->sortOrder;
	if (spec->shuffleMode == 0)
		outSpec.shuffleMode = 2;
	else if (spec->shuffleMode == 1)
		outSpec.shuffleMode = 0;
	else if (spec->shuffleMode == 2)
		outSpec.shuffleMode = 1;
	else
		return (int)0x80100E00u;
	if (spec->playlistType == 0)
		outSpec.playlistType = 18;
	else if (spec->playlistType == 1)
		outSpec.playlistType = 0;
	else if (spec->playlistType == 2)
		outSpec.playlistType = 2;
	else
		return (int)0x80100E00u;
	if (spec->repeatMode == 0)
		outSpec.repeatMode = 2;
	else if (spec->repeatMode == 1)
		outSpec.repeatMode = 0;
	else if (spec->repeatMode == 2)
		outSpec.repeatMode = 1;
	else
		return (int)0x80100E00u;
	typedef int (*Fn)(const MusicCoreHandle *, const Svc03PlaylistSpec *);
	return ((Fn)iface[2])(&h, &outSpec);
}

/* 0x8120C7A6 */
static __attribute__((noinline)) int svc03OpenUriEx(IPMI::Session *session, const Svc0dHandleIn *in,
						    const char *uri, const void *authInfo,
						    unsigned short flags)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80100E01u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80100E01u;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	int ret = svc03InitHandle(in, &h);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	h.handleId = (int)((1u << 16) | flags);
	char uriBuf[0x401];
	unsigned char authBuf[0x10];
	sce_paf_memset(uriBuf, 0, sizeof(uriBuf));
	sce_paf_strncpy(uriBuf, uri, sizeof(uriBuf));
	sce_paf_memset(authBuf, 0, sizeof(authBuf));
	sce_paf_memcpy(authBuf, authInfo, sizeof(authBuf));
	typedef int (*Fn)(const MusicCoreHandle *, const char *, const void *);
	return ((Fn)iface[12])(&h, uriBuf, authBuf);
}

/* 0x8120C880 */
static __attribute__((noinline)) int svc03GetEventError(IPMI::Session *session, const Svc0dHandleIn *in,
							Svc03EventErrOut *out)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80100E01u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80100E01u;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	int ret = svc03InitHandle(in, &h);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	h.handleId = 149;
	Svc0dErrInfo info;
	sce_paf_memset(&info, 0, sizeof(info));
	typedef int (*Fn)(const MusicCoreHandle *, Svc0dErrInfo *);
	ret = ((Fn)iface[25])(&h, &info);
	if (ret != 0)
		return ret;
	if (info.detail == 117)
		out->eventType = 3;
	else if (info.detail == 119)
		out->eventType = 24;
	else
		out->eventType = info.eventType;
	ret = svc03MapEventError(info, out);
	if (ret == 0)
		out->rawEventType = info.eventType;
	return ret;
}

/* 0x8120C954 */
static __attribute__((noinline)) int svc03GetTrackInfo(IPMI::Session *session, const Svc0dHandleIn *in,
						       Svc03TrackInfoOut *out)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return (int)0x80100E01u;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return (int)0x80100E01u;
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	int ret = svc03InitHandle(in, &h);
	if (ret != 0)
		return ret;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	h.handleId = 139;
	Svc03StatusIn st;
	sce_paf_memset(&st, 0, sizeof(st));
	typedef int (*GetStFn)(const MusicCoreHandle *, Svc03StatusIn *);
	ret = ((GetStFn)iface[5])(&h, &st);
	if (ret != 0)
		return ret;
	Svc03TrackMetaBuf meta;
	sce_paf_memset(&meta, 0, sizeof(meta));
	typedef int (*GetMetaFn)(const MusicCoreHandle *, Svc03TrackMetaBuf *);
	ret = ((GetMetaFn)iface[21])(&h, &meta);
	if (ret != 0)
		return ret;
	out->trackIndex = st.trackIndex;
	out->trackCount = st.trackCount;
	out->reservedInfo = st.reservedMeta[0];
	sce_paf_memcpy(out->title, meta.title, sizeof(out->title));
	sce_paf_memcpy(out->artist, meta.artist, sizeof(out->artist));
	sce_paf_memcpy(out->album, meta.album, sizeof(out->album));
	return 0;
}

/* 0x8120CB24 */
static __attribute__((noinline)) int svc03DispatchSync(IPMI::Session *session, unsigned int cmd,
						       const IPMI::DataInfo *inData, unsigned int inCount,
						       IPMI::BufferInfo *outBuf, unsigned int outCount)
{
	(void)inCount;
	switch (cmd) {
	case 0x030000u:
		return session->respondToSyncMethodRequest(
			svc03Open(session, (const Svc0dHandleIn *)inData[0].pData), outBuf, outCount);
	case 0x030001u:
		return session->respondToSyncMethodRequest(
			svc03Close(session, (const Svc0dHandleIn *)inData[0].pData), outBuf, outCount);
	case 0x030002u:
		return session->respondToSyncMethodRequest(
			svc03OpenPlaylist(session, (const Svc0dHandleIn *)inData[0].pData,
					  (const Svc03PlaylistSpec *)inData[1].pData),
			outBuf, outCount);
	case 0x030003u: {
		int ret = svc03GetPlaylist(session, (const Svc0dHandleIn *)inData[0].pData,
					   (Svc03PlaylistSpec *)outBuf[0].pBuffer);
		outBuf[0].outSize = 0x828u;
		return session->respondToSyncMethodRequest(ret, outBuf, outCount);
	}
	case 0x030004u:
		return session->respondToSyncMethodRequest(
			svc03OpenUri(session, (const Svc0dHandleIn *)inData[0].pData,
				     (const char *)inData[1].pData, inData[2].pData),
			outBuf, outCount);
	case 0x030005u: {
		int ret = svc03GetUri(session, (const Svc0dHandleIn *)inData[0].pData,
				      (char *)outBuf[0].pBuffer);
		outBuf[0].outSize = 0x401u;
		return session->respondToSyncMethodRequest(ret, outBuf, outCount);
	}
	case 0x030006u: {
		const Svc03ControlIn *ctrl = (const Svc03ControlIn *)inData[0].pData;
		return session->respondToSyncMethodRequest(
			svc03Control(session, (const Svc0dHandleIn *)inData[1].pData,
				     ctrl->op, ctrl->arg),
			outBuf, outCount);
	}
	case 0x030007u: {
		int ret = svc03GetStatus(session, (const Svc0dHandleIn *)inData[0].pData,
					 (Svc03StatusOut *)outBuf[0].pBuffer);
		outBuf[0].outSize = 0x70u;
		return session->respondToSyncMethodRequest(ret, outBuf, outCount);
	}
	case 0x030008u:
		return session->respondToSyncMethodRequest(
			svc03SetVolume(session, (const Svc0dHandleIn *)inData[1].pData,
				       *(const int *)inData[0].pData),
			outBuf, outCount);
	case 0x030009u:
		return session->respondToSyncMethodRequest(
			svc03SetRepeat(session, (const Svc0dHandleIn *)inData[1].pData,
				       *(const unsigned int *)inData[0].pData),
			outBuf, outCount);
	case 0x03000Au:
		return session->respondToSyncMethodRequest(
			svc03SetShuffle(session, (const Svc0dHandleIn *)inData[1].pData,
					*(const unsigned int *)inData[0].pData),
			outBuf, outCount);
	case 0x03000Bu:
		return session->respondToSyncMethodRequest(
			svc03SetParam3(session, (const Svc0dHandleIn *)inData[1].pData,
				       *(const int *)inData[0].pData),
			outBuf, outCount);
	case 0x03000Cu:
		return session->respondToSyncMethodRequest(
			svc03SetParam4(session, (const Svc0dHandleIn *)inData[1].pData,
				       *(const int *)inData[0].pData),
			outBuf, outCount);
	case 0x03000Du:
		return session->respondToSyncMethodRequest(
			svc03SetParam5(session, (const Svc0dHandleIn *)inData[1].pData,
				       *(const int *)inData[0].pData),
			outBuf, outCount);
	case 0x03000Eu: {
		const Svc0dEqualizerIn *eq = (const Svc0dEqualizerIn *)inData[0].pData;
		return session->respondToSyncMethodRequest(
			svc03SetEqualizer(session, (const Svc0dHandleIn *)inData[1].pData,
					  eq->a, eq->b, eq->c),
			outBuf, outCount);
	}
	case 0x03000Fu:
		return session->respondToSyncMethodRequest(
			svc03SetAudioMute(session, (const Svc0dHandleIn *)inData[1].pData,
					  *(const unsigned int *)inData[0].pData),
			outBuf, outCount);
	case 0x030010u:
		return session->respondToSyncMethodRequest(
			svc03SetEqMode(session, (const Svc0dHandleIn *)inData[1].pData,
				       *(const int *)inData[0].pData),
			outBuf, outCount);
	case 0x030011u: {
		int ret = svc03GetLastError(session, (const Svc0dHandleIn *)inData[0].pData,
					    (Svc0dErrOut *)outBuf[0].pBuffer);
		outBuf[0].outSize = 8u;
		return session->respondToSyncMethodRequest(ret, outBuf, outCount);
	}
	case 0x030012u:
		return session->respondToSyncMethodRequest(
			svc03ResetBlacklist(session, (const Svc0dHandleIn *)inData[0].pData),
			outBuf, outCount);
	case 0x030013u:
		return session->respondToSyncMethodRequest(
			svc03SetBgmMode(session, (const Svc0dHandleIn *)inData[1].pData,
					*(const unsigned char *)inData[0].pData),
			outBuf, outCount);
	case 0x030014u:
		return session->respondToSyncMethodRequest(
			svc03ResumeBgm(session, (const Svc0dHandleIn *)inData[0].pData),
			outBuf, outCount);
	case 0x030015u:
		return session->respondToSyncMethodRequest(
			svc03SuspendBgm(session, (const Svc0dHandleIn *)inData[0].pData),
			outBuf, outCount);
	case 0x030016u:
		return session->respondToSyncMethodRequest(
			svc03SetRejectList(session, (const Svc0dHandleIn *)inData[0].pData,
					   (const Svc03RejectList *)inData[1].pData),
			outBuf, outCount);
	case 0x030017u: {
		int ret = svc03GetAudioType(session, (const Svc0dHandleIn *)inData[0].pData,
					    (int *)outBuf[0].pBuffer);
		outBuf[0].outSize = 4u;
		return session->respondToSyncMethodRequest(ret, outBuf, outCount);
	}
	case 0x030018u:
		return session->respondToSyncMethodRequest(
			svc03OpenPlaylistEx(session, (const Svc0dHandleIn *)inData[1].pData,
					    (const Svc03PlaylistSpec *)inData[2].pData,
					    *(const unsigned short *)inData[0].pData),
			outBuf, outCount);
	case 0x030019u:
		return session->respondToSyncMethodRequest(
			svc03OpenUriEx(session, (const Svc0dHandleIn *)inData[1].pData,
				       (const char *)inData[2].pData, inData[3].pData,
				       *(const unsigned short *)inData[0].pData),
			outBuf, outCount);
	case 0x03001Au: {
		int ret = svc03GetEventError(session, (const Svc0dHandleIn *)inData[0].pData,
					     (Svc03EventErrOut *)outBuf[0].pBuffer);
		outBuf[0].outSize = 12u;
		return session->respondToSyncMethodRequest(ret, outBuf, outCount);
	}
	case 0x03001Bu: {
		int ret = svc03GetTrackInfo(session, (const Svc0dHandleIn *)inData[0].pData,
					    (Svc03TrackInfoOut *)outBuf[0].pBuffer);
		outBuf[0].outSize = 0x1810u;
		return session->respondToSyncMethodRequest(ret, outBuf, outCount);
	}
	default:
		return (int)0x800205C1u;
	}
}

int shellSvcDisp_03_Sync(IPMI::Session *session, unsigned int cmd,
			 const IPMI::DataInfo *inData, unsigned int inCount,
			 IPMI::BufferInfo *outBuf, unsigned int outCount)
{
	return svc03DispatchSync(session, cmd, inData, inCount, outBuf, outCount);
}

int shellSvcDisp_03_Async(IPMI::Session *session, unsigned int cmd, unsigned int id,
			  const IPMI::DataInfo *inData, unsigned int inCount)
{
	return shellIncomingDialogServerAsyncDispatch(session, cmd, id, inData, inCount);
}

void shellSvcDisp_03_Disconn(IPMI::Session *session)
{
	paf::Plugin *plugin = paf::Plugin::Find("musiccore_plugin");
	if (plugin == NULL)
		return;
	void *const *iface = (void *const *)plugin->GetInterface(1);
	if (iface == NULL)
		return;
	struct Svc03SlotInfo {
		int reserved[2];
		int appId;
		unsigned char pad[0x24];
	};
	typedef int (*GetInfoFn)(const MusicCoreHandle *, Svc03SlotInfo *);
	typedef int (*CloseFn)(const MusicCoreHandle *);
	MusicCoreHandle h;
	sce_paf_memset(&h, 0, sizeof(h));
	h.handleId = 0xFF;
	h.channel = 0;
	h.flags = 0;
	h.pid = session->getProcessId();
	h.appId = session->getAppId();
	Svc03SlotInfo infoBuf;
	sce_paf_memset(&infoBuf, 0, sizeof(infoBuf));
	GetInfoFn getInfo = (GetInfoFn)iface[22];
	CloseFn closeFn = (CloseFn)iface[24];
	if (getInfo(&h, &infoBuf) == 0 && h.appId == infoBuf.appId)
		closeFn(&h);
}
