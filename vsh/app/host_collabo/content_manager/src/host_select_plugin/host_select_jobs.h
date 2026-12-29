/*
 * host_select_jobs.h: Async MTP job class declarations for host_select_plugin.
 * 3.650.011-TOOL: 0x8102cc68..0x8102e030
 */
#ifndef HOST_SELECT_JOBS_H
#define HOST_SELECT_JOBS_H

#include "host_select_plugin.h"

/* 0x8102cc68 */
class HsMtpJob : public HostSelectMtpJob {
public:
	HsMtpJob(HostSelectCallback *cb)
		: HostSelectMtpJob(hsGetJobQueue(), cb, "SceHostSelectMtp")
	{
	}

	virtual ~HsMtpJob() {}
};

void hsLaunchJob(HostSelectJobListener *job);

/* Callback interfaces for asynchronous plugin loading. */
template <class T>
class HsCallback1 {
public:
	virtual ~HsCallback1() {}
	virtual void Invoke(T *param) = 0;
};

class HsSysupchkSetupCallback : public HsCallback1<paf::Plugin::InitParam> {
public:
	virtual void Invoke(paf::Plugin::InitParam *outParam);
};

void hsLoadPluginAsync(HostSelectCallback *onComplete,
		       HsCallback1<paf::Plugin::InitParam> *onSetup,
		       HsCallback1<int> *onNotify);

/* 0x8102cce4 */
class HsPrepareConnectionJob : public HsMtpJob {
public:
	HsPrepareConnectionJob(HostSelectCallback *cb) : HsMtpJob(cb) {}
	virtual int Run();
};

/* 0x8102cdf0 */
class HsDisconnectJob : public HsMtpJob {
public:
	HsDisconnectJob(HostSelectCallback *cb) : HsMtpJob(cb) {}
	virtual int Run();
};

/* 0x8102ce38 */
class HsConnectHostJob : public HsMtpJob {
public:
	HsConnectHostJob(int connType, HostSelectCallback *cb)
		: HsMtpJob(cb), m_connType(connType)
	{
	}

	virtual int Run();

	int m_connType;
};

/* 0x8102cec4 */
class HsPollConnectionJob : public HsMtpJob {
public:
	HsPollConnectionJob(HostSelectCallback *cb) : HsMtpJob(cb) {}
	virtual int Run();
};

/* 0x8102d580 */
class HsRetryConnectionJob : public HsMtpJob {
public:
	HsRetryConnectionJob(HostSelectCallback *cb) : HsMtpJob(cb) {}
	virtual int Run();
};

/* 0x8102d07a */
class HsAssignAndConnectJob : public HsMtpJob {
public:
	HsAssignAndConnectJob(HostSelectCallback *cb) : HsMtpJob(cb) {}
	virtual int Run();
};

/* 0x8102d17a */
class HsStopDiscoveryJob : public HsMtpJob {
public:
	HsStopDiscoveryJob(HostSelectCallback *cb) : HsMtpJob(cb) {}
	virtual int Run();
};

/* 0x8102d1d0 */
class HsScanHostsJob : public HsMtpJob {
public:
	HsScanHostsJob(HostSelectCallback *cb) : HsMtpJob(cb) {}
	virtual int Run();
};

/* 0x8102d1e2 */
class HsRefreshOnlineHostsJob : public HsMtpJob {
public:
	HsRefreshOnlineHostsJob(HostSelectCallback *cb) : HsMtpJob(cb) {}
	virtual int Run();
};

/* 0x8102d2d0 */
class HsScanUnregisteredHostsJob : public HsMtpJob {
public:
	HsScanUnregisteredHostsJob(HostSelectCallback *cb) : HsMtpJob(cb) {}
	virtual int Run();
};

/* 0x8102d46c */
class HsRegisterHostJob : public HsMtpJob {
public:
	HsRegisterHostJob(HostDeviceEntry *entry, HostSelectCallback *cb)
		: HsMtpJob(cb), m_entry(entry)
	{
	}

	virtual int Run();

	HostDeviceEntry *m_entry;
};

/* 0x8102d488 */
class HsSubmitPinJob : public HsMtpJob {
public:
	HsSubmitPinJob(HostSelectCallback *cb) : HsMtpJob(cb) {}
	virtual int Run();
};

/* 0x8102d51c */
class HsStopRegisterJob : public HsMtpJob {
public:
	HsStopRegisterJob(HostSelectCallback *cb) : HsMtpJob(cb) {}
	virtual int Run();
};

/* 0x8102d52e */
class HsRegisterPs3Job : public HsMtpJob {
public:
	HsRegisterPs3Job(HostDeviceEntry *entry, HostSelectCallback *cb)
		: HsMtpJob(cb), m_entry(entry)
	{
	}

	virtual int Run();

	HostDeviceEntry *m_entry;
};

/* 0x8102d5a6 */
class HsUnregisterMarkedJob : public HsMtpJob {
public:
	HsUnregisterMarkedJob(HostSelectCallback *cb) : HsMtpJob(cb) {}
	virtual int Run();
};

#if FW_TYPE_CEX
class HsPcDownloadJob : public HsMtpJob {
public:
	HsPcDownloadJob(HostSelectCallback *cb) : HsMtpJob(cb) {}
	virtual int Run();
};
#endif

/* 0x8102d60a */
class HsCancelNetSessionJob : public HsMtpJob {
public:
	HsCancelNetSessionJob(HostSelectCallback *cb) : HsMtpJob(cb) {}
	virtual int Run();
};

#endif /* HOST_SELECT_JOBS_H */
