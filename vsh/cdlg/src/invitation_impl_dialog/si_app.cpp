/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * SiDialogApp application controller, manager lifecycle, page routing,
 * and CommonDialog work memory result/send-state serialization.
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <std/stdio.h>
#include <std/string.h>
#include <activity_drawobj.h>
#include "si_common.h"

extern "C" SceUID sceKernelGetProcessId(void);

namespace si_dlg {

namespace {

struct AppMgrStatusBuffer {
	SceUInt8 header[12];
	char titleId[116];
};

struct SurfaceMarginAccessor : public paf::graph::Surface {
	static void SetMargins(paf::graph::Surface *surface,
			       uint16_t left, uint16_t bottom, uint16_t right, uint16_t top)
	{
		SurfaceMarginAccessor *acc = static_cast<SurfaceMarginAccessor *>(surface);
		acc->m_margin_left = left;
		acc->m_margin_bottom = bottom;
		acc->m_margin_right = right;
		acc->m_margin_top = top;
	}
};

} /* anonymous namespace */

SiDialogApp::SiDialogApp(paf::Plugin *plugin)
	: m_plugin(plugin),
	  m_dialogStatus(0),
	  m_mainThreadId(-1),
	  m_resultErrorCode(0),
	  m_resultUserAction(1)
{
}

SiDialogApp::~SiDialogApp()
{
}

void SiDialogApp::SetResult(IntrusivePtr<SiInvitationEntry> entry,
			    IntrusivePtr<SiSessionEntry> session,
			    SceInt32 errorCode, SceInt32 userAction,
			    SceInt32 dialogStatus)
{
	m_resultItem = entry;
	m_resultSession = session;
	m_resultErrorCode = errorCode;
	m_resultUserAction = userAction;
	m_dialogStatus = dialogStatus;
}

SceInt32 SiDialogApp::SetupRecvPages()
{
	PageBase *listPage = new InvitationListPage();
	if (listPage == NULL) {
		m_resultErrorCode = kErrLackSslPool;
		return -1;
	}
	m_pageMgr->AddPage(IntrusivePtr<PageBase>(listPage));

	PageBase *getPage = new InvitationGetPage();
	if (getPage == NULL) {
		m_resultErrorCode = kErrLackSslPool;
		return -1;
	}
	m_pageMgr->AddPage(IntrusivePtr<PageBase>(getPage));

	PageBase *detailPage = new InvitationDetailPage();
	if (detailPage == NULL) {
		m_resultErrorCode = kErrLackSslPool;
		return -1;
	}
	m_pageMgr->AddPage(IntrusivePtr<PageBase>(detailPage));

	PageBase *memberPage = new MemberListPage();
	if (memberPage == NULL) {
		m_resultErrorCode = kErrLackSslPool;
		return -1;
	}
	m_pageMgr->AddPage(IntrusivePtr<PageBase>(memberPage));

	m_eventMgr.PostMain(EV_PAGE_ACTIVATE, PAGE_ID_INV_LIST);
	return 0;
}

void SiDialogApp::RestoreAddressList()
{
	for (SceInt32 i = 0; i < SCE_INVITATION_DIALOG_ADDRESS_USER_LIST_MAX_NUMBER; ++i) {
		if (m_state.addresses[i].handle.data[0] == '\0')
			break;
		IntrusivePtr<UserItem> user =
			m_dataMgr->GetOrCreateUser(m_state.addresses[i].handle.data);
		m_sendState.m_addedRecipients.push_back(user);
	}

	m_sendState.m_recipients.clear();
	for (SceUInt32 i = 0; i < m_state.sentNpIdCount; ++i) {
		IntrusivePtr<UserItem> user =
			m_dataMgr->GetOrCreateUser(m_state.sentNpId[i].handle.data);
		m_sendState.m_recipients.push_back(user);
	}

	m_eventMgr.PostMain(EV_PAGE_ACTIVATE, PAGE_ID_ADDRESS_LIST);
}

SceInt32 SiDialogApp::SetupSendPages()
{
	PageBase *sendPage = new InvitationSendPage();
	if (sendPage == NULL) {
		m_resultErrorCode = kErrLackSslPool;
		return -1;
	}
	m_pageMgr->AddPage(IntrusivePtr<PageBase>(sendPage));

	PageBase *addrPage = new AddressListPage();
	if (addrPage == NULL) {
		m_resultErrorCode = kErrLackSslPool;
		return -1;
	}
	m_pageMgr->AddPage(IntrusivePtr<PageBase>(addrPage));

	PageBase *onlineIdPage = new OnlineIdInputPage();
	if (onlineIdPage == NULL) {
		m_resultErrorCode = kErrLackSslPool;
		return -1;
	}
	m_pageMgr->AddPage(IntrusivePtr<PageBase>(onlineIdPage));

	if (m_dialogStatus <= 1) {
		UserItemListPayload *payload =
			new UserItemListPayload(m_sendState.m_recipients);
		m_eventMgr.PostMain(EV_PAGE_ACTIVATE, PAGE_ID_INV_SEND, 0,
				    IntrusivePtr<RefObj>(payload));
	} else {
		RestoreAddressList();
	}
	return 0;
}

void SiDialogApp::SeedSendState()
{
	if (m_param.dataParam == NULL)
		return;

	const SceInvitationDialogAddressParam &addrParam =
		m_param.dataParam->SendInfo.addressParam;

	if (addrParam.addressType == SCE_INVITATION_DIALOG_ADDRESS_TYPE_USERDISABLE) {
		const SceNpOnlineId *ids = addrParam.addressInfo.UserSelectDisableAddress.onlineIds;
		SceUInt32 count = addrParam.addressInfo.UserSelectDisableAddress.onlineIdsCount;
		for (SceUInt32 i = 0; i < count; ++i) {
			IntrusivePtr<UserItem> user = m_dataMgr->GetOrCreateUser(ids[i].data);
			m_sendState.m_recipients.push_back(user);
		}
	}

	m_sendState.m_addedRecipients.clear();
	m_sendState.m_body = m_state.savedBody;
	m_sendState.m_sessionId = m_state.savedSessionId;
}

void SiDialogApp::InitGraphics()
{
	arlGraphicsInit(0);

	paf::intrusive_ptr<paf::graph::Surface> tex =
		m_plugin->GetTexture(paf::IDParam(0x580EB100u));
	if (tex.get() != NULL)
		SurfaceMarginAccessor::SetMargins(tex.get(), 14, 0, 0, 5);

	tex = m_plugin->GetTexture(paf::IDParam(0x91661F69u));
	if (tex.get() != NULL)
		SurfaceMarginAccessor::SetMargins(tex.get(), 0, 0, 14, 5);
}

__attribute__((noinline)) SceInt32 SiDialogApp::OpenInitialPages()
{
	InitGraphics();

	if (!m_dataMgr->IsSignedIn()) {
		PageBase::SwitchToErrorOnlyPage(kErrNotSignedIn, 0x42D4C19Bu);
		return -1;
	}

	if (EnqueueInitServiceTask() != 0) {
		PageBase::SwitchToErrorOnlyPage(kErrParentalControl, 0xC51AA4A4u);
		return -1;
	}

	SceInt32 ret = -1;
	if (m_param.mode == SCE_INVITATION_DIALOG_MODE_SEND) {
		SeedSendState();
		ret = SetupSendPages();
	} else if (m_param.mode == SCE_INVITATION_DIALOG_MODE_RECV) {
		ret = SetupRecvPages();
	} else {
		m_resultErrorCode = kErrInvalidMode;
		PageBase::SwitchToErrorOnlyPage(-1, 0xC51AA4A4u);
		return -1;
	}

	if (ret != 0) {
		PageBase::SwitchToErrorOnlyPage(m_resultErrorCode, 0xC51AA4A4u);
		return -1;
	}
	return 0;
}

SceInt32 SiDialogApp::InitManagers()
{
	SceInt32 ret = m_eventMgr.Start();
	if (ret != 0) {
		m_resultErrorCode = ret;
		return -1;
	}

	m_dataMgr = new SiDataManager();
	if (m_dataMgr.Get() == NULL) {
		m_resultErrorCode = kErrLackSslPool;
		return -1;
	}
	m_dataMgr->Initialize();

	m_serviceClient = new SiServiceClient();
	if (m_serviceClient.Get() == NULL) {
		m_resultErrorCode = kErrLackSslPool;
		return -1;
	}
	if (m_serviceClient->CreateCore() != 0) {
		m_resultErrorCode = kErrCoreCreateFailed;
		return -1;
	}

	m_taskMgr = new TaskManager();
	if (m_taskMgr.Get() == NULL) {
		m_resultErrorCode = kErrLackSslPool;
		return -1;
	}
	if (m_taskMgr->Start() == -1) {
		m_resultErrorCode = kErrThreadStart;
		return -1;
	}

	m_pageMgr = new PageManager();
	if (m_pageMgr.Get() == NULL) {
		m_resultErrorCode = kErrLackSslPool;
		return -1;
	}
	m_pageMgr->Register();

	m_dialogMgr = new DialogManager();
	if (m_dialogMgr.Get() == NULL) {
		m_resultErrorCode = kErrLackSslPool;
		return -1;
	}
	m_dialogMgr->Register();

	m_networkMgr = new NetworkManager();
	if (m_networkMgr.Get() == NULL) {
		m_resultErrorCode = kErrLackSslPool;
		return -1;
	}
	if (m_networkMgr->Start() == -1) {
		m_resultErrorCode = kErrThreadStart;
		return -1;
	}

	return 0;
}

SceInt32 SiDialogApp::QueryTitleInfo()
{
	AppMgrStatusBuffer statusBuf;
	sce_paf_memset(&statusBuf, 0, sizeof(statusBuf));
	SceInt32 ret = sceAppMgrGetStatusByName(NULL, &statusBuf);
	if (ret != 0) {
		m_resultErrorCode = ret;
		return -1;
	}

	m_titleIdStr = statusBuf.titleId;

	char titleName[52];
	sce_paf_memset(titleName, 0, sizeof(titleName));
	SceUID pid = sceKernelGetProcessId();
	sceAppMgrAppParamGetString(pid, 10, titleName, sizeof(titleName));
	if (sce_paf_strlen(titleName) == 0)
		sce_paf_strncpy(titleName, statusBuf.titleId, sizeof(titleName) - 1);

	if (sce_paf_strlen(titleName) == 0) {
		m_resultErrorCode = kErrTitleInfoFailed;
		return -1;
	}

	m_titleNameStr = titleName;
	return 0;
}

SceInt32 SiDialogApp::QueryCommId()
{
	char commBuf[16];
	sce_paf_memset(commBuf, 0, 13);
	SceUID pid = sceKernelGetProcessId();
	sceAppMgrAppParamGetString(pid, 7, commBuf, 13);
	if (sce_paf_strlen(commBuf) == 0) {
		sce_paf_snprintf(commBuf, 13, "%s_%02d", m_commId.data,
				 static_cast<int>(m_commId.num));
	}

	if (sce_paf_strlen(commBuf) < 2) {
		m_resultErrorCode = kErrCommIdFailed;
		return -1;
	}

	m_commIdStr = commBuf;
	return 0;
}

SceInt32 SiDialogApp::Initialize(const InvitationPluginState *state,
				 const SceInvitationDialogParam *param,
				 const SceNpCommunicationId *commId)
{
	m_mainThreadId = sceKernelGetThreadId();
	m_dialogStatus = state->dialogStatus;
	m_param = *param;
	m_state = *state;
	m_commId = *commId;

	if (QueryCommId() != 0 || QueryTitleInfo() != 0 || InitManagers() != 0) {
		if (m_resultErrorCode == 0)
			m_resultErrorCode = -1;
		return -1;
	}

	if (OpenInitialPages() != 0 && m_resultErrorCode == 0)
		m_resultErrorCode = -1;
	return 0;
}

SceInt32 SiDialogApp::ShutdownManagers()
{
	if (m_serviceClient.Get() != NULL)
		m_serviceClient->AbortCurrent();
	m_eventMgr.ClearListeners();

	if (m_dialogMgr.Get() != NULL) {
		m_dialogMgr->Unregister();
		m_dialogMgr.Reset(NULL);
	}
	if (m_pageMgr.Get() != NULL) {
		m_pageMgr->Unregister();
		m_pageMgr.Reset(NULL);
	}
	if (m_networkMgr.Get() != NULL) {
		m_networkMgr->Stop();
		m_networkMgr.Reset(NULL);
	}
	if (m_taskMgr.Get() != NULL) {
		m_taskMgr->Stop();
		m_taskMgr.Reset(NULL);
	}
	if (m_serviceClient.Get() != NULL) {
		m_serviceClient->DestroyCore();
		m_serviceClient.Reset(NULL);
	}
	if (m_dataMgr.Get() != NULL) {
		m_dataMgr->Terminate();
		m_dataMgr.Reset(NULL);
	}

	return m_eventMgr.Stop();
}

SceInt32 SiDialogApp::Terminate()
{
	ShutdownManagers();
	arlGraphicsTerm();
	return 0;
}

bool SiDialogApp::IsMainThread() const
{
	return sceKernelGetThreadId() == m_mainThreadId;
}

void SiDialogApp::WriteDialogResults(CommonDialogInvitationParam *work)
{
	sce_paf_memset(work->pluginHeader, 0, 0x30u);
	work->errorCode = m_resultErrorCode;
	work->result = static_cast<SceCommonDialogResult>(m_resultUserAction);
	work->dialogStatus = m_dialogStatus;
}

void SiDialogApp::UpdateSendState(const SendState &state)
{
	m_sendState.m_recipients = state.m_recipients;
	m_sendState.m_addedRecipients = state.m_addedRecipients;
	m_sendState.m_body = state.m_body;
	m_sendState.m_sessionId = state.m_sessionId;
}

void SiDialogApp::SetAddedRecipients(const paf::vector<IntrusivePtr<UserItem> > &users)
{
	m_sendState.m_addedRecipients = users;
}

void SiDialogApp::WriteSendData(CommonDialogInvitationParam *work)
{
	sce_paf_memset(work->addresses, 0, sizeof(work->addresses));
	sce_paf_memset(work->pluginSendState, 0, 65);
	sce_paf_memset(work->pluginSendState + 66, 0, 0x402u);

	work->sentNpIdCount = 0;
	for (SceSize i = 0; i < m_sendState.m_recipients.size(); ++i) {
		SceNpId npId;
		sce_paf_memset(&npId, 0, sizeof(npId));
		sce_paf_strncpy(npId.handle.data,
				m_sendState.m_recipients[i]->m_onlineId.c_str(), 16);
		work->sentNpId[work->sentNpIdCount++] = npId;
	}

	work->addressCount = 0;
	for (SceSize i = 0; i < m_sendState.m_addedRecipients.size(); ++i) {
		SceNpId npId;
		sce_paf_memset(&npId, 0, sizeof(npId));
		sce_paf_strncpy(npId.handle.data,
				m_sendState.m_addedRecipients[i]->m_onlineId.c_str(), 16);
		work->addresses[work->addressCount++] = npId;
	}

	sce_paf_strncpy(reinterpret_cast<char *>(work->pluginSendState),
			m_sendState.m_sessionId.c_str(), 64);
	sce_paf_wcsncpy(reinterpret_cast<wchar_t *>(work->pluginSendState + 66),
			m_sendState.m_body.c_str(), 512);
}

} /* namespace si_dlg */
