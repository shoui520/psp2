/*
 * SceDbRecoveryPlugin: what puts the applications back into the application database
 * (SceDbrPromoterApp). The queue's name is Sony's; no record or string names the classes or
 * their members: those names are ours.
 */
#ifndef DBRECOVERY_PROMOTER_H
#define DBRECOVERY_PROMOTER_H

#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include <thread/thread.h>
#include <job/job.h>
#include <dir/dir.h>
#include <plugin.h>
#include <plugins.h>
#include <graphics/gutil.h>
#include "dbrecovery_recoverer.h"
#include "../../../shell/src/livespace_db/livespace_db_internal.h"
#include "../../../game/game_plugin/game_plugin.h"

/* the pages the home has at most, and the icons the database holds at most */
#define DBR_PROMOTER_PAGES_MAX		10
#define DBR_PROMOTER_ICONS_MAX		500

/* SceLsdb's client exports the promoter calls (livespace_db's appinfo_sclient.cpp) */
extern "C" {
int SceLsdb_148D7572(AppInfoSClient *client, const paf::string *title,
	paf::vector<int> *folderIds);
int SceLsdb_1A56D1F8(AppInfoSClient *client, const paf::string *titleId);
int SceLsdb_3387B5A3(AppInfoSClient *client, int pageNo, LsdbIconList *icons, LsdbPage *page);
int SceLsdb_6769DBC4(AppInfoSClient *client, paf::vector<int> *pageNos, LsdbPageList *pages);
int SceLsdb_76C05B2E(AppInfoSClient *client, int pageNo);
int SceLsdb_76EC65E3(AppInfoSClient *client, const paf::string *titleId);
int SceLsdb_7F53B3B6(AppInfoSClient *client, const int *folderId, int *pageNo,
	const LsdbIconPtr *icon);
int SceLsdb_84D3F674(AppInfoSClient *client, LsdbAppInfoPtr *app, int pageNo,
	const LsdbIconPtr *icon, paf::vector<LsdbAppInfoPtr> *related);
int SceLsdb_87EE0526(AppInfoSClient *client, const paf::string *titleId, LsdbAppInfoPtr *info);
int SceLsdb_8FAD093B(AppInfoSClient *client, int pageNo, unsigned int flags,
	LsdbPageList *pages);
int SceLsdb_A6CEEAB3(AppInfoSClient *client, LsdbAppInfoVisitor visitor, void *arg);
SceInt64 SceLsdb_33587611(AppInfoSClient *client, int key, SceInt64 defaultValue);
int SceLsdb_B332121A(AppInfoSClient *client, int key, SceInt64 bits, SceInt64 mask);
int SceLsdb_B33FE18E(AppInfoSClient *client, const paf::string *titleId, bool removeFolder,
	int *pageNo);
int SceLsdb_BF7AFB42(AppInfoSClient *client, paf::vector<int> *fromPages,
	paf::vector<int> *fromPositions, paf::vector<int> *toPages,
	paf::vector<int> *toPositions);
int SceLsdb_C1A82AC8(AppInfoSClient *client, int pageNo, const LsdbIconPtr *icon,
	unsigned int fields, const void *image, int imageSize);
int SceLsdb_C525B99E(AppInfoSClient *client);
int SceLsdb_C5268ECB(AppInfoSClient *client);
int SceLsdb_C875C57A(const paf::string *titleId, const char *dir);
int SceLsdb_DD7D68C0(AppInfoSClient *client, LsdbQueryCondition *conditions,
	paf::vector<paf::string> *titleIds, unsigned int flags);
int SceLsdb_DE0DA538(AppInfoSClient *client, const paf::string *titleId, LsdbIconPtr *icon,
	int *pageNo, bool theme);
int SceLsdb_DEA13663(AppInfoSClient *client, LsdbAppInfoPtr *app, const LsdbIconPtr *icon,
	paf::vector<LsdbAppInfoPtr> *related);
int SceLsdb_E786531F(AppInfoSClient *client, int pageNo, const LsdbIconPtr *icon,
	const LsdbIconPtr *folderIcon, const void *image, int imageSize);
int SceLsdb_ED996867(AppInfoSClient *client, int pageNo, const LsdbIconPtr *icon);
int SceLsdb_F406822E(AppInfoSClient *client, int state);
const char *sceLsdbGetOriginalPath(const LsdbAppInfoPtr *app);
SceInt64 sceLsdbGetMetaContentsPath(const LsdbAppInfoPtr *app);
int SceLsdb_0CF73C33(void);
int SceLsdb_8D08C3E7(const paf::string *text);
int SceLsdb_C6678B98(int language);
int sceAppMgrUpdateSaveDataParam(const char *mountPoint);
int SceLsdb_C87397C0(const paf::string *titleId);
int SceLsdb_D22CFA8C(void *reserved, const paf::string *titleId, SceUInt64 *date);
int SceLsdb_F9B38E6B(const paf::string *titleId, int flags, SceInt64 *version,
	paf::string *dir);
}

