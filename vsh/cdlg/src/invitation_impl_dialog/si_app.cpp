/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * SiDialogApp controller & SendState recipient list management.
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include <np/np_manager.h>
#include <activity_drawobj.h>
#include "si_common.h"

namespace si_dlg {

/* --- SendState --- */

SendState::SendState()
	: m_flags(0)
{
}

SendState::~SendState()
{
	Clear();
}

void SendState::Clear()
{
	m_selectedUsers.clear();
	m_initialUsers.clear();
	m_messageText.clear();
	m_flags = 0;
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

bool SendState::AddRecipient(const IntrusivePtr<UserItem> &user)
{
	if (user.Get() == NULL)
		return false;
	if (HasRecipient(user->GetOnlineId()))
		return false;
	if (m_selectedUsers.size() >= SCE_INVITATION_DIALOG_ADDRESS_USER_LIST_MAX_NUMBER)
		return false;
	m_selectedUsers.push_back(user);
	return true;
}

bool SendState::RemoveRecipient(const paf::string &onlineId)
{
	for (paf::vector<IntrusivePtr<UserItem> >::iterator it = m_selectedUsers.begin();
	     it != m_selectedUsers.end(); ++it) {
		if (it->Get() != NULL && (*it)->GetOnlineId() == onlineId) {
			m_selectedUsers.erase(it);
			return true;
		}
	}
	return false;
}

/* --- SiDialogApp --- */

SiDialogApp::SiDialogApp(paf::Plugin *plugin)
	: m_plugin(plugin),
	  m_networkMgr(NULL),
	  m_taskMgr(NULL),
	  m_dialogMgr(NULL),
	  m_pageMgr(NULL),
	  m_dataMgr(NULL),
	  m_errorCode(SCE_OK),
	  m_result(SCE_COMMON_DIALOG_RESULT_OK),
	  m_dialogStatus(0),
	  m_maxRecipients(SCE_INVITATION_DIALOG_ADDRESS_USER_LIST_MAX_NUMBER),
	  m_addressEditable(true),
	  m_assumeSend(false),
	  m_suspendBlocked(false),
	  m_graphicsInited(false),
	  m_running(false)
{
	sce_paf_memset(&m_workParam, 0, sizeof(m_workParam));
	sce_paf_memset(&m_commId, 0, sizeof(m_commId));
	sce_paf_memset(&m_selfNpId, 0, sizeof(m_selfNpId));
}

SiDialogApp::~SiDialogApp()
{
	Stop();
}

SceInt32 SiDialogApp::InitGraphics()
{
	if (m_graphicsInited)
		return SCE_OK;
	arlGraphicsInit(0);
	activityShaderInit();
	m_graphicsInited = true;
	return SCE_OK;
}

SceInt32 SiDialogApp::Start(const CommonDialogInvitationParam *work,
			    const SceNpCommunicationId *commId)
{
	if (work == NULL) {
		m_errorCode = kErrInvalidParam;
		m_result = SCE_COMMON_DIALOG_RESULT_ABORTED;
		return kErrInvalidParam;
	}

	sce_paf_memcpy(&m_workParam, work, sizeof(m_workParam));
	if (commId != NULL)
		sce_paf_memcpy(&m_commId, commId, sizeof(m_commId));

	char titleBuf[16];
	sce_paf_memset(titleBuf, 0, sizeof(titleBuf));
	sce_paf_strncpy(titleBuf, m_commId.data, 9);
	m_titleId = titleBuf;

	m_running = true;
	m_errorCode = SCE_OK;
	m_result = SCE_COMMON_DIALOG_RESULT_OK;
	m_dialogStatus = 0;

	InitGraphics();

	SceInt32 evRet = m_eventMgr.Start();
	if (evRet < 0) {
		m_errorCode = kErrInitFailed;
		return evRet;
	}

	m_dataMgr = new SiDataManager();
	m_dialogMgr = new DialogManager();
	m_pageMgr = new PageManager();
	m_networkMgr = new NetworkManager();
	m_taskMgr = new TaskManager();

	if (m_dataMgr == NULL || m_dialogMgr == NULL || m_pageMgr == NULL ||
	    m_networkMgr == NULL || m_taskMgr == NULL) {
		m_errorCode = kErrInitFailed;
		return kErrInitFailed;
	}

	m_eventMgr.RegisterMainListener(m_dialogMgr);
	m_eventMgr.RegisterMainListener(m_pageMgr);
	m_eventMgr.RegisterSubListener(m_networkMgr);
	m_eventMgr.RegisterSubListener(m_taskMgr);

	m_networkMgr->Start();
	m_taskMgr->Start();

	return OpenInitialPages();
}

SceInt32 SiDialogApp::OpenInitialPages()
{
	m_pageMgr->RegisterPage(CreateErrorOnlyPage());
	m_pageMgr->RegisterPage(CreateInvitationGetPage());
	m_pageMgr->RegisterPage(CreateInvitationDetailPage());
	m_pageMgr->RegisterPage(CreateInvitationListPage());
	m_pageMgr->RegisterPage(CreateInvitationSendPage());
	m_pageMgr->RegisterPage(CreateAddressListPage());
	m_pageMgr->RegisterPage(CreateOnlineIdInputPage());
	m_pageMgr->RegisterPage(CreateMemberListPage());

	SceInt32 signInRet = sceNpManagerGetNpId(&m_selfNpId);
	if (signInRet < 0 || m_selfNpId.handle.data[0] == '\0') {
		FinishWithError(kErrNotSignedIn, SCE_COMMON_DIALOG_RESULT_ABORTED, true);
		return kErrNotSignedIn;
	}

	if (CheckParentalControlRestricted()) {
		FinishWithError(kErrRestricted, SCE_COMMON_DIALOG_RESULT_ABORTED, true);
		return kErrRestricted;
	}

	SceInt32 mode = m_workParam.param.mode;
	if (mode == SCE_INVITATION_DIALOG_MODE_SEND) {
		const SceInvitationDialogDataParam *dp = m_workParam.param.dataParam;
		if (dp == NULL) {
			FinishWithError(kErrInvalidParam, SCE_COMMON_DIALOG_RESULT_ABORTED, true);
			return kErrInvalidParam;
		}

		const SceInvitationDialogAddressParam &ap = dp->SendInfo.addressParam;
		m_assumeSend = ((dp->SendInfo.options & SCE_INVITATION_DIALOG_OPTION_ASSUME_SEND) != 0);
		m_suspendBlocked = ((dp->SendInfo.options & SCE_INVITATION_DIALOG_OPTION_SUSPEND_BLOCK) != 0);

		if (dp->SendInfo.sessionId != NULL) {
			char sidBuf[SCE_INVITATION_DIALOG_MAX_SESSION_ID_SIZE + 1];
			sce_paf_memset(sidBuf, 0, sizeof(sidBuf));
			sce_paf_strncpy(sidBuf, dp->SendInfo.sessionId->data,
					sizeof(sidBuf) - 1);
			m_sessionId = sidBuf;
		}

		if (dp->SendInfo.userMessage != NULL) {
			const char *msgPtr = reinterpret_cast<const char *>(dp->SendInfo.userMessage);
			SceSize msgLen = sce_paf_strlen(msgPtr);
			if (msgLen > SCE_INVITATION_DIALOG_MAX_USER_MESSAGE_LENGTH * 4u) {
				FinishWithError(kErrSendMsgTooLong,
						SCE_COMMON_DIALOG_RESULT_ABORTED, true);
				return kErrSendMsgTooLong;
			}
			paf::string utf8Msg(msgPtr);
			paf::common::Utf8ToUtf16(utf8Msg, &m_sendState.m_messageText, 0);
		}

		if (ap.addressType == SCE_INVITATION_DIALOG_ADDRESS_TYPE_USERDISABLE) {
			m_addressEditable = false;
			if (m_workParam.addressCount == 0 ||
			    m_workParam.addressCount > SCE_INVITATION_DIALOG_ADDRESS_USER_LIST_MAX_NUMBER) {
				FinishWithError(kErrSendAddrInvalid,
						SCE_COMMON_DIALOG_RESULT_ABORTED, true);
				return kErrSendAddrInvalid;
			}
			m_maxRecipients = m_workParam.addressCount;
			for (SceUInt32 i = 0; i < m_workParam.addressCount; ++i) {
				const char *oid = m_workParam.addresses[i].handle.data;
				if (oid[0] != '\0') {
					IntrusivePtr<UserItem> u =
						m_dataMgr->GetOrCreateUser(oid, &m_workParam.addresses[i]);
					m_sendState.AddRecipient(u);
					m_sendState.m_initialUsers.push_back(u);
				}
			}
		} else if (ap.addressType == SCE_INVITATION_DIALOG_ADDRESS_TYPE_USERENABLE) {
			m_addressEditable = true;
			SceUInt32 maxCnt = ap.addressInfo.UserSelectEnableAddress.onlineIdsMaxCount;
			if (maxCnt == 0 || maxCnt > SCE_INVITATION_DIALOG_ADDRESS_USER_LIST_MAX_NUMBER)
				maxCnt = SCE_INVITATION_DIALOG_ADDRESS_USER_LIST_MAX_NUMBER;
			m_maxRecipients = maxCnt;
		} else {
			FinishWithError(kErrSendAddrInvalid, SCE_COMMON_DIALOG_RESULT_ABORTED, true);
			return kErrSendAddrInvalid;
		}

		m_taskMgr->Enqueue(CreateInitTask());
		m_pageMgr->SwitchToPage(PAGE_ID_SEND);
		return SCE_OK;
	} else if (mode == SCE_INVITATION_DIALOG_MODE_RECV) {
		const SceInvitationDialogDataParam *dp = m_workParam.param.dataParam;
		if (dp != NULL)
			m_suspendBlocked = ((dp->RecvInfo.options & SCE_INVITATION_DIALOG_OPTION_SUSPEND_BLOCK) != 0);

		m_taskMgr->Enqueue(CreateInitTask());
		m_pageMgr->SwitchToPage(PAGE_ID_LIST);
		return SCE_OK;
	}

	FinishWithError(kErrInvalidMode, SCE_COMMON_DIALOG_RESULT_ABORTED, true);
	return kErrInvalidMode;
}

void SiDialogApp::Stop()
{
	if (!m_running)
		return;
	m_running = false;

	m_serviceClient.AbortAll();

	if (m_taskMgr != NULL) {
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
		m_dialogMgr->CloseDialog();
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

	if (m_graphicsInited) {
		activityShaderTerm();
		arlGraphicsTerm();
		m_graphicsInited = false;
	}
}

void SiDialogApp::RequestFinish(SceInt32 result, SceInt32 errorCode,
				const paf::string &launchUri)
{
	m_result = static_cast<SceCommonDialogResult>(result);
	m_errorCode = errorCode;
	if (!launchUri.empty())
		m_launchUri = launchUri;
	m_dialogStatus = (result == SCE_COMMON_DIALOG_RESULT_OK) ? 1 : 2;
	if (m_pageMgr != NULL)
		m_pageMgr->DismissActivePage();
	if (m_dialogMgr != NULL)
		m_dialogMgr->CloseDialog();
	sceInvitationDialogAbort();
}

void SiDialogApp::FinishWithError(SceInt32 errorCode, SceInt32 result, bool showErrorPage)
{
	m_errorCode = errorCode;
	m_result = static_cast<SceCommonDialogResult>(result);
	if (showErrorPage && m_pageMgr != NULL) {
		IntrusivePtr<DialogOpenPayload> pl(new DialogOpenPayload());
		pl->m_dialogType = DIALOG_TYPE_ERROR;
		pl->m_errorCode = errorCode;
		pl->m_okEventId = EV_ERROR_FINISH_OK;
		m_pageMgr->SwitchToPage(PAGE_ID_ERROR_ONLY, IntrusivePtr<RefObj>(pl.Get()));
	} else {
		RequestFinish(result, errorCode);
	}
}

void SiDialogApp::WriteResults(CommonDialogInvitationParam *work)
{
	if (work == NULL)
		return;
	work->errorCode = m_errorCode;
	work->result = m_result;
	work->dialogStatus = m_dialogStatus;
}

void SiDialogApp::WriteSendData(CommonDialogInvitationParam *work)
{
	if (work == NULL)
		return;

	work->errorCode = m_errorCode;
	work->result = m_result;
	work->dialogStatus = m_dialogStatus;

	if (m_workParam.param.mode == SCE_INVITATION_DIALOG_MODE_SEND &&
	    m_result == SCE_COMMON_DIALOG_RESULT_OK) {
		SceUInt32 count = 0;
		for (SceSize i = 0; i < m_sendState.m_selectedUsers.size() &&
		     count < SCE_INVITATION_DIALOG_ADDRESS_USER_LIST_MAX_NUMBER; ++i) {
			UserItem *u = m_sendState.m_selectedUsers[i].Get();
			if (u == NULL)
				continue;
			sce_paf_memset(&work->sentNpId[count], 0, sizeof(SceNpId));
			if (u->HasNpId()) {
				sce_paf_memcpy(&work->sentNpId[count], &u->GetNpId(), sizeof(SceNpId));
			} else {
				sce_paf_strncpy(work->sentNpId[count].handle.data,
						u->GetOnlineId().c_str(),
						sizeof(work->sentNpId[count].handle.data) - 1);
			}
			++count;
		}
		work->sentNpIdCount = count;
	}
}

} /* namespace si_dlg */
