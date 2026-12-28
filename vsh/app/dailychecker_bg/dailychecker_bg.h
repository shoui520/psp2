/*
 * dailychecker_bg.h: Core definitions, error codes, and base job class for
 * SceDailyCheckerBg (vs0:app/NPXS10079/eboot.bin).
 */
#ifndef DAILYCHECKER_BG_H
#define DAILYCHECKER_BG_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/list>
#include <std/string>
#include <common/shared_ptr.h>
#include <buffer/buffer.h>
#include <job/job.h>
#include <thread/thread.h>

/* SceDailyCheckerBg internal error codes (values from IDA) */
#define DAILYCHECKER_ERROR_NOT_INITIALIZED	((SceInt32)0x80107300)
#define DAILYCHECKER_ERROR_NO_MEMORY		((SceInt32)0x80107301)
#define DAILYCHECKER_ERROR_INVALID_ARG		((SceInt32)0x80107302)
#define DAILYCHECKER_ERROR_DUPLICATE		((SceInt32)0x80107306)
#define DAILYCHECKER_ERROR_NO_JOB		((SceInt32)0x80107307)
#define DAILYCHECKER_ERROR_CANCELED		((SceInt32)0x80107312)
#define DAILYCHECKER_ERROR_NO_POWER		((SceInt32)0x80107313)
#define DAILYCHECKER_ERROR_NO_MEMCARD		((SceInt32)0x80107314)
#define DAILYCHECKER_ERROR_NO_SPACE		((SceInt32)0x80107315)
#define DAILYCHECKER_ERROR_BGDL_FULL		((SceInt32)0x80107316)
#define DAILYCHECKER_ERROR_NOT_SIGNED_IN	((SceInt32)0x8010731B)
#define DAILYCHECKER_ERROR_NO_CONTENT		((SceInt32)0x8010731C)
#define DAILYCHECKER_ERROR_URL_INFO		((SceInt32)0x8010731D)
#define DAILYCHECKER_ERROR_IMAGE		((SceInt32)0x80107320)
#define DAILYCHECKER_ERROR_ALREADY_EXISTS	((SceInt32)0x80107327)

#define DAILYCHECKER_ERROR_PSM_INIT		((SceInt32)0x80107503)

#define DAILYCHECKER_ERROR_RD_NOT_INIT		((SceInt32)0x80107350)
#define DAILYCHECKER_ERROR_RD_CANCELED		((SceInt32)0x80107352)
#define DAILYCHECKER_ERROR_RD_DISABLED		((SceInt32)0x80107354)
#define DAILYCHECKER_ERROR_RD_NO_SPACE		((SceInt32)0x80107356)
#define DAILYCHECKER_ERROR_RD_BGDL_FULL		((SceInt32)0x80107357)
#define DAILYCHECKER_ERROR_RD_NO_NET		((SceInt32)0x80107358)
#define DAILYCHECKER_ERROR_RD_NOT_SIGNED_IN	((SceInt32)0x80107359)
#define DAILYCHECKER_ERROR_RD_UNSUPPORTED	((SceInt32)0x80107364)
#define DAILYCHECKER_ERROR_RD_SERVER		((SceInt32)0x80107365)
#define DAILYCHECKER_ERROR_RD_NET_FAIL		((SceInt32)0x80107366)
#define DAILYCHECKER_ERROR_RD_DUPLICATE		((SceInt32)0x80107367)
#define DAILYCHECKER_ERROR_RD_INSTALLED		((SceInt32)0x80107368)
#define DAILYCHECKER_ERROR_RD_INVALID_DATA	((SceInt32)0x80107369)
#define DAILYCHECKER_ERROR_RD_LOW_SPACE		((SceInt32)0x8010736A)
#define DAILYCHECKER_ERROR_RD_NO_FLAG		((SceInt32)0x8010736B)
#define DAILYCHECKER_ERROR_RD_ALREADY_EXISTS	((SceInt32)0x8010736C)
#define DAILYCHECKER_ERROR_RD_NET_TIMEOUT	((SceInt32)0x8010736D)
#define DAILYCHECKER_ERROR_RD_RIF_WRITE		((SceInt32)0x8010736E)

/* Base class tracking live jobs so they can be canceled on PFS process start */
class DailyCheckerJobBase : public paf::job::JobItem {
public:
	DailyCheckerJobBase(const char *name, const paf::job::JobItem::Option *option);
	virtual ~DailyCheckerJobBase();

