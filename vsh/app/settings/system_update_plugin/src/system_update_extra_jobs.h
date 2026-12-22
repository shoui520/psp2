/*
 * system_update_extra_jobs.h: Settings-specific system_update job subclasses
 * (MTP local check, no-copy PUP download, MTP PUP download, COM modem update list).
 * Covers 0x810d09d0..0x810d0c2c, 0x810d1d5c..0x810d1e30, 0x810d2a70..0x810d2e68,
 * and 0x810d40b0..0x810d4940 (CEX).
 */
#ifndef SYSTEM_UPDATE_EXTRA_JOBS_H
#define SYSTEM_UPDATE_EXTRA_JOBS_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <vsh/app/shell/src/idu_update_plugin/idu_update_jobs.h>
#include <system_update/system_update_download_updatelist.h>

/* MTP local PUP check job (vtable 0x81285C28, size 0x3C) */
class SystemUpdateMtpLocalCheckJob : public SystemUpdateJob {
public:
	SystemUpdateMtpLocalCheckJob(SystemUpdateListener *listener,
				     const char *pupPath,
				     paf::string *outVersion,
				     paf::string *outPath);
	virtual ~SystemUpdateMtpLocalCheckJob();

	virtual int Run();
	virtual void Finish(int result);

	const char *m_pupPath;
	paf::string *m_outVersion;
	paf::string *m_outPath;
};

/* No-copy local PUP job (vtable 0x81285CEC, size 0x80) */
class SystemUpdateNoCopyPupDownloadJob : public SystemUpdatePupDownloadJob {
public:
	SystemUpdateNoCopyPupDownloadJob(SystemUpdateDownloadObserver *observer,
					 const char *destPath,
					 SystemUpdateDownloadOption option);
	virtual ~SystemUpdateNoCopyPupDownloadJob();

	virtual int Run();
	virtual SystemUpdateResult OpenSource(const char *url);

	int m_reserved;
};

/* MTP PUP download job (vtable 0x81285D74, size 0xA0) */
class SystemUpdateMtpPupDownloadJob : public SystemUpdateHttpPupDownloadJob {
public:
	SystemUpdateMtpPupDownloadJob(SystemUpdateDownloadObserver *observer,
				      const char *destPath,
				      SystemUpdateDownloadOption option,
				      int mtpType);
	virtual ~SystemUpdateMtpPupDownloadJob();

	virtual SystemUpdateResult OnReadError(int readResult);
	virtual SystemUpdateResult OpenSource(const char *url);
	virtual SystemUpdateResult PreDownload(void);
	virtual SystemUpdateResult OnCancelled(void);
	virtual paf::HttpFile *CreateHttpFile(void);
	virtual SystemUpdateResult GetLastModified(paf::common::SharedPtr<paf::File> file,
						   paf::string *outLastModified);

	int m_mtpType;	/* +0x9C */
};

/* COM (3G modem firmware) update list download job (vtable 0x81285ECC, size 0x78) */
class SystemUpdateComListDownloadJob : public SystemUpdateDownloadJob {
public:
	SystemUpdateComListDownloadJob(SystemUpdateListener *listener,
				       paf::string *version,
				       paf::string *url,
				       SystemUpdateList *list,
				       int type);
	virtual ~SystemUpdateComListDownloadJob();

	virtual void Finish(int result);
	virtual SystemUpdateResult Download(bool *reserved);
	virtual SystemUpdateResult PostCheck(void);

	paf::string *m_url;		/* +0x48 */
	paf::string *m_version;		/* +0x4C */
	paf::string m_typeName;		/* +0x50 */
	int m_comVersion;		/* +0x5C */
	paf::string m_comUrl;		/* +0x60 */
	int m_comState;			/* +0x6C */
	SceInt64 m_comSize;		/* +0x70 */
};

/* Helpers for base job setters (0x810d2450, 0x810d2f7a) and debug update flags (0x810d76b4) */
void systemUpdateHttpJobSetCtrlType(SystemUpdateHttpPupDownloadJob *job, int ctrlType);
void systemUpdateDownloadJobSet3gCallback(SystemUpdateDownloadJob *job,
					  int (*func)(int, void *), void *arg);
SystemUpdateResult systemUpdateGetDebugRegFlag(int flagType, bool *outEnabled);

#endif
