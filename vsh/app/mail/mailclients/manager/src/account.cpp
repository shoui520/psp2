/*
 * Account: SceGrpMsgAccount (0x81032764..0x810351F8).
 */
#include "manager/include/account.h"

#include <std/stdlib.h>
#include <std/string.h>
#include <std/algorithm>
#include <std/set>
#include <rtc/rtc.h>

#include "common/include/util.h"
#include "controller/include/mail_plugin.h"
#include "manager/include/address_map.h"
#include "manager/include/mail_request_mgr.h"
#include "manager/include/network_mgr.h"
#include "psn_mail_main/psn_mail_plugin.h"

namespace mail {

static bool CompareMessagesNormal(const paf::intrusive_ptr<MessageInfo> &left,
				  const paf::intrusive_ptr<MessageInfo> &right)
{
	if ((left->m_isSending || left->m_isFailed) && (right->m_isSending || right->m_isFailed))
		return left->m_recvDate < right->m_recvDate;
	if (left->m_isSending || left->m_isFailed)
		return false;
	if (right->m_isSending || right->m_isFailed)
		return true;
	if (left->m_recvDate != right->m_recvDate)
		return left->m_recvDate < right->m_recvDate;
	return sce_paf_atoi(left->m_messageId.c_str()) < sce_paf_atoi(right->m_messageId.c_str());
}

static bool CompareMessagesActionable(const paf::intrusive_ptr<MessageInfo> &left,
				      const paf::intrusive_ptr<MessageInfo> &right)
{
	if (left->m_isActionable && !right->m_isActionable)
		return false;
	if (!left->m_isActionable && right->m_isActionable)
		return true;
	if (left->m_recvDate != right->m_recvDate)
		return left->m_recvDate < right->m_recvDate;
	return sce_paf_atoi(left->m_messageId.c_str()) < sce_paf_atoi(right->m_messageId.c_str());
}

static bool CompareAddressByOnlineId(const paf::intrusive_ptr<Address> &left,
				     const paf::intrusive_ptr<Address> &right)
{
	return sce_paf_strcasecmp(left->m_onlineId.c_str(), right->m_onlineId.c_str()) < 0;
}

static bool CompareGroupByLastUpdate(const paf::intrusive_ptr<GroupInfo> &left,
				     const paf::intrusive_ptr<GroupInfo> &right)
{
	if (left->m_lastUpdateTick == right->m_lastUpdateTick)
		return left->m_groupId > right->m_groupId;
	return left->m_lastUpdateTick > right->m_lastUpdateTick;
}

Account::Account()
	: paf::common::RefObj()
	, m_objectId(0)
	, m_selfAddress()
	, m_sendState(0)
	, m_groups()
	, m_messages()
	, m_details()
	, m_currentMessageKey("")
	, m_mutex("SceGrpMsgAccount", 0)
	, m_groupMemberMutex("SceGrpMsgGroupMemberLock", 0)
	, m_isInitialized(false)
	, m_avatarUrlTable()
	, m_panelUrlTable()
	, m_systemLatestMessage()
	, m_sessionDetail()
	, m_gameDataDetail()
{
}

Account::~Account()
{
}

void Account::SetSelfAddress(paf::intrusive_ptr<Address> addr)
{
	m_selfAddress = addr;
}

void Account::FilterAndSortGroups(paf::vector<paf::intrusive_ptr<GroupInfo> > &inGroups,
				  paf::vector<paf::intrusive_ptr<GroupInfo> > &outGroups,
				  paf::intrusive_ptr<MessageInfo> &outSystemLatest)
{
	paf::_Make_heap(inGroups.begin(), inGroups.end(), CompareGroupByLastUpdate);
	paf::_Sort_heap(inGroups.begin(), inGroups.end(), CompareGroupByLastUpdate);

	int32_t unnamedLocalCount = 0;
	int32_t namedLocalCount = 0;
	int32_t gameDataCount = 0;
	int32_t invitationCount = 0;
	int32_t systemCount = 0;
	int32_t normalCount = 0;

	for (paf::vector<paf::intrusive_ptr<GroupInfo> >::iterator it = inGroups.begin();
	     it != inGroups.end(); ++it) {
		paf::intrusive_ptr<GroupInfo> grp = *it;
		if (grp->IsUnnamedLocalSpecialGroup()) {
			if (++unnamedLocalCount > 1)
				continue;
		} else if (grp->IsNamedLocalSpecialGroup()) {
			if (++namedLocalCount > 5)
				continue;
		} else if (grp->IsGameDataGroup()) {
			if (++gameDataCount > 1)
				continue;
		} else if (grp->IsInvitationGroup()) {
			if (++invitationCount > 1)
				continue;
		} else if (grp->IsSystemGroup()) {
			if (++systemCount > 1)
				continue;
		} else {
			if (++normalCount > 200)
				continue;
		}

		if (grp->IsLocalSpecialGroup()) {
			paf::intrusive_ptr<MessageInfo> latest =
				PsnMailPlugin::GetInstance()->m_mailRequestMgr.GetLatestMessage(grp, NULL);
			if (latest.get() != NULL)
				grp->SetGroupImageId(latest->m_localIconUrlId);
		}
		if (grp->IsSystemGroup()) {
			outSystemLatest =
				PsnMailPlugin::GetInstance()->m_mailRequestMgr.GetLatestMessage(grp, NULL);
		}
		outGroups.push_back(*it);
	}
}

void Account::PruneUnusedAddresses(paf::vector<paf::intrusive_ptr<GroupInfo> > &newGroups)
{
	paf::thread::RMutexLock lock(&m_mutex);
	paf::set<paf::string> oldIds;
	paf::set<paf::string> newIds;
	paf::vector<paf::string> removedIds;

	for (paf::map<uint64_t, paf::intrusive_ptr<GroupInfo> >::iterator it = m_groups.begin();
	     it != m_groups.end(); ++it) {
		paf::vector<paf::intrusive_ptr<Address> > members = it->second->GetMembers();
		for (size_t i = 0; i < members.size(); ++i)
			oldIds.insert(members[i]->m_onlineId);
	}
	for (paf::vector<paf::intrusive_ptr<GroupInfo> >::iterator it = newGroups.begin();
	     it != newGroups.end(); ++it) {
		paf::vector<paf::intrusive_ptr<Address> > members = (*it)->GetMembers();
		for (size_t i = 0; i < members.size(); ++i)
			newIds.insert(members[i]->m_onlineId);
	}
	for (paf::set<paf::string>::iterator it = oldIds.begin(); it != oldIds.end(); ++it) {
		if (newIds.find(*it) == newIds.end())
			removedIds.push_back(*it);
	}
	PsnMailPlugin::GetInstance()->m_addressMap->RemoveList(paf::vector<paf::string>(removedIds));
}

void Account::ReplaceGroups(paf::vector<paf::intrusive_ptr<GroupInfo> > &groups,
			    paf::intrusive_ptr<MessageInfo> systemLatest)
{
	paf::thread::RMutexLock lock(&m_mutex);
	paf::intrusive_ptr<GroupInfo> markedGroup;
	for (paf::map<uint64_t, paf::intrusive_ptr<GroupInfo> >::iterator it = m_groups.begin();
	     it != m_groups.end(); ++it) {
		paf::intrusive_ptr<GroupInfo> group = it->second;
		if (group->m_isMarked) {
			markedGroup = group;
			break;
		}
	}

	PruneUnusedAddresses(groups);
	m_groups.clear();
	for (paf::vector<paf::intrusive_ptr<GroupInfo> >::iterator it = groups.begin(); it != groups.end();
	     ++it)
		m_groups[(*it)->m_groupId] = *it;
	if (markedGroup.get() != NULL)
		m_groups[markedGroup->m_groupId] = markedGroup;

	if (m_systemLatestMessage.get() != systemLatest.get()) {
		m_systemLatestMessage = systemLatest;
		if (m_systemLatestMessage.get() != NULL) {
			paf::map<uint64_t, paf::intrusive_ptr<GroupInfo> >::iterator it =
				m_groups.find(m_systemLatestMessage->m_groupId);
			if (it != m_groups.end()) {
				paf::intrusive_ptr<GroupInfo> group = it->second;
				PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
					53, 0, 0,
					paf::intrusive_ptr<paf::common::RefObj>(
						group->GetFirstMember().get()));
			}
		}
	}
}

