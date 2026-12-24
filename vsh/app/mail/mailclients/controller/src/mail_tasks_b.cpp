/*
 * MailTask subclasses Batch B (0x81044E08..0x81047980):
 *   GriefReportTask, InitAccountTask, TitleSearchTask.
 */
#include "psn_mail_main/psn_mail_plugin.h"
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include <http/http.h>
#include <appmgr.h>
#include <framework.h>
#include <common/path.h>
#include <file/localfile.h>
#include "vsh/app/common/src/grief_report/grief_report_launch.h"
#include "vsh/app/common/src/np/np_common_ps4/np_common_ps4.h"
#include "vsh/app/common/src/np/np_manager/np_manager.h"
#include "controller/include/mail_tasks.h"
#include "common/include/mail_types.h"
#include "common/include/util.h"
#include "data/include/message_info.h"
#include "data/include/session_invite_detail.h"
#include "data/include/game_data_detail.h"
#include "manager/include/account.h"
#include "np/np_utility/np_utility_internal.h"
#include "manager/include/address_map.h"
#include "manager/include/group_info.h"
#include "manager/include/mail_request_mgr.h"
#include "manager/include/game_data_request_mgr.h"
#include "manager/include/session_request_mgr.h"
#include "manager/include/network_mgr.h"
/* Sony includes the shell's app parameter keys here: this file's static
 * initializer computes all seven (0x81047910). */
#include "vsh/app/shell/src/livespace_db/lsdb_keys.h"

using namespace paf;
using namespace paf::common;

extern "C" {
int32_t SceNpManager_BF8921C8(uint32_t *outPsPlus);
}

