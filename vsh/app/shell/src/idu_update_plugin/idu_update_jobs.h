/*
 * idu_update_jobs.h: IDU auto-update observer interfaces, PUP checker,
 * download jobs (local & HTTP), extract job, and path/version helpers
 * for SceIduUpdate (vs0:vsh/shell/idu_update_plugin.suprx).
 */
#ifndef IDU_UPDATE_JOBS_H
#define IDU_UPDATE_JOBS_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <common/shared_ptr.h>
#include <file/file.h>
#include <file/httpfile.h>
#include <system_update/system_update_job.h>
#include <system_update/system_update_file.h>
#include <system_update_wordprocessor.h>

#define SYSTEM_UPDATE_ERROR_NO_MEMORY		((int)0x801825FE)
#define SYSTEM_UPDATE_ERROR_PARSE		((int)0x801825FA)
#define SYSTEM_UPDATE_ERROR_SET_MODE		((int)0x801825FB)
#define SYSTEM_UPDATE_ERROR_NOT_FOUND		((int)0x80182400)
#define SYSTEM_UPDATE_ERROR_SIZE_MISMATCH	((int)0x80182402)
#define SYSTEM_UPDATE_ERROR_EMPTY_XML		((int)0x8018240A)
#define SYSTEM_UPDATE_ERROR_EMPTY_SWU		((int)0x8018240C)
#define SYSTEM_UPDATE_ERROR_EMPTY_VERSION	((int)0x80182410)
#define SYSTEM_UPDATE_ERROR_DIFF_BUILD		((int)0x80182416)
#define SYSTEM_UPDATE_ERROR_DIFF_VERSION	((int)0x80182417)
#define SYSTEM_UPDATE_ERROR_NOT_APPLICABLE	((int)0x80182421)
#define SYSTEM_UPDATE_ERROR_READ		((int)0x80182440)
#define SYSTEM_UPDATE_ERROR_WRITE		((int)0x80182441)
#define SYSTEM_UPDATE_ERROR_DEST_OPEN		((int)0x80182460)
#define SYSTEM_UPDATE_ERROR_SRC_OPEN		((int)0x80182461)
#define SYSTEM_UPDATE_ERROR_MEDIA_REMOVED	((int)0x80182481)
#define SYSTEM_UPDATE_ERROR_HTTP_READ		((int)0x801824C0)

/* Segment analyzer interface attached to SystemUpdateDownloadObserver */
class SystemUpdateSegmentAnalyzer {
public:
	virtual ~SystemUpdateSegmentAnalyzer() {}
	virtual SystemUpdateResult Initialize(void) = 0;
	virtual SystemUpdateResult Feed(const void *data, SceUInt64 size, int *status) = 0;
	virtual SystemUpdateResult Finalize(void) = 0;
};

/* Primary observer interface implemented by IduUpdate for download jobs */
class SystemUpdateDownloadObserver {
public:
	virtual ~SystemUpdateDownloadObserver() {}
	virtual void OnDownloadStarted(SceInt64 totalSize) = 0;
	virtual void OnChunkWritten(SceInt64 writtenBytes) = 0;
	virtual void OnTransferSpeed(float bytesPerSec) = 0;
	virtual void OnProgress(int percent, SceInt64 remainingSec) = 0;
	virtual SceInt64 GetSavedOffset(void) = 0;
	virtual SystemUpdateResult OnSegmentReady(SceUInt64 segmentId) = 0;
	virtual bool ShouldRemoveOnCancel(void) = 0;

	SystemUpdateSegmentAnalyzer *m_analyzer;
};

/* Secondary observer interface implemented by IduUpdate for extract jobs */
class SystemUpdateExtractObserver : public safemode::WordProcessorListener {
public:
	virtual ~SystemUpdateExtractObserver() {}
	virtual SystemUpdateResult OnExtractStart(void) = 0;
#ifdef SYSTEM_UPDATE_EXTRACT_FEED_SEGMENT
	virtual SystemUpdateResult OnExtractData(const void *data, SceUInt64 size, int *outStatus) = 0;
#else
	virtual SystemUpdateResult OnExtractComplete(void) = 0;
#endif
	virtual SystemUpdateResult OnExtractError(void) = 0;
	virtual void OnExtractProgress(int percent, int remainingSec) = 0;
};

/* PUP validation helper (vtable 0x8102D398) */
class PupChecker {
public:
	virtual ~PupChecker() {}

	SystemUpdateResult CheckPupFile(const char *pupPath, bool checkVersion);
	SystemUpdateResult ReadPupVersion(const char *pupPath, paf::string *outVersion);
};

/* Local PUP check job (vtable 0x8102D3A8, size 0x3C) */
class SystemUpdateLocalCheckJob : public SystemUpdateJob {
public:
	SystemUpdateLocalCheckJob(SystemUpdateListener *listener, const char *pupPath,
				  paf::string *outVersion, paf::string *outPath);
	virtual ~SystemUpdateLocalCheckJob();

	virtual int Run();
	virtual void Finish(int result);

	const char *m_pupPath;
	paf::string *m_outVersion;
	paf::string *m_outPath;
};

struct SystemUpdateDownloadOption {
	int flags;
	int mode;
	int reserved;
};

/* Base PUP download job (vtable 0x8102D3C4, size 0x70) */
class SystemUpdateDownloadBaseJob : public SystemUpdateJob {
public:
	__attribute__((noinline)) SystemUpdateDownloadBaseJob(
		SystemUpdateDownloadObserver *observer,
		const char *destPath, SystemUpdateDownloadOption option);
	virtual ~SystemUpdateDownloadBaseJob();