paf::intrusive_ptr<GroupInfo> Account::AddOrUpdateGroup(
	paf::intrusive_ptr<GroupInfo> group)
{
	if (group.get() == NULL)
		return paf::intrusive_ptr<GroupInfo>(NULL);
	paf::thread::RMutexLock lock(&m_mutex);
	paf::map<uint64_t, paf::intrusive_ptr<GroupInfo> >::iterator it =
		m_groups.find(group->m_groupId);
	if (it != m_groups.end()) {
		paf::intrusive_ptr<GroupInfo> existing = it->second;
		existing->RefreshMembers(group);
		return existing;
	}
	m_groups[group->m_groupId] = group;
	return group;
}

void Account::GetSortedGroups(paf::vector<paf::intrusive_ptr<GroupInfo> > &outGroups)
{
	paf::vector<paf::intrusive_ptr<GroupInfo> > sorted;
	if (m_groups.size() != 0)
		sorted.reserve(m_groups.size());
	paf::thread::RMutexLock lock(&m_mutex);
	for (paf::map<uint64_t, paf::intrusive_ptr<GroupInfo> >::iterator it = m_groups.begin();
	     it != m_groups.end(); ++it) {
		sorted.push_back(it->second);
	}
	paf::_Make_heap(sorted.begin(), sorted.end(), CompareGroupByLastUpdate);
	paf::_Sort_heap(sorted.begin(), sorted.end(), CompareGroupByLastUpdate);
	for (paf::vector<paf::intrusive_ptr<GroupInfo> >::iterator it = sorted.begin(); it != sorted.end();
	     ++it)
		outGroups.push_back(*it);
}