	virtual int Run(void) = 0;
	virtual void Finish(int result) = 0;
	virtual bool ShouldRun(void);
	virtual bool IsCritical(void);

	static void CancelNonCriticalJobs(void);

private:
	static paf::list<DailyCheckerJobBase *> s_jobs;
	static paf::thread::RMutex s_mutex;
};

/* Resource helpers (dailychecker_bg_main.cpp) */
int dcResourceInit(void);
int dcResourceGetString(SceUInt32 id, paf::string *out);

/* Common utility helpers (dailychecker_bg_util.cpp) */
bool dcRegCheckIntOne(const char *category, const char *name);
bool dcIsAutoUpdateEnabled(void);
bool dcIsPsPlusMember(void);
bool dcIsActivated(SceUInt32 minType);
bool dcIsNpSignedIn(void);
bool dcIsPowerOnline(void);
bool dcIsUx0Mounted(void);
SceUInt64 dcGetUx0FreeSpace(void);
int dcHttpFetch(const char *url, void *buf, SceSize bufSize, SceInt64 *outSize);
int dcExtractTitleIdFromContentId(const char *contentId, paf::string *outTitleId);
SceUInt64 dcGetAccountId(bool refresh);
int dcGetSystemLanguage(void);

struct DcDownloadSessionGuard {
	DcDownloadSessionGuard();
	~DcDownloadSessionGuard();
};

/* BGDL client wrapper (dailychecker_bg_bgdl.cpp) */
struct DcBgdlClientGuard {
	DcBgdlClientGuard();
	~DcBgdlClientGuard();
};
int dcBgdlRequestDownload(const char *url, const char *productId, const char *iconPath,
			  const char *sigPath, const char *titleName, bool flag);
int dcBgdlCheckFreeSlots(void);
int dcBgdlCheckDuplicate(const char *titleId);
int dcBgdlCheckTitle(const char *titleId, const char *productId, const char *iconPath,
		     const char *titleName);

/* SceNpCommerce2 DRM content info wrapper (dailychecker_bg_commerce.cpp) */
struct DcCommerceSession {
	bool npInitialized;
	bool kdcLoaded;
	bool sessionCreated;
	SceUInt8 responseBuf[0x10000];
	SceUInt8 kdcWork[0x8001];
	SceSize responseSize;
	SceUInt32 ctxId;
	SceUInt32 reqId;
};
typedef char DcCommerceSessionSize[sizeof(DcCommerceSession) == 0x18010 ? 1 : -1];

struct DcDrmContentInfoResult {
	SceUInt8 data[0x64];
	SceUInt32 count;
	SceUInt8 tail[0x34];
};

struct DcDrmContentEntry {
	SceUInt8 commonData[0x5C];
	const char *recordId;
	SceUInt32 valueA;
	SceUInt32 kind;			/* +0x64 */
	SceUInt32 valueC;
	SceUInt32 reservedAlign;
	SceUInt64 rawA;
	SceUInt64 dateA;
	SceUInt64 dateB;
	SceUInt32 flagA;
	SceUInt32 dateAlign;
	SceUInt64 dateC;
	SceUInt64 dateD;
	SceUInt32 valueD;
	SceUInt32 flagB;
	const char *textA;
	const char *textB;		/* +0xAC: selected when kind == 1 */
	const char *textC;
	const char *textD;
	const char *textE;
	const char *textF;
	SceUInt32 valueE;
	SceUInt32 valueF;
	SceUInt64 rawB;
	SceUInt32 countOfA;
	const char *textG;
	const char *textH;
	const char *textI;		/* +0xDC: selected when kind != 1 */
	SceUInt32 mark;
	const char *textJ;
	const char *textK;
	SceUInt64 rawC;
	SceUInt32 countOfB;
	SceUInt32 valueG;
};
typedef char DcDrmContentEntrySize[sizeof(DcDrmContentEntry) == 0x100 ? 1 : -1];

struct DcCommerceGuard {
	DcCommerceGuard();
	~DcCommerceGuard();
};
int dcCommerceGetDrmContentInfo(void *outResult, const void *startPosition, int skuIds,
				int skuCount, bool autoDownload, int serviceId, int rewardIds,
				int maxCount, int drmContentType);
