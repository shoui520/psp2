/*
 * MailRequestManager implementation (0x81040420..0x81042500).
 */
#include "manager/include/mail_request_mgr.h"

#include <std/string.h>
#include <std/stdlib.h>
#include <common/char_encoding.h>
#include <file/localfile.h>

#include "common/include/mail_types.h"
#include "common/include/util.h"
#include "controller/include/mail_plugin.h"
#include "controller/include/mail_tasks.h"
#include "data/include/message_info.h"
#include "manager/include/account.h"
#include "manager/include/group_info.h"
#include "psn_mail_main/psn_mail_plugin.h"

namespace mail {

class BoolFlagBox : public paf::common::RefObj {
public:
	explicit BoolFlagBox(bool val)
		: paf::common::RefObj()
		, m_objectId(0)
		, m_value(val)
	{
	}
	virtual ~BoolFlagBox() {}

	uint32_t m_objectId;
	bool m_value;
};

class GroupListBox : public paf::common::RefObj {
public:
	GroupListBox()
		: paf::common::RefObj()
		, m_objectId(0)
		, m_groups()
	{
	}
	virtual ~GroupListBox() {}

	uint32_t m_objectId;
	paf::vector<paf::intrusive_ptr<GroupInfo> > m_groups;
};

class MessageListBox : public paf::common::RefObj {
public:
	MessageListBox()
		: paf::common::RefObj()
		, m_objectId(0)
		, m_messages()
	{
	}
	virtual ~MessageListBox() {}

	uint32_t m_objectId;
	paf::vector<paf::intrusive_ptr<MessageInfo> > m_messages;
};

static MailRequestManager *s_instance = NULL;


MailRequestManager::MailRequestManager()
	: m_session(NULL)
	, m_account()
	, m_requests()
	, m_mutex("SceGrpMsgRequestMap", 0)
	, m_isDbCorrupted(false)
	, m_lastExtractPath("")
{
	s_instance = this;
	msg_api::MsgApiSession::Create(&m_session);
}

MailRequestManager::~MailRequestManager()
{
}

int32_t MailRequestManager::Initialize(paf::intrusive_ptr<Account> account)
{
	m_account = account;
	if (account.get() == NULL)
		return msg_api::MSG_API_ERROR_FAILED;

	int32_t ret = m_session->Init(&MailRequestManager::OnSessionCallbackStatic, 2, NULL);
	if (ret < 0 && ret == msg_api::MSG_API_ERROR_DB_CORRUPT) {
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			10, static_cast<int64_t>(static_cast<uint32_t>(MAIL_ERROR_DB_CORRUPT)),
			0, paf::intrusive_ptr<paf::common::RefObj>(NULL));
		m_isDbCorrupted = true;
	}
	return ret;
}

int32_t MailRequestManager::Finalize()
{
	m_session->Term();
	msg_api::MsgApiSession::Destroy(&m_session);
	return 0;
}

int32_t MailRequestManager::CancelSendTask(int32_t reqId)
{
	if (reqId >= 0)
		return m_session->CancelSendTask(reqId, 0);
	return 0;
}

int32_t MailRequestManager::CancelReceiveTask(int32_t reqId)
{
	if (reqId >= 0)
		return m_session->CancelReceiveTask(reqId, 0);
	return 0;
}

int32_t MailRequestManager::Sync(int32_t *outReqId, bool fullSync, uint64_t groupId)
{
	m_mutex.Lock();
	uint32_t flags = fullSync ? 1u : 2u;
	int32_t taskId = m_session->SyncWithFlags(flags, groupId);
	if (taskId < 0) {
		m_mutex.Unlock();
		return msg_api::MSG_API_ERROR_FAILED;
	}
	*outReqId = taskId;
	paf::intrusive_ptr<MailRequest> req(new MailRequest(taskId));
	if (req.get() == NULL) {
		m_mutex.Unlock();
		return msg_api::MSG_API_ERROR_FAILED;
	}
	m_requests[taskId] = req;
	m_mutex.Unlock();
	req->Wait(0);
	return req->m_result;
}