bool Account::RemoveGroup(paf::intrusive_ptr<GroupInfo> group)
{
	if (group.get() == NULL)
		return false;
	paf::thread::RMutexLock lock(&m_mutex);
	PsnMailPlugin::GetInstance()->m_networkMgr.CancelRequests(
		5, group);
	m_groups.erase(group->m_groupId);
	ClearGroupAvatarCaches(group);

	paf::vector<paf::intrusive_ptr<GroupInfo> > remaining;
	GetSortedGroups(remaining);
	paf::vector<paf::intrusive_ptr<Address> > &members = group->GetMembers();
	for (paf::vector<paf::intrusive_ptr<Address> >::iterator it = members.begin();
	     it != members.end(); ++it) {
		if ((*it).get() == m_selfAddress.get())
			continue;

		bool isUsed = false;
		for (paf::vector<paf::intrusive_ptr<GroupInfo> >::iterator other = remaining.begin();
		     other != remaining.end(); ++other) {
			paf::vector<paf::intrusive_ptr<Address> > &others = (*other)->GetMembers();
			for (paf::vector<paf::intrusive_ptr<Address> >::iterator address =
				     others.begin();
			     address != others.end(); ++address) {
				if ((*address).get() == (*it).get()) {
					isUsed = true;
					break;
				}
			}
			if (isUsed)
				break;
		}
		if (!isUsed)
			PsnMailPlugin::GetInstance()->m_addressMap->Remove(*it);
	}
	return true;
}

void Account::UpdateGroupId(paf::intrusive_ptr<GroupInfo> group, uint64_t newGroupId)
{
	paf::thread::RMutexLock lock(&m_mutex);
	m_groups.erase(group->m_groupId);
	group->m_groupId = newGroupId;
	group->m_isMarked = false;
	m_groups[newGroupId] = group;
}

paf::intrusive_ptr<GroupInfo> Account::FindGroup(uint64_t groupId)
{
	paf::thread::RMutexLock lock(&m_mutex);
	paf::map<uint64_t, paf::intrusive_ptr<GroupInfo> >::iterator it =
		m_groups.find(groupId);
	if (it == m_groups.end()) {
		return paf::intrusive_ptr<GroupInfo>(NULL);
	}
	return it->second;
}