namespace mail {

/* a title id as the NP application server returns it */
struct NpAsmTitleId {
	char data[16];
};

static void *NpAsmAllocate(SceSize size, void *);
static void *NpAsmReallocate(void *ptr, SceSize size, void *);
static void NpAsmDeallocate(void *ptr, void *);

static const NpCommonPs4Allocator s_npAsmAllocator = {
	NpAsmAllocate, NpAsmReallocate, NpAsmDeallocate, NULL
};

/* ============================================================================
 * GriefReportTask (0x81044E08..0x81046114)
 * ============================================================================ */

intrusive_ptr<MailTask> GriefReportTask::Submit(intrusive_ptr<GroupInfo> group,
						intrusive_ptr<MessageInfo> msg)
{
	if (group.get() == NULL || msg.get() == NULL)
		return intrusive_ptr<MailTask>(NULL);

	GriefReportTask *task = new GriefReportTask(group, msg);
	if (task == NULL)
		return intrusive_ptr<MailTask>(NULL);

	PsnMailPlugin::GetInstance()->m_receiveTaskMgr->PushBack(intrusive_ptr<MailTask>(task));
	return intrusive_ptr<MailTask>(task);
}

GriefReportTask::~GriefReportTask()
{
}

int32_t GriefReportTask::CheckDuplicate(paf::list<intrusive_ptr<MailTask> > &queue,
					intrusive_ptr<MailTask> currentTask)
{
	return ReplaceSameTasks(this, queue, currentTask);
}

int32_t GriefReportTask::ReportNormalMessage()
{
	if (m_group.get() == NULL || m_message.get() == NULL)
		return MAIL_ERROR_GENERIC;

	intrusive_ptr<Address> sender = m_message->m_sender;
	if (sender.get() == NULL)
		return MAIL_ERROR_GENERIC;

	if (!(PsnMailPlugin::GetInstance()->GetAccount()->m_currentMessageKey == m_message->m_key)) {
		int32_t ret = PsnMailPlugin::GetInstance()->m_mailRequestMgr.DownloadAttachment(
			&m_requestId, m_message, false);
		if (ret != 0) {
			if (ret >= msg_api::MSG_API_ERROR_SERVER_FIRST && ret <= msg_api::MSG_API_ERROR_SERVER_LAST)
				return MAIL_ERROR_NET_DISCONNECTED;
			return MAIL_ERROR_GENERIC;
		}
	}

	GriefInputGroupMessage *data = new GriefInputGroupMessage;
	if (data == NULL)
		return MAIL_ERROR_OUT_OF_MEMORY;
	sce_paf_memset(data, 0, sizeof(*data));

	if (!sender->IsOnlineIdEqualNpId()) {
		intrusive_ptr<NetworkRequest> request =
			PsnMailPlugin::GetInstance()->m_networkMgr.RequestLookupNpId(sender, false);
		request->Wait(0);
		if (request->m_result == static_cast<int32_t>(MAIL_ERROR_NET_DISCONNECTED)) {
			delete data;
			return MAIL_ERROR_NET_DISCONNECTED;
		}
		if (request->m_result != 0) {
			delete data;
			return MAIL_ERROR_SEND_MESSAGE;
		}
	}
	data->from = sender->m_npId;

	paf::vector<intrusive_ptr<Address> > members = m_group->GetMembers();
	for (size_t i = 0; i < members.size(); ++i) {
		if (data->toCount >= 100u)
			break;

		intrusive_ptr<Address> member = members[i];
		if (member.get() == sender.get())
			continue;
		if (!member->IsOnlineIdEqualNpId()) {
			intrusive_ptr<NetworkRequest> request =
				PsnMailPlugin::GetInstance()->m_networkMgr.RequestLookupNpId(member, false);
			request->Wait(0);
			if (request->m_result == static_cast<int32_t>(MAIL_ERROR_NET_DISCONNECTED)) {
				delete data;
				return MAIL_ERROR_NET_DISCONNECTED;
			}
			if (request->m_result != 0) {
				delete data;
				return MAIL_ERROR_SEND_MESSAGE;
			}
		}
		data->to[data->toCount] = member->m_npId;
		++data->toCount;
		if (m_canceled) {
			delete data;
			return 0;
		}
	}

	data->date.tick = m_message->m_recvDate;
	sce_paf_strncpy(data->messageId, m_message->m_extraDataName.c_str(), sizeof(data->messageId) - 1);
	{
		paf::string subject;
		Utf16ToUtf8(paf::wstring(m_message->GetSubject()), &subject);
		sce_paf_strncpy(data->subject, subject.c_str(), sizeof(data->subject) - 1);
	}
	{
		paf::string body;
		Utf16ToUtf8(paf::wstring(m_message->GetBody()), &body);
		sce_paf_strncpy(data->body, body.c_str(), sizeof(data->body) - 1);
	}

	if (m_message->m_messageKind == 2 || m_message->m_messageKind == 4 ||
	    m_message->m_messageKind == 5) {
		intrusive_ptr<MessageDetail> detail =
			PsnMailPlugin::GetInstance()->GetAccount()->GetMessageDetail(
				m_message->m_key, false);
		if (detail.get() != NULL && detail->m_state == 2) {
			if (LocalFile::Exists(detail->GetAttachmentPath().c_str())) {
				data->attachSize =
					LocalFile::GetFileSize(detail->GetAttachmentPath().c_str());
				sce_paf_strncpy(data->attachPath, detail->GetAttachmentPath().c_str(),
						sizeof(data->attachPath) - 1);
			}
			paf::string fileName;
			paf::string dirName;
			path::Split(detail->GetAttachmentPath(), dirName, fileName);
			sce_paf_strncpy(data->attachName, fileName.c_str(),
					sizeof(data->attachName) - 1);
		}
	}

	if (m_canceled) {
		delete data;
		return 0;
	}
	griefReportLaunchGroupMessage(data);
	delete data;
	return 0;
}

int32_t GriefReportTask::ReportGameDataMessage()
{
	if (m_group.get() == NULL || m_message.get() == NULL)
		return MAIL_ERROR_GENERIC;

	intrusive_ptr<Address> sender = m_message->m_sender;
	if (sender.get() == NULL)
		return MAIL_ERROR_GENERIC;

	GriefInputGameAlert *data = new GriefInputGameAlert;
	if (data == NULL)
		return MAIL_ERROR_OUT_OF_MEMORY;
	sce_paf_memset(data, 0, sizeof(*data));

	if (!sender->IsOnlineIdEqualNpId()) {
		intrusive_ptr<NetworkRequest> request =
			PsnMailPlugin::GetInstance()->m_networkMgr.RequestLookupNpId(sender, false);
		request->Wait(0);
		if (request->m_result == static_cast<int32_t>(MAIL_ERROR_NET_DISCONNECTED)) {
			delete data;
			return MAIL_ERROR_NET_DISCONNECTED;
		}
		if (request->m_result != 0) {
			delete data;
			return MAIL_ERROR_SEND_MESSAGE;
		}
	}
	data->from = sender->m_npId;

	paf::vector<paf::string> onlineIds;
	intrusive_ptr<GameDataDetail> detail =
		PsnMailPlugin::GetInstance()->GetAccount()->GetGameDataDetail();
	if (detail.get() != NULL)
		onlineIds = detail->GetToOnlineIds();
	for (size_t i = 0; i < onlineIds.size(); ++i) {
		if (data->toCount >= 100u)
			break;

		intrusive_ptr<Address> member = CreateAddressFromString(onlineIds[i]);
		if (!member->IsOnlineIdEqualNpId()) {
			intrusive_ptr<NetworkRequest> request =
				PsnMailPlugin::GetInstance()->m_networkMgr.RequestLookupNpId(member, false);
			request->Wait(0);
			if (request->m_result == static_cast<int32_t>(MAIL_ERROR_NET_DISCONNECTED)) {
				delete data;
				return MAIL_ERROR_NET_DISCONNECTED;
			}
			if (request->m_result != 0) {
				delete data;
				return MAIL_ERROR_SEND_MESSAGE;
			}
		}
		data->to[data->toCount] = member->m_npId;
		++data->toCount;
		if (m_canceled) {
			delete data;
			return 0;
		}
	}

	data->date.tick = m_message->m_recvDate;
	sce_paf_strncpy(data->messageId, m_message->m_extraDataName.c_str(), sizeof(data->messageId) - 1);
	{
		paf::string body;
		Utf16ToUtf8(paf::wstring(m_message->GetBody()), &body);
		sce_paf_strncpy(data->message, body.c_str(), sizeof(data->message) - 1);
	}
	sce_paf_strncpy(data->npTitleId, m_message->m_titleId.c_str(), sizeof(data->npTitleId) - 1);
	sce_paf_strncpy(data->npTitleName, m_message->m_titleNameUtf8.c_str(),
			sizeof(data->npTitleName) - 1);

	if (m_canceled) {
		delete data;
		return 0;
	}
	griefReportLaunchGameAlert(data);
	delete data;
	return 0;
}

int32_t GriefReportTask::ReportInvitationMessage()
{
	if (m_group.get() == NULL || m_message.get() == NULL)
		return MAIL_ERROR_GENERIC;

	intrusive_ptr<Address> sender = m_message->m_sender;
	if (sender.get() == NULL)
		return MAIL_ERROR_GENERIC;

	GriefInputInvitation *data = new GriefInputInvitation;
	if (data == NULL)
		return MAIL_ERROR_OUT_OF_MEMORY;
	sce_paf_memset(data, 0, sizeof(*data));

	if (!sender->IsOnlineIdEqualNpId()) {
		intrusive_ptr<NetworkRequest> request =
			PsnMailPlugin::GetInstance()->m_networkMgr.RequestLookupNpId(sender, false);
		request->Wait(0);
		if (request->m_result == static_cast<int32_t>(MAIL_ERROR_NET_DISCONNECTED)) {
			delete data;
			return MAIL_ERROR_NET_DISCONNECTED;
		}
		if (request->m_result != 0) {
			delete data;
			return MAIL_ERROR_SEND_MESSAGE;
		}
	}
	data->from = sender->m_npId;

	intrusive_ptr<Address> self = PsnMailPlugin::GetInstance()->GetAccount()->GetSelfAddress();
	if (!self->IsOnlineIdEqualNpId()) {
		intrusive_ptr<NetworkRequest> request =
			PsnMailPlugin::GetInstance()->m_networkMgr.RequestLookupNpId(self, false);
		request->Wait(0);
		if (request->m_result == static_cast<int32_t>(MAIL_ERROR_NET_DISCONNECTED)) {
			delete data;
			return MAIL_ERROR_NET_DISCONNECTED;
		}
		if (request->m_result != 0) {
			delete data;
			return MAIL_ERROR_SEND_MESSAGE;
		}
	}
	data->to[data->toCount] = self->m_npId;
	++data->toCount;
	if (m_canceled) {
		delete data;
		return 0;
	}

	data->date.tick = m_message->m_recvDate;
	sce_paf_strncpy(data->invitationId, m_message->m_messageId.c_str(),
			sizeof(data->invitationId) - 1);
	{
		paf::string body;
		Utf16ToUtf8(paf::wstring(m_message->GetBody()), &body);
		sce_paf_strncpy(data->message, body.c_str(), sizeof(data->message) - 1);
	}
	sce_paf_strncpy(data->npTitleId, m_message->m_titleId.c_str(), sizeof(data->npTitleId) - 1);
	sce_paf_strncpy(data->npTitleName, m_message->m_titleNameUtf8.c_str(),
			sizeof(data->npTitleName) - 1);

	if (m_canceled) {
		delete data;
		return 0;
	}
	griefReportLaunchInvitation(data);
	delete data;
	return 0;
}

int32_t GriefReportTask::Execute(intrusive_ptr<MailEvent>)
{
	int32_t kind = m_message->m_messageKind;
	if (kind == 11)
		return ReportInvitationMessage();
	if (kind == 10)
		return ReportGameDataMessage();
	return ReportNormalMessage();
}

bool GriefReportTask::IsSameTask(intrusive_ptr<MailTask> other) const
{
	return other.get() != NULL && other->GetTaskType() == 0x0A;
}

/* ============================================================================
 * InitAccountTask (0x81046114..0x8104658C)
 * ============================================================================ */

int32_t InitAccountTask::Submit()
{
	InitAccountTask *task = new InitAccountTask();
	if (task == NULL)
		return MAIL_ERROR_GENERIC;
	PsnMailPlugin::GetInstance()->m_receiveTaskMgr->PushBack(intrusive_ptr<MailTask>(task));
	return 0;
}

InitAccountTask::~InitAccountTask()
{
}

int32_t InitAccountTask::CheckDuplicate(paf::list<intrusive_ptr<MailTask> > &queue,
					intrusive_ptr<MailTask> currentTask)
{
	return ReplaceSameTasks(this, queue, currentTask);
}

int32_t InitAccountTask::Execute(intrusive_ptr<MailEvent>)
{
	MailRequestManager *requestMgr = &PsnMailPlugin::GetInstance()->m_mailRequestMgr;

	NpManagerAccountInfo info;
	sce_paf_memset(&info, 0, sizeof(info));
	if (SceNpManager_E45E4003(&info) != 0)
		return MAIL_ERROR_ACCOUNT_INFO;

	Account *newAccount = new Account();
	if (newAccount == NULL)
		return MAIL_ERROR_GENERIC;
	intrusive_ptr<Account> account(newAccount);
	PsnMailPlugin::GetInstance()->SetAccount(account);

	uint32_t isPlus = 0;
	SceNpManager_BF8921C8(&isPlus);

	Address *newAddress = new Address();
	if (newAddress == NULL)
		return MAIL_ERROR_GENERIC;
	intrusive_ptr<Address> address(newAddress);
	address->m_onlineId = paf::string(info.npId.handle.data);
	address->SetNpId(&info.npId);
	address->UpdateProfile(info.avatarUrl.data,
			       reinterpret_cast<const NpLookupPanel *>(&info.panelBgc), isPlus != 0);

	intrusive_ptr<Address> self = PsnMailPlugin::GetInstance()->m_addressMap->GetOrAdd(address);
	account->SetSelfAddress(self);

	if (ResetAttachDir() < 0)
		return MAIL_ERROR_GENERIC;

	int isRestricted;
	if (sceNpManagerGetChatRestrictionFlag(&isRestricted) == 0 && isRestricted != 0)
		PsnMailPlugin::GetInstance()->m_isChatRestricted = true;

	int32_t ret = requestMgr->Initialize(account);
	if (ret < 0)
		return MAIL_ERROR_GENERIC;
	ret = PsnMailPlugin::GetInstance()->m_sessionRequestMgr.Initialize(account);
	if (ret < 0)
		return MAIL_ERROR_GENERIC;
	ret = PsnMailPlugin::GetInstance()->m_gameDataRequestMgr.Initialize(account);
	if (ret < 0)
		return MAIL_ERROR_GENERIC;

	if (PsnMailPlugin::GetInstance()->m_appParams.size() == 0)
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			11, 3, 0, intrusive_ptr<RefObj>(NULL));