/* how far an application of a directory moves the step on */
#define DBR_PROGRESS_APP	1.4f

/* the phone application, which the telephony plugin may name otherwise */
#define DBR_TITLE_ID_PHONE	"NPXS10021"

/* the game plugin's functions the promoter calls through its interface */
#define DBR_GAME_FUNC_PSPEMU_WORK_MOUNT		6
#define DBR_GAME_FUNC_PSPEMU_WORK_UNMOUNT	7
#define DBR_GAME_FUNC_PROMOTE			17
#define DBR_GAME_FUNC_SETUP_UR0			51
#define DBR_GAME_FUNC_PARAM_JOB_RUN		57

/*
 * The telephony plugin's modem object as the promoter's code was built to call it: an older
 * interface, whose method 13 gave the phone application's title ID (the 3.65 shell's object
 * has another method there, TelephonyModemVtable's checkContentDownloadCode).
 */
class DbrTelephonyModem {
public:
	virtual ~DbrTelephonyModem();
	virtual int StartModem();
	virtual int StopModemSoft();
	virtual int StopModemForce();
	virtual int AddGeneralListener(TelephonyGeneralListener listener, void *userData);
	virtual int RemoveGeneralListener(TelephonyGeneralListener listener, void *userData);
	virtual int GetNetworkName(char *name);
	virtual int NeedsInitialCheck();
	virtual int CheckSimConditionCode();
	virtual int GetControlKeyStateCode();
	virtual int GetControlKeyBlockTypeCode();
	virtual int GetAntennaDisplayType();
	virtual int GetPhoneTitleId(const char **titleId);
};

/*
 * An application as the game plugin's promoter hands it over (the game plugin's
 * DbrAppRegistration, which lays the icon out again under its own names: here the icon is
 * SceLsdb's, as the promoter passes it on).
 */
struct DbrAppRegistration {
	DbrAppRegistration() : icon(new LsdbIcon), info(new LsdbAppInfo), liveAreaState(0xFFFFFF),
			       reserved(true), mode(0)
	{
	}

	LsdbIconPtr icon;
	LsdbAppInfoPtr info;
	paf::vector<LsdbAppInfoPtr> related;
	int liveAreaState;		/* 0 for an application without an icon */
	bool reserved;
	int mode;
};

/* an icon's place, from nowhere */
struct DbrIconLocation : LsdbIconLocation {
	DbrIconLocation()
	{
		pageNo = 0;
		pos = 0;
		folderPageNo = 0;
		folderPos = 0;
	}
};

/* an application's appmeta made in ur0, behind the promoter */
class DbrSetUpUr0AppMetaJob : public paf::job::JobItem {
public:
	DbrSetUpUr0AppMetaJob(const LsdbAppInfoPtr &info, int type)
		: paf::job::JobItem("SceDbrSetUpUr0AppMetaJob", NULL), m_info(info), m_type(type)
	{
	}

	virtual ~DbrSetUpUr0AppMetaJob()
	{
	}

