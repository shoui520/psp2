/*
 * SceGameCardInstallerPlugin (vs0:vsh/game/gamecard_installer_plugin.suprx): installs an
 * application (execute_mode 0) or additional content (execute_mode 1) from a game card.
 */
#ifndef GAMECARD_INSTALLER_PLUGIN_H
#define GAMECARD_INSTALLER_PLUGIN_H

#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <job/job.h>
#include <plugin.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>

#define GAMECARD_INSTALLER_EXECUTE_MODE_AC	1	/* additional content */

/* what devctl 0x3001 gives for a device */
struct GameCardDevInfo {
	SceUInt64 maxSize;
	SceUInt64 freeSize;
	SceUInt32 clusterSize;
	SceUInt32 reserved;
};
#define GAMECARD_DEVCTL_GET_INFO	0x3001

/* the plugin's errors */
#define GAMECARD_INSTALLER_ERROR_CANCELED		0x80108500
#define GAMECARD_INSTALLER_ERROR_NOT_INITIALIZED	0x80108501	/* no promoter utility */
#define GAMECARD_INSTALLER_ERROR_NO_MEMORY		0x80108502
#define GAMECARD_INSTALLER_ERROR_NO_MEMORY_CARD		0x80108504
#define GAMECARD_INSTALLER_ERROR_NO_SPACE		0x80108505
#define GAMECARD_INSTALLER_ERROR_NO_TITLE		0x80108506
#define GAMECARD_INSTALLER_ERROR_CARD_REMOVED		0x80108509
#define GAMECARD_INSTALLER_ERROR_SFO			0x8010850B	/* a bad param.sfo */
#define GAMECARD_INSTALLER_ERROR_APP_RUNNING		0x8010850C	/* it did not end */
#define GAMECARD_INSTALLER_ERROR_APP_ALIVE		0x8010850D	/* an application to end is still there */
#define GAMECARD_INSTALLER_ERROR_ICON			0x8010850E	/* an icon did not load */
#define GAMECARD_INSTALLER_ERROR_NO_CONTENT		0x8010850F	/* no additional content */

/* what gameCardInstallerHold and gameCardInstallerRelease take */
#define GAMECARD_INSTALLER_HOLD_TOPMENU_BUSY	0x1	/* topmenu's busy calls */
#define GAMECARD_INSTALLER_HOLD_POWER		0x2	/* the power lock */
#define GAMECARD_INSTALLER_HOLD_TOPMENU_GAME	0x4	/* topmenu's game hold */
#define GAMECARD_INSTALLER_HOLD_ALL		0x7

/* the game card as the media callback last told */
#define GAMECARD_STATE_INSERTED		1
#define GAMECARD_STATE_REMOVED		2
#define GAMECARD_STATE_REMOVE_SHOWN	3

/* SceShell's media event of the game card */
#define SHELL_MEDIA_EVENT_GAMECARD	10

/* the plugin's jobs run here */
extern paf::job::JobQueue *g_gameCardInstallerJobQueue;

/* a directory deleted: renamed first, so none of it is left under its name (0x81007E9E) */
int gameCardInstallerRemoveDir(const paf::string &path);
/* an application's game data mounted with its licence of the card (0x81007FCC) */
int gameCardInstallerMountGameData(const char *appPath, const char *titleId, char *mountPoint);
/* impose told the install is done with (0x8100839E) */
void gameCardInstallerNotifyImpose(paf::Plugin *plugin);
/* applauncher told of the title (0x810083C2) */
void gameCardInstallerNotifyAppLauncher(paf::Plugin *plugin, const char *titleId);
/* the promoter utility loaded and started (0x81008440), and stopped (0x81008476) */
int gameCardInstallerPromoterInit(void);
int gameCardInstallerPromoterExit(void);
/* a package folder promoted with its licence (0x810084AC), and how far the promoter is, in
   tenths of a percent (0x810084D4) */
int gameCardInstallerPromote(const char *path);
int gameCardInstallerPromoteResult(float *progress);
/* an icon file loaded into the plugin's surface pool (0x810084FA) */
int gameCardInstallerLoadIcon(paf::Plugin *plugin, const char *path,
			      paf::intrusive_ptr<paf::graph::Surface> *icon);
