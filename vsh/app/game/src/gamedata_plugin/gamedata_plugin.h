#ifndef VSH_APP_GAME_GAMEDATA_PLUGIN_H
#define VSH_APP_GAME_GAMEDATA_PLUGIN_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <plugin.h>
#include <module/module.h>
#include <job/job.h>
#include <thread/thread.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include <datetime/datetime.h>
#include <graphics/surface/surface.h>
#include <std/string>
#include <savedata_dialog/furl_stack.h>

enum GameDataPluginMode {
	GAMEDATA_MODE_DEFAULT        = 0,
	GAMEDATA_MODE_HOST_EXPORT    = 1,
	GAMEDATA_MODE_HOST_IMPORT    = 2,
	GAMEDATA_MODE_PLUS_UPLOAD    = 3,
	GAMEDATA_MODE_PLUS_DOWNLOAD  = 4,
	GAMEDATA_MODE_DELETE         = 5,
	GAMEDATA_MODE_PLUS_AUTO      = 6,
	GAMEDATA_MODE_BACKUP_RESTORE = 7,
	GAMEDATA_MODE_ADDCONT        = 8,
};

struct GameDataFurlManager;

class DefaultCategoryController;
typedef DefaultCategoryController GameDataControllerBase;

extern paf::Plugin *g_plugin;
extern GameDataControllerBase *g_controller;
extern paf::job::JobQueue *g_jobQueue;
extern paf::Module *g_mtpClientModule;
extern bool g_unloading;
extern int32_t g_mode;
extern int32_t g_mcMgrType;
extern bool g_isRunning;
extern paf::thread::RMutex g_runningMutex;
extern GameDataFurlManager *g_furlMgr;

struct GameDataFurlManager {
	GameDataFurlManager(paf::Plugin *p, paf::ui::Scene *pg)
		: plugin(p),
		  page(pg),
		  stack(false),
		  onPopCallback(NULL),
		  onPopUserData(NULL),
		  isPopping(false)
	{
	}

	paf::Plugin *plugin;
	paf::ui::Scene *page;
	FurlStack stack;
	FurlStackNotifyCallback onPopCallback;
	void *onPopUserData;
	bool isPopping;
};

struct EmuListVersion {
	uint32_t formatVersion;
	uint32_t listMode;
	uint32_t version;
};
typedef char EmuListVersionSize[sizeof(EmuListVersion) == 12 ? 1 : -1];

struct EmuListVersionFile {
	EmuListVersion header;
	char url[0x400];
};
typedef char EmuListVersionFileSize[sizeof(EmuListVersionFile) == 0x40C ? 1 : -1];

/* Cross-TU plugin helpers (gamedata_util.cpp & controllers) */
void gamedataRunInitArray(void);
void gamedataRunFiniArray(void);

void gamedataSetHeaderTitle(const paf::wstring &title);
void gamedataSetDebugBackButtonCallback(paf::ui::HandlerCB cb, void *userData);
void gamedataShowHostStatusBar(paf::ui::Widget *widget);
void gamedataPreloadModeTextures(int32_t mode);
void gamedataSetOptionButton(bool show, paf::ui::HandlerCB cb, void *userData);
void gamedataReleaseHeaderFocus(void);
void gamedataSetupPageBg(paf::ui::Widget *page);
void gamedataNotifySystemSettings(bool close);
int32_t gamedataMountWorkDir(void);
int32_t gamedataUmountWorkDir(void);
int plusLoadTelephonyUtil(void);
int plusUnloadTelephonyUtil(void);

void gamedataHostInit(void);
void gamedataStartHostExport(void);
void gamedataStartPlusUpload(void);
void gamedataStartHostImport(void);
void gamedataStartPlusDownload(void);
void gamedataNotifyExternalEvent(void);
void gamedataStartDeleteMode(void);
void gamedataStartPlusAuto(void);
void gamedataStopHostMode(void);
void gamedataExitHostMode(void);
void gamedataStopPlusMode(void);
void gamedataExitPlusMode(void);
void gamedataExitDeleteMode(void);
void gamedataInitBackupRestore(void);
void gamedataStartBackupRestore(int32_t mcMgrType);
void gamedataStopBackupRestore(void);
void gamedataExitBackupRestore(void);

void gamedataStartDefaultMode(void);
void gamedataStartAddcontMode(void);
void gamedataFurlSetTitleWidget(GameDataFurlManager *mgr, paf::ui::Widget *widget);
void gamedataFurlPop(GameDataFurlManager *mgr);
void gamedataFurlSetCallback(GameDataFurlManager *mgr, FurlStackNotifyCallback cb, void *userData);
void gamedataFurlCreate(paf::Plugin *plugin, paf::ui::Scene *page);
void gamedataFurlDestroy(void);

extern void defaultCategoryReloadList(GameDataControllerBase *ctrl);

void gamedataPlusUtilInit(void);
void gamedataPlusUtilTerm(void);

void gamedataClosePluginPages(void);

struct LocalSfoParamData {
	char category[4];
	int32_t parentalLevel;
	uint32_t attribute;
	char title[0x80];
	char savedataTitle[0x80];
	char appVer[8];
	char savedataDetail[0x400];
	char gamedataId[0x10];
	char installDirSavedata[0x0C];
	char installDirAddcont[8][0x0C];
	uint8_t tailPad[4];
};
typedef char LocalSfoParamDataSize[sizeof(LocalSfoParamData) == 0x594 ? 1 : -1];

struct LocalSfoInfo {
	int32_t appType;
	int32_t formatVersion;
	int32_t isCorrupted;
	paf::datetime::DateTime mtime;
	paf::datetime::DateTime ctime;
	LocalSfoParamData param;
};
typedef char LocalSfoInfoSize[sizeof(LocalSfoInfo) == 0x5D0 ? 1 : -1];

int32_t gamedataReadLocalSfo(const char *dirPath, int32_t mode, LocalSfoInfo *outInfo);
int32_t gamedataParseLocalSfoBuffer(const char *contentId, int32_t mode, const void *buf,
				    uint32_t size, LocalSfoInfo *outInfo);
int32_t gamedataReadLocalIcon(const char *dirPath, uint32_t bufSize, void *outBuf,
			      uint32_t *outSize);
int32_t gamedataSanitizeUtf8String(const paf::string &src, paf::string *dst);
int32_t gamedataCalcDirSize(const char *path, uint64_t *outSize, int32_t (*cancelCb)(void *),
			    void *userData, int32_t flags, uint64_t clusterSize);
void gamedataSetupIconLoadOption(int32_t type, paf::graph::Surface::LoadOption *opt);
int32_t gamedataFormatSqliteDateTime(const paf::string &inStr, paf::string *outStr);
paf::string gamedataFormatDateTime(const paf::datetime::DateTime &dt);
bool gamedataIsParentalRestricted(int32_t parentalLevel);
paf::string gamedataGetLocalizedTitle(const char *titleId);

#endif /* VSH_APP_GAME_GAMEDATA_PLUGIN_H */
