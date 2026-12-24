/*
 * Account: SceGrpMsgAccount — holds groups, messages, message details,
 * and avatar/panel URL tables (0x81032764..0x810351F8).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_MANAGER_ACCOUNT_H
#define VSH_APP_MAIL_MAILCLIENTS_MANAGER_ACCOUNT_H

#include <stdint.h>
#include <std/map>
#include <std/memory>
#include <std/string>
#include <std/vector>
#include <common/ref_obj.h>
#include <thread/thread.h>
#include "common/include/mail_types.h"
#include "data/include/game_data_detail.h"
#include "data/include/message_info.h"
#include "data/include/session_invite_detail.h"
#include "manager/include/group_info.h"

namespace mail {

class Account : public paf::common::RefObj {
public:
	Account();
	virtual ~Account();

	paf::intrusive_ptr<Address> GetSelfAddress() { return m_selfAddress; }
	void SetSelfAddress(paf::intrusive_ptr<Address> addr);

	void FilterAndSortGroups(paf::vector<paf::intrusive_ptr<GroupInfo> > &inGroups,
				 paf::vector<paf::intrusive_ptr<GroupInfo> > &outGroups,
				 paf::intrusive_ptr<MessageInfo> &outSystemLatest);
	void PruneUnusedAddresses(paf::vector<paf::intrusive_ptr<GroupInfo> > &newGroups);
	void ReplaceGroups(paf::vector<paf::intrusive_ptr<GroupInfo> > &groups,
			   paf::intrusive_ptr<MessageInfo> systemLatest);
	paf::intrusive_ptr<GroupInfo> AddOrUpdateGroup(paf::intrusive_ptr<GroupInfo> group);
	void GetSortedGroups(paf::vector<paf::intrusive_ptr<GroupInfo> > &outGroups);
	bool RemoveGroup(paf::intrusive_ptr<GroupInfo> group);
	void UpdateGroupId(paf::intrusive_ptr<GroupInfo> group, uint64_t newGroupId);
	paf::intrusive_ptr<GroupInfo> FindGroup(uint64_t groupId);
	paf::intrusive_ptr<GroupInfo> CreateDraftGroup(
		paf::vector<paf::intrusive_ptr<Address> > &members);

	void ClearMessages();
	paf::intrusive_ptr<MessageInfo> MatchSendingMessage(
		paf::intrusive_ptr<MessageInfo> msg);
	paf::intrusive_ptr<MessageInfo> AddOrUpdateMessage(
		paf::intrusive_ptr<MessageInfo> msg, bool matchSending);
	paf::intrusive_ptr<MessageInfo> FindMessage(const paf::string &key) const;
	void SortMessagesNormal(paf::vector<paf::intrusive_ptr<MessageInfo> > &msgs);
	void SortMessagesActionable(paf::vector<paf::intrusive_ptr<MessageInfo> > &msgs);
	void GetGroupMessages(paf::intrusive_ptr<GroupInfo> group,
			      paf::vector<paf::intrusive_ptr<MessageInfo> > &outMsgs);
	int32_t CountGroupMessages(paf::intrusive_ptr<GroupInfo> group);

	paf::intrusive_ptr<SessionInviteDetail> GetSessionDetail();
	void SetSessionDetail(paf::intrusive_ptr<SessionInviteDetail> detail);
	paf::intrusive_ptr<GameDataDetail> GetGameDataDetail() { return m_gameDataDetail; }
	void ClearGameDataDetail() { m_gameDataDetail = NULL; }
	paf::intrusive_ptr<MessageInfo> RemoveMessage(paf::intrusive_ptr<MessageInfo> msg);
	void SyncMessages(paf::vector<paf::intrusive_ptr<MessageInfo> > &keepMsgs);
	paf::intrusive_ptr<MessageDetail> GetMessageDetail(const paf::string &key, bool create);
	void ClearDetailAttachmentPaths();

	static paf::intrusive_ptr<Address> GetOrCreateAddress(const char *onlineId);

	void SetSendStateIdle();
	void SetSendStateStarting();
	void SetSendStateSending();

	const paf::string &GetAvatarUrl(int32_t index);
	int32_t InternAvatarUrl(const paf::string &url, int32_t *outIndex);
	const paf::string &GetPanelUrl(int32_t index);
	int32_t InternPanelUrl(const paf::string &url, int32_t *outIndex);

	uint32_t m_objectId;						/* +0x08 */
	paf::intrusive_ptr<Address> m_selfAddress;			/* +0x0C */
	int32_t m_sendState;						/* +0x10 */
	paf::map<uint64_t, paf::intrusive_ptr<GroupInfo> > m_groups;	/* +0x14 (12B) */
	paf::map<paf::string, paf::intrusive_ptr<MessageInfo> > m_messages; /* +0x20 (12B) */
	paf::map<paf::string, paf::intrusive_ptr<MessageDetail> > m_details; /* +0x2C (12B) */
	paf::string m_currentMessageKey;				/* +0x38 (12B) */
	mutable paf::thread::RMutex m_mutex;				/* +0x48 (32B) */
	paf::thread::RMutex m_groupMemberMutex;				/* +0x68 (32B) */
	bool m_isInitialized;						/* +0x88 */
	paf::vector<paf::string> m_avatarUrlTable;			/* +0x8C (16B) */
	paf::vector<paf::string> m_panelUrlTable;			/* +0x9C (16B) */
	paf::intrusive_ptr<MessageInfo> m_systemLatestMessage;		/* +0xAC */
	paf::intrusive_ptr<SessionInviteDetail> m_sessionDetail;	/* +0xB0 */
	paf::intrusive_ptr<GameDataDetail> m_gameDataDetail;		/* +0xB4 */
};

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_MANAGER_ACCOUNT_H */
