/*
 * GameDataRequestManager implementation (0x8103B1C8..0x8103B8A8).
 */
#include "psn_mail_main/psn_mail_plugin.h"
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <np/np_error.h>
#include "manager/include/account.h"
#include "manager/include/game_data_request_mgr.h"
#include "common/include/mail_types.h"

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

static int32_t gcdCreateRequest(int libCtxId, const char *apiGroup, const char *path,
				SceNpWebApiHttpMethod method,
				const SceNpWebApiContentParameter *content,
				const void *extraData, SceInt64 *outReqId)
{
	return SceNpWebApi_0D910413(libCtxId, apiGroup, path, method, content, extraData, outReqId);
}

static int32_t gcdCreateHandle(int libCtxId)
{
	return SceNpWebApi_BED99F66(libCtxId);
}

static int32_t gcdDeleteHandle(int libCtxId, int handleId)
{
	return SceNpWebApi_1D427258(libCtxId, handleId);
}

GameDataRequestManager *GameDataRequestManager::s_instance = NULL;

GameDataRequestManager::GameDataRequestManager()
	: m_account()
	, m_requests()
	, m_mutex("SceGrpMsgGameDataRequestMap", 0)
{
	s_instance = this;
}

GameDataRequestManager::~GameDataRequestManager()
{
}

int32_t GameDataRequestManager::Initialize(intrusive_ptr<Account> account)
{
	m_account = account;
	if (account.get() == NULL)
		return MAIL_ERROR_GENERIC;

	gcd_core::CreateGcdCore(&m_core, 0x100000FB, 0x8000);
	if (m_core == NULL)
		return MAIL_ERROR_GENERIC;

	gcd_core::GcdWebApiOps ops;
	sce_paf_memset(&ops, 0, sizeof(ops));
	ops.createRequest = gcdCreateRequest;
	ops.createHandle = gcdCreateHandle;
	ops.deleteHandle = gcdDeleteHandle;

	int32_t libCtxId = PsnMailPlugin::GetInstance()->m_webApiLibCtxId;
	if (m_core->Initialize(libCtxId, &ops, StaticCallback, NULL) != 0)
		return MAIL_ERROR_GENERIC;

	return 0;
}

int32_t GameDataRequestManager::Finalize()
{
	m_core->Terminate();
	gcd_core::DestroyGcdCore(&m_core);
	return 0;
}

int32_t GameDataRequestManager::RequestDetail(int32_t *outReqId, const string &itemId)
{
	m_mutex.Lock();
	int32_t reqId = m_core->RequestDetail(itemId.c_str(), (SceUInt32)-2);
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

SharedPtr<paf::File> GameDataRequestManager::RequestThumbnail(
	int32_t *outReqId, const string &itemId)
{
	SharedPtr<paf::File> result;
	m_mutex.Lock();
	int32_t reqId = m_core->RequestThumbnail(itemId.c_str(), NULL);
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

void GameDataRequestManager::OnCallback(const gcd_core::GcdCallbackEvent *ev)
{
	int32_t errResult = 0;
	if (ev->kind == gcd_core::GCD_REQ_PUSH)
		return;

	m_mutex.Lock();
	map<int32_t, intrusive_ptr<MailRequest> >::iterator it = m_requests.find(ev->reqId);
	if (it == m_requests.end()) {
		m_mutex.Unlock();
		return;
	}
	intrusive_ptr<MailRequest> req = it->second;
	m_mutex.Unlock();

	if (ev->kind == gcd_core::GCD_REQ_DETAIL) {
		const gcd_core::GcdItem *item = (const gcd_core::GcdItem *)ev->argA;
		intrusive_ptr<GameDataDetail> detail;
		if (item != NULL) {
			detail = intrusive_ptr<GameDataDetail>(new GameDataDetail(item));
			item->GetAttachmentDetail();
			gcd_core::GcdNpTitleDetail *extra = item->GetNpTitleDetail();
			if (extra != NULL)
				extra->GetNpTitleId();
		} else {
			errResult = (ev->result == gcd_core::kErrCanceled ||
				     ev->result == SCE_NP_WEBAPI_ERROR_ABORTED)
					? MAIL_ERROR_ABORTED : MAIL_ERROR_GENERIC;
		}
		intrusive_ptr<Account> acc = PsnMailPlugin::GetInstance()->GetAccount();
		acc->m_gameDataDetail = detail;
	} else if (ev->kind == gcd_core::GCD_REQ_THUMBNAIL ||
		   ev->kind == gcd_core::GCD_REQ_INDEX_ICON) {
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
	}

	if (ev->result != gcd_core::kErrStreamItem) {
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

void GameDataRequestManager::StaticCallback(const gcd_core::GcdCallbackEvent *ev, void *userData)
{
	(void)userData;
	if (ev != NULL)
		s_instance->OnCallback(ev);
}

} /* namespace mail */
