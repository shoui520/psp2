/*
 * SceGameCardInstallerPlugin: the jobs of the application install pages. Each calls its callback
 * from Finish, on the main thread, with the argument it was made with.
 */
#ifndef GAMECARD_INSTALLER_JOBS_H
#define GAMECARD_INSTALLER_JOBS_H

#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <job/job.h>
#include <thread/thread.h>
#include <buffer/buffer.h>
#include <common/shared_ptr.h>
#include <plugin.h>
#include "gamecard_installer_plugin.h"

/* title IDs go by value between the pages and their jobs */
PAF_VECTOR_INLINE_DTOR(string)
PAF_VECTOR_NOINLINE_COPY(string)

#include "../../shell/src/livespace_db/livespace_db_internal.h"

struct GameCardSfoFile;

/* finds the card's applications: whether one has a patch, and whether the patch is wanted */
class Job_AppInstInitialize : public paf::job::JobItem {
public:
	typedef void (*Callback)(int result, const char *titleId, bool resumed, void *arg);

	Job_AppInstInitialize(bool *hasPatch, bool *noSpaceCheck,
			      paf::vector<GameCardAppEntry> *apps, Callback callback, void *arg);
	virtual ~Job_AppInstInitialize();
	virtual int Run();
	virtual void Finish(int result);

	/* the card's title and its applications read from its param.sfo (0x8100CDD8) */
	int ReadApps(GameCardSfoFile *sfo);

	void *m_arg;				/* +0x1C */
	Callback m_callback;			/* +0x20 */
	paf::string m_titleId;			/* +0x24 */
	bool m_resumed;				/* +0x30: the system knows every application */
	bool *m_hasPatch;			/* +0x34 */
	bool *m_noSpaceCheck;			/* +0x38 */
	paf::vector<GameCardAppEntry> *m_apps;	/* +0x3C */
};

/* cleans up after the install pages close */
class Job_AppInstFinalize : public paf::job::JobItem {
public:
	typedef void (*Callback)(int result, void *arg);

	Job_AppInstFinalize(const char *titleId, bool patch, bool installed, bool showResult,
			    Callback callback, void *arg);
	virtual ~Job_AppInstFinalize();
	virtual int Run();
	virtual void Finish(int result);

	void *m_arg;				/* +0x1C */
	Callback m_callback;			/* +0x20 */
	paf::string m_titleId;			/* +0x24 */
	bool m_patch;				/* +0x30: the patch is to be installed too */
	bool m_installed;			/* +0x31 */
	bool m_showResult;			/* +0x32 */
};

/* works out whether the memory card has room for an application of the card */
class Job_CalcSize : public paf::job::JobItem {
public:
	typedef void (*Callback)(int result, SceInt64 size, void *arg);

	Job_CalcSize(const char *titleId, SceInt32 clusters, Callback callback, void *arg);
	virtual ~Job_CalcSize();
	virtual void Cancel();
	virtual int Run();
	virtual void Finish(int result);

	void *m_arg;				/* +0x1C */
	Callback m_callback;			/* +0x20 */
	paf::string m_titleId;			/* +0x24 */
	SceUInt32 m_clusters;			/* +0x30: what it takes, in the card's clusters */
	SceInt64 m_size;			/* +0x38: its bytes, or the bytes missing */
};

/* copies an application of the card to the memory card and promotes it */
class Job_InstallFromGameCard : public paf::job::JobItem {
public:
	typedef void (*Callback)(int result, void *arg);

	Job_InstallFromGameCard(const char *titleId, SceInt32 clusters, Callback callback,
				paf::Plugin *plugin, void *arg);
	virtual ~Job_InstallFromGameCard();
	virtual int Run();
	virtual void Finish(int result);

	/* a tree of the card copied to a directory made anew (0x8100DB32) */
	static int CopyDir(const paf::string &src, const paf::string &dst,
			   paf::common::SharedPtr<paf::MallocBuffer> *buffer)
		__attribute__((noinline));
	/* the application and its licence copied, then promoted (0x8100DBE8) */
	int Install(const paf::string &gameDir, const paf::string &licenseDir);

	paf::string m_titleId;			/* +0x1C */
	SceInt32 m_clusters;			/* +0x28 */
	Callback m_callback;			/* +0x2C */
	paf::Plugin *m_plugin;			/* +0x30 */
	void *m_arg;				/* +0x34 */
};

/* copies the additional contents chosen to the memory card, their licences too */
class Job_AcInstExecInstall : public paf::job::JobItem {
public:
	typedef void (*Callback)(int result, void *arg);

	Job_AcInstExecInstall(Callback callback, const paf::vector<GameCardAcEntry> &entries,
			      void *arg);
	virtual ~Job_AcInstExecInstall();
	virtual int Run();
	virtual void Finish(int result);

	void *m_arg;				/* +0x1C */
	Callback m_callback;			/* +0x20 */
	paf::vector<GameCardAcEntry> m_entries;	/* +0x24 */
};

/* finds the card's additional contents and the applications they may be of */
class Job_AcInstIntialize : public paf::job::JobItem {
public:
	typedef void (*Callback)(int result, bool hasApp, void *arg);

	Job_AcInstIntialize(paf::Plugin *plugin, Callback callback, GameCardAcInfo *info,
			    void *arg);
	virtual ~Job_AcInstIntialize();
	virtual int Run();
	virtual void Finish(int result);

