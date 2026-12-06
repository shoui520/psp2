/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * GcdDialogApp lifecycle, graphics initialization, initial page routing, and work results.
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <kernel/processmgr.h>
#include <std/stdio.h>
#include <std/string.h>
#include <wchar.h>
#include <graphics/surface/surface.h>
#include <activity_drawobj.h>
#include "gcd_common.h"

namespace gcd_dlg {

namespace {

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

struct AppMgrStatusInfo {
	SceUInt32 header[3];
	char titleId[16];
	char reserved[100];
};

} /* namespace */

/* --- SendState --- */

SendState::SendState()
	: m_flags(0)
{
}

SendState::~SendState()
{
}

void SendState::Clear()
{
	m_flags = 0;
	m_selectedUsers.clear();
	m_initialUsers.clear();
	m_messageText.clear();
}

bool SendState::AddRecipient(const IntrusivePtr<UserItem> &user)
{
	if (user.Get() == NULL)
		return false;
	if (HasRecipient(user->GetOnlineId()))
		return false;
	if (m_selectedUsers.size() >= SCE_GAME_CUSTOM_DATA_DIALOG_ADDRESS_USER_LIST_MAX_NUMBER)
		return false;
	m_selectedUsers.push_back(user);
	return true;
}

bool SendState::RemoveRecipient(const paf::string &onlineId)
{
	for (paf::vector<IntrusivePtr<UserItem> >::iterator it = m_selectedUsers.begin();
	     it != m_selectedUsers.end(); ++it) {
		if ((*it).Get() != NULL && (*it)->GetOnlineId() == onlineId) {
			m_selectedUsers.erase(it);
			return true;
		}
	}
	return false;
}

bool SendState::HasRecipient(const paf::string &onlineId) const
{
	for (SceSize i = 0; i < m_selectedUsers.size(); ++i) {
		if (m_selectedUsers[i].Get() != NULL &&
		    m_selectedUsers[i]->GetOnlineId() == onlineId)
			return true;
	}
	return false;
}

/* --- GcdDialogApp --- */

GcdDialogApp::GcdDialogApp(paf::Plugin *plugin)
	: m_plugin(plugin),
	  m_dialogResult(SCE_COMMON_DIALOG_RESULT_USER_CANCELED),
	  m_mainThreadId(-1),
	  m_taskMgr(NULL),
	  m_pageMgr(NULL),
	  m_dialogMgr(NULL),
	  m_networkMgr(NULL),
	  m_dataMgr(NULL),
	  m_errorCode(SCE_OK),
	  m_status(1),
	  m_graphicsInited(false)
{
	sce_paf_memset(&m_workParam, 0, sizeof(m_workParam));
	sce_paf_memset(&m_commId, 0, sizeof(m_commId));
}

GcdDialogApp::~GcdDialogApp()
{
	Stop();
}

void GcdDialogApp::InitGraphics()
{
	if (m_graphicsInited)
		return;

	arlGraphicsInit(0);
	m_graphicsInited = true;

	if (m_plugin != NULL) {
		paf::intrusive_ptr<paf::graph::Surface> surfLeft =
			m_plugin->GetTexture(paf::IDParam(0x580EB100u));
		if (surfLeft.get() != NULL)
			SurfaceMarginAccessor::SetMargins(surfLeft.get(), 14, 5, 0, 0);

		paf::intrusive_ptr<paf::graph::Surface> surfRight =
			m_plugin->GetTexture(paf::IDParam(0x91661F69u));
		if (surfRight.get() != NULL)
			SurfaceMarginAccessor::SetMargins(surfRight.get(), 0, 5, 14, 0);
	}
}

void GcdDialogApp::TermGraphics()
{
	if (!m_graphicsInited)
		return;
	arlGraphicsTerm();
	m_graphicsInited = false;
}

SceInt32 GcdDialogApp::Start(const CommonDialogGameCustomDataParam *work,
			     const SceNpCommunicationId *commId)
{
	if (work == NULL || commId == NULL) {
		m_errorCode = kErrInvalidMode;
		return m_errorCode;
	}

	m_mainThreadId = sceKernelGetThreadId();
	m_workParam = *work;
	m_commId = *commId;
	m_dialogResult = SCE_COMMON_DIALOG_RESULT_USER_CANCELED;
	m_errorCode = SCE_OK;
	m_status = 1;

	char commBuf[16];
	sce_paf_memset(commBuf, 0, sizeof(commBuf));
	if (sceAppMgrAppParamGetString(sceKernelGetProcessId(), 7, commBuf, 13) < 0)
		m_errorCode = kErrCommIdFailed;
	if (sce_paf_strlen(commBuf) == 0) {
		sce_paf_snprintf(commBuf, sizeof(commBuf), "%s_%02d",
				 m_commId.data,
				 static_cast<unsigned int>(static_cast<unsigned char>(m_commId.num)));
	}
	m_commIdStr = commBuf;

	AppMgrStatusInfo statusInfo;
	sce_paf_memset(&statusInfo, 0, sizeof(statusInfo));
	sceAppMgrGetStatusByName(NULL, &statusInfo);
	m_titleId = statusInfo.titleId;

	char titleNameBuf[256];
	sce_paf_memset(titleNameBuf, 0, sizeof(titleNameBuf));
	if (sceAppMgrAppParamGetString(sceKernelGetProcessId(), 10, titleNameBuf,
				       sizeof(titleNameBuf) - 1) == 0) {
		m_titleName = titleNameBuf;
	} else {
		m_errorCode = kErrTitleInfoFailed;
	}

	InitGraphics();

	m_dataMgr = new GcdDataManager();
	m_dialogMgr = new DialogManager();
	m_pageMgr = new PageManager();
	m_networkMgr = new NetworkManager();
	m_taskMgr = new TaskManager();

	if (m_dataMgr == NULL || m_dialogMgr == NULL || m_pageMgr == NULL ||
	    m_networkMgr == NULL || m_taskMgr == NULL) {
		m_errorCode = kErrLackSslPool;
		return m_errorCode;
	}

	if (m_eventMgr.Start() < 0) {
		m_errorCode = kErrLackSslPool;
		return m_errorCode;
	}

	m_eventMgr.RegisterMainListener(m_dialogMgr);
	m_eventMgr.RegisterMainListener(m_pageMgr);
	m_eventMgr.RegisterSubListener(m_networkMgr);
	m_eventMgr.RegisterSubListener(m_taskMgr);

	if (m_networkMgr->Start() < 0 || m_taskMgr->Start() < 0) {
		m_errorCode = kErrLackSslPool;
		return m_errorCode;
	}

	if (m_serviceClient.CreateCore() < 0) {
		m_errorCode = kErrLackSslPool;
		return m_errorCode;
	}

	return OpenInitialPages();
}

SceInt32 GcdDialogApp::OpenInitialPages()
{
	/* Check NP sign-in state */
	int signedIn = 0;
	if (SceNpManager_E45E4003(&signedIn) < 0 || signedIn == 0) {
		m_errorCode = kErrNotSignedIn;
		PageBase *errPage = CreateErrorOnlyPage();
		if (errPage != NULL) {
			m_pageMgr->RegisterPage(errPage);
			IntrusivePtr<DialogOpenPayload> p(new DialogOpenPayload());
			p->m_dialogType = DIALOG_TYPE_MSG;
			p->m_errorCode = kErrNotSignedIn;
			if (m_plugin != NULL) {
				const wchar_t *msg = m_plugin->GetString(paf::IDParam(0x42D4C19Bu));
				if (msg != NULL)
					p->m_message = msg;
			}
			m_eventMgr.PostMainEvent(EV_PAGE_ACTIVATE, PAGE_ID_ERROR_ONLY, 0,
						 IntrusivePtr<RefObj>(p.Get()));
		}
		return SCE_OK;
	}

	/* Check parental control chat/content restriction */
	if (CheckParentalControlRestricted()) {
		m_errorCode = kErrParentalControl;
		PageBase *errPage = CreateErrorOnlyPage();
		if (errPage != NULL) {
			m_pageMgr->RegisterPage(errPage);
			IntrusivePtr<DialogOpenPayload> p(new DialogOpenPayload());
			p->m_dialogType = DIALOG_TYPE_MSG;
			p->m_errorCode = kErrParentalControl;
			if (m_plugin != NULL) {
				const wchar_t *msg = m_plugin->GetString(paf::IDParam(0xC51AA4A4u));
				if (msg != NULL)
					p->m_message = msg;
			}
			m_eventMgr.PostMainEvent(EV_PAGE_ACTIVATE, PAGE_ID_ERROR_ONLY, 0,
						 IntrusivePtr<RefObj>(p.Get()));
		}
		return SCE_OK;
	}

	SceGameCustomDataDialogMode mode = m_workParam.param.mode;
	if (mode == SCE_GAME_CUSTOM_DATA_DIALOG_MODE_SEND ||
	    mode == SCE_GAME_CUSTOM_DATA_DIALOG_MODE_SEND_URL) {
		/* Seed initial recipients from work memory if provided */
		if (m_workParam.addressCount > 0) {
			SceUInt32 count = m_workParam.addressCount;
			if (count > SCE_GAME_CUSTOM_DATA_DIALOG_ADDRESS_USER_LIST_MAX_NUMBER)
				count = SCE_GAME_CUSTOM_DATA_DIALOG_ADDRESS_USER_LIST_MAX_NUMBER;
			for (SceUInt32 i = 0; i < count; ++i) {
				const char *oid = m_workParam.addresses[i].handle.data;
				if (oid[0] != '\0') {
					IntrusivePtr<UserItem> u =
						m_dataMgr->GetOrCreateUser(oid, &m_workParam.addresses[i]);
					m_sendState.m_initialUsers.push_back(u);
					m_sendState.AddRecipient(u);
				}
			}
		}

		/* Pre-fill initial userMessage into SendState */
		if (m_workParam.param.dataParam != NULL) {
			const char *initMsg = reinterpret_cast<const char *>(
				(mode == SCE_GAME_CUSTOM_DATA_DIALOG_MODE_SEND)
					? m_workParam.param.dataParam->SendInfo.userMessage
					: m_workParam.param.dataParam->SendUrlInfo.userMessage);
			if (initMsg != NULL && initMsg[0] != '\0') {
				gcd_core::ConvertUtf8ToUtf16(initMsg, sce_paf_strlen(initMsg),
							     m_sendState.m_messageText);
			}
		}

		m_pageMgr->RegisterPage(CreateDataSendPage());
		m_pageMgr->RegisterPage(CreateAddressListPage());
		m_pageMgr->RegisterPage(CreateOnlineIdInputPage());

		m_taskMgr->Enqueue(CreateInitTask());
		m_eventMgr.PostMainEvent(EV_PAGE_ACTIVATE, PAGE_ID_DATA_SEND);
		return SCE_OK;
	}

	if (mode == SCE_GAME_CUSTOM_DATA_DIALOG_MODE_RECV) {
		m_pageMgr->RegisterPage(CreateDataListPage());
		m_pageMgr->RegisterPage(CreateDataGetPage());
		m_pageMgr->RegisterPage(CreateDataDetailPage());

		m_taskMgr->Enqueue(CreateInitTask());
		m_eventMgr.PostMainEvent(EV_PAGE_ACTIVATE, PAGE_ID_DATA_LIST);
		return SCE_OK;
	}

	m_errorCode = kErrInvalidMode;
	return m_errorCode;
}

void GcdDialogApp::Stop()
{
	m_serviceClient.AbortAll();

	if (m_taskMgr != NULL) {
		m_taskMgr->CancelTasks(-1);
		m_eventMgr.UnregisterSubListener(m_taskMgr);
		m_taskMgr->Stop();
		delete m_taskMgr;
		m_taskMgr = NULL;
	}

	if (m_networkMgr != NULL) {
		m_eventMgr.UnregisterSubListener(m_networkMgr);
		m_networkMgr->Stop();
		delete m_networkMgr;
		m_networkMgr = NULL;
	}

	if (m_pageMgr != NULL) {
		m_eventMgr.UnregisterMainListener(m_pageMgr);
		m_pageMgr->DestroyAllPages();
		delete m_pageMgr;
		m_pageMgr = NULL;
	}

	if (m_dialogMgr != NULL) {
		m_eventMgr.UnregisterMainListener(m_dialogMgr);
		m_dialogMgr->CloseDialog(DIALOG_TYPE_ANY_B);
		delete m_dialogMgr;
		m_dialogMgr = NULL;
	}

	m_eventMgr.Stop();
	m_serviceClient.DestroyCore();

	if (m_dataMgr != NULL) {
		m_dataMgr->ClearAll();
		delete m_dataMgr;
		m_dataMgr = NULL;
	}

	m_sendState.Clear();
	TermGraphics();
}

void GcdDialogApp::WriteResults(CommonDialogGameCustomDataParam *work)
{
	if (work == NULL)
		return;
	work->errorCode = m_errorCode;
	work->result = static_cast<SceCommonDialogResult>(m_dialogResult);
	work->dialogStatus = m_status;
}

void GcdDialogApp::WriteSendData(CommonDialogGameCustomDataParam *work)
{
	if (work == NULL)
		return;

	WriteResults(work);

	SceUInt32 count = 0;
	for (SceSize i = 0; i < m_sendState.m_selectedUsers.size() &&
	     count < SCE_GAME_CUSTOM_DATA_DIALOG_ADDRESS_USER_LIST_MAX_NUMBER; ++i) {
		const IntrusivePtr<UserItem> &u = m_sendState.m_selectedUsers[i];
		if (u.Get() == NULL)
			continue;
		sce_paf_memset(&work->sentNpId[count], 0, sizeof(SceNpId));
		if (u->HasNpId()) {
			work->sentNpId[count] = u->GetNpId();
		} else {
			sce_paf_strncpy(work->sentNpId[count].handle.data,
					u->GetOnlineId().c_str(),
					sizeof(work->sentNpId[count].handle.data) - 1);
		}
		++count;
	}
	work->sentNpIdCount = count;
}

void GcdDialogApp::RequestFinish(SceInt32 dialogResult, SceInt32 errorCode,
				 const paf::string &launchUri)
{
	m_dialogResult = dialogResult;
	m_errorCode = errorCode;
	if (!launchUri.empty())
		m_launchUri = launchUri;
	m_status = 0;

	if (m_pageMgr != NULL)
		m_pageMgr->DismissActivePage();
	if (m_dialogMgr != NULL)
		m_dialogMgr->CloseDialog(DIALOG_TYPE_ANY_B);

	sceGameCustomDataDialogAbort();
}

void GcdDialogApp::FinishWithError(SceInt32 errorCode, SceInt32 dialogResult, bool abortDialog)
{
	m_errorCode = errorCode;
	m_dialogResult = dialogResult;
	m_status = 0;
	if (abortDialog)
		sceGameCustomDataDialogAbort();
}

} /* namespace gcd_dlg */
