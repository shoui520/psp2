/*
 * SceNpMessageDlgImplPlugin (vs0:sys/external/np_message_dialog_impl.suprx):
 * module entry points, SceNpMessageDialogPlugin exports, and NpMessageDialogApp.
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <kernel/processmgr.h>
#include <rtc.h>
#include <std/stdio.h>
#include <std/string.h>
#include <wchar.h>
#include <graphics/surface/surface.h>
#include <activity_panel.h>
#include "../../../cdlg_main/common_dialog_main.h"
#include "psm_proxy_common.h"

extern "C" {
void psmProxyCrtInit(void);
void psmProxyCrtFini(void);
}

namespace psm_proxy {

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

} /* namespace */

static NpMessageDialogApp *g_app = NULL;

NpMessageDialogApp *GetApp()
{
	return g_app;
}

NpMessageDialogApp::NpMessageDialogApp(paf::Plugin *plugin)
	: m_plugin(plugin),
	  m_dialogStatus(0),
	  m_mainThreadId(-1),
	  m_resultUserAction(SCE_NP_MESSAGE_DIALOG_USER_ACTION_CANCEL),
	  m_resultCode(1)
{
	sce_paf_memset(&m_param, 0, sizeof(m_param));
	sce_paf_memset(&m_commId, 0, sizeof(m_commId));
	m_conflictGuard.Acquire();
}

NpMessageDialogApp::~NpMessageDialogApp()
{
}