	virtual int Run();

	virtual void Finish(int result)
	{
	}

	LsdbAppInfoPtr m_info;
	int m_type;
};

/* the appmeta of applications taken out of ur0, behind the promoter */
class DbrRemoveUr0AppMetaJob : public paf::job::JobItem {
public:
	DbrRemoveUr0AppMetaJob(paf::vector<paf::string> *titleIds)
		: paf::job::JobItem("SceDbrRmvUr0ApMtJob", NULL), m_titleIds(titleIds)
	{
	}

	virtual ~DbrRemoveUr0AppMetaJob()
	{
	}

	virtual int Run();

	virtual void Finish(int result)
	{
	}

	paf::vector<paf::string> *m_titleIds;
};

/* an application whose icon waits for the applications before it */
struct DbrPendingApp {
	inline __attribute__((always_inline)) ~DbrPendingApp()
	{
	}

	paf::string path;
	paf::string titleId;
	int pageNo;
	int pos;
	bool update;
};

class DbrPromoterApp : public DbrPromoter {
public:
	DbrPromoterApp();
	virtual ~DbrPromoterApp();
	virtual int Init();
	virtual int Run();

	/* the folders that lost icons get their icons drawn again */
	__attribute__((noinline)) void UpdateFolderIcons();
	/* the step's progress moved on by a part of its total */
	void AddProgress(float step);
	/* a folder that lost an icon */
	void AddChangedFolder(int pageNo);
	/* an application of the memory card set up in ur0 again; one that cannot be is taken
	   out of the database */
	int SetupOrRemoveApp(const paf::string *titleId);
	/* a page added to the home, with the theme's background */
	int AddPage(int pageNo);
	/* the first free place after the home's last icon; the waiting page when the home
	   is full */
	int FindFreePlace(int *pageNo, int *pos);
	/* the icons of the waiting page moved to the home; how many were */
	int PlaceWaitingIcons(LsdbIconListPtr *icons);
	int PlaceAllWaitingIcons();
	/* 0 when the place holds no icon; the pages up to it are added */
	int IsPlaceTaken(int pageNo, int pos);
	/* an icon's place in the folder it was in, or in a new folder where that one was */
	int FindPlaceInFolder(int *pageNo, int *pos, LsdbIconLocation *location, bool *newFolder);
	/* an icon's place in the last folder of the home, or in a new one after it */
	int FindPlaceInLastFolder(int *pageNo, int *pos, bool *newFolder,
		LsdbIconLocation *location);
	/* where an application's icon goes */
	int FindPlace(const char *titleId, int *pageNo, DbrAppRegistration *registration,
		bool *newFolder, LsdbIconLocation *location);
	/* an application put into the database, its icon at its place */
	int RegisterApp(const paf::string *path, const char *titleId, AppInfoSClient *client,
		DbrAppRegistration *registration, int *pageNo);
	/* the application of a directory promoted and put into the database */
	int PromoteApp(const char *dir, const char *titleId, bool update, int pageNo, int pos);
	/* the same for the phone application, under the title the telephony plugin gives */
	__attribute__((noinline)) int PromotePhoneApp(const char *dir, const char *titleId,
		bool update, int pageNo, int pos);
	/* the applications that waited for others promoted */
	void PromotePendingApps();

	/* where the icons of the memory card's applications are, kept for their return */
	int SaveIconLocations();
	/* the themes of the memory card installed again */
	int PromoteThemes();
	/* the applications of a directory promoted; onlyNew leaves the ones in the database */
	int PromoteAppsIn(const char *dir, bool onlyNew, bool update);
	/* the applications whose path is like a pattern */
	int QueryTitlesByPath(const char *pattern, paf::vector<paf::string> *titleIds);
	/* those applications taken out of the database, their appmeta out of ur0 */
	int RemoveAppsByPath(const char *pattern);
	/* the power button's icon put at a place of the home */
	int AddPowerIcon(int pageNo, int pos);
	/* the system's applications promoted: the ones of the layout at their places, then
	   the ones without a place */
	int PromoteSystemApps(const char *const *titles, int count, float step);
	/* whether a title is a system application without a place of its own */
	bool IsHiddenTitle(const char *titleId);