	ret = requestMgr->SearchGroups();
	if (ret < 0)
		return MAIL_ERROR_GENERIC;
	return ret;
}

bool InitAccountTask::IsBlockingTask() const
{
	return true;
}

/* ============================================================================
 * TitleSearchTask (0x8104658C..0x81047980)
 * ============================================================================ */

int32_t TitleSearchTask::Submit(intrusive_ptr<MessageInfo> msg)
{
	TitleSearchTask *task = new TitleSearchTask(msg);
	if (task == NULL)
		return MAIL_ERROR_GENERIC;
	PsnMailPlugin::GetInstance()->m_receiveTaskMgr->PushBack(intrusive_ptr<MailTask>(task));
	return 0;
}

TitleSearchTask::~TitleSearchTask()
{
}

int32_t TitleSearchTask::CheckDuplicate(paf::list<intrusive_ptr<MailTask> > &queue,
					intrusive_ptr<MailTask> currentTask)
{
	return ReplaceSameTasks(this, queue, currentTask);
}

int32_t TitleSearchTask::LaunchGame(const paf::vector<paf::string> &titleIds,
				    const paf::string &titleName)
{
	if (m_canceled)
		return MAIL_ERROR_ABORTED;
	if (titleIds.size() == 0)
		return MAIL_ERROR_GENERIC;

	paf::string uri;
	paf::string altTitleIds;
	altTitleIds = "";
	for (size_t i = 1; i < titleIds.size(); ++i) {
		if (i == 1)
			altTitleIds.append("&alttitleids=");
		else
			altTitleIds.append(",");
		altTitleIds.append(titleIds[i]);
	}

	char buf[0x400];
	if (m_message->m_messageKind == 11) {
		intrusive_ptr<SessionInviteDetail> session =
			PsnMailPlugin::GetInstance()->GetAccount()->GetSessionDetail();
		if (session.get() == NULL)
			return MAIL_ERROR_GENERIC;
		sce_paf_snprintf(buf, sizeof(buf),
				 "%splay?type=%s&titleid=%s%s&invitationid=%s&sessionid=%s",
				 "psgm:", "SESSION_INVITATION", titleIds[0].c_str(),
				 altTitleIds.c_str(), session->m_invitationId.c_str(),
				 session->m_sessionId.c_str());
	} else if (m_message->m_messageKind == 10) {
		sce_paf_snprintf(buf, sizeof(buf), "%splay?type=%s&titleid=%s%s&itemid=%s", "psgm:",
				 "GAME_CUSTOM_DATA", titleIds[0].c_str(), altTitleIds.c_str(),
				 m_message->m_messageId.c_str());
	} else {
		return MAIL_ERROR_GENERIC;
	}
	uri = buf;

	if (titleName.size() != 0) {
		paf::string encoded = http::url::Encode(titleName.c_str());
		uri.append("&titlename=" + encoded);
	}
	if (sceAppMgrLaunchAppByUri(0x20000, uri.c_str()) != 0)
		return MAIL_ERROR_GENERIC;
	return 0;
}

