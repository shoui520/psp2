/*
 * SceAvContentHandler: module entry points and the exported host AV content API.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <kernel/error.h>
#include <kernel/threadmgr.h>
#include <thread/thread.h>
#include "avch_internal.h"
#include "avch_mtp_client_manager.h"
#include "avch_cell_source.h"

MtpClientManager *g_mtpClientManager;
AvContentHandlerBase *g_avContentHandler;

/* the last known host connection (0x81040F18, kept by the MTP status callback) */
class HostAvchHostInfo {
public:
	MtpClientStatus status;
	MtpClientHostVersion version;
	int hostKind;			/* avchClassifyHost() of status and version */
	int linkKind;
	int notifyState;		/* cleared on a host reset and on status event 9 */
	int sessionKind;
	int versionState;		/* worked out on first use: 1 usable, 2 version mismatch */
	SceUInt8 hostId[16];
	int hostType;
	bool valid;
};

/* created by the init export, which is not written yet */
paf::thread::RMutex *g_avchApiLock;		/* "SceAvchApiLock": one API call at a time */
paf::thread::RMutex *g_avchHostInfoLock;	/* "SceAvchHostInfoQLock" */
SceUID g_avchConnectEventFlag;			/* "SceAvchConnectEventFlag" */

static HostAvchHostInfo s_hostInfo;

/* set while a host connection this module asked for is under way */
static bool s_connectRequested;

/* connectEventFlag bits */
#define AVCH_CONNECT_EVENT_CONNECTED	0x1
#define AVCH_CONNECT_EVENT_CANCELED	0x2
#define AVCH_CONNECT_EVENT_DISCONNECTED	0x4

/* the host connected but is not registered with this console (no name in the error table) */
#define AVCH_ERROR_HOST_NOT_REGISTERED	((int)0x8010341A)

extern "C" int module_start(SceSize argSize, const void *argBlock)
{
	avchRunInitArray();
	return 0;
}

extern "C" int module_stop(SceSize argSize, const void *argBlock)
{
	avchRunFiniArray();
	return 0;
}

int HostAvchRecordAccessor::Update()
{
	HostContentCacheRequest request;
	request.parentOhfi = m_parentOhfi;
	request.index = m_index;
	request.cancelCb = NULL;
	request.cancelArg = NULL;
	request.timeout = 20;
	request.retryCount = 5;
	return AvContentHandlerBase::getContentCacheMgr()->waitForObject(request);
}

namespace {

/* reads a visualizer's record from the content cache off the UI thread */
class UpdateAccessorJob : public paf::common::SlotJobItem {
public:
	UpdateAccessorJob(paf::intrusive_ptr<HostAvchRecordAccessor> accessor, void *heap)
		: paf::common::SlotJobItem("UpdateAccessorJob", NULL),
		  m_accessor(accessor),
		  m_heap(heap),
		  m_result(0)
	{
	}

	virtual ~UpdateAccessorJob()
	{
	}

	virtual int Run()
	{
		m_result = m_accessor->Update();
		return m_result;
	}

	paf::intrusive_ptr<HostAvchRecordAccessor> m_accessor;
	void *m_heap;
	int m_result;
};

} /* anonymous namespace */

paf::intrusive_ptr<paf::ui::filelist::Visualizer> HostAvchVisualizerFactory::CreateVisualizer(
	paf::ui::Widget *parent, const HostAvchObjectInfo &object)
{
	return paf::intrusive_ptr<paf::ui::filelist::Visualizer>();
}

paf::intrusive_ptr<paf::ui::filelist::Visualizer> HostAvchVisualizerFactory::CreateVisualizer(
	paf::ui::Widget *parent, paf::intrusive_ptr<HostAvchRecordAccessor> accessor)
{
	return paf::intrusive_ptr<paf::ui::filelist::Visualizer>();
}

HostAvchVisualizer::HostAvchVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
				       paf::intrusive_ptr<HostAvchRecordAccessor> accessor,
				       const paf::IDParam &templateId,
				       const paf::IDParam &itemId)
	: filelist::BasicVisualizer(parent, plugin, templateId, itemId),
	  m_accessorJobSlots(),
	  m_recordAccessor(accessor),
	  m_heap(NULL)
{
	m_accessorJobSlots.SetRemovedFunction(&HostAvchVisualizer::AccessorJobRemovedCallback, this);
}

void HostAvchVisualizer::RequestRefresh()
{
}

void HostAvchVisualizer::RequestUpdate()
{
	paf::common::SharedPtr<paf::job::JobItem> job(
		new UpdateAccessorJob(m_recordAccessor, m_heap));
	m_accessorJobSlots.Enqueue(0, AvContentHandlerBase::getJobQueue(0), job);
}