int32_t MailRequestManager::DownloadAttachment(int32_t *outReqId,
					       paf::intrusive_ptr<MessageInfo> msg,
					       bool notifyProgress)
{
	if (msg.get() == NULL)
		return msg_api::MSG_API_ERROR_FAILED;
	paf::intrusive_ptr<BoolFlagBox> flagBox(new BoolFlagBox(notifyProgress));
	if (flagBox.get() == NULL)
		return msg_api::MSG_API_ERROR_FAILED;

	m_mutex.Lock();
	int32_t taskId = m_session->DownloadAttachment(
		msg->m_groupId, msg->m_messageId.c_str(), 1);
	if (taskId < 0) {
		m_mutex.Unlock();
		return msg_api::MSG_API_ERROR_FAILED;
	}
	*outReqId = taskId;
	paf::intrusive_ptr<MailRequest> req(new MailRequest(taskId));
	if (req.get() == NULL) {
		m_mutex.Unlock();
		return msg_api::MSG_API_ERROR_FAILED;
	}
	req->m_resultObj = flagBox;
	m_requests[taskId] = req;
	m_mutex.Unlock();

	req->Wait(0);
	int32_t res = req->m_result;
	if (res == 0 || res == msg_api::MSG_API_ERROR_NO_DATA) {
		m_account->m_currentMessageKey = msg->m_key;
	} else {
		m_account->m_currentMessageKey = "";
	}
	return res;
}

int32_t MailRequestManager::ExtractAttachment(paf::intrusive_ptr<MessageInfo> msg,
					      paf::string &outPath)
{
	if (m_lastExtractPath != "")
		paf::LocalFile::RemoveFile(m_lastExtractPath.c_str());

	paf::common::SharedPtr<paf::File> srcFile;
	int32_t attachType = 0;
	int32_t kind = msg->m_messageKind;
	int32_t ret;

	if (kind == 2 || kind == 14 || kind == 4 || kind == 5 || kind == 21) {
		ret = m_session->OpenAttachment(
			msg->m_groupId, msg->m_messageId.c_str(), kind,
			&srcFile, &attachType);
		paf::string fileName("attachment");
		fileName += ".";
		paf::string ext = GetAttachmentExtension(attachType);
		fileName += ext.c_str();
		paf::string dir = GetAttachDirPath();
		m_lastExtractPath = JoinPath(dir.c_str(), fileName);
	} else if ((msg->m_stateFlags & 2ULL) != 0) {
		ret = m_session->OpenIndexIcon(
			msg->m_groupId, msg->m_messageId.c_str(), kind,
			&srcFile, &attachType);
		paf::string dir = GetAttachDirPath();
		paf::string fileName("indexIcon.png");
		m_lastExtractPath = JoinPath(dir.c_str(), fileName);
	} else {
		return msg_api::MSG_API_ERROR_FAILED;
	}

	if (ret != 0) {
		if (ret == msg_api::MSG_API_ERROR_DB_CORRUPT) {
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
				10, static_cast<int64_t>(static_cast<uint32_t>(MAIL_ERROR_DB_CORRUPT)),
				0, paf::intrusive_ptr<paf::common::RefObj>(NULL));
			m_isDbCorrupted = true;
		}
		return ret;
	}

	outPath = m_lastExtractPath;
	int32_t openErr = 0;
	paf::common::SharedPtr<paf::File> dstFile =
		paf::LocalFile::Open(outPath.c_str(), 0x10602u, 0x1FFu, &openErr);
	void *buf = sce_paf_malloc(0x10000u);
	if (buf == NULL) {
		dstFile->Close();
		return msg_api::MSG_API_ERROR_FAILED;
	}
	for (;;) {
		int32_t nread = srcFile->Read(buf, 0x10000u);
		if (nread <= 0)
			break;
		dstFile->Write(buf, static_cast<size_t>(nread));
	}
	sce_paf_free(buf);
	dstFile->Close();
	srcFile->Close();
	return ret;
}