paf::intrusive_ptr<GroupInfo> Account::CreateDraftGroup(
	paf::vector<paf::intrusive_ptr<Address> > &members)
{
	paf::thread::RMutexLock lock(&m_mutex);
	paf::vector<paf::intrusive_ptr<Address> > list;
	bool hasSelf = false;
	for (paf::vector<paf::intrusive_ptr<Address> >::iterator it = members.begin(); it != members.end();
	     ++it) {
		list.push_back(*it);
		hasSelf = hasSelf | ((*it)->m_onlineId == m_selfAddress->m_onlineId);
	}
	if (!hasSelf)
		list.push_back(m_selfAddress);
	paf::sort(list.begin(), list.end(), CompareAddressByOnlineId);

	paf::intrusive_ptr<GroupInfo> grp(new GroupInfo(0ULL));
	if (grp.get() == NULL) {
		return paf::intrusive_ptr<GroupInfo>(NULL);
	}
	grp->m_isMarked = true;
	for (paf::vector<paf::intrusive_ptr<Address> >::iterator it = list.begin(); it != list.end(); ++it) {
		grp->AddMember(*it);
		grp->AddMemberId((*it)->m_onlineId);
	}
	AddOrUpdateGroup(grp);
	return grp;
}

void Account::ClearMessages()
{
	paf::thread::RMutexLock lock(&m_mutex);
	m_messages.clear();
	m_details.clear();
}

paf::intrusive_ptr<MessageInfo> Account::MatchSendingMessage(
	paf::intrusive_ptr<MessageInfo> msg)
{
	paf::intrusive_ptr<Address> sender = msg->m_sender;
	for (paf::map<paf::string, paf::intrusive_ptr<MessageInfo> >::iterator it = m_messages.begin();
	     it != m_messages.end(); ++it) {
		paf::intrusive_ptr<MessageInfo> cur = it->second;
		if (!cur->m_isSending && !cur->m_isFailed && (cur->m_stateFlags & 8ULL) == 0)
			continue;
		if (!(cur->m_fakeMessageId == msg->m_fakeMessageId))
			continue;

		bool wasSending = cur->m_isSending;
		paf::string oldKey = cur->m_key;
		m_messages.erase(cur->m_key);
		cur->CopyFrom(msg);
		m_messages[cur->m_key] = cur;

		paf::map<paf::string, paf::intrusive_ptr<MessageDetail> >::iterator dit =
			m_details.find(oldKey);
		if (dit != m_details.end()) {
			m_details[cur->m_key] = dit->second;
			m_details.erase(dit);
		}
		if (msg->m_fakeMessageId == msg->m_messageId)
			cur->SetIsFailed(true);
		if (wasSending)
			cur->SetIsNewlySent(true);
		return cur;
	}
	return paf::intrusive_ptr<MessageInfo>(NULL);
}

paf::intrusive_ptr<MessageInfo> Account::AddOrUpdateMessage(
	paf::intrusive_ptr<MessageInfo> msg, bool matchSending)
{
	if (msg.get() == NULL)
		return paf::intrusive_ptr<MessageInfo>(NULL);
	paf::thread::RMutexLock lock(&m_mutex);
	if (matchSending) {
		if (msg->m_messageKind == 1 || msg->m_messageKind == 2 || msg->m_messageKind == 3 ||
		    msg->m_messageKind == 4 || msg->m_messageKind == 5) {
			paf::intrusive_ptr<MessageInfo> matched = MatchSendingMessage(msg);
			if (matched.get() != NULL) {
				return matched;
			}
		}
		paf::map<paf::string, paf::intrusive_ptr<MessageInfo> >::iterator it =
			m_messages.find(msg->m_key);
		if (it != m_messages.end()) {
			paf::intrusive_ptr<MessageInfo> existing = it->second;
			if (existing->m_isDeleted) {
				return paf::intrusive_ptr<MessageInfo>(NULL);
			}
			existing->MergeFlags(msg);
			return existing;
		}
	}
	m_messages[msg->m_key] = msg;
	return msg;
}

paf::intrusive_ptr<MessageInfo> Account::FindMessage(const paf::string &key) const
{
	paf::thread::RMutexLock lock(&m_mutex);
	paf::map<paf::string, paf::intrusive_ptr<MessageInfo> >::iterator it =
		m_messages.find(key);
	if (it == m_messages.end()) {
		return paf::intrusive_ptr<MessageInfo>(NULL);
	}
	return it->second;
}

void Account::SortMessagesNormal(paf::vector<paf::intrusive_ptr<MessageInfo> > &msgs)
{
	paf::_Make_heap(msgs.begin(), msgs.end(), CompareMessagesNormal);
	paf::_Sort_heap(msgs.begin(), msgs.end(), CompareMessagesNormal);
}