void HostAvchVisualizer::OnAccessorUpdated()
{
}

void HostAvchVisualizer::AccessorJobRemovedCallback(uint32_t slotIndex,
						    paf::common::SharedPtr<paf::job::JobItem> job,
						    void *userdata)
{
	HostAvchVisualizer *self = static_cast<HostAvchVisualizer *>(userdata);
	self->OnAccessorJobRemoved(slotIndex, job);
}

void HostAvchVisualizer::OnAccessorJobRemoved(uint32_t slotIndex,
					      paf::common::SharedPtr<paf::job::JobItem> job)
{
	if (slotIndex == 0)
		OnAccessorUpdated();
}

/* 1: USB, 2: Wi-Fi, 0: neither or unknown */
int avchGetConnectionType(void)
{
	int ifMode = 0;

	if (g_mtpClientManager->GetCurrentInterface(&ifMode) != 0)
		return 0;
	if (ifMode == 1)
		return 1;
	if (ifMode == 2)
		return 2;
	return 0;
}

int avchConnectToHost(const SceUInt8 *hostId, int timeoutMode)
{
	int option = 0;

	if (timeoutMode == 1)
		option = 10000;
	s_connectRequested = true;
	return g_mtpClientManager->ConnectToRegisteredHost(hostId, option);
}

int avchGetAssignedHostId(SceUInt8 *hostId)
{
	MtpClientNetHost host;
	int ret;

	sce_paf_memset(&host, 0, sizeof(host));
	ret = g_mtpClientManager->GetAssignedHost(&host);
	if (ret == 0)
		sce_paf_memcpy(hostId, host.hostId, sizeof(host.hostId));
	return ret;
}

