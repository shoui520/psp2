/*
 * MessageDetail (0x8104A66C..0x8104A7CC) and MessageInfo (0x8104A7CC..0x8104BF08).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_DATA_MESSAGE_INFO_H
#define VSH_APP_MAIL_MAILCLIENTS_DATA_MESSAGE_INFO_H

#include <stdint.h>
#include <std/string>
#include <std/memory>
#include <common/ref_obj.h>
#include <common/shared_ptr.h>
#include <file/file.h>
#include <widget/core/widget.h>
#include "common/include/mail_types.h"
#include "manager/include/group_info.h"

namespace msg_api {
struct MsgApiMessageInfo;
}

namespace mail {

class MessageInfo;

class MessageDetail : public paf::common::RefObj {
public:
	explicit MessageDetail(paf::intrusive_ptr<MessageInfo> msg);
	virtual ~MessageDetail();

	void Reset();
	void SetState(int32_t state);
	const wchar_t *GetBodyText() const
	{
		return m_bodyText.c_str() != NULL ? m_bodyText.c_str() : L"";
	}
	void SetBodyText(paf::wstring text) { m_bodyText = text; }
	paf::string GetAttachmentPath() const { return m_attachmentPath; }
	void SetAttachmentPath(paf::string path) { m_attachmentPath = path; }

	uint32_t m_objectId;			/* +0x08 */
	MessageInfo *m_owner;			/* +0x0C (raw non-owning ptr) */
	int32_t m_state;			/* +0x10 */
	paf::wstring m_bodyText;		/* +0x14 (12B) */
	paf::string m_attachmentPath;		/* +0x20 (12B) */
};

class MessageInfo : public paf::common::RefObj {
public:
	MessageInfo();
	MessageInfo(paf::intrusive_ptr<GroupInfo> group,
		    const msg_api::MsgApiMessageInfo *record, bool isSending);
	virtual ~MessageInfo();

	virtual void MergeFlags(paf::intrusive_ptr<MessageInfo> other);
	virtual void CopyFrom(paf::intrusive_ptr<MessageInfo> other);

	void SetStateFlags(uint64_t stateFlags);
	void SetGroupId(uint64_t groupId);
	void SetMessageId(const paf::string &messageId);
	void SetRecvDate(const uint64_t &recvDate);
	void SetSender(paf::intrusive_ptr<Address> sender);
	void SetBody(const paf::wstring &body);
	void SetMessageKind(int32_t kind);
	void SetFakeMessageId(const char *fakeId);
	void UpdateFlags(uint64_t setBits, uint64_t maskBits);

	bool HasSystemAvatar2() const;
	bool HasSystemAvatar1() const;
	bool IsSpecialInviteKind() const;
	bool IsPartyInvitation() const;

	void SetIsSending(bool sending);
	void SetIsFailed(bool failed);
	void SetIsNewlySent(bool newlySent);

	uint32_t GetDisplayColor(bool ignoreOverride) const;
	void ApplyAvatarBg(paf::ui::Widget *widget);
	void LoadAvatarTexture(paf::ui::Widget *widget);

	int32_t CheckExpiration(uint64_t nowTick) const;
	bool IsVitaSupported() const;
	void UpdateActionable(uint64_t nowTick);
	bool IsPs4Supported() const;

	void SetThumbnailKey(const paf::string &key);
	void SetAttachmentState(int32_t state);
	void SetLocalAttachmentPath(const paf::string &path);
	void LoadThumbnail(paf::ui::Widget *widget);

	static paf::common::SharedPtr<paf::File> OpenThumbnailFile(
		const char *cacheKey, void *userData, int32_t *outErr);

	paf::intrusive_ptr<Address> GetSender() const { return m_sender; }
	paf::string GetMessageId() const { return m_messageId; }
	const wchar_t *GetSubject() const
	{
		return m_subject.c_str() != NULL ? m_subject.c_str() : L"";
	}
	const wchar_t *GetBody() const
	{
		return m_body.c_str() != NULL ? m_body.c_str() : L"";
	}

	uint32_t m_objectId;			/* +0x08 */
	paf::string m_key;			/* +0x0C (12B): "<groupId>_<messageId>" */
	uint64_t m_groupId;			/* +0x18 */
	paf::string m_messageId;		/* +0x20 (12B) */
	uint64_t m_recvDate;			/* +0x30 */
	paf::intrusive_ptr<Address> m_sender;	/* +0x38 */
	paf::wstring m_subject;			/* +0x3C (12B) */
	paf::wstring m_body;			/* +0x48 (12B) */
	int32_t m_messageKind;			/* +0x54 */
	uint64_t m_stateFlags;			/* +0x58 */
	uint64_t m_flags;			/* +0x60 */
	bool m_isSending;			/* +0x68 */
	bool m_isFailed;			/* +0x69 */
	bool m_isNewlySent;			/* +0x6A */
	bool m_isDeleted;			/* +0x6B */
	paf::string m_extraDataName;		/* +0x6C (12B) */
	paf::string m_fakeMessageId;		/* +0x78 (12B) */
	paf::string m_titleId;			/* +0x84 (12B) */
	paf::string m_npCommId;			/* +0x90 (12B) */
	paf::string m_titleNameUtf8;		/* +0x9C (12B) */
	paf::string m_contentId;		/* +0xA8 (12B) */
	uint64_t m_expireDate;			/* +0xB8 */
	bool m_isActionable;			/* +0xC0 */
	uint32_t m_platformFlags;		/* +0xC4 */
	uint32_t m_voiceDuration;		/* +0xC8 */
	int32_t m_localIconUrlId;		/* +0xCC (-1) */
	uint32_t m_systemColor;			/* +0xD0 */
	paf::string m_thumbnailKey;		/* +0xD4 (12B) */
	paf::string m_localAttachmentPath;	/* +0xE0 (12B) */
	int32_t m_attachmentState;		/* +0xEC */
};

} /* namespace mail */

PAF_VECTOR_NOINLINE_PUSH_BACK(paf::intrusive_ptr<mail::MessageInfo>,
			      paf::allocator<paf::intrusive_ptr<mail::MessageInfo> >)

#endif /* VSH_APP_MAIL_MAILCLIENTS_DATA_MESSAGE_INFO_H */