SceInt32 NpMessageDialogApp::Initialize(const NpMessageDialogPluginState *state,
					const SceNpMessageDialogParam *param,
					const SceNpCommunicationId *commId)
{
	m_mainThreadId = sceKernelGetThreadId();
	m_dialogStatus = state->dialogStatus;
	m_param = *param;
	m_commId = *commId;

	char commIdBuf[14];
	sce_paf_memset(commIdBuf, 0, sizeof(commIdBuf));
	sceAppMgrAppParamGetString(sceKernelGetProcessId(), 7, commIdBuf, 13);
	if (sce_paf_strlen(commIdBuf) == 0) {
		sce_paf_snprintf(commIdBuf, 13, "%s_%02d",
				 m_commId.data, (unsigned int)(unsigned char)m_commId.num);
	}
	m_commIdStr = commIdBuf;

	/* Query caller title ID via sceAppMgrGetStatusByName (offset 0x0C holds titleId) */
	struct AppMgrStatusInfo {
		SceUInt32 header[3];
		char titleId[16];
		char reserved[100];
	} statusInfo;
	sce_paf_memset(&statusInfo, 0, sizeof(statusInfo));
	sceAppMgrGetStatusByName(NULL, &statusInfo);
	const char *titleIdStr = statusInfo.titleId;
	m_titleIdStr = titleIdStr;

	char titleNameBuf[52];
	sce_paf_memset(titleNameBuf, 0, sizeof(titleNameBuf));
	sceAppMgrAppParamGetString(sceKernelGetProcessId(), 10, titleNameBuf, sizeof(titleNameBuf));
	if (sce_paf_strlen(titleNameBuf) == 0)
		sce_paf_strncpy(titleNameBuf, titleIdStr, sizeof(titleNameBuf) - 1);
	m_titleNameStr = titleNameBuf;

	ActivityPanelInit();

	SceInt32 ret = m_eventBus.Start();
	if (ret != 0)
		return ret;

	m_taskMgr = new NpMessageDialogTask();
	if (!m_taskMgr)
		return (SceInt32)0x8001000Cu;
	m_taskMgr->Register();

	if (m_param.sendParam != NULL) {
		for (SceSize i = 0; i < m_param.sendParam->npIdsCount; ++i) {
			msg_api::IntrusivePtr<UserItem> user =
				m_taskMgr->GetOrCreateUser(m_param.sendParam->npIds[i].handle.data);
			m_sendState.m_recipients.push_back(user);
		}
		m_sendState.m_addedRecipients.clear();
		m_sendState.m_body = state->savedBody;
	}

	m_pageMgr = new PageManager();
	if (!m_pageMgr)
		return (SceInt32)0x8001000Cu;
	m_pageMgr->Register();

	m_dialogMgr = new DialogManager();
	if (!m_dialogMgr)
		return (SceInt32)0x8001000Cu;
	m_dialogMgr->Register();

	m_networkMgr = new NpMessageDialogNetwork();
	if (!m_networkMgr)
		return (SceInt32)0x8001000Cu;
	m_networkMgr->Register();

	m_eventBus.PostSub(EV_TASK_INIT);

	/* Configure speech balloon corner textures (9-slice margins) */
	paf::intrusive_ptr<paf::graph::Surface> tex =
		m_plugin->GetTexture(paf::IDParam(0xC90D4C70u));
	if (tex.get() != NULL)
		SurfaceMarginAccessor::SetMargins(tex.get(), 14, 0, 0, 0);

	tex = m_plugin->GetTexture(paf::IDParam(0x7662DD43u));
	if (tex.get() != NULL)
		SurfaceMarginAccessor::SetMargins(tex.get(), 0, 0, 14, 0);

	if (!m_taskMgr->IsSignedIn()) {
		m_pageMgr->AddPage(msg_api::IntrusivePtr<PageBase>(
			new ErrorOnlyPage((SceInt32)0x8055050Au, 0x42D4C19Bu)));
		m_eventBus.PostMain(EV_PAGE_ACTIVATE, PAGE_ID_ERROR_ONLY);
		return 0;
	}

	switch (m_param.mode) {
	case SCE_NP_MESSAGE_DIALOG_MODE_MESSAGE_SEND: {
		m_pageMgr->AddPage(msg_api::IntrusivePtr<PageBase>(new MessageSendPage()));
		m_pageMgr->AddPage(msg_api::IntrusivePtr<PageBase>(new AddressListPage()));
		m_pageMgr->AddPage(msg_api::IntrusivePtr<PageBase>(new OnlineIdInputPage()));

		if (m_dialogStatus <= 1) {
			msg_api::IntrusivePtr<UserItemListPayload> payload(
				new UserItemListPayload(m_sendState.m_recipients));
			m_eventBus.PostMain(EV_PAGE_ACTIVATE, PAGE_ID_MESSAGE_SEND, 0,
					    msg_api::IntrusivePtr<msg_api::RefObj>(payload.Get()));
		} else {
			/* Returning from external FriendSelect / Contacts / PartyMemberList plugin */
			for (SceSize i = 0; i < SCE_NP_MESSAGE_DIALOG_MAX_RECIPIENTS; ++i) {
				if (state->sendNpIds[i].handle.data[0] == '\0')
					break;
				msg_api::IntrusivePtr<UserItem> u =
					m_taskMgr->GetOrCreateUser(state->sendNpIds[i].handle.data);
				m_sendState.m_addedRecipients.push_back(u);
			}
			m_sendState.m_recipients.clear();
			for (SceUInt32 i = 0; i < state->savedRecipientCount; ++i) {
				msg_api::IntrusivePtr<UserItem> u =
					m_taskMgr->GetOrCreateUser(state->savedRecipients[i].handle.data);
				m_sendState.m_recipients.push_back(u);
			}
			m_eventBus.PostMain(EV_PAGE_ACTIVATE, PAGE_ID_ADDRESS_LIST);
		}
		break;
	}
	case SCE_NP_MESSAGE_DIALOG_MODE_MESSAGE_LIST:
		m_pageMgr->AddPage(msg_api::IntrusivePtr<PageBase>(new MessageListPage()));
		m_pageMgr->AddPage(msg_api::IntrusivePtr<PageBase>(new MessageDetailPage()));
		m_eventBus.PostMain(EV_PAGE_ACTIVATE, PAGE_ID_MESSAGE_LIST);
		break;
	case SCE_NP_MESSAGE_DIALOG_MODE_MESSAGE_DETAIL:
		m_pageMgr->AddPage(msg_api::IntrusivePtr<PageBase>(new MessageDetailPage()));
		m_eventBus.PostMain(EV_PAGE_ACTIVATE, PAGE_ID_MESSAGE_DETAIL);
		break;
	case SCE_NP_MESSAGE_DIALOG_MODE_MESSAGE_GET:
		m_pageMgr->AddPage(msg_api::IntrusivePtr<PageBase>(new MessageGetPage()));
		m_eventBus.PostMain(EV_PAGE_ACTIVATE, PAGE_ID_MESSAGE_GET);
		break;
	default:
		break;
	}

	return 0;
}