int32_t MailRequestManager::OpenThumbnail(paf::intrusive_ptr<MessageInfo> msg,
					  paf::common::SharedPtr<paf::File> *outFile)
{
	if (msg.get() == NULL)
		return MAIL_ERROR_GENERIC;
	int32_t ret = m_session->OpenThumbnail(
		msg->m_groupId, msg->m_messageId.c_str(), outFile, 0);
	if (ret == 0)
		return 0;
	if (ret == msg_api::MSG_API_ERROR_DB_CORRUPT) {
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			10, static_cast<int64_t>(static_cast<uint32_t>(MAIL_ERROR_DB_CORRUPT)),
			0, paf::intrusive_ptr<paf::common::RefObj>(NULL));
		m_isDbCorrupted = true;
	}
	return MAIL_ERROR_GENERIC;
}

int32_t MailRequestManager::LoadTextAttachment(paf::intrusive_ptr<MessageDetail> detail)
{
	paf::intrusive_ptr<MessageInfo> msg(detail->m_owner);
	if (msg.get() == NULL)
		return msg_api::MSG_API_ERROR_FAILED;

	paf::common::SharedPtr<paf::File> file;
	int32_t ret = m_session->OpenAttachment(
		msg->m_groupId, msg->m_messageId.c_str(), msg->m_messageKind,
		&file, NULL);
	if (ret != 0) {
		if (ret == msg_api::MSG_API_ERROR_DB_CORRUPT) {
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
				10, static_cast<int64_t>(static_cast<uint32_t>(MAIL_ERROR_DB_CORRUPT)),
				0, paf::intrusive_ptr<paf::common::RefObj>(NULL));
			m_isDbCorrupted = true;
		}
		return msg_api::MSG_API_ERROR_FAILED;
	}

	char *buf = new char[60051];
	sce_paf_memset(buf, 0, 60051);
	if (file->Read(buf, 60050) == 0) {
		delete[] buf;
		return msg_api::MSG_API_ERROR_FAILED;
	}
	paf::string utf8(buf);
	paf::wstring utf16;
	paf::common::Utf8ToUtf16(utf8, &utf16, 0);
	detail->m_bodyText = utf16;
	delete[] buf;
	return 0;
}

int32_t MailRequestManager::UploadThumbnail(paf::intrusive_ptr<MessageInfo> msg,
					    const void *data, uint32_t size)
{
	if (msg.get() == NULL)
		return msg_api::MSG_API_ERROR_FAILED;
	m_mutex.Lock();
	int32_t taskId = m_session->UploadThumbnail(
		msg->m_groupId, msg->m_messageId.c_str(), data, size);
	if (taskId < 0) {
		m_mutex.Unlock();
		return msg_api::MSG_API_ERROR_FAILED;
	}
	paf::intrusive_ptr<MailRequest> req(new MailRequest(taskId));
	if (req.get() == NULL) {
		m_mutex.Unlock();
		return msg_api::MSG_API_ERROR_FAILED;
	}
	m_requests[taskId] = req;
	m_mutex.Unlock();

	req->Wait(0);
	int32_t res = req->m_result;
	if (res == 0)
		msg->SetThumbnailKey(msg->m_key);
	return res;
}

