/*
 * SessionRequestManager implementation (0x81052EAC..0x81053794).
 */
#include "psn_mail_main/psn_mail_plugin.h"
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <np/np_error.h>
#include "manager/include/network_mgr.h"
#include "manager/include/account.h"
#include "manager/include/session_request_mgr.h"
#include "common/include/mail_types.h"
#include "controller/include/mail_event.h"

extern "C" {
int32_t SceNpWebApi_0D910413(int32_t libCtxId, const char *apiGroup, const char *path,
			     SceNpWebApiHttpMethod method,
			     const SceNpWebApiContentParameter *content,
			     const void *extraData, SceInt64 *outReqId);
int32_t SceNpWebApi_BED99F66(int32_t libCtxId);
int32_t SceNpWebApi_1D427258(int32_t libCtxId, int32_t handleId);
}

using namespace paf;
using namespace paf::common;

namespace mail {

static int32_t siCreateRequest(int libCtxId, const char *apiGroup, const char *path,
			       SceNpWebApiHttpMethod method,
			       const SceNpWebApiContentParameter *content,
			       const void *extraData, SceInt64 *outReqId)
{
	return SceNpWebApi_0D910413(libCtxId, apiGroup, path, method, content, extraData, outReqId);
}

static int32_t siCreateHandle(int libCtxId)
{
	return SceNpWebApi_BED99F66(libCtxId);
}

static int32_t siDeleteHandle(int libCtxId, int handleId)
{
	return SceNpWebApi_1D427258(libCtxId, handleId);
}

SessionRequestManager *SessionRequestManager::s_instance = NULL;

SessionRequestManager::SessionRequestManager()
	: m_account()
	, m_requests()
	, m_mutex("SceGrpMsgSessionRequestMap", 0)
{
	s_instance = this;
}

SessionRequestManager::~SessionRequestManager()
{
}

int32_t SessionRequestManager::Initialize(intrusive_ptr<Account> account)
{
	m_account = account;
	if (account.get() == NULL)
		return MAIL_ERROR_GENERIC;

	si_core::CreateSiCore(&m_core);
	if (m_core == NULL)
		return MAIL_ERROR_GENERIC;

	si_core::SiWebApiOps ops;
	sce_paf_memset(&ops, 0, sizeof(ops));
	ops.createRequest = siCreateRequest;
	ops.createHandle = siCreateHandle;
	ops.deleteHandle = siDeleteHandle;

	int32_t libCtxId = PsnMailPlugin::GetInstance()->m_webApiLibCtxId;
	if (m_core->Initialize(libCtxId, &ops, StaticCallback, NULL) != 0)
		return MAIL_ERROR_GENERIC;

	return 0;
}

int32_t SessionRequestManager::Finalize()
{
	m_core->Terminate();
	si_core::DestroySiCore(&m_core);
	return 0;
}

int32_t SessionRequestManager::RequestInvitationDetail(int32_t *outReqId,
						       const string &invitationId)
{
	m_mutex.Lock();
	int32_t reqId = m_core->RequestInvitationDetail(invitationId.c_str(), 0x400E);
	if (reqId < 0) {
		m_mutex.Unlock();
		return MAIL_ERROR_GENERIC;
	}
	*outReqId = reqId;

	intrusive_ptr<MailRequest> req(new MailRequest(reqId));
	if (req.get() == NULL) {
		m_mutex.Unlock();
		return MAIL_ERROR_GENERIC;
	}
	m_requests[reqId] = req;
	m_mutex.Unlock();

	req->Wait(0);
	*outReqId = -1;
	return req->m_result;
}

SharedPtr<paf::File> SessionRequestManager::RequestSessionImage(
	int32_t *outReqId, const string &sessionId)
{
	SharedPtr<paf::File> result;
	m_mutex.Lock();
	int32_t reqId = m_core->RequestSessionImage(sessionId.c_str(), NULL);
	if (reqId < 0) {
		m_mutex.Unlock();
		return result;
	}
	*outReqId = reqId;

	intrusive_ptr<MailRequest> req(new MailRequest(reqId));
	if (req.get() == NULL) {
		m_mutex.Unlock();
		return result;
	}
	m_requests[reqId] = req;
	m_mutex.Unlock();

	req->Wait(0);
	*outReqId = -1;

	intrusive_ptr<SharedPtrWrapper<paf::File> > holder(
		(SharedPtrWrapper<paf::File> *)req->m_resultObj.get());
	if (holder.get() != NULL)
		result = holder->m_ptr;
	return result;
}

int32_t SessionRequestManager::RequestSessionInfo(int32_t *outReqId, const string &sessionId)
{
	m_mutex.Lock();
	int32_t reqId = m_core->RequestSessionInfo(sessionId.c_str(), 0x4000);
	if (reqId < 0) {
		m_mutex.Unlock();
		return MAIL_ERROR_GENERIC;
	}
	*outReqId = reqId;

	intrusive_ptr<MailRequest> req(new MailRequest(reqId));
	if (req.get() == NULL) {
		m_mutex.Unlock();
		return MAIL_ERROR_GENERIC;
	}
	m_requests[reqId] = req;
	m_mutex.Unlock();

	req->Wait(0);
	*outReqId = -1;
	return req->m_result;
}

void SessionRequestManager::AbortRequest(int32_t reqId)
{
	if (reqId >= 0)
		m_core->AbortRequest(reqId);
}

void SessionRequestManager::OnCallback(const si_core::SiCallbackEvent *ev)
{
	int32_t errResult = 0;
	if (ev->kind == 21) {
		const si_core::SiSessionSummary *push =
			(const si_core::SiSessionSummary *)ev->argA;
		string sessionId(push->GetSessionId());
		intrusive_ptr<RefObj> obj(new ValueBox<string>(sessionId));
		MailEventManager *evMgr = &PsnMailPlugin::GetInstance()->m_eventMgr;
		evMgr->PostMainEvent(64, 0, 0, obj);
		return;
	}

	m_mutex.Lock();
	map<int32_t, intrusive_ptr<MailRequest> >::iterator it = m_requests.find(ev->reqId);
	if (it == m_requests.end()) {
		m_mutex.Unlock();
		return;
	}
	intrusive_ptr<MailRequest> req = it->second;
	m_mutex.Unlock();

	switch (ev->kind) {
	case 17: {
		const si_core::SiInvitation *inv = (const si_core::SiInvitation *)ev->argA;
		if (inv != NULL) {
			intrusive_ptr<SessionInviteDetail> detail(new SessionInviteDetail(inv));
			intrusive_ptr<Account> acc = PsnMailPlugin::GetInstance()->GetAccount();
			acc->SetSessionDetail(detail);
			inv->GetSubject();
			inv->GetSessionId();
			const si_core::SiSession *sess = inv->GetSession();
			if (sess != NULL) {
				sess->GetSessionStatus();
				sess->GetNpTitleDetail();
			}
		} else {
			errResult = (ev->result == si_core::kErrCanceled ||
				     ev->result == SCE_NP_WEBAPI_ERROR_ABORTED)
					? MAIL_ERROR_ABORTED : MAIL_ERROR_GENERIC;
		}
		break;
	}
	case 8: {
		if (ev->result == 0) {
			const SharedPtr<paf::File> *imgPtr =
				(const SharedPtr<paf::File> *)ev->argB;
			if (imgPtr->get() != NULL) {
				SharedPtr<paf::File> copy(*imgPtr);
				if (copy.get() != NULL) {
					intrusive_ptr<SharedPtrWrapper<paf::File> >
						wrapper(new SharedPtrWrapper<paf::File>(copy));
					req->m_resultObj = wrapper;
				}
			}
		}
		break;
	}
	case 6: {
		const si_core::SiSession *sess = (const si_core::SiSession *)ev->argA;
		if (sess != NULL) {
			intrusive_ptr<Account> acc = PsnMailPlugin::GetInstance()->GetAccount();
			intrusive_ptr<SessionInviteDetail> detail = acc->GetSessionDetail();
			if (detail.get() != NULL)
				detail->SetLocked(sess->GetSessionLockFlag());
		} else {
			errResult = (ev->result == si_core::kErrCanceled ||
				     ev->result == SCE_NP_WEBAPI_ERROR_ABORTED)
					? MAIL_ERROR_ABORTED : ev->result;
		}
		break;
	}
	default:
		break;
	}

	if (ev->result != si_core::kErrStreamItem) {
		req->m_result = errResult;
		req->Notify();
		m_mutex.Lock();
		map<int32_t, intrusive_ptr<MailRequest> >::iterator eraseIt =
			m_requests.find(ev->reqId);
		if (eraseIt != m_requests.end())
			m_requests.erase(eraseIt);
		m_mutex.Unlock();
	}
}

void SessionRequestManager::StaticCallback(const si_core::SiCallbackEvent *ev, void *userData)
{
	(void)userData;
	if (ev != NULL)
		s_instance->OnCallback(ev);
}

} /* namespace mail */