SceInt32 NpMessageDialogApp::Terminate()
{
	m_eventBus.ClearListeners();

	if (m_networkMgr) {
		m_networkMgr->Unregister();
		m_networkMgr.Reset(NULL);
	}
	if (m_dialogMgr) {
		m_dialogMgr->Unregister();
		m_dialogMgr.Reset(NULL);
	}
	if (m_pageMgr) {
		m_pageMgr->Unregister();
		m_pageMgr.Reset(NULL);
	}
	if (m_taskMgr) {
		m_taskMgr->Unregister();
		m_taskMgr.Reset(NULL);
	}

	m_eventBus.Stop();
	ActivityPanelTerm();
	return 0;
}

bool NpMessageDialogApp::IsMainThread() const
{
	return sceKernelGetThreadId() == m_mainThreadId;
}

void NpMessageDialogApp::SetResult(const msg_api::IntrusivePtr<MessageItem> &msg,
				   SceInt32 userAction, SceInt32 resultCode,
				   SceInt32 dialogStatus)
{
	m_resultMessage = msg;
	m_resultUserAction = userAction;
	m_resultCode = resultCode;
	m_dialogStatus = dialogStatus;
}

void NpMessageDialogApp::WriteDialogResults(CommonDialogNpMessageWork *work)
{
	SceNpMessageDialogResult *res = &work->result;
	sce_paf_memset(res, 0, sizeof(*res));
	res->mode = work->param.mode;
	res->type = work->param.type;
	res->userdata = work->param.userData;
	sce_paf_memset(&res->messageEntry, 0, sizeof(res->messageEntry));

	if (m_resultMessage) {
		sce_paf_strncpy(reinterpret_cast<char *>(res->messageEntry.messageId.uid),
				m_resultMessage->m_messageId.c_str(), 70);

		if (m_resultMessage->m_recvDate != 0) {
			SceRtcTick localTick;
			if ((work->param.options & 8) != 0) {
				localTick.tick = m_resultMessage->m_recvDate;
			} else {
				SceRtcTick utcTick;
				utcTick.tick = m_resultMessage->m_recvDate;
				sceRtcConvertUtcToLocalTime(&utcTick, &localTick);
			}
			sceRtcSetTick(&res->messageEntry.dateTime, &localTick);
		}

		msg_api::IntrusivePtr<UserItem> sender = m_resultMessage->m_sender;
		if (sender)
			res->messageEntry.from = sender->m_npId;

		SceSize fullBodyLen = CopyUtf16ToUtf8Truncated(
			m_resultMessage->m_body,
			reinterpret_cast<char *>(res->messageEntry.preview), 126);

		if (m_resultMessage->m_expireDate != 0) {
			SceRtcTick localTick;
			if ((work->param.options & 8) != 0) {
				localTick.tick = m_resultMessage->m_expireDate;
			} else {
				SceRtcTick utcTick;
				utcTick.tick = m_resultMessage->m_expireDate;
				sceRtcConvertUtcToLocalTime(&utcTick, &localTick);
			}
			sceRtcSetTick(&res->messageEntry.expirationDate, &localTick);
		}

		if ((m_resultMessage->m_flags & 1u) != 0)
			res->messageEntry.messageFlag |= 0x0002u;
		if ((m_resultMessage->m_flags & 4u) != 0)
			res->messageEntry.messageFlag |= 0x0080u;

		if (res->mode == SCE_NP_MESSAGE_DIALOG_MODE_MESSAGE_GET) {
			res->messageBodySize = fullBodyLen;
			res->attachedDataSize = m_resultMessage->m_dataSize;
		}
	}

	res->userAction = m_resultUserAction;
	res->result = m_resultCode;
	work->state.dialogStatus = m_dialogStatus;
}

