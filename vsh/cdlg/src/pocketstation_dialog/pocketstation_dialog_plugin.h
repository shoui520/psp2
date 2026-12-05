/*
 * ScePocsDialogPlugin (vs0:sys/external/libcdlg_pocketstation.suprx):
 * plugin entry, work memory layout, and callback declarations.
 */
#ifndef POCKETSTATION_DIALOG_PLUGIN_H
#define POCKETSTATION_DIALOG_PLUGIN_H

#include <scetypes.h>
#include <common_dialog.h>
#include <plugin.h>
#include "../cdlg_mgr/common_dialog_mgr.h"
#include "../cdlg_main/common_dialog_main.h"

#define POCKETSTATION_DIALOG_ERROR_NO_WORK_MEMORY	(-2146399358)	/* 0x80108B82 */
#define POCKETSTATION_DIALOG_STATE_RUNNING		1
#define POCKETSTATION_DIALOG_STATE_RESUME		7

struct PocketStationCorrespondentInfo {
	SceUInt32 id;
	char name[20];
};

struct PocketStationMenuParam {
	SceUInt32 openMode;
	SceUInt32 unusedModeFlag;
	const wchar_t *gameTitle;
	SceInt32 errorCode;
	SceUInt32 resumeFlag;
	SceUInt32 screenshotState;
	const char *disconnectedPeerName;
	SceUInt8 hasCorrespondent;
	SceUInt8 hasCorrespondentPad[3];
	const wchar_t *gameId;
	SceUInt32 canChangeBg;
	SceUInt32 unusedBgFlag;
	SceUInt32 screenMode;
	SceUInt32 selectedAction;
	SceInt32 (*cbSaveScreenshot)(SceInt32 (*onDone)(SceInt32));
	void *(*cbGetBgBuffer)(void);
	SceInt32 (*cbBgModeChanged)(void);
	SceInt32 (*cbGetCorrespondentList)(PocketStationCorrespondentInfo *outList, SceInt32 *outCount);
	SceInt32 (*cbCorrespondentOp)(SceInt32 op, SceInt32 id);
	SceInt32 (*cbGetConnectStatus)(SceInt32 id);
	SceInt32 (*cbGetPeerInfo)(PocketStationCorrespondentInfo *outInfo);
	SceInt32 (*cbGetCurrentCorrespondent)(PocketStationCorrespondentInfo *outInfo);
	SceInt32 (*cbSetPeerDisconnectNotifier)(SceInt32 (*cb)(void));
	SceInt32 (*cbSetDisconnectNotifier)(SceInt32 (*cb)(void));
	SceInt32 (*cbCanConnect)(SceInt32 id);
};

typedef char PocketStationMenuParamSizeCheck[sizeof(PocketStationMenuParam) == 96 ? 1 : -1];

struct PocketStationDialogParam {
	SceUInt32 sdkVersion;
	SceCommonDialogParam commonParam;
	PocketStationMenuParam menuParam;
};

struct PocketStationDialogResult {
	SceInt32 result;
	SceUInt32 screenMode;
	SceUInt32 selectedAction;
};

struct CommonDialogPocketStationParam {
	SceInt32 abortRequested;
	SceInt32 abortResult;
	SceInt32 state;
	PocketStationDialogParam param;
	PocketStationDialogResult result;
	char apiName[64];
};

typedef char PocketStationDialogParamSizeCheck[sizeof(PocketStationDialogParam) == 176 ? 1 : -1];
typedef char CommonDialogPocketStationParamSizeCheck[sizeof(CommonDialogPocketStationParam) == 264 ? 1 : -1];

typedef void (*PocketStationCloseCallback)(SceInt32 result);

extern paf::Plugin *g_pocketStationPlugin;

#endif /* POCKETSTATION_DIALOG_PLUGIN_H */
