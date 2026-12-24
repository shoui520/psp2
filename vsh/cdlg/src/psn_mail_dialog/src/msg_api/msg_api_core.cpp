/*
 * Implementation of msg_api::MsgApiCore.
 */
#include <stddef.h>
#include <scetypes.h>
#include <np/np_common.h>
#include <std/string.h>
#include "msg_api_core.h"
#include "msg_api_db.h"
#include "msg_api_ipmi.h"
#include "msg_api_util.h"
#include "msg_api_workers.h"

extern "C" {
int sceNpManagerGetNpId(SceNpId *npId);
int SceNpManager_A775A452(void);
}

namespace msg_api {

MsgApiCore::MsgApiCore(MsgApiCallback cb, void *userData)
	: m_paths(NULL)
	, m_db(NULL)
	, m_uid(NULL)
	, m_ipmi(NULL)
	, m_cb(cb)
	, m_userData(userData)
{
}

void MsgApiCore::Term()
{
	IntrusivePtr<SearchWorker> search;
	IntrusivePtr<SendWorker> send;
	IntrusivePtr<ReceiveWorker> recv;

	if (m_searchWorker) {
		search = m_searchWorker;
		m_searchWorker = NULL;
	}
	if (m_sendWorker) {
		send = m_sendWorker;
		m_sendWorker = NULL;
	}
	if (m_recvWorker) {
		recv = m_recvWorker;
		m_recvWorker = NULL;
	}

	if (search) {
		search->StopWorker();
		search = NULL;
	}
	if (send) {
		send->StopWorker();
		send = NULL;
	}
	if (recv) {
		recv->StopWorker();
		recv = NULL;
	}

	if (m_masterWorker) {
		IntrusivePtr<MasterWorker> master = m_masterWorker;
		m_masterWorker = NULL;
		master->StopWorker();
	}

	if (m_ipmi != NULL) {
		m_ipmi->Stop();
		delete m_ipmi;
		m_ipmi = NULL;
	}
	if (m_uid != NULL) {
		delete m_uid;
		m_uid = NULL;
	}
	if (m_db != NULL) {
		m_db->Close();
		delete m_db;
		m_db = NULL;
	}
	if (m_paths != NULL) {
		delete m_paths;
		m_paths = NULL;
	}
}

MsgApiCore::~MsgApiCore()
{
	Term();
}

SceInt32 MsgApiCore::Init()
{
	m_clientVersion = 1;

	if (m_paths == NULL) {
		m_paths = new PathConfig(this);
		if (m_paths == NULL)
			return MSG_API_ERROR_OUT_OF_MEMORY;
	}

	if (m_db == NULL) {
		m_db = new MsgApiDb(this);
		if (m_db == NULL)
			return MSG_API_ERROR_OUT_OF_MEMORY;
	}

	if (m_uid == NULL) {
		m_uid = new UniqueId();
		if (m_uid == NULL || !m_uid->IsValid())
			return MSG_API_ERROR_OUT_OF_MEMORY;
	}

	if (!m_masterWorker) {
		m_masterWorker = new MasterWorker(this);
		if (!m_masterWorker || !m_masterWorker->IsReady())
			return MSG_API_ERROR_OUT_OF_MEMORY;
	}

	if (!m_recvWorker) {
		m_recvWorker = new ReceiveWorker(this);
		if (!m_recvWorker || !m_recvWorker->IsReady())
			return MSG_API_ERROR_OUT_OF_MEMORY;
	}

	if (!m_sendWorker) {
		m_sendWorker = new SendWorker(this);
		if (!m_sendWorker || !m_sendWorker->IsReady())
			return MSG_API_ERROR_OUT_OF_MEMORY;
	}

	if (!m_searchWorker) {
		m_searchWorker = new SearchWorker(this);
		if (!m_searchWorker || !m_searchWorker->IsReady())
			return MSG_API_ERROR_OUT_OF_MEMORY;
	}

	return 0;
}

const paf::string &MsgApiCore::GetSelfOnlineId()
{
	if (m_selfOnlineId.empty()) {
		SceNpId npId;
		if (sceNpManagerGetNpId(&npId) == 0) {
			m_selfOnlineId = reinterpret_cast<const char *>(npId.handle.data);
			m_selfNpOnlineId = npId.handle;
		}
	}
	return m_selfOnlineId;
}

SceInt32 MsgApiCore::ConnectIpmi(SceInt32 budget)
{
	if (SceNpManager_A775A452() != 1)
		return MSG_API_ERROR_NOT_SIGNED_IN;

	if (m_ipmi == NULL) {
		m_ipmi = new IpmiClient();
		if (m_ipmi == NULL)
			return MSG_API_ERROR_OUT_OF_MEMORY;
	}

	SceInt32 ret = m_ipmi->Start(budget, this);
	if (ret != 0) {
		delete m_ipmi;
		m_ipmi = NULL;
		return ret;
	}

	m_ipmi->WaitConnected();
	return 0;
}

void MsgApiCore::InvokeCallback(const MsgApiCallbackData *event)
{
	if (m_cb != NULL)
		m_cb(event, m_userData);
}

} /* namespace msg_api */
