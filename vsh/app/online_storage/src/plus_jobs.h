/*
 * plus_jobs.h: Background job classes and confirmation dialog for SceOnlineStoragePlugin.
 */
#ifndef ONLINE_STORAGE_PLUS_JOBS_H
#define ONLINE_STORAGE_PLUS_JOBS_H

#include <scetypes.h>
#include <rtc.h>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <job/job.h>
#include <graphics/surface/surface.h>
#include <std/memory>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "online_storage_types.h"

/* 0x810091A8..0x81009480: Toggle auto-upload setting for an app */
class Job_AutoUploadSetting : public paf::job::JobItem {
public:
	typedef void (*FinishCallback)(int result, bool corrupted, const OnlineStorageItemInfo &item, void *userData);

	Job_AutoUploadSetting(const OnlineStorageItemInfo &item, bool enabled, FinishCallback cb, void *userData);
	virtual ~Job_AutoUploadSetting();
	virtual int Run(void);
	virtual void Finish(int result);

private:
	FinishCallback m_callback;
	bool m_enabled;
	bool m_corrupted;
	OnlineStorageItemInfo m_item;
	void *m_userData;
};

/* 0x81009480..0x8100AE36: Download savedata from PS Plus online storage */
class Job_DownloadExec : public paf::job::JobItem {
public:
	typedef void (*FinishCallback)(int result, bool flag, void *userData);

	Job_DownloadExec(paf::Plugin *plugin, const OnlineStorageItemInfo &item, bool flagA, bool flagB,
			 FinishCallback cb, void *userData);
	virtual ~Job_DownloadExec();
	virtual void Cancel(void);
	virtual int Run(void);
	virtual void Finish(int result);

	void UpdateProgressBar(void);
	void UpdateEtaAndProgress(SceInt64 extraBytes);
	void OnDownloadProgress(SceUInt64 transferred, SceUInt64 total);
	static void OnExtractProgress(SceUInt64 processed, SceUInt64 total, void *userData);
	void OpenProgressDialog(void);

	static void StaticDownloadProgressCb(SceUInt64 transferred, SceUInt64 total, void *userData);

private:
	OnlineStorageItemInfo m_item;
	bool m_flagA;
	bool m_flagB;
	paf::Plugin *m_plugin;
	void *m_userData;
	FinishCallback m_callback;
	bool m_cancelRequested;
	int m_progressDialogId;
	int m_confirmDialogId;
	int m_phaseIndex;
	int m_totalPhases;
	SceInt64 m_totalWorkBytes;
	SceInt64 m_expectedTotalBytes;
	SceInt64 m_extractTotalBytes;
	SceInt64 m_extractDoneBytes;
	SceInt64 m_downloadTotalBytes;
	SceInt64 m_downloadDoneBytes;
	SceInt64 m_currentItemTotal;
	SceInt64 m_currentExtractEstimate;
	SceInt64 m_currentDownloadEstimate;
	bool m_downloadFinished;
	SceRtcTick m_lastProgressTick;
	SceRtcTick m_lastEtaTick;
	SceInt64 m_extractBytesAccum;
	SceInt64 m_extractTimeAccum;
	SceInt64 m_downloadBytesAccum;
	SceInt64 m_downloadTimeAccum;
	SceInt64 m_curExtractBytes;
	SceInt64 m_curExtractTime;
	SceInt64 m_curDownloadBytes;
	SceInt64 m_curDownloadTime;
	SceUInt64 m_barCurExtractTotal;
	SceUInt64 m_barCurExtractDone;
	SceUInt64 m_barCurDownloadTotal;
	SceUInt64 m_barCurDownloadDone;
};

/* 0x8100AEC0..0x8100CEB0: Initial preparation (LSDB + local/server metadata + icon load) */
class Job_InitPrepare : public paf::job::JobItem {
public:
	typedef void (*FinishCallback)(int result, const OnlineStorageItemInfo &localItem,
				       const OnlineStorageServerItemInfo &serverItem,
				       const paf::vector<RelatedAppEntry> &relatedApps,
				       bool needRefresh, int mode, void *userData);