	/* an application's appmeta in ur0 brought in line with its parameters; what was
	   done in state */
	int UpdateAppMeta(const char *titleId, LsdbAppInfoPtr *old, LsdbAppInfoPtr *info,
		int *state);
	/* an application's icon brought in line with the promoted one, or added or taken
	   out */
	int UpdateIcon(const char *titleId, LsdbIconPtr *icon, int liveAreaState, int *state);
	/* the parameters the database keeps carried over into the promoted ones; state is
	   set when the others differ */
	void MergeAppInfo(LsdbAppInfoPtr *info, LsdbAppInfoPtr *old, int *state);
	/* an application's parameters written when they changed */
	int UpdateAppInfo(const char *titleId, LsdbAppInfoPtr *old, LsdbAppInfoPtr *info,
		int *state);
	/* whether a title is one of the system's; renamed is set for a title the telephony
	   plugin does not name */
	bool IsSystemTitle(const char *titleId, bool *renamed);
	/* a system application of the database promoted again, or taken out with its
	   save data when its directory is gone */
	int RefreshSystemApp(LsdbAppInfoPtr *info);

	/* an application taken out of the database */
	inline int RemoveApp(const paf::string &titleId)
	{
		int pageNo = 0;
		int ret = SceLsdb_B33FE18E(m_client, &titleId, true, &pageNo);

		if (ret == 0)
			AddChangedFolder(pageNo);
		return ret;
	}

	/* the place the layout gives a title */
	inline int FindLayoutPlace(const char *titleId, int *pageNo, int *pos)
	{
		for (unsigned int i = 0; i < m_layoutTitleCount; i++) {
			if (sce_paf_strcmp(titleId, m_layoutTitles[i]) == 0) {
				*pageNo = i / LSDB_PAGE_ICONS;
				*pos = i % LSDB_PAGE_ICONS;
				return 0;
			}
		}
		return LSDB_ERROR_NOT_FOUND;
	}

	/* the system applications of the database promoted again */
	int RefreshSystemApps();
	/* a page given the default background again */
	int ResetPage(int pageNo);
	/* the pages whose background is gone or of a colour this model has not, reset */
	int CheckPages();
	/* the titles of the home in the order of the layout, with the power button's place
	   on a PS TV */
	paf::vector<const char *> GetLayoutTitles();
	/* the same in the places the theme gives; the titles it gives none follow */
	paf::vector<const char *> GetThemeLayoutTitles();
	/* the system's applications promoted, then the ones of the memory card */
	int PromoteAllApps(bool card);
	/* the folders left of removed applications taken away */
	void RemoveLeftovers();
	/* how many themes the memory card holds */
	__attribute__((noinline)) int CountThemes();
	/* how many folders a directory holds */
	__attribute__((noinline)) int CountDirEntries(const char *dir);
	/* how many applications have a path like a pattern */
	__attribute__((noinline)) int CountAppsByPath(const char *pattern);
	/* how many system applications the home may show */
	__attribute__((noinline)) int CountSystemTitles();
	/* the part of the total the system applications of the database take */
	__attribute__((noinline)) float CountSystemAppsProgress();
	/* how many folders are left of removed applications */
	__attribute__((noinline)) int CountLeftovers();

	/* the step's total worked out from what is to do */
	int ComputeTotal(int state, bool cardChanged, const paf::string *cardMid,
		const paf::string *storedMid);

	/* an application promoted, the phone application under its own title */
	inline int PromoteAnyApp(const char *dir, const char *titleId, bool update, int pageNo,
				 int pos)
	{
		if (sce_paf_strcmp(titleId, DBR_TITLE_ID_PHONE) == 0)
			return PromotePhoneApp(dir, titleId, update, pageNo, pos);
		return PromoteApp(dir, titleId, update, pageNo, pos);
	}

