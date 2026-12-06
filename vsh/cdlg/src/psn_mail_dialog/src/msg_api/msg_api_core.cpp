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
	: m_flags(0)
	, m_paths(NULL)
	, m_db(NULL)
	, m_uid(NULL)
	, m_ipmi(NULL)
	, m_cb(cb)
	, m_userData(userData)
{
	sce_paf_memset(&m_selfNpOnlineId, 0, sizeof(m_selfNpOnlineId));
}

MsgApiCore::~MsgApiCore()
{
	Term();
}

SceInt32 MsgApiCore::Init(SceUInt32 flags)
{
	m_flags = flags;

	if (m_paths == NULL) {
		m_paths = new PathConfig();
		if (m_paths == NULL)
			return (SceInt32)0x8068620Fu;
		SceInt32 ret = m_paths->Init(flags);
		if (ret != 0)
			return ret;
	}

	if (m_db == NULL) {
		m_db = new MsgApiDb();
		if (m_db == NULL)
			return (SceInt32)0x8068620Fu;
	}

	if (m_uid == NULL) {
		m_uid = new UniqueId();
		if (m_uid == NULL || !m_uid->IsValid())
			return (SceInt32)0x8068620Fu;
	}

	if (!m_masterWorker) {
		m_masterWorker.Reset(new MasterWorker(this));
		if (!m_masterWorker || !m_masterWorker->StartWorker())
			return (SceInt32)0x8068620Fu;
	}

	if (!m_recvWorker) {
		m_recvWorker.Reset(new ReceiveWorker(this));
		if (!m_recvWorker || !m_recvWorker->StartWorker())
			return (SceInt32)0x8068620Fu;
	}

	if (!m_sendWorker) {
		m_sendWorker.Reset(new SendWorker(this));
		if (!m_sendWorker || !m_sendWorker->StartWorker())
			return (SceInt32)0x8068620Fu;
	}

	if (!m_searchWorker) {
		m_searchWorker.Reset(new SearchWorker(this));
		if (!m_searchWorker || !m_searchWorker->StartWorker())
			return (SceInt32)0x8068620Fu;
	}

	return 0;
}

SceInt32 MsgApiCore::Term()
{
	IntrusivePtr<SearchWorker> search = m_searchWorker;
	m_searchWorker.Reset(NULL);
	IntrusivePtr<SendWorker> send = m_sendWorker;
	m_sendWorker.Reset(NULL);
	IntrusivePtr<ReceiveWorker> recv = m_recvWorker;
	m_recvWorker.Reset(NULL);

	if (search)
		search->StopWorker();
	if (send)
		send->StopWorker();
	if (recv)
		recv->StopWorker();

	IntrusivePtr<MasterWorker> master = m_masterWorker;
	m_masterWorker.Reset(NULL);
	if (master)
		master->StopWorker();

	if (m_ipmi != NULL) {
		delete m_ipmi;
		m_ipmi = NULL;
	}
	if (m_db != NULL) {
		delete m_db;
		m_db = NULL;
	}
	if (m_uid != NULL) {
		delete m_uid;
		m_uid = NULL;
	}
	if (m_paths != NULL) {
		delete m_paths;
		m_paths = NULL;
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
			return (SceInt32)0x8068620Fu;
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