	Job_InitPrepare(paf::Plugin *plugin, const char *titleId, FinishCallback cb, void *userData,
			int mode, bool checkNet);
	virtual ~Job_InitPrepare();
	virtual void Cancel(void);
	virtual int Run(void);
	virtual void Finish(int result);

private:
	int CollectRelatedApps(void);
	int CheckLocalSaveCorrupted(const char *saveDirName, int storageType,
				    bool *outCorrupted, bool *outNoDevice);
	int FormatDateTime(const SceRtcTick *utcTick, paf::string &outStr);
	int CheckSaveDataIsFree(const char *titleId, void *lsdbRecPtr, bool *outIsFree);
	int GetLocalSaveMtime(const paf::string &path, paf::string &outDate, bool *outExists);
	int LoadIconTexture(const paf::string &iconPath,
			    paf::intrusive_ptr<paf::graph::Surface> &outSurface);
	int LoadLocalIcon(const char *titleId);
	int BuildLocalSavePath(const paf::string &saveDirName, int storageType,
			       paf::string &outPath);
	int GetStorageType(void *lsdbRecPtr, int *outStorageType);
	__attribute__((noinline)) int QueryLsdbAppRecord(const char *titleId, void *lsdbRecPtr);
	int LoadLocalSaveInfo(const void *serverEntry, bool hasServerData);
	int LoadServerSaveInfo(const void *serverEntry);

	paf::Plugin *m_plugin;
	paf::string m_titleId;
	void *m_userData;
	FinishCallback m_callback;
	OnlineStorageItemInfo m_localItem;
	OnlineStorageServerItemInfo m_serverItem;
	paf::vector<RelatedAppEntry> m_relatedApps;
	bool m_needRefresh;
	bool m_checkNet;
	int m_mode;
};

/* 0x8100CF20..0x8100D50C: Check PS Plus membership status */
class Job_PlusMemberCheck : public paf::job::JobItem {
public:
	typedef void (*FinishCallback)(int result, SceInt32 isMember, void *userData);

	Job_PlusMemberCheck(FinishCallback cb, const paf::string &titleId, void *userData);
	virtual ~Job_PlusMemberCheck();
	virtual void Cancel(void);
	virtual int Run(void);
	virtual void Finish(int result);

private:
	int WriteLiveAreaJoin(void);
	static int OnShellEvent(int eventId, int eventArg, int eventFlags, void *userData);

	FinishCallback m_callback;
	SceInt32 m_isMember;
	void *m_userData;
	paf::string m_titleId;
};

/* 0x8100D50C..0x8100E248: Restore local backup */
class Job_RestoreLocalBackup : public paf::job::JobItem {
public:
	typedef void (*FinishCallback)(int result);

	Job_RestoreLocalBackup(const char *titleId, FinishCallback cb);
	virtual ~Job_RestoreLocalBackup();
	virtual int Run(void);
	virtual void Finish(int result);

private:
	int CheckFreeSpaceForRestore(const char *saveDirName);
	int BuildRestoreDirPath(const int &kind, const char *saveDirName, paf::string *outPath);

	paf::string m_titleId;
	FinishCallback m_callback;
};

/* 0x8100E248..0x8100E530: Sign-in check and launch NPXS10016 */
class Job_SignInCheckAndSetting : public paf::job::JobItem {
public:
	typedef void (*FinishCallback)(int result, bool signedIn, void *userData);

	Job_SignInCheckAndSetting(FinishCallback cb, void *userData);
	virtual ~Job_SignInCheckAndSetting();
	virtual void Cancel(void);
	virtual int Run(void);
	virtual void Finish(int result);

private:
	FinishCallback m_callback;
	bool m_signedIn;
	void *m_userData;
	SceInt32 m_cbDone;
	bool m_cbError;
};

/* 0x8100E530..0x8100F09C: Sign-up check and la_access.dat update */
class Job_SignUpCheckAndSetting : public paf::job::JobItem {
public:
	typedef void (*FinishCallback)(int result, SceInt32 signedUp, void *userData);

	Job_SignUpCheckAndSetting(FinishCallback cb, const paf::string &titleId, void *userData);
	virtual ~Job_SignUpCheckAndSetting();
	virtual void Cancel(void);
	virtual int Run(void);
	virtual void Finish(int result);

private:
	int UpdateLiveAreaAccess(void);

	FinishCallback m_callback;
	SceInt32 m_signedUp;
	void *m_userData;
	SceInt32 m_cbDone;
	bool m_cbError;
	paf::string m_titleId;
};

/* 0x8100F09C..0x8100F1C4: Synchronous network connection via SceNetCtlIcmConnect */
class Job_SyncNetConnect : public paf::job::JobItem {
public:
	typedef void (*FinishCallback)(int result, bool flagA, bool flagB, void *userData);

	Job_SyncNetConnect(bool flagA, bool flagB, FinishCallback cb, void *userData);
	virtual ~Job_SyncNetConnect();
	virtual void Cancel(void);
	virtual int Run(void);
	virtual void Finish(int result);

private:
	void *m_userData;
	FinishCallback m_callback;
	int m_socket;
	bool m_flagA;
	bool m_flagB;
};