	/* the card's title ID, size and guide texts (0x8100AB1E) */
	int ReadSfo(GameCardSfoFile *sfo, SceInt32 language);
	/* the applications not promoted taken off the list (0x8100AD0A) */
	int CheckPromoted();
	/* the installed applications that take the title's additional contents (0x8100AE00) */
	int FindApps(const char *titleId, SceUInt8 *installed);
	/* the additional contents in a directory of the card (0x8100B11E) */
	int ReadEntries(const char *dirname, const char *titleId);
	/* an application's icon, or the default one (0x8100B2CA) */
	int LoadAppIcon(const char *titleId);

	void *m_arg;			/* +0x1C */
	paf::Plugin *m_plugin;		/* +0x20 */
	Callback m_callback;		/* +0x24 */
	GameCardAcInfo *m_info;		/* +0x28 */
	bool m_hasApp;			/* +0x2C: an application for them is installed */
	paf::string m_guideNoApp;	/* +0x30 */
	paf::string m_guideFinish;	/* +0x3C */
};

/* tells which additional contents are installed already, and whether the rest fit */
class Job_AcInstCheckExist : public paf::job::JobItem {
public:
	typedef void (*Callback)(int result, paf::vector<GameCardAcEntry> entries,
				 GameCardAcApp app, bool allInstalled, SceInt64 size, void *arg);

	Job_AcInstCheckExist(paf::Plugin *plugin, Callback callback,
			     const paf::vector<paf::string> &titleIds,
			     const paf::vector<GameCardAcEntry> &entries, SceInt32 clusters,
			     SceInt32 language, void *arg);
	virtual ~Job_AcInstCheckExist();
	virtual int Run();
	virtual void Finish(int result);

	/* an application's icon, or the default one (0x81009C2A) */
	int LoadIcon(const LsdbAppInfoPtr *info, const char *titleId,
		     paf::intrusive_ptr<paf::graph::Surface> *icon);

	void *m_arg;				/* +0x1C */
	paf::Plugin *m_plugin;			/* +0x20 */
	Callback m_callback;			/* +0x24 */
	paf::vector<paf::string> m_titleIds;	/* +0x28: the applications they may be of */
	paf::vector<GameCardAcEntry> m_entries;	/* +0x38 */
	SceInt32 m_clusters;			/* +0x48: what they take, in the card's clusters */
	SceInt32 m_language;			/* +0x4C */
	bool m_allInstalled;			/* +0x50 */
	SceInt64 m_size;			/* +0x58: their bytes, or the bytes missing */
	GameCardAcApp m_app;			/* +0x60 */
};

/* reads the system language and the name the card gives its additional contents */
class Job_AcInitPrepareInitialize : public paf::job::JobItem {
public:
	typedef void (*Callback)(int result, void *arg);

	Job_AcInitPrepareInitialize(paf::Plugin *plugin, Callback callback, GameCardAcInfo *info,
				    void *arg);
	virtual ~Job_AcInitPrepareInitialize();
	virtual int Run();
	virtual void Finish(int result);

	/* the name, in the language or the default one (0x8100C464) */
	int ReadTitle(GameCardSfoFile *sfo, SceInt32 language);

	void *m_arg;			/* +0x1C */
	paf::Plugin *m_plugin;		/* +0x20 */
	Callback m_callback;		/* +0x24 */
	GameCardAcInfo *m_info;		/* +0x28 */
};

/* ends the applications the additional contents are of, and waits until they are gone */
class Job_AcInstTermProcess : public paf::job::JobItem {
public:
	typedef void (*Callback)(int result, void *arg, paf::vector<GameCardAcTermApp> apps);

	Job_AcInstTermProcess(Callback callback, void *arg);
	virtual ~Job_AcInstTermProcess();
	virtual int Run();
	virtual void Finish(int result);

	void AddApps(const paf::vector<GameCardAcTermApp> &apps);

	void *m_arg;					/* +0x1C */
	Callback m_callback;				/* +0x20 */
	paf::vector<GameCardAcTermApp> m_apps;		/* +0x24 */
};

/* what the additional content install job is at, for the progress dialog */
extern paf::thread::RMutex g_gameCardAcInstallMutex;
extern bool g_gameCardAcInstallDone;
extern paf::string g_gameCardAcInstallTitle;

/* how far the install job is: copying, copied, promoting, done */
enum {
	GAMECARD_INSTALL_PHASE_COPY,
	GAMECARD_INSTALL_PHASE_COPIED,
	GAMECARD_INSTALL_PHASE_PROMOTE,
	GAMECARD_INSTALL_PHASE_DONE
};

extern paf::thread::RMutex g_gameCardInstallPhaseMutex;
extern SceInt32 g_gameCardInstallPhase;

static inline void gameCardInstallSetPhase(SceInt32 phase)
{
	g_gameCardInstallPhaseMutex.Lock();
	g_gameCardInstallPhase = phase;
	g_gameCardInstallPhaseMutex.Unlock();
}

static inline SceInt32 gameCardInstallGetPhase()
{
	g_gameCardInstallPhaseMutex.Lock();

	SceInt32 phase = g_gameCardInstallPhase;

	g_gameCardInstallPhaseMutex.Unlock();
	return phase;
}

#endif