	/* the pages up to one added to the home */
	inline int AddPagesUpTo(int pageNo)
	{
		int count = SceLsdb_94128795(m_client);

		if (count < 0)
			return count;
		if (pageNo < count)
			return 0;
		for (int i = count; i <= pageNo; i++) {
			int ret = AddPage(i);

			if (ret != 0)
				return ret;
		}
		return 0;
	}

	paf::Plugin *m_plugin;
	GamePluginInterface *m_gamePlugin;
	AppInfoSClient *m_client;
	bool m_intoFolders;
	float m_total;
	float m_done;
	paf::job::JobQueue *m_queue;
	paf::thread::Mutex m_gameMutex;
	int m_pageColor;
	paf::common::SharedPtr<LsdbThemeInfo> m_theme;
	const char *const *m_layoutTitles;
	unsigned int m_layoutTitleCount;
	const char *const *m_hiddenTitles;
	unsigned int m_hiddenTitleCount;
	paf::vector<DbrPendingApp> m_pending;
	paf::vector<int> m_changedFolders;
	int m_reserved;
};

/* the database's tables set up after a rebuild; how many of them wait for it
   (dbrecovery_setup.cpp) */
int dbRecoverySetUpDatabase(AppInfoSClient *client, GamePluginInterface *gamePlugin, int state);
int dbRecoveryCountSetupSteps(AppInfoSClient *client, int state);

/* whether an application has a live area of its own (dbrecovery_livearea.cpp) */
bool dbRecoveryHasLiveArea(const char *titleId);
/* the version a live area's template.xml states (dbrecovery_template.cpp) */
/* "#appconf" (lsdb_keys.h computes it for the shell's statics) */
#define LSDB_KEY_APPCONF	0x5142196Bu
/* "#appconf": the bit that says the shell's settings were applied, those settings, and the
   bit of an application that was started or updated while its database was away */
#define DBR_APPCONF_SET		1
#define DBR_APPCONF_SHELL_BITS	0xE
#define DBR_APPCONF_UPDATED	0x200

/* what SceLsdb says of the database it opened */
#define LSDB_ERROR_NO_DATABASE		0x801010F1
#define LSDB_ERROR_EMPTY_DATABASE	0x801010F2
#define LSDB_ERROR_OLD_DATABASE		0x801010F4
#define LSDB_ERROR_UPDATED		0x801010F5
#define LSDB_ERROR_BROKEN_DATABASE	0x801010FE
#define LSDB_ERROR_LOST_DATABASE	0x801010FF

/* a part of a set-up step of the database (dbrecovery_setup.cpp) */
typedef int DbrSetupFunc(AppInfoSClient *client, GamePluginInterface *gamePlugin);

/* dbrecovery_config.cpp: the shell's notification settings as bits of "#appconf", and the
   step that sets them up */
SceInt64 dbRecoveryGetAppconfBits(void);
DbrSetupFunc dbRecoveryApplyAppconfBits;
DbrSetupFunc dbRecoveryUpdateLaunchedBits;
DbrSetupFunc dbRecoveryResetNotifySettings;
/* dbrecovery_setup_refresh.cpp: the step that refreshes the applications' live areas */
DbrSetupFunc dbRecoveryRefreshBegin;
DbrSetupFunc dbRecoveryRefreshLiveAreas;
DbrSetupFunc dbRecoveryRefreshEnd;

/* the folders' icons drawn again from the icons they hold (dbrecovery_folder_icon.cpp) */
void dbRecoveryUpdateFolderIcons(paf::graph::SurfacePool *pool, AppInfoSClient *client,
	paf::vector<int> *folders);

/* the promoter at work, NULL without one */
extern DbrPromoterApp *g_dbrPromoterApp;
/* how much of the promoter's step a set-up step of the database is, and a folder's icon */
extern const float g_dbrProgressSetup;
extern const float g_dbrProgressFolder;

#endif
