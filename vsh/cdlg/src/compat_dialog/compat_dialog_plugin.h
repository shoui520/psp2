/*
 * SceCompatDialogPlugin (vs0:sys/external/libcdlg_compat.suprx):
 * CommonDialog work-memory protocol, settings/config structs, and plugin entry.
 */
#ifndef COMPAT_DIALOG_PLUGIN_H
#define COMPAT_DIALOG_PLUGIN_H

#include <scetypes.h>
#include <common_dialog.h>
#include <plugin.h>
#include "../cdlg_mgr/common_dialog_mgr.h"
#include "../cdlg_main/common_dialog_main.h"

#define COMPAT_DIALOG_ERROR_NO_WORK_MEMORY	(-2146412414)	/* 0x80105882 */
#define COMPAT_DIALOG_ERROR_ALREADY_OPEN	(-2146412542)	/* 0x80105802 */
#define COMPAT_DIALOG_STATE_RUNNING		1
#define COMPAT_DIALOG_STATE_RESUME		7

/* Mutable 64-byte settings block passed in CompatDialogParam and returned in CompatDialogResult */
struct CompatSettings {
	SceUInt8 bilinearFilter;	/* +0x00 (0x8105EB34) */
	SceUInt8 colorSpace;		/* +0x01 (0x8105EB35) */
	SceUInt8 rightStickAssign;	/* +0x02 (0x8105EB36) */
	SceUInt8 camera;		/* +0x03 (0x8105EB37) */
	SceUInt8 discNumber;		/* +0x04 (0x8105EB38) 1..5 */
	SceUInt8 discAction;		/* +0x05 (0x8105EB39) 1=switch, 2=reset */
	SceUInt8 discChangeDisabled;	/* +0x06 (0x8105EB3A) 1=blocked (PocketStation) */
	SceUInt8 controllerMode;	/* +0x07 (0x8105EB3B) low 7b=0:Digital/1:Analog, 0x80=locked */
	SceUInt8 controllerPort;	/* +0x08 (0x8105EB3C) 0=Controller 1, 1=Controller 2 */
	SceUInt8 screenMode;		/* +0x09 (0x8105EB3D) 0..4 (4=custom) */
	SceUInt8 volume;		/* +0x0A (0x8105EB3E) 2=High, 1=Normal, 0=Low */
	SceUInt8 discLoadSpeed;		/* +0x0B (0x8105EB3F) 1=Fast, 0=Normal */
	SceUInt8 leftStickAssign;	/* +0x0C (0x8105EB40) 0=D-Pad, 1=Left Stick */
	SceUInt8 touchTopLeft;		/* +0x0D (0x8105EB41) */
	SceUInt8 touchTopRight;		/* +0x0E (0x8105EB42) */
	SceUInt8 touchBottomLeft;	/* +0x0F (0x8105EB43) */
	SceUInt8 touchBottomRight;	/* +0x10 (0x8105EB44) */
	SceUInt8 screenshotState;	/* +0x11 (0x8105EB45) 0=ok, 1=disabled, 2=hidden */
	SceUInt8 mcDisabled;		/* +0x12 (0x8105EB46) 1=disabled */
	SceUInt8 discBlockMsgType;	/* +0x13 (0x8105EB47) 0/1 selects disc-change notice msg */
	SceUInt8 buttonAssignCustom;	/* +0x14 (0x8105EB48) 0=Standard, 1=Custom */
	SceUInt8 backTouchTopLeft;	/* +0x15 (0x8105EB49) */
	SceUInt8 backTouchTopRight;	/* +0x16 (0x8105EB4A) */
	SceUInt8 backTouchBottomLeft;	/* +0x17 (0x8105EB4B) */
	SceUInt8 backTouchBottomRight;	/* +0x18 (0x8105EB4C) */
	SceUInt8 pspOptionFlag;		/* +0x19 (0x8105EB4D) */
	SceUInt8 alignGap[2];		/* +0x1A..0x1B */
	SceUInt8 pspCameraAvailable;	/* +0x1C (0x8105EB50) */
	SceUInt8 customButtons[24];	/* +0x1D..0x34 (0x8105EB51..0x8105EB68) 18 active */
	SceUInt8 dialogConfirmResult;	/* +0x35 (0x8105EB69) */
	SceUInt8 dialogNoticeAck;	/* +0x36 (0x8105EB6A) */
	SceUInt8 dialogAlign;		/* +0x37 */
	SceInt32 customScreenSize;	/* +0x38 (0x8105EB6C) hi16=w-640, lo16=h-480 */
	SceInt32 customScreenPos;	/* +0x3C (0x8105EB70) hi16=x, lo16=y */
};

typedef char CompatSettingsSizeCheck[sizeof(CompatSettings) == 64 ? 1 : -1];

/* QA / SVN version strings & title ID block (28B at param + 144) */
struct CompatQaInfo {
	const char *svnCorePath;	/* +0x00 (0x8105EB74) */
	const char *svnCoreRev;		/* +0x04 (0x8105EB78) */
	const char *svnVshPath;		/* +0x08 (0x8105EB7C) */
	const char *svnVshRev;		/* +0x0C (0x8105EB80) */
	const char *titleId;		/* +0x10 (0x8105EB84) */
	const char *svnExtraPath;	/* +0x14 (0x8105EB88) */
	const char *svnExtraRev;	/* +0x18 (0x8105EB8C) */
};