void NpMessageDialogApp::UpdateSendState(const SendStatePayload &state)
{
	m_sendState.m_isSendReady = state.m_isSendReady;
	m_sendState.m_recipients = state.m_recipients;
	m_sendState.m_addedRecipients = state.m_addedRecipients;
	m_sendState.m_body = state.m_body;
}

void NpMessageDialogApp::SetAddedRecipients(const paf::vector<msg_api::IntrusivePtr<UserItem> > &users)
{
	m_sendState.m_addedRecipients = users;
}

void NpMessageDialogApp::WriteSendData(CommonDialogNpMessageWork *work)
{
	sce_paf_memset(work->state.sendNpIds, 0, sizeof(work->state.sendNpIds));
	sce_paf_memset(work->state.savedBody, 0, sizeof(work->state.savedBody));

	work->state.savedRecipientCount = 0;
	for (SceSize i = 0; i < m_sendState.m_recipients.size(); ++i) {
		UserItem *u = m_sendState.m_recipients[i].Get();
		work->state.savedRecipients[work->state.savedRecipientCount] = u->m_npId;
		sce_paf_strncpy(work->state.savedRecipients[work->state.savedRecipientCount].handle.data,
				u->m_onlineId.c_str(), 16);
		work->state.savedRecipientCount++;
	}

	work->state.sendNpIdCount = 0;
	for (SceSize i = 0; i < m_sendState.m_addedRecipients.size(); ++i) {
		UserItem *u = m_sendState.m_addedRecipients[i].Get();
		work->state.sendNpIds[work->state.sendNpIdCount] = u->m_npId;
		sce_paf_strncpy(work->state.sendNpIds[work->state.sendNpIdCount].handle.data,
				u->m_onlineId.c_str(), 16);
		work->state.sendNpIdCount++;
	}

	sce_paf_wcsncpy(work->state.savedBody, m_sendState.m_body.c_str(), 512);
}

void NpMessageDialogApp::SetLaunchUri(const char *uri)
{
	if (uri != NULL)
		m_launchUri = uri;
	else
		m_launchUri.clear();
}

} /* namespace psm_proxy */

extern "C" {

int module_start(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	psmProxyCrtInit();
	return 0;
}

int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	psmProxyCrtFini();
	return 0;
}

/* Plugin init callback (0x30A03EE4) */
void SceNpMessageDialogPlugin_30A03EE4(paf::Plugin *plugin)
{
	psm_proxy::g_app = new psm_proxy::NpMessageDialogApp(plugin);
}