int32_t MailRequestManager::SendMessage(int32_t *outReqId,
					paf::intrusive_ptr<GroupInfo> group,
					paf::intrusive_ptr<MessageInfo> msg,
					const paf::string &attachPath)
{
	char fakeId[71];
	sce_paf_memset(fakeId, 0, sizeof(fakeId));

	m_mutex.Lock();
	msg_api::MsgApiSendParam param;
	msg_api::MsgApiSendSource attachInfo;
	msg_api::MsgApiSendExtra auxInfo;
	sce_paf_memset(&param, 0, sizeof(param));
	sce_paf_memset(&attachInfo, 0, sizeof(attachInfo));
	sce_paf_memset(&auxInfo, 0, sizeof(auxInfo));

	if (attachPath.size() != 0) {
		sce_paf_strncpy(attachInfo.filePath, attachPath.c_str(), 256);
		paf::string pathCopy(attachPath);
		attachInfo.attachFileType = GetAttachmentFileType(pathCopy);
		attachInfo.sourceType = 1;
		param.attachment = &attachInfo;
		if (msg->m_messageKind == 4)
			auxInfo.voiceSeconds = msg->m_voiceDuration;
		param.extra = &auxInfo;
	}

	param.messageKind = static_cast<uint32_t>(msg->m_messageKind);
	sce_paf_wcsncpy(param.body, msg->m_body.c_str(), 512);

	if (group->m_groupId != 0) {
		param.sendMode = 1;
		param.target.groupId = group->m_groupId;
	} else {
		param.sendMode = 2;
		paf::intrusive_ptr<Address> selfAddr =
			PsnMailPlugin::GetInstance()->GetAccount()->m_selfAddress;
		const paf::vector<paf::string> &memberIds = group->GetMemberIds();
		uint32_t count = 0;
		for (size_t i = 0; i < memberIds.size(); ++i) {
			if (selfAddr->m_onlineId != memberIds[i]) {
				sce_paf_strncpy(param.recipients.onlineIds[count],
						memberIds[i].c_str(), 16);
				++count;
			}
		}
		param.target.recipientCount = count;
		if (count > 1)
			sce_paf_wcsncpy(param.groupName, group->m_title.c_str(), 128);
	}

	int32_t taskId = m_session->SendMessage(&param, fakeId, sizeof(fakeId), 0);
	if (taskId < 0) {
		m_mutex.Unlock();
		return msg_api::MSG_API_ERROR_FAILED;
	}
	*outReqId = taskId;
	paf::intrusive_ptr<MailRequest> req(new MailRequest(taskId));
	if (req.get() == NULL) {
		m_mutex.Unlock();
		return msg_api::MSG_API_ERROR_FAILED;
	}
	m_requests[taskId] = req;
	m_mutex.Unlock();

	msg->SetFakeMessageId(fakeId);
	req->Wait(0);
	int32_t res = req->m_result;
	if (res != 0) {
		m_account->RemoveMessage(msg);
	} else {
		uint64_t *newGroupIdPtr = static_cast<uint64_t *>(req->m_response.data);
		if (newGroupIdPtr != NULL) {
			paf::intrusive_ptr<MessageInfo> copy(new MessageInfo());
			if (copy.get() != NULL) {
				copy->CopyFrom(msg);
				copy->SetGroupId(*newGroupIdPtr);
				paf::string fakeStr(fakeId);
				copy->SetMessageId(fakeStr);
				copy->SetIsSending(false);
				m_account->AddOrUpdateMessage(copy, true);
				m_account->UpdateGroupId(group, *newGroupIdPtr);
			}
		}
	}
	return res;
}

int32_t MailRequestManager::DeleteMessage(int32_t *outReqId, uint64_t groupId, const char *msgId)
{
	m_mutex.Lock();
	int32_t taskId = m_session->DeleteMessage(groupId, msgId);
	if (taskId < 0) {
		m_mutex.Unlock();
		return msg_api::MSG_API_ERROR_FAILED;
	}
	*outReqId = taskId;
	paf::intrusive_ptr<MailRequest> req(new MailRequest(taskId));
	if (req.get() == NULL) {
		m_mutex.Unlock();
		return msg_api::MSG_API_ERROR_FAILED;
	}
	m_requests[taskId] = req;
	m_mutex.Unlock();
	req->Wait(0);
	return req->m_result;
}

int32_t MailRequestManager::LeaveGroup(int32_t *outReqId, uint64_t groupId)
{
	m_mutex.Lock();
	int32_t taskId = m_session->LeaveGroup(groupId);
	if (taskId < 0) {
		m_mutex.Unlock();
		return msg_api::MSG_API_ERROR_FAILED;
	}
	*outReqId = taskId;
	paf::intrusive_ptr<MailRequest> req(new MailRequest(taskId));
	if (req.get() == NULL) {
		m_mutex.Unlock();
		return msg_api::MSG_API_ERROR_FAILED;
	}
	m_requests[taskId] = req;
	m_mutex.Unlock();
	req->Wait(0);
	return req->m_result;
}