typedef char CompatQaInfoSizeCheck[sizeof(CompatQaInfo) == 28 ? 1 : -1];

/* PocketStation status structure filled by cbPocsGetInfo */
struct PocketStationInfo {
	SceUInt8 isInstalled;		/* +0 */
	SceUInt8 isEnabled;		/* +1 */
	SceUInt8 slotIndex;		/* +2 */
	SceUInt8 hasData;		/* +3 */
	SceUInt32 reserved;		/* +4 */
};

typedef char PocketStationInfoSizeCheck[sizeof(PocketStationInfo) == 8 ? 1 : -1];

/* Runtime mode & host callbacks block (68B at param + 172) */
struct CompatRuntimeConfig {
	SceUInt8 mode;			/* +0x00 (0x8105EB90) 0=PSP, 1=PS1, 2..8=dialogs */
	SceUInt8 subMode;		/* +0x01 (0x8105EB91) */
	SceUInt8 discCount;		/* +0x02 (0x8105EB92) */
	SceUInt8 modeAlign;		/* +0x03 */
	SceUInt32 runtimeFlags;		/* +0x04 (0x8105EB94) */
	const wchar_t *ps1Title;	/* +0x08 (0x8105EB98) */
	SceInt32 errorCode;		/* +0x0C (0x8105EB9C) */
	SceInt32 (*cbSaveScreenShot)(SceInt32 mode, void *arg);	/* +0x10 (0x8105EBA0) */
	void *(*cbGetFrameBuffer)(SceInt32 *outHeight);		/* +0x14 (0x8105EBA4) */
	SceInt32 (*cbSetScreenMode)(SceInt32 mode, SceInt32 filter,
				    SceInt32 *outX, SceInt32 *outY);	/* +0x18 (0x8105EBA8) */
	SceInt32 (*cbMcGetGameCount)(void);				/* +0x1C (0x8105EBAC) */
	SceInt32 (*cbMcGetGameInfo)(SceInt32 idx, char *id,
				    char *title, SceInt32 *flag);	/* +0x20 (0x8105EBB0) */
	SceInt32 (*cbMcOpenSlot)(const char *id, SceInt32 flag);	/* +0x24 (0x8105EBB4) */
	SceInt32 (*cbMcReadBlocks)(SceInt32 mode, void *outBlocks);	/* +0x28 (0x8105EBB8) */
	SceInt32 (*cbMcImportSlot)(SceInt32 slot, const char *id);	/* +0x2C (0x8105EBBC) */
	SceInt32 (*cbMcCopyBlock)(SceInt32 slot, const char *blockName);/* +0x30 (0x8105EBC0) */
	SceInt32 (*cbMcDeleteBlock)(SceInt32 slot, const char *blockName);/* +0x34 (0x8105EBC4) */
	SceInt32 (*cbPocsGetInfo)(PocketStationInfo *outInfo);		/* +0x38 (0x8105EBC8) */
	SceInt32 (*cbPocsLaunch)(void);					/* +0x3C (0x8105EBCC) */
	SceInt32 (*cbPocsSetDispMode)(SceBool enable);			/* +0x40 (0x8105EBD0) */
};

typedef char CompatRuntimeConfigSizeCheck[sizeof(CompatRuntimeConfig) == 68 ? 1 : -1];

struct CompatDialogParam {
	SceUInt32 sdkVersion;		/* +0x00 */
	SceCommonDialogParam commonParam;/* +0x04 (76B) */
	CompatSettings settings;	/* +0x50 (64B) */
	CompatQaInfo qaInfo;		/* +0x90 (28B) */
	CompatRuntimeConfig config;	/* +0xAC (68B) */
	SceUInt8 reserved[32];		/* +0xF0 (32B) */
};

struct CompatDialogResult {
	SceInt32 result;		/* +0x00 */
	CompatSettings settings;	/* +0x04 (64B) */
	SceUInt8 reserved[32];		/* +0x44 (32B) */
};

struct CommonDialogCompatParam {
	SceInt32 abortRequested;	/* +0x000 */
	SceInt32 abortResult;		/* +0x004 */
	SceInt32 state;			/* +0x008 */
	CompatDialogParam param;	/* +0x00C (272B) */
	CompatDialogResult result;	/* +0x11C (100B) */
	char apiName[64];		/* +0x180 (64B) */
};

typedef char CompatDialogParamSizeCheck[sizeof(CompatDialogParam) == 272 ? 1 : -1];
typedef char CompatDialogResultSizeCheck[sizeof(CompatDialogResult) == 100 ? 1 : -1];
typedef char CommonDialogCompatParamSizeCheck[sizeof(CommonDialogCompatParam) == 448 ? 1 : -1];

typedef void (*CompatDialogDoneCallback)(SceInt32 result, const CompatSettings *outSettings);

extern paf::Plugin *g_compatPlugin;

#endif /* COMPAT_DIALOG_PLUGIN_H */