int32_t TitleSearchTask::GetRelatedTitleIds(const paf::string &service, const paf::string &titleId,
					    paf::vector<paf::string> *titleIds)
{
	AsmInfo info;
	paf::string key = service + titleId;

	m_mutex.Lock();
	if (PsnMailPlugin::GetInstance()->m_asmInfoCache.Get(key, info) == 0) {
		*titleIds = info.m_titleIds;
		m_mutex.Unlock();
		return 0;
	}
	m_mutex.Unlock();

	NpCommonPs4Allocator allocator;
	sce_paf_memset(&allocator, 0, sizeof(allocator));
	allocator = s_npAsmAllocator;

	m_mutex.Lock();
	if (m_canceled) {
		m_mutex.Unlock();
		return MAIL_ERROR_ABORTED;
	}
	int32_t requestId = SceNpCommonPs4_A525742F(&allocator);
	if (requestId < 0) {
		m_mutex.Unlock();
		return MAIL_ERROR_GENERIC;
	}
	m_webReqId = requestId;
	m_mutex.Unlock();

	char npTitleId[16];
	unsigned int count;
	sce_paf_memset(npTitleId, 0, sizeof(npTitleId));
	sce_paf_snprintf(npTitleId, 13, "%s_00", titleId.c_str());
	int32_t ret = SceNpCommonPs4_337328A1(requestId, service.c_str(), npTitleId, &count);
	if (ret < 0) {
		if (ret == NP_ASM_ERROR_ABORTED)
			ret = MAIL_ERROR_ABORTED;
	} else {
		NpAsmTitleId *relatedIds = new NpAsmTitleId[count];
		if (SceNpCommonPs4_CA8A4A5E(m_webReqId, relatedIds, count) == 0) {
			for (unsigned int i = 0; i < count; ++i) {
				char id[10];
				sce_paf_memset(id, 0, sizeof(id));
				sce_paf_strncpy(id, relatedIds[i].data, sizeof(id) - 1);
				titleIds->push_back(paf::string(id));
			}

			int maxAge = 0;
			if (SceNpCommonPs4_9C1D3462(requestId, &maxAge) != 0)
				maxAge = 3600;
			m_mutex.Lock();
			info.m_titleIds = *titleIds;
			PsnMailPlugin::GetInstance()->m_asmInfoCache.Add(key, maxAge, info);
			m_mutex.Unlock();
		}
		delete[] relatedIds;
		ret = 0;
	}

	m_mutex.Lock();
	SceNpCommonPs4_09C98408(requestId);
	m_webReqId = -1;
	m_mutex.Unlock();
	return ret;
}