int32_t MailRequestManager::AddGroupMembers(uint64_t groupId, const char *const *onlineIds,
					    uint32_t memberCount, uint64_t *outNewGroupId)
{
	m_mutex.Lock();
	int32_t taskId = m_session->AddMembers(groupId, onlineIds, memberCount);
	if (taskId < 0) {
		m_mutex.Unlock();
		return msg_api::MSG_API_ERROR_FAILED;
	}
	paf::intrusive_ptr<MailRequest> req(new MailRequest(taskId));
	if (req.get() == NULL) {
		m_mutex.Unlock();
		return msg_api::MSG_API_ERROR_FAILED;
	}
	m_requests[taskId] = req;
	m_mutex.Unlock();
	req->Wait(0);
	*outNewGroupId = req->m_extra;
	return req->m_result;
}

int32_t MailRequestManager::OpenAvatarIcon(paf::intrusive_ptr<MessageInfo> msg,
					   paf::common::SharedPtr<paf::File> *outFile)
{
	if (msg.get() == NULL)
		return MAIL_ERROR_GENERIC;
	int32_t ret = m_session->OpenAvatarIcon(
		msg->m_groupId, msg->m_messageId.c_str(), outFile);
	if (ret == 0)
		return 0;
	if (ret == msg_api::MSG_API_ERROR_NOT_FOUND)
		msg->SetStateFlags(msg->m_stateFlags & ~0x200ULL);
	return MAIL_ERROR_GENERIC;
}

int32_t MailRequestManager::OpenAvatarPanel(paf::intrusive_ptr<MessageInfo> msg,
					    paf::common::SharedPtr<paf::File> *outFile)
{
	if (msg.get() == NULL)
		return MAIL_ERROR_GENERIC;
	int32_t ret = m_session->OpenAvatarPanel(
		msg->m_groupId, msg->m_messageId.c_str(), outFile);
	if (ret == 0)
		return 0;
	if (ret == msg_api::MSG_API_ERROR_NOT_FOUND)
		msg->SetStateFlags(msg->m_stateFlags & ~0x400ULL);
	return MAIL_ERROR_GENERIC;
}

int32_t MailRequestManager::SearchGroups()
{
	paf::intrusive_ptr<GroupListBox> box(new GroupListBox());
	if (box.get() == NULL)
		return msg_api::MSG_API_ERROR_FAILED;

	m_mutex.Lock();
	int32_t taskId = m_session->SearchGroups(-1, 2ULL);
	if (taskId < 0) {
		m_mutex.Unlock();
		return msg_api::MSG_API_ERROR_FAILED;
	}
	paf::intrusive_ptr<MailRequest> req(new MailRequest(taskId));
	if (req.get() == NULL) {
		m_mutex.Unlock();
		return msg_api::MSG_API_ERROR_FAILED;
	}
	req->m_resultObj = box;
	m_requests[taskId] = req;
	m_mutex.Unlock();

	req->Wait(0);
	int32_t res = req->m_result;
	if (res == 0 || res == msg_api::MSG_API_ERROR_NO_DATA) {
		paf::intrusive_ptr<MessageInfo> systemLatest;
		paf::vector<paf::intrusive_ptr<GroupInfo> > filtered;
		m_account->FilterAndSortGroups(box->m_groups, filtered, systemLatest);
		m_account->ReplaceGroups(filtered, systemLatest);
		return req->m_result;
	}
	return res;
}

int32_t MailRequestManager::UpdateGroupTitle(uint64_t groupId, const wchar_t *title)
{
	m_mutex.Lock();
	int32_t taskId = m_session->UpdateGroupName(groupId, title);
	if (taskId < 0) {
		m_mutex.Unlock();
		return msg_api::MSG_API_ERROR_FAILED;
	}
	paf::intrusive_ptr<MailRequest> req(new MailRequest(taskId));
	if (req.get() == NULL) {
		m_mutex.Unlock();
		return msg_api::MSG_API_ERROR_FAILED;
	}
	m_requests[taskId] = req;
	m_mutex.Unlock();
	req->Wait(0);
	return req->m_result;
}

