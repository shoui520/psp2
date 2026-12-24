/*
 * SessionInviteDetail implementation (0x810525E4..0x81052EAC).
 */
#include "psn_mail_main/psn_mail_plugin.h"
#include <stddef.h>
#include <stdint.h>
#include "manager/include/image_surface_pool.h"
#include "manager/include/account.h"
#include <scetypes.h>
#include <std/string.h>
#include <thread/thread.h>
#include <common/char_encoding.h>
#include "data/include/session_invite_detail.h"
#include "common/include/mail_types.h"
#include "manager/include/address_map.h"

using namespace paf;
using namespace paf::common;
using namespace paf::ui;

namespace mail {

class ImageSurfacePool;
class MailPlugin;



static paf::thread::RMutex s_sessionImageMutex("SceGrpMsgSessionImage", 0);

SessionInviteDetail::SessionInviteDetail(const si_core::SiInvitation *inv)
	: RefObj()
	, m_objectId(0)
	, m_invitationId()
	, m_sessionId("")
	, m_sessionName("")
	, m_createTick(0)
	, m_sessionStatus("")
	, m_maxUsers(0)
	, m_members()
	, m_isUsed(false)
	, m_isLocked(false)
	, m_sessionImage()
	, m_titleIconPath("")
{
	const char *invId = inv->GetInvitationId();
	if (invId != NULL)
		m_invitationId = invId;

	if (inv->GetNpTitleDetail() != NULL &&
	    inv->GetNpTitleDetail()->GetNpTitleId() != NULL) {
		const char *tid = inv->GetNpTitleDetail()->GetNpTitleId();
		if (tid != NULL)
			m_titleIconPath = tid;
	}

	m_isUsed = inv->IsUsed();
	const si_core::SiSession *sess = inv->GetSession();
	if (sess == NULL)
		return;

	const char *sessId = sess->GetSessionId();
	if (sessId != NULL)
		m_sessionId = sessId;

	const wchar_t *nameW = sess->GetSessionName();
	wstring nameWs(nameW != NULL ? nameW : L"");
	string nameUtf8;
	Utf16ToUtf8(nameWs, &nameUtf8);
	m_sessionName = nameUtf8.c_str();

	m_createTick = sess->GetSessionCreateTick();

	const wchar_t *statusW = sess->GetSessionStatus();
	wstring statusWs(statusW != NULL ? statusW : L"");
	string statusUtf8;
	Utf16ToUtf8(statusWs, &statusUtf8);
	m_sessionStatus = statusUtf8.c_str();

	m_maxUsers = sess->GetSessionMaxUser();
	m_isLocked = sess->GetSessionLockFlag();

	size_t count = sess->GetMemberCount();
	for (size_t i = 0; i < count; ++i) {
		const char *id = sess->GetMemberOnlineId(i);
		string idStr(id != NULL ? id : "");
		intrusive_ptr<Address> addr =
			PsnMailPlugin::GetInstance()->m_addressMap->Find(idStr);
		if (addr.get() != NULL)
			addr->SetPlatforms(0);
	}

	size_t memberCount = sess->GetMemberCount();
	for (size_t i = 0; i < memberCount; ++i) {
		const char *id = sess->GetMemberOnlineId(i);
		string idStr(id != NULL ? id : "");
		int32_t platform = sess->GetMemberPlatform(i);
		if (idStr.size() == 0)
			break;

		intrusive_ptr<Address> found;
		for (size_t j = 0; j < m_members.size(); ++j) {
			if (m_members[j].get() != NULL &&
			    sce_paf_strcmp(m_members[j]->m_onlineId.c_str(), idStr.c_str()) == 0) {
				found = m_members[j];
				break;
			}
		}

		if (found.get() == NULL) {
			intrusive_ptr<Account> acc =
				PsnMailPlugin::GetInstance()->GetAccount();
			found = acc->GetOrCreateAddress(idStr.c_str());
			if (found.get() == NULL)
				break;
			m_members.push_back(found);
		}
		found->SetPlatforms((uint32_t)platform);
	}
}

SessionInviteDetail::~SessionInviteDetail()
{
}

SharedPtr<File> SessionInviteDetail::GetSessionImage()
{
	s_sessionImageMutex.Lock();
	SharedPtr<File> img(m_sessionImage);
	s_sessionImageMutex.Unlock();
	return img;
}

void SessionInviteDetail::SetSessionImage(SharedPtr<File> img)
{
	s_sessionImageMutex.Lock();
	m_sessionImage = img;
	s_sessionImageMutex.Unlock();
}

int32_t SessionInviteDetail::RequestSessionImage(Widget *widget)
{
	if (widget == NULL)
		return MAIL_ERROR_GENERIC;
	ImageSurfacePool *pool = PsnMailPlugin::GetInstance()->m_imagePool;
	pool->ClearCache(3, m_sessionId);
	pool->RequestImage(widget, 3, m_sessionId, FetchSessionImageCallback);
	return 0;
}

SharedPtr<File> SessionInviteDetail::FetchSessionImageCallback(const char *cacheKey,
							       void *userData, int32_t *outErr)
{
	(void)userData;
	(void)outErr;
	SharedPtr<File> result;
	intrusive_ptr<Account> acc = PsnMailPlugin::GetInstance()->GetAccount();
	intrusive_ptr<SessionInviteDetail> detail = acc->GetSessionDetail();

	ImageSurfacePool *pool = PsnMailPlugin::GetInstance()->m_imagePool;
	string sessId = pool->ExtractKey(cacheKey);
	if (detail.get() != NULL && detail->m_sessionId == sessId)
		result = detail->GetSessionImage();
	return result;
}

void SessionInviteDetail::SetLocked(bool locked)
{
	m_isLocked = locked;
}

} /* namespace mail */