void Account::SortMessagesActionable(paf::vector<paf::intrusive_ptr<MessageInfo> > &msgs)
{
	paf::_Make_heap(msgs.begin(), msgs.end(), CompareMessagesActionable);
	paf::_Sort_heap(msgs.begin(), msgs.end(), CompareMessagesActionable);
}

void Account::GetGroupMessages(paf::intrusive_ptr<GroupInfo> group,
			       paf::vector<paf::intrusive_ptr<MessageInfo> > &outMsgs)
{
	if (group.get() == NULL)
		return;
	outMsgs.clear();
	if (outMsgs.capacity() < m_messages.size())
		outMsgs.reserve(m_messages.size());
	paf::thread::RMutexLock lock(&m_mutex);
	uint64_t nowTick = 0;
	paf::rtc::GetCurrentNetworkTick(&nowTick);
	for (paf::map<paf::string, paf::intrusive_ptr<MessageInfo> >::iterator it = m_messages.begin();
	     it != m_messages.end(); ++it) {
		paf::intrusive_ptr<MessageInfo> msg = it->second;
		if (group->m_groupId == msg->m_groupId && !msg->m_isDeleted)
			outMsgs.push_back(msg);
		if (group->IsInvitationGroup() || group->IsGameDataGroup())
			msg->UpdateActionable(nowTick);
	}
	if (group->IsInvitationGroup() || group->IsGameDataGroup())
		SortMessagesActionable(outMsgs);
	else
		SortMessagesNormal(outMsgs);
}

int32_t Account::CountGroupMessages(paf::intrusive_ptr<GroupInfo> group)
{
	if (group.get() == NULL)
		return -1;
	paf::thread::RMutexLock lock(&m_mutex);
	int32_t count = 0;
	for (paf::map<paf::string, paf::intrusive_ptr<MessageInfo> >::iterator it = m_messages.begin();
	     it != m_messages.end(); ++it) {
		paf::intrusive_ptr<MessageInfo> msg = it->second;
		if (group->m_groupId == msg->m_groupId && !msg->m_isDeleted)
			++count;
	}
	return count;
}

paf::intrusive_ptr<SessionInviteDetail> Account::GetSessionDetail()
{
	paf::thread::RMutexLock lock(&m_mutex);
	return m_sessionDetail;
}

void Account::SetSessionDetail(paf::intrusive_ptr<SessionInviteDetail> detail)
{
	paf::thread::RMutexLock lock(&m_mutex);
	m_sessionDetail = detail;
}

paf::intrusive_ptr<MessageInfo> Account::RemoveMessage(
	paf::intrusive_ptr<MessageInfo> msg)
{
	if (msg.get() == NULL)
		return paf::intrusive_ptr<MessageInfo>(NULL);
	paf::thread::RMutexLock lock(&m_mutex);
	paf::intrusive_ptr<GroupInfo> group =
		PsnMailPlugin::GetInstance()->GetAccount()->FindGroup(msg->m_groupId);
	bool wasSending = msg->m_isSending;
	paf::map<paf::string, paf::intrusive_ptr<MessageInfo> >::iterator it =
		m_messages.find(msg->m_key);
	if (it != m_messages.end()) {
		msg->m_isDeleted = true;
		m_messages.erase(it);
	}
	paf::map<paf::string, paf::intrusive_ptr<MessageDetail> >::iterator dit =
		m_details.find(msg->m_key);
	if (dit != m_details.end())
		m_details.erase(dit);
	if (!wasSending && CountGroupMessages(group) == 0)
		RemoveGroup(group);
	return paf::intrusive_ptr<MessageInfo>(NULL);
}

void Account::SyncMessages(paf::vector<paf::intrusive_ptr<MessageInfo> > &keepMsgs)
{
	paf::map<paf::string, paf::intrusive_ptr<MessageInfo> > stale = m_messages;
	for (paf::vector<paf::intrusive_ptr<MessageInfo> >::iterator keep = keepMsgs.begin();
	     keep != keepMsgs.end(); ++keep) {
		paf::intrusive_ptr<MessageInfo> msg = *keep;
		paf::map<paf::string, paf::intrusive_ptr<MessageInfo> >::iterator it =
			stale.find(msg->m_key);
		if (it != stale.end())
			stale.erase(it);
	}
	for (paf::map<paf::string, paf::intrusive_ptr<MessageInfo> >::iterator it = stale.begin();
	     it != stale.end(); ++it) {
		paf::intrusive_ptr<MessageInfo> msg = it->second;
		if (!msg->m_isSending)
			RemoveMessage(msg);
	}
}