/* a device's size and free space (0x8100F010) */
int gameCardInstallerGetDeviceSize(const char *device, SceUInt64 *maxSize, SceUInt64 *freeSize);
/* topmenu and the power lock held (0x81008716) and let go (0x810087D6), by the bits above */
void gameCardInstallerHold(SceUInt8 flags);
void gameCardInstallerRelease(SceUInt8 flags);

/* an application of the card: its title ID and what it takes on the memory card */
struct GameCardAppEntry {
	paf::string titleId;
	SceInt32 size;
};

/* as Sony's build has them: the destructor inline, the copies out of line */
PAF_VECTOR_INLINE_DTOR(GameCardAppEntry)
PAF_VECTOR_NOINLINE_COPY(GameCardAppEntry)
PAF_VECTOR_NOINLINE_ASSIGN(GameCardAppEntry)
PAF_VECTOR_NOINLINE_PUSH_BACK(GameCardAppEntry, paf::allocator<GameCardAppEntry>)

/* an additional content of the card */
#define GAMECARD_AC_KEYSTONE_SIZE	96
/* the keystone of an additional content's directory */
struct GameCardAcKeystone {
	char data[GAMECARD_AC_KEYSTONE_SIZE];
};

struct GameCardAcEntry {
	paf::string titleId;		/* +0x00: the application it adds to */
	paf::string title;		/* +0x0C: its name, from its directory's parameters */
	paf::string label;		/* +0x18: its entitlement label, the directory's name */
	GameCardAcKeystone keystone;	/* +0x24 */
	bool installed;			/* +0x84: already on the memory card, licence included */
};

PAF_VECTOR_NOINLINE_COPY(GameCardAcEntry)
PAF_VECTOR_NOINLINE_PUSH_BACK(GameCardAcEntry, paf::allocator<GameCardAcEntry>)

/* the application the additional contents are of, once it is found on the console */
struct GameCardAcApp {
	paf::string titleId;				/* +0x00 */
	paf::string title;				/* +0x0C */
	paf::intrusive_ptr<paf::graph::Surface> icon;	/* +0x18 */
};

/* what the additional content pages know of the card */
struct GameCardAcInfo {
	GameCardAcInfo() : titleId(""), clusters(0), title(""), guide(""), language(-1)
	{
	}

	paf::string titleId;				/* +0x00: the card's title ID */
	SceInt32 clusters;				/* +0x0C: what they take on the card */
	paf::string title;				/* +0x10: the name they go by */
	paf::string guide;				/* +0x1C: what the first page tells */
	SceInt32 language;				/* +0x28: the system language */
	paf::intrusive_ptr<paf::graph::Surface> icon;	/* +0x2C: their application's icon */
	paf::vector<GameCardAcEntry> entries;		/* +0x30 */
	paf::vector<paf::string> titleIds;		/* +0x40: the applications they may be of */
};

/* an application to end before the install, and how that went */
struct GameCardAcTermApp {
	GameCardAcTermApp() : titleId(""), processId(-1), state(0)
	{
	}

	paf::string titleId;	/* +0x00 */
	SceUID processId;	/* +0x0C: -1 once it is gone */
	SceInt32 state;		/* +0x10: GAMECARD_AC_TERM_*, or an error */
};
#define GAMECARD_AC_TERM_DONE		0
#define GAMECARD_AC_TERM_NOT_RUNNING	1
#define GAMECARD_AC_TERM_QUITTING	2

PAF_VECTOR_INLINE_DTOR(GameCardAcTermApp)
PAF_VECTOR_NOINLINE_COPY(GameCardAcTermApp)
PAF_VECTOR_NOINLINE_PUSH_BACK(GameCardAcTermApp, paf::allocator<GameCardAcTermApp>)

class AppdataDirnameItemVisualizer;

/* the application install pages */
class GameCardAppInstaller {
public:
	GameCardAppInstaller(paf::Plugin *plugin);
	~GameCardAppInstaller();

	static GameCardAppInstaller *Create(paf::Plugin *plugin);
	static void Destroy();
	static GameCardAppInstaller *Get();
	void SetJobQueue(paf::job::JobQueue *queue);
	void Start();

