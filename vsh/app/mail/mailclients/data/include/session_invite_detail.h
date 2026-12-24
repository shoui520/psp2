/*
 * SessionInviteDetail: parsed session invitation detail (112B, 0x810525E4..0x81052EAC).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_DATA_SESSION_INVITE_DETAIL_H
#define VSH_APP_MAIL_MAILCLIENTS_DATA_SESSION_INVITE_DETAIL_H

#include <stdint.h>
#include <std/string>
#include <std/vector>
#include <std/memory>
#include <common/ref_obj.h>
#include <common/shared_ptr.h>
#include <file/file.h>
#include <widget/core/widget.h>
#include "vsh/cdlg/src/invitation_impl_dialog/si_core.h"
#include "common/include/mail_types.h"

namespace mail {

class SessionInviteDetail : public paf::common::RefObj {
public:
	explicit SessionInviteDetail(const si_core::SiInvitation *inv);
	virtual ~SessionInviteDetail();

	paf::common::SharedPtr<paf::File> GetSessionImage();
	void SetSessionImage(paf::common::SharedPtr<paf::File> img);
	int32_t RequestSessionImage(paf::ui::Widget *widget);
	static paf::common::SharedPtr<paf::File> FetchSessionImageCallback(
		const char *cacheKey, void *userData, int32_t *outErr);
	void SetLocked(bool locked);
	const paf::vector<paf::intrusive_ptr<Address> > &GetMembers() const { return m_members; }

	paf::string GetSessionId() const { return m_sessionId; }

	uint32_t m_objectId;					/* +0x08 */
	paf::string m_invitationId;				/* +0x0C (12B) */
	paf::string m_sessionId;				/* +0x18 (12B) */
	paf::string m_sessionName;				/* +0x24 (12B) */
	uint64_t m_createTick;					/* +0x30 (8B) */
	paf::string m_sessionStatus;				/* +0x38 (12B) */
	uint32_t m_maxUsers;					/* +0x44 */
	paf::vector<paf::intrusive_ptr<Address> > m_members;	/* +0x48 (16B) */
	bool m_isUsed;						/* +0x58 */
	bool m_isLocked;					/* +0x59 */
	paf::common::SharedPtr<paf::File> m_sessionImage;	/* +0x5C (8B) */
	paf::string m_titleIconPath;				/* +0x64 (12B) */
};

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_DATA_SESSION_INVITE_DETAIL_H */