int32_t TitleSearchTask::LaunchParty()
{
	paf::string uri;
	char buf[0x400];
	sce_paf_snprintf(buf, sizeof(buf), "%splay?npcommid=%s&titleid=%s&type=%s&uid=%s", "pspy:",
			 m_message->m_npCommId.c_str(), m_message->m_titleId.c_str(),
			 "INVITATION_MESSAGE", m_message->m_messageId.c_str());
	uri = buf;

	paf::string titleName = m_message->m_titleNameUtf8;
	if (titleName.size() != 0) {
		paf::string encoded = http::url::Encode(titleName.c_str());
		uri.append("&titlename=" + encoded);
	}
	paf::string contentId = m_message->m_contentId;
	if (contentId.size() != 0)
		uri.append("&content=" + contentId);

	if (sceAppMgrLaunchAppByUri(0x20000, uri.c_str()) != 0)
		return MAIL_ERROR_GENERIC;
	return 0;
}

int32_t TitleSearchTask::CheckSession()
{
	int32_t ret;
	intrusive_ptr<SessionInviteDetail> session =
		PsnMailPlugin::GetInstance()->GetAccount()->GetSessionDetail();

	if (session.get() == NULL) {
		ret = PsnMailPlugin::GetInstance()->m_sessionRequestMgr.RequestInvitationDetail(
			&m_sessionReqId, m_message->GetMessageId());
		m_sessionReqId = -1;
		if (ret == 0)
			session = PsnMailPlugin::GetInstance()->GetAccount()->GetSessionDetail();
	} else {
		if (session->m_sessionId.size() == 0)
			return MAIL_ERROR_NO_SESSION;
		ret = PsnMailPlugin::GetInstance()->m_sessionRequestMgr.RequestSessionInfo(
			&m_sessionReqId, session->GetSessionId());
		m_sessionReqId = -1;
	}

	if (ret == 0 && session.get() != NULL) {
		if (session->m_isLocked)
			return MAIL_ERROR_JOIN_SESSION;
		return 0;
	}
	if (ret == static_cast<int32_t>(MAIL_ERROR_ABORTED))
		return MAIL_ERROR_ABORTED;
	if (ret == NP_WEBAPI_SERVER_ERROR_SESSION_ENDED)
		return MAIL_ERROR_NO_SESSION;
	return ret;
}