int avchSetFilter(int stage, const HostAvchCallback &filter)
{
	int ret;

	if (g_avContentHandler == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;
	ret = g_avContentHandler->setFilter(stage, filter);
	avchConvertError(&ret, NULL);
	return ret;
}

int avchSetFolderHandler(HostAvchFolderHandler *handler)
{
	if (g_avContentHandler == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;
	return g_avContentHandler->setFolderHandler(handler);
}

/* 1: USB, 2: PC/PS3 over the network, 3: transport 8, 4: nasne */
static int avchClassifyHost(const MtpClientStatus *status, const MtpClientHostVersion *version)
{
	int kind = 0;

	switch (status->transport) {
	case 1:
	case 10:
		kind = 1;
		break;
	case 8:
		kind = 3;
		break;
	case 9:
		kind = 2;
		if (sce_paf_strncmp(version->modelName, "nasne", sizeof(version->modelName)) == 0)
			kind = 4;
		break;
	case 11:
		kind = 4;
		break;
	default:
		if (status->transport >= 2 && status->transport <= 7)
			kind = 2;
		break;
	}
	return kind;
}

int avchGetHostKind(void)
{
	paf::thread::RMutex *lock = g_avchHostInfoLock;
	int kind;

	lock->Lock();
	kind = 0;
	if (s_hostInfo.valid)
		kind = s_hostInfo.hostKind;
	lock->Unlock();
	return kind;
}

int avchGetHostLinkKind(void)
{
	return s_hostInfo.linkKind;
}

int avchGetHostNotifyState(void)
{
	return s_hostInfo.notifyState;
}

int avchGetHostSessionKind(void)
{
	if (s_hostInfo.valid)
		return s_hostInfo.sessionKind;
	return 0;
}

int avchGetHostVersionState(void)
{
	int state;

	if (!s_hostInfo.valid)
		return 0;
	state = s_hostInfo.versionState;
	if (state != 0)
		return state;
	switch (s_hostInfo.version.result) {
	case 0:
		state = 1;
		break;
	case (int)0x8054001D:
	case (int)0x8054001E:
		state = 2;
		s_hostInfo.hostKind = 0;
		break;
	default:
		state = 0;
		break;
	}
	s_hostInfo.versionState = state;
	return state;
}

int avchGetCurrentHostKind(void)
{
	int kind = avchClassifyHost(&s_hostInfo.status, &s_hostInfo.version);

	if (s_hostInfo.status.transport == 8)
		return 2;
	return kind;
}

/* over Wi-Fi, (re)connects to the assigned host and waits for the connection */
static __attribute__((noinline)) int avchConnectWifiHost(void)
{
	int ret = 0;
	int ifMode = 0;
	MtpClientStatus status;
	SceUInt8 hostId[16];
	MtpClientNetHost host;

	g_mtpClientManager->GetCurrentInterface(&ifMode);
	if (ifMode != 2)
		return ret;
	ret = sceKernelClearEventFlag(g_avchConnectEventFlag, 0);
	if (ret != 0)
		return ret;
	sce_paf_memset(&status, 0, sizeof(status));
	ret = g_mtpClientManager->GetHostStatus(&status);
	if (ret != 0)
		return ret;
	if (s_connectRequested) {
		s_connectRequested = false;
		if (status.registered == 1)
			return ret;
	} else if (status.state == 4) {
		return ret;
	}
	sce_paf_memset(hostId, 0, sizeof(hostId));
	sce_paf_memset(&host, 0, sizeof(host));
	if (g_mtpClientManager->GetAssignedHost(&host) == 0)
		sce_paf_memcpy(hostId, host.hostId, sizeof(hostId));
	s_connectRequested = true;
	ret = g_mtpClientManager->ConnectToRegisteredHost(hostId, 0);
	if (ret == 0) {
		SceUInt32 outBits = 0;
		SceUInt32 timeout = 100000000;

		ret = sceKernelWaitEventFlag(g_avchConnectEventFlag,
					     AVCH_CONNECT_EVENT_CONNECTED | AVCH_CONNECT_EVENT_CANCELED |
					     AVCH_CONNECT_EVENT_DISCONNECTED,
					     SCE_KERNEL_EVF_WAITMODE_OR | SCE_KERNEL_EVF_WAITMODE_CLEAR_ALL,
					     &outBits, &timeout);
		if (ret == (int)SCE_KERNEL_ERROR_WAIT_TIMEOUT) {
			ret = SCE_AVCH_ERROR_HOST_NOT_RESPOND;
		} else if (ret == 0) {
			if (outBits & AVCH_CONNECT_EVENT_CANCELED) {
				ret = SCE_AVCH_ERROR_ABORTED;
			} else if (outBits & AVCH_CONNECT_EVENT_CONNECTED) {
				sce_paf_memset(&status, 0, sizeof(status));
				ret = g_mtpClientManager->GetHostStatus(&status);
				if (ret == 0) {
					if (status.state != 4 && status.state != 3)
						ret = SCE_AVCH_ERROR_HOST_NOT_RESPOND;
					else if (status.state == 4 && status.registered != 1)
						ret = AVCH_ERROR_HOST_NOT_REGISTERED;
				}
			} else if (outBits & AVCH_CONNECT_EVENT_DISCONNECTED) {
				ret = SCE_AVCH_ERROR_ABORTED;
			}
		}
	}
	return ret;
}

int avchGetNumOfObjects(SceUInt64 parent)
{
	HostAvchTryLock lock(g_avchApiLock);
	int ret = lock.getResult();

	if (ret != 0)
		return ret;
	if (g_avContentHandler == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;
	g_avContentHandler->clearCancel();
	ret = avchConnectWifiHost();
	if (ret != 0)
		return ret;
	ret = g_avContentHandler->getNumOfObjects(0, parent, 0, true);
	if (ret < 0)
		ret = avchConvertError(ret);
	return ret;
}

int avchGetPropertyValue(const int *propertyId, SceUInt64 ohfi, HostAvchPropertyValue *value)
{
	HostAvchTryLock lock(g_avchApiLock);
	int ret = lock.getResult();

	if (ret != 0)
		return ret;
	if (g_avContentHandler == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;
	g_avContentHandler->clearCancel();
	ret = avchConnectWifiHost();
	if (ret != 0)
		return ret;
	ret = g_avContentHandler->getPropertyValue(propertyId, ohfi, value);
	return avchConvertError(&ret, NULL);
}

int avchPause(void)
{
	HostAvchTryLock lock(g_avchApiLock);
	int ret = lock.getResult();

	if (ret != 0)
		return ret;
	if (g_avContentHandler == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;
	ret = g_avContentHandler->pause();
	return avchConvertError(&ret, NULL);
}

/* wakes a connect wait first, then cancels what the handler is doing (takes no API lock) */
int avchCancel(void)
{
	int ret;

	if (g_avContentHandler == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;
	ret = 0;
	sceKernelSetEventFlag(g_avchConnectEventFlag, AVCH_CONNECT_EVENT_CANCELED);
	ret = g_avContentHandler->cancel();
	avchConvertError(&ret, NULL);
	return ret;
}

int avchDeleteImportedObject(SceUInt64 ohfi, int mode)
{
	HostAvchTryLock lock(g_avchApiLock);
	int ret = lock.getResult();

	if (ret != 0)
		return ret;
	if (g_avContentHandler == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;
	g_avContentHandler->clearCancel();
	ret = g_avContentHandler->deleteImportedObject(ohfi, mode);
	if (ret == 0)
		g_avContentHandler->setAccessing(false);
	return avchConvertError(&ret, NULL);
}