int dcCommerceGetDrmContentData(int index, const char *outPath, bool flag);
int dcCommerceGetDrmContentSize(const char *contentId,
				paf::common::SharedPtr<paf::MallocBuffer> *outBuf, bool flag);
void dcCommerceAbort(void);
const char *dcDrmEntryGetValue(const DcDrmContentEntry *entry);

/* Notification / icon helpers (dailychecker_bg_notify.cpp) */
int dcLoadDdsBuffer(const char *path, paf::common::SharedPtr<paf::MallocBuffer> *outBuf);
int dcConvertImageToDdsBuffer(const char *path,
			      paf::common::SharedPtr<paf::MallocBuffer> *outBuf);
int dcSaveImageAsDds(const char *src, const char *dst);
int dcSendPreorderNotification(const char *titleId, const char *iconPath, const char *title,
			       int status, bool isAuto);

/* Job classes */
class CalendarSyncJob : public DailyCheckerJobBase {
public:
	CalendarSyncJob();
	virtual ~CalendarSyncJob();
	virtual int Run(void);
	virtual void Finish(int result);
	virtual bool ShouldRun(void);
	virtual bool IsCritical(void);
};

class CompatJob : public DailyCheckerJobBase {
public:
	CompatJob();
	virtual ~CompatJob();
	virtual int Run(void);
	virtual void Finish(int result);
	virtual bool IsCritical(void);
};

class UpdateLaunchableListJob : public DailyCheckerJobBase {
public:
	UpdateLaunchableListJob();
	virtual ~UpdateLaunchableListJob();
	virtual int Run(void);
	virtual void Finish(int result);
	virtual bool IsCritical(void);
};

class PodlJob : public DailyCheckerJobBase {
public:
	PodlJob();
	virtual ~PodlJob();
	virtual int Run(void);
	virtual void Finish(int result);
};

class SystemUpdateCheckJob : public DailyCheckerJobBase {
public:
	SystemUpdateCheckJob();
	virtual ~SystemUpdateCheckJob();
	virtual int Run(void);
	virtual void Finish(int result);
	virtual bool ShouldRun(void);
	virtual bool IsCritical(void);
};

class TrophySyncJob : public DailyCheckerJobBase {
public:
	TrophySyncJob();
	virtual ~TrophySyncJob();
	virtual void Cancel(void);
	virtual int Run(void);
	virtual void Finish(int result);
	virtual bool ShouldRun(void);
	virtual bool IsCritical(void);

private:
	paf::thread::Mutex m_mutex;
	SceInt32 m_handle;
};

class PsmJob : public DailyCheckerJobBase {
public:
	PsmJob();
	virtual ~PsmJob();
	virtual int Run(void);
	virtual void Finish(int result);
};

class UpdateCheckJob : public DailyCheckerJobBase {
public:
	UpdateCheckJob();
	virtual ~UpdateCheckJob();
	virtual int Run(void);
	virtual void Finish(int result);
	virtual bool ShouldRun(void);
	virtual bool IsCritical(void);
};

class UpdateLicenseJob : public DailyCheckerJobBase {
public:
	UpdateLicenseJob();
	virtual ~UpdateLicenseJob();
	virtual int Run(void);
	virtual void Finish(int result);
	virtual bool ShouldRun(void);
	virtual bool IsCritical(void);
};

class UpdateAddContLicenseJob : public DailyCheckerJobBase {
public:
	UpdateAddContLicenseJob();
	virtual ~UpdateAddContLicenseJob();
	virtual int Run(void);
	virtual void Finish(int result);
	virtual bool ShouldRun(void);
	virtual bool IsCritical(void);
};

class RemoteDownloadJob : public DailyCheckerJobBase {
public:
	RemoteDownloadJob();
	virtual ~RemoteDownloadJob();
	virtual void Cancel(void);
	virtual int Run(void);
	virtual void Finish(int result);
};

class UploadSavedataVitaJob : public DailyCheckerJobBase {
public:
	UploadSavedataVitaJob();
	virtual ~UploadSavedataVitaJob();
	virtual void Cancel(void);
	virtual int Run(void);
	virtual void Finish(int result);
	virtual bool ShouldRun(void);
	virtual bool IsCritical(void);

private:
	paf::thread::Mutex m_mutex;
	bool m_servicesStarted;
	bool m_runStarted;
};

#endif /* DAILYCHECKER_BG_H */