/* 0x8100F1C4..0x8100F514: Terminate conflicting running applications */
class Job_TermProcess : public paf::job::JobItem {
public:
	typedef void (*FinishCallback)(int result, void *userData,
				       paf::vector<OnlineStorageTermProcessItem> items);

	Job_TermProcess(FinishCallback cb, void *userData);
	virtual ~Job_TermProcess();
	virtual int Run(void);
	virtual void Finish(int result);

	void SetTargetList(const paf::vector<OnlineStorageTermProcessItem> &items);

private:
	FinishCallback m_callback;
	void *m_userData;
	paf::vector<OnlineStorageTermProcessItem> m_items;
};

/* 0x8100F514..0x81011066: Upload savedata to PS Plus online storage */
class Job_UploadExec : public paf::job::JobItem {
public:
	typedef void (*FinishCallback)(int result, bool flag, void *userData);

	Job_UploadExec(paf::Plugin *plugin, const OnlineStorageItemInfo &item, bool autoUpload, bool flagB,
		       FinishCallback cb, void *userData);
	virtual ~Job_UploadExec();
	virtual void Cancel(void);
	virtual int Run(void);
	virtual void Finish(int result);

	void UpdateProgressBar(void);
	void UpdateEtaAndProgress(SceInt64 extraBytes);
	void OnUploadProgress(SceUInt64 transferred, SceUInt64 total);
	void OnArchiveProgress(SceUInt64 processed, SceUInt64 total);
	void OpenProgressDialog(void);

	static void StaticUploadProgressCb(SceUInt64 transferred, SceUInt64 total, void *userData);
	static void StaticArchiveProgressCb(SceUInt64 processed, SceUInt64 total, void *userData);

private:
	OnlineStorageItemInfo m_item;
	bool m_autoUpload;
	bool m_flagB;
	paf::Plugin *m_plugin;
	void *m_userData;
	FinishCallback m_callback;
	bool m_cancelRequested;
	int m_progressDialogId;
	int m_confirmDialogId;
	int m_phaseIndex;
	int m_totalPhases;
	SceInt64 m_totalWorkBytes;
	SceInt64 m_expectedTotalBytes;
	SceInt64 m_archiveTotalBytes;
	SceInt64 m_archiveDoneBytes;
	SceInt64 m_uploadTotalBytes;
	SceInt64 m_uploadDoneBytes;
	SceInt64 m_currentItemTotal;
	SceInt64 m_currentArchiveEstimate;
	SceInt64 m_currentUploadEstimate;
	bool m_uploadFinished;
	SceRtcTick m_lastProgressTick;
	SceRtcTick m_lastEtaTick;
	SceInt64 m_archiveBytesAccum;
	SceInt64 m_archiveTimeAccum;
	SceInt64 m_uploadBytesAccum;
	SceInt64 m_uploadTimeAccum;
	SceInt64 m_curArchiveBytes;
	SceInt64 m_curArchiveTime;
	SceInt64 m_curUploadBytes;
	SceInt64 m_curUploadTime;
	SceUInt64 m_barCurArchiveTotal;
	SceUInt64 m_barCurArchiveDone;
	SceUInt64 m_barCurUploadTotal;
	SceUInt64 m_barCurUploadDone;
};

/* 0x810110F0..0x81011BAC: Confirmation dialog with icon, title, and detail lines */
class OnlineStorageConfirmDialog {
public:
	typedef void (*ResultCallback)(int button, void *userData);

	OnlineStorageConfirmDialog(paf::Plugin *plugin, ResultCallback cb, void *userData);
	~OnlineStorageConfirmDialog();

	void SetIconSurface(const paf::intrusive_ptr<paf::graph::Surface> &surf);
	void SetTitle(const paf::string &title);
	void AddDetailLine(const paf::string &line);
	int Open(void);
	void Close(void);

	ResultCallback m_callback;
	void *m_userData;
	int m_dialogId;

private:
	int OpenLayoutDialog(const paf::wstring &text, SceUInt32 soundId,
			     const CommonGuiDialogLayout *layout, CommonGuiDialogHandler *handler);

	paf::Plugin *m_plugin;
	paf::string m_title;
	paf::intrusive_ptr<paf::graph::Surface> m_iconSurface;
	paf::vector<paf::string> m_detailLines;
};

#endif /* ONLINE_STORAGE_PLUS_JOBS_H */