/* Plugin start callback (0xC80065AA) */
void SceNpMessageDialogPlugin_C80065AA(paf::Plugin *plugin)
{
	(void)plugin;
	SceNpCommunicationId commId;
	sce_paf_memset(&commId, 0, sizeof(commId));
	SceNpCommunicationId *commIdPtr = NULL;
	if (SceNpManager_96DF1B76(&commIdPtr) == 0 && commIdPtr != NULL)
		commId = *commIdPtr;

	SceNpMessageDialogParam param;
	psm_proxy::NpMessageDialogPluginState state;
	sce_paf_memset(&param, 0, sizeof(param));
	sce_paf_memset(&state, 0, sizeof(state));

	SceCommonDialogMain_B9D0E5A8(5);
	psm_proxy::CommonDialogNpMessageWork *work =
		static_cast<psm_proxy::CommonDialogNpMessageWork *>(SceCommonDialogMain_DD2CAC30(5));
	sce_paf_strncpy(work->apiName, "getParams", sizeof(work->apiName) - 1);
	work->apiName[sizeof(work->apiName) - 1] = '\0';
	if (work != NULL) {
		param = work->param;
		state = work->state;
	}
	sce_paf_memset(work->apiName, 0, sizeof(work->apiName));
	SceCommonDialogMain_5739BC42(5);

	char component[32];
	sce_paf_memset(component, 0, sizeof(component));
	sce_paf_strncpy(component, "NpMessageDialog", sizeof(component));
	paf::string detail;
	msg_api::AssignFormat(detail, "%s_%02d", commId.data, (unsigned int)(unsigned char)commId.num);
	SceNpManager_9554802B("NpMessageDialog", detail.c_str(), component);

	if ((param.options & SCE_NP_MESSAGE_DIALOG_OPTION_ASSUME_SEND) != 0 &&
	    param.sendParam != NULL && param.sendParam->npIdsCount == 0) {
		param.options = (param.options ^ SCE_NP_MESSAGE_DIALOG_OPTION_ASSUME_SEND) |
				SCE_NP_MESSAGE_DIALOG_OPTION_FORBID_EDIT_MESSAGE;
	}

	if (psm_proxy::g_app != NULL)
		psm_proxy::g_app->Initialize(&state, &param, &commId);
}

/* Plugin stop callback (0x618894C6) */
void SceNpMessageDialogPlugin_618894C6(paf::Plugin *plugin)
{
	(void)plugin;
	SceCommonDialogMain_B9D0E5A8(5);
	psm_proxy::CommonDialogNpMessageWork *work =
		static_cast<psm_proxy::CommonDialogNpMessageWork *>(SceCommonDialogMain_DD2CAC30(5));
	sce_paf_strncpy(work->apiName, "setDialogResults", sizeof(work->apiName) - 1);
	work->apiName[sizeof(work->apiName) - 1] = '\0';
	if (work != NULL && psm_proxy::g_app != NULL)
		psm_proxy::g_app->WriteDialogResults(work);
	sce_paf_memset(work->apiName, 0, sizeof(work->apiName));
	SceCommonDialogMain_5739BC42(5);
}

/* Plugin exit callback (0x47DA49AB) */
void SceNpMessageDialogPlugin_47DA49AB(paf::Plugin *plugin)
{
	(void)plugin;
	SceCommonDialogMain_B9D0E5A8(5);
	psm_proxy::CommonDialogNpMessageWork *work =
		static_cast<psm_proxy::CommonDialogNpMessageWork *>(SceCommonDialogMain_DD2CAC30(5));
	sce_paf_strncpy(work->apiName, "setSendData", sizeof(work->apiName) - 1);
	work->apiName[sizeof(work->apiName) - 1] = '\0';
	if (work != NULL && psm_proxy::g_app != NULL)
		psm_proxy::g_app->WriteSendData(work);
	sce_paf_memset(work->apiName, 0, sizeof(work->apiName));
	SceCommonDialogMain_5739BC42(5);

	paf::string launchUri;
	if (psm_proxy::g_app != NULL) {
		launchUri = psm_proxy::g_app->GetLaunchUri();
		psm_proxy::g_app->Terminate();
		delete psm_proxy::g_app;
		psm_proxy::g_app = NULL;
	}

	if (!launchUri.empty())
		sceAppMgrLaunchAppByUri(0x00160000u, launchUri.c_str());
}

/* Empty exported hook (0x62ED2200) */
void SceNpMessageDialogPlugin_62ED2200(void)
{
}

} /* extern "C" */
