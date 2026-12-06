#pragma once

#include <stddef.h>
#include <scetypes.h>
#include <stdint.h>
#include <appmgr/appmgr_launch.h>
#include <appmgr/appmgr_notification.h>

#ifdef __cplusplus
extern "C" {
#endif

/* SceAppMgr's error codes beyond the SDK's (appmgr.h): error_table.csv, henkaku wiki, vitasdk */
#define SCE_APPMGR_ERROR_INVALID_PARAM_SFO	0x80800015
#define SCE_APPMGR_ERROR_PARAM			0x80802002
#define SCE_APP_MGR_ERROR_PERMISSION		(-2139086820)	/* 0x8080201c (error_table.csv) */
#define SCE_APPMGR_ERROR_NOEXEC			0x8080201F	/* the caller may not do this */

/* SceAppMgr's errors no SDK header names (SceAppUtilExt translates them, SQLite's work
 * directory mount accepts ALREADY_MOUNTED) */
#define APPMGR_ERROR_INVALID_ARGUMENT		(-2139095039)	/* 0x80800001 */
#define APPMGR_ERROR_NOT_MOUNTED		(-2139095038)	/* 0x80800002 */
#define APPMGR_ERROR_ALREADY_MOUNTED		(-2139095037)	/* 0x80800003 */
#define APPMGR_ERROR_LICENSE_NOT_FOUND		(-2139095036)	/* 0x80800004 */
#define APPMGR_ERROR_KEYSTONE_READ		(-2139095035)	/* 0x80800005 */
#define APPMGR_ERROR_PASSCODE_MISMATCH		(-2139095034)	/* 0x80800006: a save data add-mount passcode that does not match */
#define APPMGR_ERROR_INVALID_PATH		(-2139095033)	/* 0x80800007 */
#define APPMGR_ERROR_NO_PERMISSION		(-2139095031)	/* 0x80800009 */
#define APPMGR_ERROR_PATH_TOO_LONG		(-2139095030)	/* 0x8080000a */
#define APPMGR_ERROR_INVALID_TITLE_ID		(-2139095029)	/* 0x8080000b */
#define APPMGR_ERROR_INVALID_DRIVE		(-2139095028)	/* 0x8080000c */
#define APPMGR_ERROR_CONTENT_NOT_FOUND		(-2139095027)	/* 0x8080000d */
#define APPMGR_ERROR_UNSUPPORTED_DEVICE		(-2139095026)	/* 0x8080000e */
#define APPMGR_ERROR_INVALID_PATCH_PATH		(-2139095025)	/* 0x8080000f */
#define APPMGR_ERROR_INVALID_LICENSE		(-2139095024)	/* 0x80800010 */
#define APPMGR_ERROR_LICENSE_EXPIRED		(-2139095023)	/* 0x80800011 */
#define APPMGR_ERROR_APP_NOT_FOUND		(-2139095022)	/* 0x80800012 */
#define APPMGR_ERROR_SAFEMEMORY_NOT_FOUND	(-2139095021)	/* 0x80800013 */
#define APPMGR_ERROR_SAFEMEMORY_IO		(-2139095020)	/* 0x80800014 */
#define APPMGR_ERROR_NO_SPACE			(-2139095018)	/* 0x80800016 */
#define APPMGR_ERROR_MOUNT_CONFLICT		(-2139095017)	/* 0x80800017 */
#define APPMGR_ERROR_LICENSE_NOT_STARTED	(-2139095016)	/* 0x80800018 */
#define APPMGR_ERROR_SAVEDATA_NO_SPACE		(-2139095015)	/* 0x80800019 */
#define APPMGR_ERROR_INVALID_SELF		(-2139095014)	/* 0x8080001a */
#define APPMGR_ERROR_SELF_READ			(-2139095013)	/* 0x8080001b */
#define APPMGR_ERROR_SELF_CONTROL_FLAG		(-2139095012)	/* 0x8080001c */
#define APPMGR_ERROR_NO_PACKAGE_LICENSE		(-2139095011)	/* 0x8080001d */
#define APPMGR_ERROR_TOO_MANY_MOUNTS		(-2139095010)	/* 0x8080001e */
#define APPMGR_ERROR_BUFFER_TOO_SMALL		(-2139095009)	/* 0x8080001f */
#define APPMGR_ERROR_MAPFILE_OPEN		(-2139095008)	/* 0x80800020 */
#define APPMGR_ERROR_MAPFILE_PARSE		(-2139095007)	/* 0x80800021 */
#define APPMGR_ERROR_INVALID_LAUNCH_DIR		(-2139095006)	/* 0x80800022 */
#define APPMGR_ERROR_MAPFILE_OVERLAY		(-2139095005)	/* 0x80800023 */
#define APPMGR_ERROR_SFO_INVALID_PARAM		(-2139094991)	/* 0x80800031 */
#define APPMGR_ERROR_SFO_NO_MEMORY		(-2139094990)	/* 0x80800032 */
#define APPMGR_ERROR_SFO_READ			(-2139094989)	/* 0x80800033 */
#define APPMGR_ERROR_SFO_INVALID_DATA		(-2139094988)	/* 0x80800034 */
#define APPMGR_ERROR_MOUNT_POINT_MISMATCH	(-2139094976)	/* 0x80800040 */
#define APPMGR_ERROR_INSTALL_PERIOD_BUSY	(-2139094975)	/* 0x80800041 */
#define APPMGR_ERROR_INSTALL_PERIOD_INACTIVE	(-2139094974)	/* 0x80800042 */
#define APPMGR_ERROR_SEALEDKEY_READ		(-2139094973)	/* 0x80800043 */
#define APPMGR_ERROR_DEBUG_SETTING_RANGE	(-2139094972)	/* 0x80800044 */
#define APPMGR_ERROR_DIR_ALREADY_EXISTS		(-2139094971)	/* 0x80800045 */
#define APPMGR_ERROR_LOOPBACK_BUSY		(-2139094970)	/* 0x80800046 */
#define APPMGR_ERROR_MOUNT_LIMIT_OVER		(-2139094968)	/* 0x80800048 */
#define APPMGR_ERROR_SAFEMEMORY_INIT_FAILED	(-2139094967)	/* 0x80800049 */
#define APPMGR_ERROR_SAFEMEMORY_INITIALIZED	(-2139094966)	/* 0x8080004a: the safe memory is already set up */
#define APPMGR_ERROR_FAKE_SAVEDATA_WRITE	(-2139094965)	/* 0x8080004b */
#define APPMGR_ERROR_NON_PFS_UX0		(-2139094964)	/* 0x8080004c */
#define APPMGR_ERROR_PSP_SAVEDATA_MAC		(-2139094944)	/* 0x80800060 */
#define APPMGR_ERROR_PSP_SAVEDATA_NOT_FOUND	(-2139094943)	/* 0x80800061 */
#define APPMGR_ERROR_PSP_SAVEDATA_TYPE		(-2139094942)	/* 0x80800062 */
#define APPMGR_ERROR_PSP_SAVEDATA_BUFFER_SIZE	(-2139094941)	/* 0x80800063 */
#define APPMGR_ERROR_PSP_SAVEDATA_BROKEN	(-2139094940)	/* 0x80800064 */
#define APPMGR_ERROR_PSP_SAVEDATA_READ		(-2139094939)	/* 0x80800065 */
#define APPMGR_ERROR_PSP_SAVEDATA_FILE_SIZE	(-2139094938)	/* 0x80800066 */
#define APPMGR_ERROR_PSP_SAVEDATA_HASH		(-2139094937)	/* 0x80800067 */
#define APPMGR_ERROR_CLOUDDATA_NO_ACCOUNT	(-2139094912)	/* 0x80800080 */
#define APPMGR_ERROR_CLOUDDATA_DIGEST		(-2139094911)	/* 0x80800081 */
#define APPMGR_ERROR_CLOUDDATA_SIGN		(-2139094910)	/* 0x80800082 */
#define APPMGR_ERROR_CLOUDDATA_SIGNATURE	(-2139094909)	/* 0x80800083 */
#define APPMGR_ERROR_CLOUDDATA_ACCOUNT_MISMATCH	(-2139094908)	/* 0x80800084 */
#define APPMGR_ERROR_MCID_INVALID		(-2139094907)	/* 0x80800085 */
#define APPMGR_ERROR_MCID_SIZE			(-2139094906)	/* 0x80800086 */
#define APPMGR_ERROR_MCID_OPEN			(-2139094905)	/* 0x80800087 */
#define APPMGR_ERROR_MCID_READ			(-2139094904)	/* 0x80800088 */
#define APPMGR_ERROR_MCID_WRITE			(-2139094903)	/* 0x80800089 */
#define APPMGR_ERROR_BACKUP_LIST_READ		(-2139094902)	/* 0x8080008a */
#define APPMGR_ERROR_BACKUP_LIST_WRITE		(-2139094901)	/* 0x8080008b */
#define APPMGR_ERROR_BACKUP_LIST_FULL		(-2139094900)	/* 0x8080008c */
#define APPMGR_ERROR_REMOVE_TREE_CANCELLED	(-2139094879)	/* 0x808000a1 */
#define APPMGR_ERROR_REMOVE_TREE_PATH_TOO_LONG	(-2139094878)	/* 0x808000a2 */
#define APPMGR_ERROR_REMOVE_TREE_DEPTH		(-2139094877)	/* 0x808000a3 */
#define APPMGR_ERROR_TEMP_COPY_FAILED		(-2139094876)	/* 0x808000a4 */
#define APPMGR_ERROR_OUT_OF_RANGE		(-2139090944)	/* 0x80801000: an offset or size past the buffer */
#define APPMGR_ERROR_INVALID_BUFFER		(-2139090943)	/* 0x80801001: no buffer, or one too large */
#define APPMGR_ERROR_PROCESS_NOT_FOUND		(-2139090942)	/* 0x80801002 */
#define APPMGR_ERROR_DIR_NOT_FOUND		(-2139090939)	/* 0x80801005 */
#define APPMGR_ERROR_NO_MEMORY			(-2139090938)	/* 0x80801006 */
#define APPMGR_ERROR_APPDATA_ALREADY_MOUNTED	(-2139090880)	/* 0x80801040 */
#define APPMGR_ERROR_APPDATA_NOT_MOUNTED	(-2139090879)	/* 0x80801041 */
#define APPMGR_ERROR_UNKNOWN_APP_PARAM		(-2139090878)	/* 0x80801042 */
#define APPMGR_ERROR_SAVEDATA_ALREADY_MOUNTED	(-2139090816)	/* 0x80801080 */
#define APPMGR_ERROR_SAVEDATA_NOT_MOUNTED	(-2139090815)	/* 0x80801081 */
#define APPMGR_ERROR_SAVEDATA_SLOT_OUT_OF_RANGE	(-2139090812)	/* 0x80801084 */
#define APPMGR_ERROR_SAVEDATA_SLOT_COUNT_MISMATCH (-2139090811)	/* 0x80801085 */
#define APPMGR_ERROR_SAVEDATA_SLOT_CORRUPT	(-2139090810)	/* 0x80801086 */
#define APPMGR_ERROR_SAVEDATA_SLOT_FILE		(-2139090809)	/* 0x80801087: the slot file cannot be opened */
#define APPMGR_ERROR_SAVEDATA_SLOT_READ		(-2139090808)	/* 0x80801088 */
#define APPMGR_ERROR_SAVEDATA_SLOT_WRITE	(-2139090807)	/* 0x80801089 */
#define APPMGR_ERROR_SAVEDATA_SLOT_EXISTS	(-2139090806)	/* 0x8080108a */
#define APPMGR_ERROR_SAVEDATA_SLOT_NOT_FOUND	(-2139090805)	/* 0x8080108b */
#define APPMGR_ERROR_SAVEDATA_NO_SPACE_QUOTA	(-2139090804)	/* 0x8080108c */
#define APPMGR_ERROR_SAVEDATA_NO_SPACE_FS	(-2139090803)	/* 0x8080108d */
#define APPMGR_ERROR_SAVEDATA_PARAMETER		(-2139090802)	/* 0x8080108e */
#define APPMGR_ERROR_SAVEDATA_IO		(-2139090801)	/* 0x8080108f */
#define APPMGR_ERROR_SAVEDATA_SLOT_NOT_OPEN	(-2139090800)	/* 0x80801090 */
#define APPMGR_ERROR_SAVEDATA_SLOT_BUSY		(-2139090799)	/* 0x80801091 */
#define APPMGR_ERROR_SDUT_HEADER		(-2139090798)	/* 0x80801092 */
#define APPMGR_ERROR_SDUT_READ			(-2139090797)	/* 0x80801093 */
#define APPMGR_ERROR_SDUT_NOT_FOUND		(-2139090796)	/* 0x80801094 */
#define APPMGR_ERROR_SDUS_HEADER		(-2139090795)	/* 0x80801095 */
#define APPMGR_ERROR_SDUS_FULL			(-2139090794)	/* 0x80801096 */
#define APPMGR_ERROR_SDUS_READ			(-2139090793)	/* 0x80801097 */
#define APPMGR_ERROR_SDUS_EXISTS		(-2139090792)	/* 0x80801098 */
#define APPMGR_ERROR_SDUS_WRITE			(-2139090791)	/* 0x80801099 */
#define APPMGR_ERROR_PHOTO_ALREADY_MOUNTED	(-2139090752)	/* 0x808010c0 */
#define APPMGR_ERROR_PHOTO_NOT_MOUNTED		(-2139090751)	/* 0x808010c1 */
#define APPMGR_ERROR_SAFEMEMORY_NOT_INITIALIZED	(-2139090720)	/* 0x808010e0 */
#define APPMGR_ERROR_SYSDATA_READ		(-2139090704)	/* 0x808010f0 */
#define APPMGR_ERROR_SYSDATA_SIZE		(-2139090703)	/* 0x808010f1 */
#define APPMGR_ERROR_PLAYREADY_HEADER		(-2139090702)	/* 0x808010f2 */
#define APPMGR_ERROR_PLAYREADY_NO_DATA		(-2139090701)	/* 0x808010f3 */
#define APPMGR_ERROR_PLAYREADY_WRITE		(-2139090700)	/* 0x808010f4 */
#define APPMGR_ERROR_MARLIN_IPTV_DIRTY		(-2139090699)	/* 0x808010f5 */
#define APPMGR_ERROR_INVALID_SIZE		(-2139086847)	/* 0x80802001 */
#define APPMGR_ERROR_NOT_FOUND			(-2139086830)	/* 0x80802012 */
#define APPMGR_ERROR_QUEUE_FULL			(-2139086828)	/* 0x80802014 */
#define APPMGR_ERROR_QUEUE_EMPTY		(-2139086827)	/* 0x80802015 */
#define APPMGR_ERROR_MINI_APP_LIMIT		(-2139086824)	/* 0x80802018 */
#define APPMGR_ERROR_GAME_RUNNING		(-2139086823)	/* 0x80802019 */
#define APPMGR_ERROR_PARAM_CANCELLED		(-2139086821)	/* 0x8080201b */
#define APPMGR_ERROR_NO_EVENT			(-2139086816)	/* 0x80802020 */
#define APPMGR_ERROR_DEBUGGER_EVENT_TIMEOUT	(-2139086815)	/* 0x80802021 */
#define APPMGR_ERROR_SHELL_RUNNING		(-2139086814)	/* 0x80802022 */
#define APPMGR_ERROR_QUEUE_TIMEOUT		(-2139086812)	/* 0x80802024 */
#define APPMGR_ERROR_DEBUGGER_SUSPENDED		(-2139086811)	/* 0x80802025 */
#define APPMGR_ERROR_LAUNCH_LIMIT		(-2139086810)	/* 0x80802026 */
#define APPMGR_ERROR_BOOT_INCOMPLETE		(-2139086809)	/* 0x80802027 */
#define APPMGR_ERROR_NO_COREDUMP		(-2139086808)	/* 0x80802028 */
#define APPMGR_ERROR_INVALID_FRAMEBUF_DIM	(-2139086807)	/* 0x80802029 */
#define APPMGR_ERROR_MINI_APP_CONFLICT		(-2139086806)	/* 0x8080202a */
#define APPMGR_ERROR_ALREADY_ACTIVE		(-2139082751)	/* 0x80803001 */
#define APPMGR_ERROR_MINI_APP_UNSTOPPABLE	(-2139082750)	/* 0x80803002 */

int _sceAppMgrAcquireSoundOutExclusive3(int priority, SceUInt32 displayEnabled, SceUInt32 displayMode, const void *userArguments);
int _sceAppMgrAppParamGetInt(int pid, int param, int *value);
int _sceAppMgrGetAppMgrState(void *appMgrState);
int _sceAppMgrGetAppParam2(void *appParam);
int _sceAppMgrGetCurrentBgmState2(void *bgmState);
int _sceAppMgrGetFgAppInfo(void *appInfo);
int _sceAppMgrGetRawPathOfApp0ByAppIdForShell(int appId, char *path);
int _sceAppMgrGetRawPathOfApp0ByPidForShell(SceUID pid, char *path);
int _sceAppMgrGetRecommendedScreenOrientation(int *orientation);
int _sceAppMgrGetStatusByAppId(int appId, void *appStatus);
int _sceAppMgrGetStatusById(SceUID id, void *appStatus);
int _sceAppMgrGetVs0UserDataDrive(char *mountPoint);
int _sceAppMgrGetVs0UserModuleDrive(char *mountPoint);
int _sceAppMgrIsCameraActive(int appId, int *active);
int _sceAppMgrReceiveEvent(void *appEvent);
int _sceAppMgrReceiveEventNum(int *eventNum);
int _sceAppMgrSetNetworkDisconnectionWarningDialogState(SceBool enable, const void *userOptParam);
int _sceAppMgrSetPowerSaveMode(int mode, int suspendBackgroundApps);
int _sceAppMgrSetRecommendedScreenOrientationForShell(int orientation);
int _sceAppMgrSetShellScreenOrientation(int orientation);
int _sceAppMgrSetSystemDataFile(SceUInt32 location, const void *userData, SceSize dataSize);
int _sceAppMgrSystemParamDateTimeGetConf(void *conf);
int _sceAppMgrSystemParamGetInt(int parameter, int *value);
int appmgrAcquireBgmPortForMusicPlayerSyscall(void);
int appmgrAcquireBgmPortSyscall(void);
int appmgrAcquireBgmPortWithPrioritySyscall(int priority);
int appmgrAcquireBtrmSyscall(void);
int appmgrDeclareSystemChatAppSyscall(void);
int appmgrEnableCoredumpForTestSyscall(void);
int appmgrEnableDuckingOnSystemChatSyscall(int enabled, SceUInt32 volume);
int appmgrEnablePrioritizingSystemChatSyscall(int enabled);
int appmgrFinishCoredumpForShellSyscall(void);
int appmgrReleaseBgmPortSyscall(void);
int appmgrReleaseBtrmSyscall(void);
int appmgrSetBgmSubPriorityForSystemChatSyscall(int enabled);
int appmgrSetBgmSubPrioritySyscall(int enabled, int priority);
int appmgrSetDisplayMergeConfSyscall(SceUInt32 setting, SceUInt32 alpha);
int sceAppMgrAcidDirSet(const char *mountPoint, const char *dir);
int sceAppMgrAcquireBgmPort(void);
int sceAppMgrAcquireBgmPortForMusicPlayer(void);
int sceAppMgrAcquireBgmPortWithPriority(int priority);
int sceAppMgrAcquireBtrm(void);
int sceAppMgrAcquireSoundOutExclusive(int priority, SceUInt32 displayEnabled, SceUInt32 displayMode);
int sceAppMgrAcquireSoundOutExclusive2(int priority, SceUInt32 displayEnabled, SceUInt32 displayMode, int displayRequest);
int sceAppMgrDeclareShellProcess2(const char *titleId);
int sceAppMgrDeclareSystemChatApp(void);
int sceAppMgrDump(void);
int sceAppMgrEnableDuckingOnSystemChat(int enabled, SceUInt32 volume);
int sceAppMgrEnablePrioritizingSystemChat(int enabled);
int sceAppMgrGetAppIdByAppId(int appId);
/* SceAppMgrUser's (driver_us); the kernel's function of the same name is appmgr's mount.c */
#if !defined(PSP2_KERNEL)
int sceAppMgrGetRawPath(const char *path, char *out, int outSize);
int sceAppMgrGetMediaTypeFromDrive(const char *drive, int *mediaType);
int sceAppMgrSaveDataGetCachedRequiredSizeKiB(void);
#endif
int sceAppMgrNotifyLiveBoardModeForShell(int appId, int mode);
int sceAppMgrReceiveShellEventNum(void);
int sceAppMgrReleaseBgmPort(void);
int sceAppMgrReleaseBtrm(void);
int sceAppMgrReleaseSoundOutExclusive(void);
int sceAppMgrReleaseSoundOutExclusive2(void);
int sceAppMgrReleaseSoundOutExclusive3(void);
int sceAppMgrRestoreDisplaySettingForShell(void);
int sceAppMgrSendLiveBoardMode(int mode);
int sceAppMgrSetBgmSubPriority(int enabled, int priority);
int sceAppMgrSetBgmSubPriorityForSystemChat(int enabled);
int sceAppMgrSetDisplayMergeConf(SceUInt32 setting, SceUInt32 alpha);
int sceAppMgrSetSystemImposeState(int state);
int sceAppMgrSetSystemImposeState2(int state);

struct SceKernelProcessOpt;

/*
 * SceAppMgrForDriver's debugger launch (deci4p loadp): opt goes on to process creation, its
 * flags limited to those a debugger may give.
 */
SceUID sceAppMgrLaunchAppForDebugger(const char *path, const char *args, SceSize argSize,
				     SceUInt32 processCreateFlags,
				     const struct SceKernelProcessOpt *opt,
				     const AppmgrLaunchOptions *options);
int sceAppMgrKillAppForDebugger(SceUID pid);
int sceAppMgrKillAppByNameForDebugger(const char *titleId);
int sceAppMgrGetPidByNameForDebugger(const char *titleId, SceUID *pid);
int sceAppMgrGetAppIdByNameForDebugger(const char *titleId, int *appId);

/* What sceAppMgrGetCurrentBgmState2 copies out: the BGM port's owner. */
typedef struct AppmgrCurrentBgmState {
	SceUID bgmOutPortOwner;
	int priority;
	int subPriority;
	int appId;			/* -1 when nobody owns the port */
	SceUInt32 reserved[4];
} AppmgrCurrentBgmState;

_Static_assert(sizeof(AppmgrCurrentBgmState) == 32, "current BGM state");

/* the BGM port's owner (appmgr's appmgr_device.c; SceAppMgrUser's, for the shell) */
int sceAppMgrGetCurrentBgmState2(AppmgrCurrentBgmState *state);

/* a boot parameter: SceAppMgrForDriver_D2541B4A clears the attribute and version (the words
 * of the SDK's SceAppUtilBootParam) behind the size */
typedef struct AppmgrBootParam {
	SceSize size;
	SceUInt32 attribute;
	SceUInt32 appVersion;
	SceUInt8 reserved[32];			/* SceAppUtil's record runs to 44 bytes */
} AppmgrBootParam;

/* vitasdk: ksceAppMgrGetBootParam */
int SceAppMgrForDriver_D2541B4A(SceUInt32 request, AppmgrBootParam *bootParam);

struct AppmgrLaunchAppOption;
int sceAppMgrLaunchAppForTest2(const char *appPath, const char *name, SceUInt32 budgetSize,
		const char *param, SceUInt32 processAttr, int startByUpdater,
		const char *const *argv, const struct AppmgrLaunchAppOption *option);

/* the status SceAppMgrForDriver_DC13160A reports of a process's application */
typedef struct AppmgrInfobarState {
	unsigned char visibility;
	unsigned char color;
	unsigned char transparency;
	unsigned char reserved;
} AppmgrInfobarState;

typedef struct SceAppMgrAppStatus {
	SceUID launchSourceProcessId;
	SceUInt32 launchMode;
	SceUInt32 protectionMode;
	char appName[32];
	SceUInt32 paramDeliveryHandled;
	int appId;
	SceUID processId;
	SceBool activated;
	SceBool processRunRequested;
	SceUInt32 networkDisconnectionWarningDialogEnabled;
	int launchSourceAppId;
	AppmgrInfobarState infobar;
	SceUInt32 launchArgumentMarker;
	char bgmProxyAppName[32];
	unsigned char launchOrigin;
	unsigned char budgetType;
	SceUInt32 processAttr;
	int systemOrientation;
	SceUInt32 recommendedOrientationActivated;
} SceAppMgrAppStatus;

_Static_assert(sizeof(SceAppMgrAppStatus) == 128 &&
	       offsetof(SceAppMgrAppStatus, appName) == 12 &&
	       offsetof(SceAppMgrAppStatus, appId) == 48 &&
	       offsetof(SceAppMgrAppStatus, infobar) == 72 &&
	       offsetof(SceAppMgrAppStatus, bgmProxyAppName) == 80 &&
	       offsetof(SceAppMgrAppStatus, launchOrigin) == 112 &&
	       offsetof(SceAppMgrAppStatus, budgetType) == 113 &&
	       offsetof(SceAppMgrAppStatus, processAttr) == 116 &&
	       offsetof(SceAppMgrAppStatus, recommendedOrientationActivated) == 124,
	       "application status output");

/* The launcher's options (sceAppMgrLaunchAppByName2ndStage): the status and the parameter
 * delivery result are copied out to its user pointers */
typedef struct AppmgrLaunchAppOption {
	SceSize size;
	SceUInt32 flags;
	char appName[32];			/* taken when flags has 0x100000 */
	SceAppMgrAppStatus *status;
	SceUInt32 pycontSize;
	AppmgrInfobarState defaultInfobar;
	SceUInt32 launchArgumentMarker;
	char proxyAppName[32];
	SceUInt32 launchOrigin;
	SceUInt32 reserved;
	SceUInt32 *paramResult;			/* four words */
	SceUInt32 useCommonDialog;
	SceUInt32 enlargeGameMemorySize;	/* MiB, at most 109 */
	SceUInt32 reservedTail[5];		/* the system calls copy 128 bytes; SceShell clears them */
} AppmgrLaunchAppOption;

_Static_assert(sizeof(AppmgrLaunchAppOption) == 128 &&
	       offsetof(AppmgrLaunchAppOption, status) == 40 &&
	       offsetof(AppmgrLaunchAppOption, proxyAppName) == 56 &&
	       offsetof(AppmgrLaunchAppOption, paramResult) == 96, "launch option fields");

/* The option block of the launches by name (the system calls copy it in whole) */
typedef struct AppmgrLaunchAppByNameOption {
	SceSize size;
	SceUInt32 launchMode;
	SceUInt32 reserved;
	SceUID launchCallbackId;		/* the caller's own UIDs */
	SceUID paramCallbackId;
	int creatorAppId;			/* taken when launchMode has 0x840000 */
	SceUInt32 evictionThresholdClass;
	SceUInt32 resumeCreatorOnLaunchFailure;
	signed char reservedTail[32];		/* must be zero */
} AppmgrLaunchAppByNameOption;

_Static_assert(sizeof(AppmgrLaunchAppByNameOption) == 64 &&
	       offsetof(AppmgrLaunchAppByNameOption, launchCallbackId) == 12 &&
	       offsetof(AppmgrLaunchAppByNameOption, reservedTail) == 32,
	       "launch by name option fields");

/* SceAppMgrUser's (driver_us, whose appmgr.c defines them with untyped words) */
#if !defined(PSP2_KERNEL)
int sceAppMgrGetUserDirPath(int partitionId, char *path, SceSize size);
int sceAppMgrLaunchAppByName(int flags, const char *name, const char *param);
int sceAppMgrLaunchAppByName2(const char *name, const char *param,
			      const AppmgrLaunchAppByNameOption *option);
int sceAppMgrLaunchAppByPath4(const char *path, const char *name, SceUInt32 budgetSize,
			      const char *param, SceUInt32 processAttr,
			      const AppmgrLaunchAppOption *option);
int sceAppMgrGetStatusByAppId(int appId, void *status);
int sceAppMgrActivateApp(int appId);
int sceAppMgrGetBootParam(SceUID pid, AppmgrBootParam *bootParam);
/* the text the application was last sent (an app event), SCE_APPUTIL_APPEVENT_PARAM_MAXSIZE */
int sceAppMgrGetAppParam(char *param);
/* whether the application runs as a PS Now client (larger save data allowed) */
int sceAppMgrIsPsNowClient(void);

/* sceAppMgrSystemParamDateTimeGetConf's record: the date and time settings */
typedef struct SceAppMgrDateTimeConf {
	SceInt32 dateFormat;			/* SCE_SYSTEM_PARAM_DATE_FORMAT_* */
	SceInt32 timeFormat;			/* SCE_SYSTEM_PARAM_TIME_FORMAT_* */
	SceInt32 reserved;
	SceInt32 timeZone;			/* minutes from UTC */
	SceInt32 summertime;
} SceAppMgrDateTimeConf;

/* the system parameters SceAppMgr gives to system applications only, by their registry keys */
#define APPMGR_SYSTEM_PARAM_NP_COUNTRY			1	/* /CONFIG/NP/country */
#define APPMGR_SYSTEM_PARAM_IMPOSE_AUDIO_BALANCE	2	/* /CONFIG/MUSIC/MUSIC_APP/impose_audio_balance */
#define APPMGR_SYSTEM_PARAM_NP_ENV			3	/* /CONFIG/NP/env */
#define APPMGR_SYSTEM_PARAM_VOICE_PRIORITY		4	/* /CONFIG/SHELL/voice_priority */
#define APPMGR_SYSTEM_PARAM_HDMI_OUT_SCALING_RATIO	5	/* /CONFIG/DISPLAY/hdmi_out_scaling_ratio */
#define APPMGR_SYSTEM_PARAM_PSNOW_APP_CACHED_URL	6	/* /CONFIG/PSNOW/app_cached_url */

int sceAppMgrSystemParamDateTimeGetConf(SceAppMgrDateTimeConf *conf);
int sceAppMgrSystemParamGetInt(int parameter, int *value);
int sceAppMgrSystemParamGetString(int parameter, char *value, SceSize size);
#endif

/* not written in C yet: the prototypes are their callers' (vshbridge, deci4p_loadp, appmgr's
 * system calls) */
int sceAppMgrLaunchAppByNameForDebugger(const char *name, const char *param);
int SceAppMgrForDriver_99AA37C1(const char *name);
int SceAppMgrForDriver_DC13160A(SceUID pid, struct SceAppMgrAppStatus *status);
int sceAppMgrUmount(const char *driveId);
int sceAppMgrDestroyAppForTest(SceUID pid);
int sceAppMgrLiveAreaOperationByNameForLoadp(int operation, const char *appName);
int sceAppMgrLiveAreaOperationForLoadp(int operation);
int SceAppMgrForDriver_12CE29F7(int pid, int param, int *value);	/* vitasdk: ksceAppMgrAppParamGetInt */
struct AppmgrAppMountParam;
struct AppmgrAppUmountParam;
/* vitasdk: ksceAppMgrAppMount */
int SceAppMgrForDriver_EF0C9533(const struct AppmgrAppMountParam *param);
/* vitasdk: ksceAppMgrAppUmount */
int SceAppMgrForDriver_1DE3B7C4(const struct AppmgrAppUmountParam *param);
struct ScePfsRndDriveId;
/* vitasdk: ksceAppMgrGameDataMount */
int SceAppMgrForDriver_CE356B2D(const char *appPath, const char *patchPath,
				const char *rifPath, struct ScePfsRndDriveId *mountPoint);
/* the mount ID of the media drive photo0: */
#define APPMGR_MOUNT_ID_PHOTO	100

int sceAppMgrAppDataMount(unsigned int mountId, struct ScePfsRndDriveId *mountPoint);
int sceAppMgrWorkDirMount(unsigned int mountId, struct ScePfsRndDriveId *mountPoint);

/* photo0: to mount for the caller */
typedef struct SceAppMgrPhotoMountParam {
	SceSize size;				/* sizeof(SceAppMgrPhotoMountParam) */
	SceUInt8 reserved[128];
} SceAppMgrPhotoMountParam;

_Static_assert(sizeof(SceAppMgrPhotoMountParam) == 0x84, "SceAppMgrPhotoMountParam");

/* photo0: to unmount */
typedef struct SceAppMgrPhotoUmountParam {
	SceSize size;				/* sizeof(SceAppMgrPhotoUmountParam) */
} SceAppMgrPhotoUmountParam;

/* vitasdk: ksceAppMgrPhotoMount */
int SceAppMgrForDriver_43A35729(const SceAppMgrPhotoMountParam *param);
int SceAppMgrForDriver_DCADB9FE(const SceAppMgrPhotoUmountParam *param);
int sceAppMgrPhotoUmount(const SceAppMgrPhotoUmountParam *param);
/* vitasdk: ksceAppMgrTrophyMount */
int SceAppMgrForDriver_E977A833(unsigned int mountId, SceUID pid,
				struct ScePfsRndDriveId *mountPoint);
/* vitasdk: ksceAppMgrMmsMount */
int SceAppMgrForDriver_13D54107(unsigned int mountId, struct ScePfsRndDriveId *mountPoint);
int sceAppMgrAppDataMountById(unsigned int mountId, const char *id,
				struct ScePfsRndDriveId *mountPoint);
int SceAppMgrForDriver_EC9D5A35(void *status);	/* vitasdk: ksceAppMgrSaveDataSlotGetStatus */
int sceAppMgrGetSystemDataFile(SceUInt32 location, void *buffer, SceSize size);
/* SceAppMgrUser's system data calls (SceDriverUser); location 1 is the PlayReady information, 2 its
 * data */
int sceAppMgrSetSystemDataFile(SceUInt32 location, const void *userData, SceSize dataSize);
int sceAppMgrSendNotificationRequest(const AppmgrNotificationRequest *request, int wait);
int sceAppMgrReceiveNotificationRequestForShell(void *request);
int sceAppMgrGetSystemDataFilePlayReady(SceUInt32 location, void *information, void *userData,
					SceSize dataSize);
int sceAppMgrSetSystemDataFilePlayReady(SceUInt32 location, const void *information,
					const void *userData, SceSize dataSize);
int SceAppMgrForDriver_193784A9(SceUID pid);	/* vitasdk: ksceAppMgrCheckContentInstallPeriod */
int sceAppMgrUpdateRifInfo(const char *titleId);
int SceAppMgrForDriver_B53FB98E(const char *path, int kind);	/* vitasdk: ksceAppMgrRegisterPath */

/* an add-on content directory name (the SDK's SceAppUtilDrmAddcontId) */
typedef struct SceAppMgrDrmAddcontId {
	char data[17];
	char padding[3];
} SceAppMgrDrmAddcontId;

/* the add-on content directory to open or close (names from sceAppUtilDrmOpen) */
typedef struct SceAppMgrDrmOpenParam {
	SceSize size;
	SceAppMgrDrmAddcontId dirName;
	char mountPoint[16];
} SceAppMgrDrmOpenParam;

/* sceAppMgrLoopBackFormat's image size: in for create, out for query and shrink */
typedef struct AppmgrLoopBackImageInfo {
	SceUInt64 size;
	char reserved[32];			/* must be zero */
} AppmgrLoopBackImageInfo;

_Static_assert(sizeof(AppmgrLoopBackImageInfo) == 40, "loop back image info");

/* sceAppMgrLoopBackFormat's commands (mount ID 100) */
#define APPMGR_LOOPBACK_CREATE		0	/* a new image of info->size */
#define APPMGR_LOOPBACK_QUERY		1	/* the image's size */
#define APPMGR_LOOPBACK_DELETE		2
#define APPMGR_LOOPBACK_OWNER		3	/* the caller becomes the only one to format */
#define APPMGR_LOOPBACK_SHRINK		4	/* 128 MiB less, a step of its removal */
#define APPMGR_LOOPBACK_RELEASE		5	/* the owner forgotten (the shell) */

/* sceAppMgrAppParamGetString's and sceAppMgrAppParamGetInt's parameters */
#define APPMGR_APP_PARAM_TITLE_ID	12	/* 10 bytes */

/* a queued background download, as the shell publishes it (sceAppMgrBgdlGetQueueStatus gives 32) */
typedef struct AppmgrBgdlQueueItem {
	SceUInt32 type;		/* 1, 3: an application (3 its license); 2: additional content */
	SceInt32 state;		/* 0 not ready, 1 ready */
	char contentId[48];	/* its title ID at 7 */
} AppmgrBgdlQueueItem;

_Static_assert(sizeof(AppmgrBgdlQueueItem) == 56, "background-download queue item");

#define APPMGR_BGDL_TYPE_APP		1
#define APPMGR_BGDL_TYPE_ADDCONT	2
#define APPMGR_BGDL_TYPE_LICENSE	3
#define APPMGR_BGDL_STATE_NOT_READY	0
#define APPMGR_BGDL_STATE_READY		1

/* vitasdk: ksceAppMgrDrmOpen */
int SceAppMgrForDriver_EA75D157(const SceAppMgrDrmOpenParam *param);
/* vitasdk: ksceAppMgrDrmClose */
int SceAppMgrForDriver_088670A6(const SceAppMgrDrmOpenParam *param);

/* SceAppMgrUser's (driver_us) mount, device and content calls, which SceAppUtil makes (its
 * LaunchAppByUri, AppParamGetString and LoopBackFormat are in the SDK's <appmgr.h>) */
#if !defined(PSP2_KERNEL)
int sceAppMgrLaunchAppByUri2(const char *uri, const AppmgrLaunchAppByNameOption *option);
int sceAppMgrContentInstallPeriodStart(void);
int sceAppMgrContentInstallPeriodStop(void);
int sceAppMgrDrmOpen(const SceAppMgrDrmOpenParam *param);
int sceAppMgrDrmClose(const SceAppMgrDrmOpenParam *param);
int sceAppMgrLoopBackMount(unsigned int mountId, const char *id, struct ScePfsRndDriveId *mountPoint);
int sceAppMgrForceUmount(int mountId);
int sceAppMgrGetDevInfo(const char *path, SceUInt64 *maxSize, SceUInt64 *freeSize);
int sceAppMgrWorkDirMountById(unsigned int mountId, const char *id,
			      struct ScePfsRndDriveId *mountPoint);
int sceAppMgrBgdlGetQueueStatus(AppmgrBgdlQueueItem *status);
#endif
/* vitasdk: ksceAppMgrCloudDataCreateHeader */
/* SceAppMgrForDriver_2FAA6ABD's output (names unknown) */
typedef struct SceAppMgrCloudDataKey {
	char accountId[16];
	SceUInt64 parameters;
} SceAppMgrCloudDataKey;

int SceAppMgrForDriver_ED87F191(const char *accountId, SceSize size, const void *digest,
				void *header);
int SceAppMgrForDriver_55D48190(const void *header);	/* vitasdk: ksceAppMgrCloudDataVerifyHeader */
int SceAppMgrForDriver_2FAA6ABD(SceAppMgrCloudDataKey *key);	/* vitasdk: ksceAppMgrCloudDataSetupKey */
int sceAppMgrCloudDataSrcMount(unsigned int type, const char *titleId,
			       struct ScePfsRndDriveId *mountPoint);
int sceAppMgrCloudDataDstCreateMount(const char *name, struct ScePfsRndDriveId *mountPoint);
int sceAppMgrFakeSaveDataCreateMount(const char *path, struct ScePfsRndDriveId *mountPoint);
int SceAppMgrForDriver_0B94BB90(int location, const SceUInt64 *mcId);	/* vitasdk: ksceAppMgrCloudDataSetMcId */
int SceAppMgrForDriver_1286AF64(int location, SceUInt64 *mcId);	/* vitasdk: ksceAppMgrCloudDataGetMcId */
int SceAppMgrForDriver_EC408FEF(int location);	/* vitasdk: ksceAppMgrCloudDataClearMcId */
int sceAppMgrInitSafeMemoryById(const char *id);
int sceAppMgrSaveSafeMemory(const void *data, SceSize size, SceOff offset);
int sceAppMgrLoadSafeMemory(void *data, SceSize size, SceOff offset);
int sceAppMgrGetPfsProcessStatus(void);
/* the PFS drive ("pfs0x...") a mount point of a mounted application uses */
int sceAppMgrGetPfsDrive(const char *mountPoint, char *drive);
int sceAppMgrIsExclusiveProcessRunning(const char *titleId);
/* an additional content's directory in gro0:acinst: its keystone and title */
typedef struct SceAppMgrAcdirParam {
	unsigned char keystone[96];
	char title[128];
} SceAppMgrAcdirParam;

_Static_assert(sizeof(SceAppMgrAcdirParam) == 0xe0, "acdir parameters");

int sceAppMgrAcInstGetAcdirParam(const char *titleId, const char *entitlementLabel,
				 SceAppMgrAcdirParam *param);
/* vitasdk: ksceAppMgrSaveDataLocalBackupTargetGetList */
int SceAppMgrForDriver_9B3F7D66(void *list);
/* vitasdk: ksceAppMgrSaveDataLocalBackupTargetRemoveItem */
int SceAppMgrForDriver_C4EF95BB(const char *saveDataTitleId);
int SceAppMgrForDriver_61B13981(void *offlineId, SceUInt32 *checkWord);	/* vitasdk: ksceAppMgrLocalBackupGetOfflineId */
/* vitasdk: ksceAppMgrLocalBackupVerifyOfflineHeader */
int SceAppMgrForDriver_62E98C42(const void *header);
int sceAppMgrSaveDataNotifyBackupFinished(const char *saveDataTitleId);
/*
 * the user side of SceAppMgrForDriver_2FAA6ABD, _61B13981 and _C4EF95BB (SceVshBridge's stub
 * wrappers)
 */
int vshAppMgrCloudDataSetupKey(SceAppMgrCloudDataKey *key);
int vshAppMgrLocalBackupGetOfflineId(void *offlineId, SceUInt32 *checkWord);
int vshAppMgrSaveDataLocalBackupTargetRemoveItem(const char *saveDataTitleId);

#ifdef __cplusplus
}
#endif