int32_t MailRequestManager::SearchMessages(paf::intrusive_ptr<GroupInfo> group)
{
	paf::intrusive_ptr<MessageListBox> box(new MessageListBox());
	if (box.get() == NULL)
		return msg_api::MSG_API_ERROR_FAILED;

	m_mutex.Lock();
	int32_t taskId = m_session->SearchMessages(group->m_groupId, 2, 200, 0, NULL);
	if (taskId < 0) {
		m_mutex.Unlock();
		return msg_api::MSG_API_ERROR_FAILED;
	}
	paf::intrusive_ptr<MailRequest> req(new MailRequest(taskId));
	if (req.get() == NULL) {
		m_mutex.Unlock();
		return msg_api::MSG_API_ERROR_FAILED;
	}
	req->m_resultObj = box;
	req->m_auxObj = group;
	m_requests[taskId] = req;
	m_mutex.Unlock();

	req->Wait(0);
	int32_t res = req->m_result;
	if (res == 0 || res == msg_api::MSG_API_ERROR_NO_DATA) {
		m_account->SyncMessages(box->m_messages);
		return 0;
	}
	return res;
}

paf::intrusive_ptr<MessageInfo> MailRequestManager::GetLatestMessage(
	paf::intrusive_ptr<GroupInfo> group, const char *msgIdOverride)
{
	msg_api::MsgApiMessageInfo record;
	sce_paf_memset(&record, 0, sizeof(record));
	const char *msgId = (msgIdOverride != NULL) ? msgIdOverride : group->m_lastMessageId.c_str();
	if (m_session->GetMessageById(group->m_groupId, msgId, &record) < 0)
		return paf::intrusive_ptr<MessageInfo>(NULL);
	paf::intrusive_ptr<MessageInfo> msg(new MessageInfo(group, &record, false));
	return msg;
}

int32_t MailRequestManager::MarkMessagesSeen(uint64_t groupId, paf::vector<const char *> messageIds)
{
	m_mutex.Lock();
	int32_t taskId = m_session->MarkMessagesSeen(groupId, messageIds.begin().m_ptr, messageIds.size());
	if (taskId < 0) {
		m_mutex.Unlock();
		return MAIL_ERROR_GENERIC;
	}
	paf::intrusive_ptr<MailRequest> req(new MailRequest(taskId));
	if (req.get() == NULL) {
		m_mutex.Unlock();
		return MAIL_ERROR_GENERIC;
	}
	m_requests[taskId] = req;
	m_mutex.Unlock();
	return 0;
}

int32_t MailRequestManager::SetMessageFlags(paf::intrusive_ptr<GroupInfo> group,
					    const paf::string &msgId, uint32_t flags)
{
	if (msgId.size() == 0)
		return MAIL_ERROR_GENERIC;
	m_mutex.Lock();
	int32_t taskId = m_session->SetMessageFlags(group->m_groupId, msgId.c_str(), flags);
	if (taskId < 0) {
		m_mutex.Unlock();
		return MAIL_ERROR_GENERIC;
	}
	paf::intrusive_ptr<MailRequest> req(new MailRequest(taskId));
	if (req.get() == NULL) {
		m_mutex.Unlock();
		return MAIL_ERROR_GENERIC;
	}
	m_requests[taskId] = req;
	m_mutex.Unlock();
	return 0;
}

