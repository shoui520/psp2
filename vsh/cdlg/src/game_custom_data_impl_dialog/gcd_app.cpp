/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * GcdDialogApp application controller, manager lifecycle, page routing,
 * and CommonDialog work memory result/send-state serialization.
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <std/stdio.h>
#include <std/string.h>
#include <activity_drawobj.h>
#include "gcd_common.h"

extern "C" SceUID sceKernelGetProcessId(void);

namespace gcd_dlg {

namespace {

struct AppMgrStatusBuffer {
	SceUInt8 header[12];
	char titleId[116];
};

} /* anonymous namespace */

GcdDialogApp::GcdDialogApp(paf::Plugin *plugin)
	: m_plugin(plugin),
	  m_dialogStatus(0),
	  m_mainThreadId(-1),
	  m_resultErrorCode(0),
	  m_resultUserAction(1)
{
}

GcdDialogApp::~GcdDialogApp()
{
}

void GcdDialogApp::SetResult(IntrusivePtr<GcdItemEntry> entry, SceInt32 errorCode,
			     SceInt32 userAction, SceInt32 dialogStatus)
{
	m_resultItem = entry;
	m_resultErrorCode = errorCode;
	m_resultUserAction = userAction;
	m_dialogStatus = dialogStatus;
}

void GcdDialogApp::OpenErrorOnlyPage(SceInt32 errorCode, SceUInt32 msgResId)
{
	if (errorCode != 0)
		m_resultErrorCode = errorCode;

	ErrorOnlyPage *page = new ErrorOnlyPage(errorCode, msgResId);
	if (page == NULL) {
		GetApp()->SetResult(IntrusivePtr<GcdItemEntry>(), errorCode, 2, 1);
		GetApp()->GetEventMgr().PostMain(EV_APP_FINISH);
	}
	m_pageMgr->AddPage(IntrusivePtr<PageBase>(page));
	m_eventMgr.PostMain(EV_PAGE_ACTIVATE, PAGE_ID_ERROR_ONLY);
}

SceInt32 GcdDialogApp::SetupRecvPages()
{
	PageBase *listPage = new DataListPage();
	if (listPage == NULL) {
		m_resultErrorCode = kErrLackSslPool;
		return -1;
	}
	m_pageMgr->AddPage(IntrusivePtr<PageBase>(listPage));

	PageBase *getPage = new DataGetPage();
	if (getPage == NULL) {
		m_resultErrorCode = kErrLackSslPool;
		return -1;
	}
	m_pageMgr->AddPage(IntrusivePtr<PageBase>(getPage));

	PageBase *detailPage = new DataDetailPage();
	if (detailPage == NULL) {
		m_resultErrorCode = kErrLackSslPool;
		return -1;
	}
	m_pageMgr->AddPage(IntrusivePtr<PageBase>(detailPage));

	m_eventMgr.PostMain(EV_PAGE_ACTIVATE, PAGE_ID_DATA_LIST);
	return 0;
}

void GcdDialogApp::RestoreAddressList()
{
	for (SceInt32 i = 0; i < SCE_GAME_CUSTOM_DATA_DIALOG_ADDRESS_USER_LIST_MAX_NUMBER; ++i) {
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

SceInt32 GcdDialogApp::SetupSendPages()
{
	PageBase *sendPage = new DataSendPage();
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
		m_eventMgr.PostMain(EV_PAGE_ACTIVATE, PAGE_ID_DATA_SEND, 0,
				    IntrusivePtr<RefObj>(payload));
	} else {
		RestoreAddressList();
	}
	return 0;
}

void GcdDialogApp::SeedSendState()
{
	if (m_param.dataParam == NULL)
		return;

	const SceGameCustomDataDialogAddressParam &addrParam =
		(m_param.mode == SCE_GAME_CUSTOM_DATA_DIALOG_MODE_SEND_URL)
			? m_param.dataParam->SendUrlInfo.addressParam
			: m_param.dataParam->SendInfo.addressParam;

	if (addrParam.addressType == SCE_GAME_CUSTOM_DATA_DIALOG_ADDRESS_TYPE_USERDISABLE) {
		const SceNpOnlineId *ids = addrParam.addressInfo.UserSelectDisableAddress.onlineIds;
		SceUInt32 count = addrParam.addressInfo.UserSelectDisableAddress.onlineIdsCount;
		for (SceUInt32 i = 0; i < count; ++i) {
			IntrusivePtr<UserItem> user = m_dataMgr->GetOrCreateUser(ids[i].data);
			m_sendState.m_recipients.push_back(user);
		}
	}

	m_sendState.m_addedRecipients.clear();
	m_sendState.m_body = m_state.savedBody;
}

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

void GcdDialogApp::InitGraphics()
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

SceInt32 GcdDialogApp::OpenInitialPages()
{
	InitGraphics();

	if (!m_dataMgr->IsSignedIn()) {
		OpenErrorOnlyPage(kErrNotSignedIn, 0x42D4C19Bu);
		return -1;
	}

	if (EnqueueInitServiceTask() != 0) {
		OpenErrorOnlyPage(kErrParentalControl, 0xC51AA4A4u);
		return -1;
	}

	SceInt32 ret = -1;
	switch (m_param.mode) {
	case SCE_GAME_CUSTOM_DATA_DIALOG_MODE_SEND:
	case SCE_GAME_CUSTOM_DATA_DIALOG_MODE_SEND_URL:
		SeedSendState();
		ret = SetupSendPages();
		break;
	case SCE_GAME_CUSTOM_DATA_DIALOG_MODE_RECV:
		ret = SetupRecvPages();
		break;
	default:
		m_resultErrorCode = kErrInvalidMode;
		OpenErrorOnlyPage(0, 0xC51AA4A4u);
		return -1;
	}

	if (ret != 0) {
		OpenErrorOnlyPage(0, 0xC51AA4A4u);
		return -1;
	}
	return 0;
}

SceInt32 GcdDialogApp::InitManagers()
{
	SceInt32 ret = m_eventMgr.Start();
	if (ret != 0) {
		m_resultErrorCode = ret;
		return -1;
	}

	m_dataMgr = new GcdDataManager();
	if (m_dataMgr.Get() == NULL) {
		m_resultErrorCode = kErrLackSslPool;
		return -1;
	}
	m_dataMgr->Initialize();

	ret = m_serviceClient.CreateCore();
	if (ret != 0) {
		m_resultErrorCode = ret;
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

SceInt32 GcdDialogApp::QueryTitleInfo()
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

SceInt32 GcdDialogApp::QueryCommId()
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

SceInt32 GcdDialogApp::Initialize(const GameCustomDataPluginState *state,
				  const SceGameCustomDataDialogParam *param,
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

SceInt32 GcdDialogApp::ShutdownManagers()
{
	m_serviceClient.AbortCurrent();
	m_eventMgr.ClearListeners();

	if (m_networkMgr.Get() != NULL) {
		m_networkMgr->Stop();
		m_networkMgr.Reset(NULL);
	}
	if (m_dialogMgr.Get() != NULL) {
		m_dialogMgr->Unregister();
		m_dialogMgr.Reset(NULL);
	}
	if (m_pageMgr.Get() != NULL) {
		m_pageMgr->Unregister();
		m_pageMgr.Reset(NULL);
	}
	if (m_taskMgr.Get() != NULL) {
		m_taskMgr->Stop();
		m_taskMgr.Reset(NULL);
	}

	m_serviceClient.DestroyCore();

	if (m_dataMgr.Get() != NULL) {
		m_dataMgr->Terminate();
		m_dataMgr.Reset(NULL);
	}

	return m_eventMgr.Stop();
}

SceInt32 GcdDialogApp::Terminate()
{
	ShutdownManagers();
	arlGraphicsTerm();
	return 0;
}

bool GcdDialogApp::IsMainThread() const
{
	return sceKernelGetThreadId() == m_mainThreadId;
}

void GcdDialogApp::WriteDialogResults(CommonDialogGameCustomDataParam *work)
{
	sce_paf_memset(work->pluginHeader, 0, 0x30u);
	work->errorCode = m_resultErrorCode;
	work->result = static_cast<SceCommonDialogResult>(m_resultUserAction);
	work->dialogStatus = m_dialogStatus;
}

void GcdDialogApp::UpdateSendState(const SendState &state)
{
	m_sendState.m_recipients = state.m_recipients;
	m_sendState.m_addedRecipients = state.m_addedRecipients;
	m_sendState.m_body = state.m_body;
}

void GcdDialogApp::SetAddedRecipients(const paf::vector<IntrusivePtr<UserItem> > &users)
{
	m_sendState.m_addedRecipients = users;
}

void GcdDialogApp::WriteSendData(CommonDialogGameCustomDataParam *work)
{
	sce_paf_memset(work->addresses, 0, sizeof(work->addresses));
	sce_paf_memset(work->pluginSendState, 0, 0x402u);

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

	sce_paf_wcsncpy(reinterpret_cast<wchar_t *>(work->pluginSendState),
			m_sendState.m_body.c_str(), 512);
}

void GcdDialogApp::SetLaunchUri(const char *uri)
{
	m_launchUri = (uri != NULL) ? uri : "";
}

} /* namespace gcd_dlg */