int32_t TitleSearchTask::Execute(intrusive_ptr<MailEvent>)
{
	Framework *framework = Framework::Instance();
	if (framework != NULL)
		m_locale = framework->GetLocale();

	paf::string service;
	service = "";
	if (m_message->m_messageKind == 10) {
		if (m_message->CheckExpiration(0) == static_cast<int32_t>(MAIL_ERROR_INVALID_FILE))
			return MAIL_ERROR_INVALID_FILE;
		service = "gameCustomData";
	} else if (m_message->m_messageKind == 11) {
		int32_t ret = CheckSession();
		if (ret != 0)
			return ret;
		service = "sessionInvitation";
	} else {
		return MAIL_ERROR_GENERIC;
	}

	if (m_message->IsPartyInvitation())
		return LaunchParty();

	paf::string titleId;
	paf::string titleName;
	paf::string iconUrl;
	paf::vector<paf::string> titleIds;
	titleId = "";
	titleName = "";
	iconUrl = "";
	int32_t ret = GetRelatedTitleIds(service, m_message->m_titleId, &titleIds);
	if (m_canceled)
		return MAIL_ERROR_ABORTED;
	if (ret == 0)
		ret = LaunchGame(titleIds, titleName);
	PsnMailPlugin::GetInstance()->m_asmInfoCache.Dump("AsmInfo");
	return ret;
}

void TitleSearchTask::Cancel()
{
	m_mutex.Lock();
	PsnMailPlugin::GetInstance()->m_eventMgr.PostBgEvent(
		63, (int64_t)m_webReqId, (int64_t)m_sessionReqId, intrusive_ptr<RefObj>(NULL));
	m_webReqId = -1;
	m_sessionReqId = -1;
	MailTask::Cancel();
	m_mutex.Unlock();
}

void TitleSearchTask::AbortWebApiAndSession(int32_t webReqId, int32_t sessionReqId)
{
	if (webReqId >= 0)
		SceNpCommonPs4_602C6A9A(webReqId);
	if (sessionReqId >= 0)
		PsnMailPlugin::GetInstance()->m_sessionRequestMgr.AbortRequest(sessionReqId);
}

static void *NpAsmAllocate(SceSize size, void *)
{
	return sce_paf_malloc(size);
}

static void *NpAsmReallocate(void *ptr, SceSize size, void *)
{
	return sce_paf_realloc(ptr, size);
}

static void NpAsmDeallocate(void *ptr, void *)
{
	sce_paf_free(ptr);
}

} /* namespace mail */