void MailRequestManager::OnSessionCallback(const msg_api::MsgApiCallbackData *event)
{
	int32_t result = event->result;
	if (result == msg_api::MSG_API_ERROR_DB_CORRUPT) {
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			10, static_cast<int64_t>(static_cast<uint32_t>(MAIL_ERROR_DB_CORRUPT)),
			0, paf::intrusive_ptr<paf::common::RefObj>(NULL));
		m_isDbCorrupted = true;
		return;
	}
	if (result == msg_api::MSG_API_ERROR_NOT_SIGNED_IN) {
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			55, 0, 0, paf::intrusive_ptr<paf::common::RefObj>(NULL));
	}
	if (event->eventType == 1024)
		SyncServerTask::Submit(true, false, 31);

	m_mutex.Lock();
	paf::map<int32_t, paf::intrusive_ptr<MailRequest> >::iterator it =
		m_requests.find(event->taskId);
	if (it == m_requests.end()) {
		m_mutex.Unlock();
		return;
	}
	paf::intrusive_ptr<MailRequest> req = it->second;
	m_mutex.Unlock();

	bool copyData = false;
	int32_t evType = event->eventType;
	if (evType == 768) {
		if (result >= 0 && event->count > 0) {
			const msg_api::MsgApiGroupInfo *rec =
				static_cast<const msg_api::MsgApiGroupInfo *>(event->data);
			paf::intrusive_ptr<GroupInfo> grp(new GroupInfo(*rec));
			paf::intrusive_ptr<GroupInfo> existing = m_account->FindGroup(rec->groupId);
			if (existing.get() != NULL) {
				existing->RefreshMembers(grp);
				grp = existing;
			}
			if (grp.get() != NULL && req->m_resultObj.get() != NULL) {
				GroupListBox *box = static_cast<GroupListBox *>(req->m_resultObj.get());
				box->m_groups.push_back(grp);
			}
			return;
		}
	} else if (evType == 769) {
		if (result >= 0 && event->count > 0) {
			paf::intrusive_ptr<GroupInfo> grp = paf::static_pointer_cast<GroupInfo>(req->m_auxObj);
			const msg_api::MsgApiMessageInfo *rec =
				static_cast<const msg_api::MsgApiMessageInfo *>(event->data);
			paf::intrusive_ptr<MessageInfo> msg(new MessageInfo(grp, rec, false));
			if (msg.get() != NULL) {
				int32_t k = msg->m_messageKind;
				if ((k == 2 || k == 14 || k == 21) &&
				    m_session->HasThumbnail(msg->m_groupId,
							    msg->m_messageId.c_str()) == 0) {
					msg->SetThumbnailKey(msg->m_key);
				}
				paf::intrusive_ptr<MessageInfo> added =
					m_account->AddOrUpdateMessage(msg, true);
				if (added.get() != NULL && req->m_resultObj.get() != NULL) {
					MessageListBox *box =
						static_cast<MessageListBox *>(req->m_resultObj.get());
					box->m_messages.push_back(added);
				}
			}
			return;
		}
	} else if (evType == 256) {
		if (result >= 0 && event->count > 0)
			return;
	} else if (evType == 257) {
		req->m_extra = *static_cast<const uint64_t *>(event->data);
		SearchGroups();
	} else if (evType == 260) {
		if (result == msg_api::MSG_API_ERROR_IN_PROGRESS) {
			if (req->m_resultObj.get() != NULL) {
				BoolFlagBox *box = static_cast<BoolFlagBox *>(req->m_resultObj.get());
				if (box->m_value) {
					uint32_t pct = static_cast<uint32_t>(event->count);
					if (pct >= 90)
						pct = 90;
					PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
						56, 0, 0,
						paf::intrusive_ptr<paf::common::RefObj>(NULL));
					PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
						35, static_cast<int64_t>(pct), 0,
						paf::intrusive_ptr<paf::common::RefObj>(NULL));
				}
			}
			return;
		}
	} else if (evType == 263) {
		copyData = true;
	} else if (evType == 512) {
		copyData = true;
		if (result == msg_api::MSG_API_ERROR_IN_PROGRESS) {
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
				34, static_cast<int64_t>(event->count), 0,
				paf::intrusive_ptr<paf::common::RefObj>(NULL));
			return;
		}
	}

	req->m_result = result;
	req->SetResponse(event, copyData);
	req->Notify();

	m_mutex.Lock();
	paf::map<int32_t, paf::intrusive_ptr<MailRequest> >::iterator eit =
		m_requests.find(event->taskId);
	if (eit != m_requests.end())
		m_requests.erase(eit);
	m_mutex.Unlock();
}

void MailRequestManager::OnSessionCallbackStatic(const msg_api::MsgApiCallbackData *event,
						 void *userData)
{
	(void)userData;
	if (s_instance != NULL)
		s_instance->OnSessionCallback(event);
}

} /* namespace mail */