	void KillPowerTickTimer();
	inline void RemovePowerCallback();
	inline void CloseDialog();
	static void Close(GameCardAppInstaller *self, bool notifyClosed);
	void ShowBusyDialog();
	void Finish(bool installed);
	void SetupPage(paf::ui::Widget *page, bool resumed);
	void OpenPages(bool resumed);
	void ShowResultDialog(GameCardAppInstaller *owner);
	void StartPowerTickTimer();
	void ShowError(SceInt32 error, SceUInt64 size, bool finish);
	void SetProgressContents(SceInt32 dialogId, const char *title,
				 const paf::intrusive_ptr<paf::graph::Surface> &icon,
				 const paf::IDParam &messageId);
	SceInt32 ShowProgressDialog(const char *title,
				    const paf::intrusive_ptr<paf::graph::Surface> &icon, SceInt64 size,
				    bool cancel);
	void StartInstall(SceInt64 size);
	void ResetList();

	static void OnPowerEvent(void *arg);
	static void OnCreateListItem(AppdataDirnameItemVisualizer *visualizer, void *arg);
	static void OnItemDecide(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
				 void *arg);
	static void OnMediaEvent(int event, int unused1, int unused2, void *arg);
	static void OnInitialized(int result, const char *titleId, bool resumed, void *arg);
	static void OnFinalized(int result, void *arg);
	static void OnCalcSize(int result, SceInt64 size, void *arg);
	static void OnInstalled(int result, void *arg);
	static void OnPageClosed(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
				 void *arg);
	static void OnListReady(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
				void *arg);
	static void OnListShow(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
			       void *arg);
	static void OnCancel(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
			     void *arg);
	static void OnFocus(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
			    void *arg);
	static void OnPowerTick(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
				void *arg);
	static void OnCardWatch(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
				void *arg);

	static GameCardAppInstaller *s_instance;

	paf::job::JobQueue *m_jobQueue;		/* +0x00 */
	paf::string m_titleId;			/* +0x04 */
	paf::Plugin *m_plugin;			/* +0x10 */
	paf::ui::Scene *m_bgPage;		/* +0x14 */
	paf::ui::Scene *m_page;			/* +0x18 */
	SceInt32 m_dialogId;			/* +0x1C */
	bool m_showResult;			/* +0x20 */
	bool m_hasPatch;			/* +0x21 */
	bool m_noSpaceCheck;			/* +0x22 */
	paf::ui::Widget *m_selectedItem;	/* +0x24 */
	SceInt32 m_cardState;			/* +0x28 */
	bool m_selectable;			/* +0x2C */
	bool m_busy;				/* +0x2D */
	paf::vector<GameCardAppEntry> m_apps;	/* +0x30 */
};

/* the additional content install pages: all of them dialogs */
class GameCardAcInstaller {
public:
	GameCardAcInstaller(paf::Plugin *plugin);
	~GameCardAcInstaller();

	static GameCardAcInstaller *Create(paf::Plugin *plugin);
	static void Destroy();
	static GameCardAcInstaller *Get();
	void SetJobQueue(paf::job::JobQueue *queue);

	void ShowError(SceInt32 error, SceUInt64 size);
	void Enqueue(paf::job::JobItem *job);
	void Start();
	void ShowProgressDialog();
	void ShowAppDialog();
	static void OnConfirm(SceInt32 dialogId, SceInt32 button, GameCardAcInstaller *self);
	void ShowBusyDialog();
	void TerminateApp();
	void ShowCheckDialog();
	static void OnPrepared(int result, void *arg);
	void CheckExist();
	void ShowNoAppDialog();
	static void OnInitialized(int result, bool hasApp, void *arg);
	void ShowConfirmDialog();
	static void OnCheckExist(int result, paf::vector<GameCardAcEntry> entries, GameCardAcApp app,
				 bool allInstalled, SceInt64 size, void *arg);
	static void OnTerminated(int result, void *arg, paf::vector<GameCardAcTermApp> apps);
	void ShowGuideDialog();
	static void OnInstalled(int result, void *arg);
	static void OnPowerEvent(void *arg);

	inline void RemovePowerCallback();
	inline void CloseDialog();
	inline void Exit();
	inline void ExecInstall();

	static GameCardAcInstaller *s_instance;

	paf::Plugin *m_plugin;		/* +0x00 */
	paf::job::JobQueue *m_jobQueue;	/* +0x04 */
	SceInt32 m_dialogId;		/* +0x08 */
	GameCardAcInfo m_info;		/* +0x0C */
	SceInt64 m_size;		/* +0x60: what the contents to install take */
	GameCardAcApp m_app;		/* +0x68 */
};

#endif
