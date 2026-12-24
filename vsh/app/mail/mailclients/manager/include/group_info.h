/*
 * GroupInfo: group/thread metadata and member list (0x8103B8A8..0x8103CC98).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_MANAGER_GROUP_INFO_H
#define VSH_APP_MAIL_MAILCLIENTS_MANAGER_GROUP_INFO_H

#include <stdint.h>
#include <std/string>
#include <std/vector>
#include <std/memory>
#include <common/ref_obj.h>
#include "common/include/mail_types.h"

namespace msg_api {
struct MsgApiGroupInfo;
}

namespace mail {

class GroupInfo : public paf::common::RefObj {
public:
	enum GroupType {
		TYPE_NORMAL        = 0,
		TYPE_GROUP         = 1,
		TYPE_INVITATIONS   = 0x100,
		TYPE_GAME_DATA     = 0x101,
		TYPE_SYSTEM        = 0x102,
		TYPE_LOCAL_SPECIAL = 0x104
	};

	explicit GroupInfo(uint64_t groupId);
	explicit GroupInfo(const msg_api::MsgApiGroupInfo &record);
	virtual ~GroupInfo();

	bool IsNormalOrGroup() const;
	bool IsGameDataGroup() const;
	bool IsInvitationGroup() const;
	bool IsLocalSpecialGroup() const;
	bool IsNamedLocalSpecialGroup() const;
	bool IsSystemGroup() const;
	bool IsUnnamedLocalSpecialGroup() const;
	paf::string GetSpecialGroupTitleUtf8() const;

	bool IsSelfOnlyGroup() const;
	size_t GetMemberIdCount() const;
	paf::vector<paf::string> &GetMemberIds();
	size_t GetMemberCount() const;
	paf::vector<paf::intrusive_ptr<Address> > &GetMembers();
	paf::vector<paf::intrusive_ptr<Address> > GetDisplayMembers(size_t maxCount) const;
	paf::intrusive_ptr<Address> GetFirstMember();
	paf::intrusive_ptr<Address> FindMember(const paf::string &onlineId);
	void AddMember(paf::intrusive_ptr<Address> addr);
	void AddMemberId(const paf::string &onlineId);
	void TruncateMembers(size_t maxCount);
	void RefreshMembers(paf::intrusive_ptr<GroupInfo> other);
	void SetGroupImageId(int32_t imageId);

	void SetTitle(paf::wstring title) { m_title = title; }

	uint32_t m_objectId;					/* +0x08 */
	uint64_t m_groupId;					/* +0x10 */
	int32_t m_type;						/* +0x18 */
	paf::wstring m_title;					/* +0x1C (12B) */
	int32_t m_unreadCount;					/* +0x28 */
	uint64_t m_lastUpdateTick;				/* +0x30 */
	paf::string m_lastMessageId;				/* +0x38 (12B) */
	paf::vector<paf::intrusive_ptr<Address> > m_members;	/* +0x44 (16B) */
	paf::vector<paf::string> m_memberIds;			/* +0x54 (16B) */
	uint32_t m_flags;					/* +0x64 */
	bool m_isMarked;					/* +0x68 */
	int32_t m_groupImageId;					/* +0x6C (-1) */
};

} /* namespace mail */

PAF_INTRUSIVE_PTR_INLINE_ASSIGN(mail::GroupInfo)
PAF_VECTOR_NOINLINE_PUSH_BACK(paf::intrusive_ptr<mail::GroupInfo>,
			      paf::allocator<paf::intrusive_ptr<mail::GroupInfo> >)

#endif /* VSH_APP_MAIL_MAILCLIENTS_MANAGER_GROUP_INFO_H */