paf::intrusive_ptr<MessageDetail> Account::GetMessageDetail(const paf::string &key, bool create)
{
	paf::thread::RMutexLock lock(&m_mutex);
	paf::map<paf::string, paf::intrusive_ptr<MessageDetail> >::iterator it =
		m_details.find(key);
	if (it != m_details.end()) {
		return it->second;
	}
	if (create) {
		paf::intrusive_ptr<MessageInfo> msg = FindMessage(key);
		if (msg.get() != NULL) {
			paf::intrusive_ptr<MessageDetail> detail(new MessageDetail(msg));
			if (detail.get() != NULL) {
				m_details[key] = detail;
				return detail;
			}
		}
	}
	return paf::intrusive_ptr<MessageDetail>(NULL);
}

void Account::ClearDetailAttachmentPaths()
{
	paf::thread::RMutexLock lock(&m_mutex);
	for (paf::map<paf::string, paf::intrusive_ptr<MessageDetail> >::iterator it = m_details.begin();
	     it != m_details.end(); ++it) {
		it->second->SetAttachmentPath("");
	}
}

paf::intrusive_ptr<Address> Account::GetOrCreateAddress(const char *onlineId)
{
	paf::string idStr(onlineId);
	AddressMap *addrMap = PsnMailPlugin::GetInstance()->m_addressMap;
	paf::intrusive_ptr<Address> found = addrMap->Find(idStr);
	if (found.get() != NULL)
		return found;
	paf::intrusive_ptr<Address> addr(new Address());
	if (addr.get() == NULL)
		return paf::intrusive_ptr<Address>(NULL);
	addr->m_onlineId = idStr;
	return addrMap->GetOrAdd(addr);
}

void Account::SetSendStateIdle()
{
	m_sendState = 0;
	PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
		24, 0, 0, paf::intrusive_ptr<paf::common::RefObj>(NULL));
}

void Account::SetSendStateStarting()
{
	m_sendState = 1;
	PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
		24, 0, 0, paf::intrusive_ptr<paf::common::RefObj>(NULL));
}

void Account::SetSendStateSending()
{
	m_sendState = 2;
	PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
		24, 0, 0, paf::intrusive_ptr<paf::common::RefObj>(NULL));
}

const paf::string &Account::GetAvatarUrl(int32_t index)
{
	paf::thread::RMutexLock lock(&m_mutex);
	if (index >= 0 && static_cast<size_t>(index) < m_avatarUrlTable.size())
		return m_avatarUrlTable[index];
	static paf::string s_empty;
	return s_empty;
}

int32_t Account::InternAvatarUrl(const paf::string &url, int32_t *outIndex)
{
	if (url.empty())
		return MAIL_ERROR_GENERIC;
	paf::thread::RMutexLock lock(&m_mutex);
	for (paf::vector<paf::string>::iterator it = m_avatarUrlTable.begin();
	     it != m_avatarUrlTable.end(); ++it) {
		if (*it == url) {
			*outIndex = it - m_avatarUrlTable.begin();
			return 0;
		}
	}
	m_avatarUrlTable.push_back(url);
	*outIndex = static_cast<int32_t>(m_avatarUrlTable.size()) - 1;
	return 0;
}

const paf::string &Account::GetPanelUrl(int32_t index)
{
	paf::thread::RMutexLock lock(&m_mutex);
	if (index >= 0 && static_cast<size_t>(index) < m_panelUrlTable.size())
		return m_panelUrlTable[index];
	static paf::string s_empty;
	return s_empty;
}

int32_t Account::InternPanelUrl(const paf::string &url, int32_t *outIndex)
{
	if (url.empty())
		return MAIL_ERROR_GENERIC;
	paf::thread::RMutexLock lock(&m_mutex);
	for (paf::vector<paf::string>::iterator it = m_panelUrlTable.begin();
	     it != m_panelUrlTable.end(); ++it) {
		if (*it == url) {
			*outIndex = it - m_panelUrlTable.begin();
			return 0;
		}
	}
	m_panelUrlTable.push_back(url);
	*outIndex = static_cast<int32_t>(m_panelUrlTable.size()) - 1;
	return 0;
}

} /* namespace mail */
