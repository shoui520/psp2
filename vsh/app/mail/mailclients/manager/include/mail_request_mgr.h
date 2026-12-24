/*
 * MailRequestManager: SceGrpMsgRequestMap wrapper around msg_api::MsgApiSession
 * (0x81040420..0x81042500).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_MANAGER_MAIL_REQUEST_MGR_H
#define VSH_APP_MAIL_MAILCLIENTS_MANAGER_MAIL_REQUEST_MGR_H

#include <stdint.h>
#include <std/vector>
#include <std/map>
#include <std/memory>
#include <std/string>
#include <common/shared_ptr.h>
#include <file/file.h>
#include <thread/thread.h>
#include "manager/include/mail_request.h"
#include "vsh/cdlg/src/psn_mail_dialog/src/msg_api/msg_api_session.h"

namespace mail {

class Account;
class GroupInfo;
class MessageDetail;
class MessageInfo;

class MailRequestManager {
public:
	MailRequestManager();
	~MailRequestManager();

	int32_t Initialize(paf::intrusive_ptr<Account> account);
	int32_t Finalize();
	int32_t CancelSendTask(int32_t reqId);
	int32_t CancelReceiveTask(int32_t reqId);
	int32_t Sync(int32_t *outReqId, bool fullSync, uint64_t groupId);
	int32_t DownloadAttachment(int32_t *outReqId,
				   paf::intrusive_ptr<MessageInfo> msg,
				   bool notifyProgress);
	int32_t ExtractAttachment(paf::intrusive_ptr<MessageInfo> msg,
				  paf::string &outPath);
	int32_t OpenThumbnail(paf::intrusive_ptr<MessageInfo> msg,
			      paf::common::SharedPtr<paf::File> *outFile);
	int32_t LoadTextAttachment(paf::intrusive_ptr<MessageDetail> detail);
	int32_t UploadThumbnail(paf::intrusive_ptr<MessageInfo> msg,
				const void *data, uint32_t size);
	int32_t SendMessage(int32_t *outReqId,
			    paf::intrusive_ptr<GroupInfo> group,
			    paf::intrusive_ptr<MessageInfo> msg,
			    const paf::string &attachPath);
	int32_t DeleteMessage(int32_t *outReqId, uint64_t groupId, const char *msgId);
	int32_t LeaveGroup(int32_t *outReqId, uint64_t groupId);
	int32_t AddGroupMembers(uint64_t groupId, const char *const *onlineIds,
				uint32_t memberCount, uint64_t *outNewGroupId);
	int32_t OpenAvatarIcon(paf::intrusive_ptr<MessageInfo> msg,
			       paf::common::SharedPtr<paf::File> *outFile);
	int32_t OpenAvatarPanel(paf::intrusive_ptr<MessageInfo> msg,
				paf::common::SharedPtr<paf::File> *outFile);
	int32_t SearchGroups();
	int32_t UpdateGroupTitle(uint64_t groupId, const wchar_t *title);
	int32_t SearchMessages(paf::intrusive_ptr<GroupInfo> group);
	paf::intrusive_ptr<MessageInfo> GetLatestMessage(
		paf::intrusive_ptr<GroupInfo> group, const char *msgIdOverride);
	int32_t MarkMessagesSeen(uint64_t groupId, paf::vector<const char *> messageIds);
	int32_t SetMessageFlags(paf::intrusive_ptr<GroupInfo> group,
				const paf::string &msgId, uint32_t flags);

	void OnSessionCallback(const msg_api::MsgApiCallbackData *event);
	static void OnSessionCallbackStatic(const msg_api::MsgApiCallbackData *event, void *userData);

	msg_api::MsgApiSession *m_session;			/* +0x00 */
	paf::intrusive_ptr<Account> m_account;				/* +0x04 */
	paf::map<int32_t, paf::intrusive_ptr<MailRequest> > m_requests;	/* +0x08 (12B) */
	paf::thread::Mutex m_mutex;					/* +0x18 (32B) */
	bool m_isDbCorrupted;						/* +0x38 */
	paf::string m_lastExtractPath;					/* +0x3C (12B) */
};

} /* namespace mail */

PAF_VECTOR_NOINLINE_COPY(const char *)

#endif /* VSH_APP_MAIL_MAILCLIENTS_MANAGER_MAIL_REQUEST_MGR_H */
