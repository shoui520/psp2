/*
 * GroupInfo implementation (0x8103B8A8..0x8103CC98).
 */
#include "psn_mail_main/psn_mail_plugin.h"
#include <std/string.h>
#include <std/algorithm>
#include <rtc/rtc.h>
#include <common/string_util.h>
#include <thread/thread.h>
#include <versatileparam/idparam.h>
#include <plugin.h>
#include "common/include/util.h"
#include "manager/include/group_info.h"
#include "manager/include/account.h"
#include "view/include/view_stack.h"
#include "vsh/cdlg/src/psn_mail_dialog/src/msg_api/msg_api_types.h"

using namespace paf;
using namespace paf::common;
using namespace paf::thread;

namespace mail {

static bool compareAddressOnlineId(const intrusive_ptr<Address> &lhs,
				   const intrusive_ptr<Address> &rhs)
{
	return sce_paf_strcasecmp(lhs->m_onlineId.c_str(), rhs->m_onlineId.c_str()) < 0;
}

GroupInfo::GroupInfo(uint64_t groupId)
	: m_objectId(0)
	, m_groupId(groupId)
	, m_type(TYPE_NORMAL)
	, m_title()
	, m_unreadCount(0)
	, m_lastUpdateTick(0)
	, m_lastMessageId("")
	, m_members()
	, m_memberIds()
	, m_flags(0)
	, m_isMarked(false)
	, m_groupImageId(-1)
{
	rtc::GetCurrentTick(&m_lastUpdateTick);
}

GroupInfo::GroupInfo(const msg_api::MsgApiGroupInfo &record)
	: m_objectId(0)
	, m_groupId(record.groupId)
	, m_type((int32_t)record.groupType)
	, m_title(record.groupName)
	, m_unreadCount(record.unseenCount)
	, m_lastUpdateTick(record.latestRecvDate)
	, m_lastMessageId(record.latestMessageId)
	, m_members()
	, m_memberIds()
	, m_flags(0)
	, m_isMarked(false)
	, m_groupImageId(-1)
{
	for (int32_t i = 0; i < 5; ++i) {
		if (sce_paf_strlen(record.members[i]) == 0)
			break;
		m_members.push_back(PsnMailPlugin::GetInstance()->GetAccount()->GetOrCreateAddress(record.members[i]));
	}
	for (int32_t i = 0; i < 100; ++i) {
		if (sce_paf_strlen(record.members[i]) == 0)
			break;
		m_memberIds.push_back(string(record.members[i]));
	}
	if (!IsNormalOrGroup() && sce_paf_strlen(record.members[0]) == 0) {
		string synthetic = "@" + GetSpecialGroupTitleUtf8();
		m_members.push_back(PsnMailPlugin::GetInstance()->GetAccount()->GetOrCreateAddress(synthetic.c_str()));
		m_memberIds.push_back(string(synthetic.c_str()));
	}
	if (IsNormalOrGroup())
		m_title = m_title.substr(0, 32);
	if (m_lastUpdateTick == 0)
		rtc::GetCurrentTick(&m_lastUpdateTick);
}

GroupInfo::~GroupInfo()
{
}

bool GroupInfo::IsNormalOrGroup() const
{
	return (uint32_t)m_type <= 1u;
}

bool GroupInfo::IsGameDataGroup() const
{
	return m_type == TYPE_GAME_DATA;
}

bool GroupInfo::IsInvitationGroup() const
{
	return m_type == TYPE_INVITATIONS;
}

bool GroupInfo::IsLocalSpecialGroup() const
{
	return m_type == TYPE_LOCAL_SPECIAL;
}

bool GroupInfo::IsNamedLocalSpecialGroup() const
{
	if (m_type == TYPE_LOCAL_SPECIAL)
		return m_title.size() != 0;
	return false;
}

bool GroupInfo::IsSystemGroup() const
{
	return m_type == TYPE_SYSTEM;
}

bool GroupInfo::IsUnnamedLocalSpecialGroup() const
{
	if (m_type == TYPE_LOCAL_SPECIAL)
		return m_title.size() == 0;
	return false;
}

string GroupInfo::GetSpecialGroupTitleUtf8() const
{
	Plugin *plugin = PsnMailPlugin::GetInstance()->m_plugin;
	if (m_type == TYPE_LOCAL_SPECIAL && m_title.size() == 0) {
		wstring text(plugin->GetString(IDParam(0x72B55952u)));
		string out;
		Utf16ToUtf8(text, &out);
		return out;
	}
	if (m_type == TYPE_SYSTEM) {
		wstring text(plugin->GetString(IDParam(0x64C716E0u)));
		string out;
		Utf16ToUtf8(text, &out);
		return out;
	}
	if (m_type == TYPE_LOCAL_SPECIAL && m_title.size() != 0) {
		wstring text(m_title.c_str() != NULL ? m_title.c_str() : L"");
		string utf8;
		Utf16ToUtf8(text, &utf8);
		return string(utf8.c_str());
	}
	if (m_type == TYPE_INVITATIONS) {
		wstring text(plugin->GetString(IDParam(0x971B64E3u)));
		string out;
		Utf16ToUtf8(text, &out);
		return out;
	}
	if (m_type == TYPE_GAME_DATA) {
		wstring text(plugin->GetString(IDParam(0xC554D33Cu)));
		string out;
		Utf16ToUtf8(text, &out);
		return out;
	}
	return string("");
}

bool GroupInfo::IsSelfOnlyGroup() const
{
	if (m_memberIds.size() != 1 || m_type != TYPE_NORMAL)
		return false;
	intrusive_ptr<Address> self = PsnMailPlugin::GetInstance()->GetAccount()->GetSelfAddress();
	return m_memberIds[0] == self->m_onlineId;
}

size_t GroupInfo::GetMemberIdCount() const
{
	RMutexLock lock(&PsnMailPlugin::GetInstance()->GetAccount()->m_groupMemberMutex);
	return m_memberIds.size();
}

vector<string> &GroupInfo::GetMemberIds()
{
	RMutexLock lock(&PsnMailPlugin::GetInstance()->GetAccount()->m_groupMemberMutex);
	return m_memberIds;
}

size_t GroupInfo::GetMemberCount() const
{
	RMutexLock lock(&PsnMailPlugin::GetInstance()->GetAccount()->m_groupMemberMutex);
	return m_members.size();
}

vector<intrusive_ptr<Address> > &GroupInfo::GetMembers()
{
	RMutexLock lock(&PsnMailPlugin::GetInstance()->GetAccount()->m_groupMemberMutex);
	return m_members;
}

vector<intrusive_ptr<Address> > GroupInfo::GetDisplayMembers(size_t maxCount) const
{
	RMutexLock lock(&PsnMailPlugin::GetInstance()->GetAccount()->m_groupMemberMutex);
	intrusive_ptr<Address> self = PsnMailPlugin::GetInstance()->GetAccount()->GetSelfAddress();
	vector<intrusive_ptr<Address> > members(m_members);
	size_t count = members.size();

	for (size_t i = 0; i < count; ++i) {
		intrusive_ptr<Address> member = members[i];
		if (count > 1 && member->m_onlineId == self->m_onlineId) {
			members.erase(members.begin() + i);
			break;
		}
	}
	if (members.size() > maxCount)
		members.resize(maxCount);
	return members;
}

intrusive_ptr<Address> GroupInfo::GetFirstMember()
{
	RMutexLock lock(&PsnMailPlugin::GetInstance()->GetAccount()->m_groupMemberMutex);
	return *m_members.begin();
}

intrusive_ptr<Address> GroupInfo::FindMember(const string &onlineId)
{
	RMutexLock lock(&PsnMailPlugin::GetInstance()->GetAccount()->m_groupMemberMutex);
	for (vector<intrusive_ptr<Address> >::iterator it = m_members.begin();
	     it != m_members.end(); ++it) {
		intrusive_ptr<Address> member = *it;
		if (member->m_onlineId == onlineId)
			return member;
	}
	return intrusive_ptr<Address>(NULL);
}

void GroupInfo::AddMember(intrusive_ptr<Address> addr)
{
	RMutexLock lock(&PsnMailPlugin::GetInstance()->GetAccount()->m_groupMemberMutex);
	for (vector<intrusive_ptr<Address> >::iterator it = m_members.begin();
	     it != m_members.end(); ++it) {
		string onlineId((*it)->m_onlineId);
		if (onlineId == addr->m_onlineId)
			return;
	}
	m_members.push_back(addr);
	paf::sort(m_members.begin(), m_members.end(), compareAddressOnlineId);
}

void GroupInfo::AddMemberId(const string &onlineId)
{
	RMutexLock lock(&PsnMailPlugin::GetInstance()->GetAccount()->m_groupMemberMutex);
	if (paf::find(m_memberIds.begin(), m_memberIds.end(), onlineId) == m_memberIds.end())
		m_memberIds.push_back(onlineId);
}

void GroupInfo::TruncateMembers(size_t maxCount)
{
	RMutexLock lock(&PsnMailPlugin::GetInstance()->GetAccount()->m_groupMemberMutex);
	for (int32_t i = m_members.size() - 1; i >= 0; --i) {
		if ((size_t)i < maxCount)
			break;
		m_members.erase(m_members.begin() + i);
	}
}

/* Take over the server's record of the group and rebuild the member list: the first 5 members
   come from the address map, the rest are made only for the group on screen. */
void GroupInfo::RefreshMembers(intrusive_ptr<GroupInfo> other)
{
	if (other.get() == NULL)
		return;

	m_type = other->m_type;
	m_title = other->m_title;
	m_unreadCount = other->m_unreadCount;
	m_lastUpdateTick = other->m_lastUpdateTick;
	m_flags = other->m_flags;
	m_lastMessageId = other->m_lastMessageId;

	RMutexLock lock(&PsnMailPlugin::GetInstance()->GetAccount()->m_groupMemberMutex);
	m_memberIds.clear();
	for (size_t i = 0; i < other->m_memberIds.size(); ++i)
		m_memberIds.push_back(other->m_memberIds[i]);

	vector<intrusive_ptr<Address> > members;
	for (size_t i = 0; i < 5 && i < m_memberIds.size(); ++i) {
		string onlineId(m_memberIds[i]);
		intrusive_ptr<Address> addr = FindMember(onlineId);
		if (addr.get() == NULL)
			addr = PsnMailPlugin::GetInstance()->GetAccount()->GetOrCreateAddress(
				onlineId.c_str());
		members.push_back(addr);
	}

	intrusive_ptr<MailView> view = PsnMailPlugin::GetInstance()->m_viewStack->GetCurrentView();
	intrusive_ptr<GroupInfo> current = view->GetCurrentGroup();
	if (current.get() != NULL && current->m_groupId == other->m_groupId) {
		for (size_t i = 5; i < 100 && i < m_memberIds.size(); ++i) {
			string onlineId(m_memberIds[i]);
			intrusive_ptr<Address> addr = FindMember(onlineId);
			if (addr.get() == NULL)
				addr = CreateAddressFromString(onlineId);
			members.push_back(addr);
		}
	}
	vector<intrusive_ptr<Address> >(members).swap(m_members);
}

void GroupInfo::SetGroupImageId(int32_t imageId)
{
	if (imageId >= -1 && m_groupImageId != imageId) {
		m_groupImageId = imageId;
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			53, 0, 0, m_members[0]);
	}
}

} /* namespace mail */