	virtual void Cancel();
	virtual SystemUpdateResult Download(bool analyzeSegment, bool resume, bool *outCancelled);
	virtual void SetFile(paf::common::SharedPtr<paf::File> file);
	virtual SystemUpdateResult OnReadError(int readResult);

	const char *m_destPath;
	SceInt64 m_totalSize;
	SceInt64 m_resumeOffset;
	paf::common::SharedPtr<paf::File> m_file;
	SceInt64 m_minSegmentSize;
	SystemUpdateDownloadOption m_option;
	bool m_segmentAvailable;
	SystemUpdateSegmentAnalyzer *m_analyzer;
	SystemUpdateDownloadObserver *m_observer;
};

/* Abstract PUP download job (vtable 0x8102D3EC, size 0x7C) */
class SystemUpdatePupDownloadJob : public SystemUpdateDownloadBaseJob {
public:
	SystemUpdatePupDownloadJob(SystemUpdateDownloadObserver *observer,
				   const char *destPath, SystemUpdateDownloadOption option)
		: SystemUpdateDownloadBaseJob(observer, destPath, option),
		  m_running(false),
		  m_version(NULL),
		  m_url(NULL)
	{
	}
	virtual ~SystemUpdatePupDownloadJob();

	virtual int Run();
	virtual void Finish(int result);
	virtual void SetSource(const char *version, const char *url);
	virtual SystemUpdateResult OpenSource(const char *url) = 0;
	virtual SystemUpdateResult CheckResume(bool *outResume);
	virtual SystemUpdateResult PostDownload(bool cancelled);
	virtual SystemUpdateResult PreDownload(void);
	virtual SystemUpdateResult OnCancelled(void);

	static SystemUpdateResult RemovePupInfoFile(void);
	static SystemUpdateResult RemoveAllPupFiles(void);

	bool m_running;
	const char *m_version;
	const char *m_url;
};

/* Local PUP copy/download job (vtable 0x8102D42C, size 0x80) */
class SystemUpdateLocalPupDownloadJob : public SystemUpdatePupDownloadJob {
public:
	SystemUpdateLocalPupDownloadJob(SystemUpdateDownloadObserver *observer,
					const char *destPath, SystemUpdateDownloadOption option);
	virtual ~SystemUpdateLocalPupDownloadJob();

	virtual SystemUpdateResult OnReadError(int readResult);
	virtual SystemUpdateResult OpenSource(const char *path);
	virtual SystemUpdateResult PreDownload(void);
	virtual SystemUpdateResult OnCancelled(void);

	int m_reserved;
};

/* HTTP PUP download job (vtable 0x8102D46C, size 0x98) */
class SystemUpdateHttpPupDownloadJob : public SystemUpdatePupDownloadJob {
public:
	SystemUpdateHttpPupDownloadJob(SystemUpdateDownloadObserver *observer,
				       const char *destPath, SystemUpdateDownloadOption option);
	virtual ~SystemUpdateHttpPupDownloadJob();

	virtual SystemUpdateResult OnReadError(int readResult);
	virtual SystemUpdateResult OpenSource(const char *url);
	virtual SystemUpdateResult CheckResume(bool *outResume);
	virtual SystemUpdateResult PostDownload(bool cancelled);
	virtual SystemUpdateResult PreDownload(void);
	virtual SystemUpdateResult OnCancelled(void);
	virtual paf::HttpFile *CreateHttpFile(void);
	virtual SystemUpdateResult GetLastModified(paf::common::SharedPtr<paf::File> file,
						   paf::string *outLastModified);

	SystemUpdateCtrl *m_ctrl;
	int m_ctrlType;
	SceInt64 m_contentSize;
	paf::HttpFile *m_httpFile;
	int m_reserved;
};

/* PUP segment extraction job (vtable 0x8102D5C4, size 0x10040) */
class SystemUpdateExtractJob : public SystemUpdateJob {
public:
	SystemUpdateExtractJob(SystemUpdateExtractObserver *observer, const char *pupPath);
	virtual ~SystemUpdateExtractJob();

	virtual void Cancel();
	virtual int Run();
	virtual void Finish(int result);

	void SetSegmentId(SceUInt64 segmentId);

private:
	SystemUpdateResult ParseXmlSegment(SceUInt64 segmentId, SceUInt64 segmentSize);
	SystemUpdateResult ExtractSegment(SceUInt64 segmentId, SceUInt64 segmentSize);

	SceUInt64 m_segmentId;
	unsigned char m_buffer[0x10000];
	const char *m_pupPath;
	SystemUpdateExtractObserver *m_observer;
};

/* Path & updater_core helpers */
const char *systemUpdateGetPupPath(void);
const char *systemUpdateGetPupInfoPath(void);
const char *systemUpdateGetSwuPath(void);
SceUInt64 systemUpdateGetSegmentAnalysisSize(void);

/* PUP version & applicability helpers */
int systemUpdateCheckPupVersionStub(void);
int systemUpdateCheckPupApplicable(const char *pupPath, bool *outApplicable,
				   SystemUpdateResult *outResult);
SystemUpdateResult systemUpdateCheckDiffPupBaseVersion(void);

/* Plugin shutdown flag queried by SystemUpdateExtractJob::Finish */
bool iduUpdateIsShuttingDown(void);

#endif
