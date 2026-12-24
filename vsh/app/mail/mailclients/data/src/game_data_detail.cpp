/*
 * GameDataDetail implementation (0x8103AAE0..0x8103B1C8).
 */
#include "psn_mail_main/psn_mail_plugin.h"
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include "data/include/game_data_detail.h"
#include "common/include/mail_types.h"
#include "manager/include/account.h"
#include "manager/include/image_surface_pool.h"
#include "manager/include/game_data_request_mgr.h"

using namespace paf;
using namespace paf::common;
using namespace paf::ui;

namespace mail {

GameDataDetail::GameDataDetail(const gcd_core::GcdItem *item)
	: RefObj()
	, m_objectId(0)
	, m_itemId("")
	, m_dataName("")
	, m_dataDescription("")
	, m_hasThumbnail(false)
	, m_hasIndexIcon(false)
	, m_toOnlineIds()
	, m_attachmentUrl("")
	, m_titleIconPath("")
{
	m_toOnlineIds.clear();
	if (item == NULL)
		return;

	const char *id = item->GetItemId();
	if (id != NULL)
		m_itemId = id;

	if (item->GetGameDataDetail() != NULL) {
		const wchar_t *nameW = item->GetGameDataDetail()->GetDataName();
		wstring nameWs(nameW != NULL ? nameW : L"");
		string nameUtf8;
		Utf16ToUtf8(nameWs, &nameUtf8);
		m_dataName = nameUtf8.c_str();

		const wchar_t *descW = item->GetGameDataDetail()->GetDataDescription();
		wstring descWs(descW != NULL ? descW : L"");
		string descUtf8;
		Utf16ToUtf8(descWs, &descUtf8);
		m_dataDescription = descUtf8.c_str();
	}

	m_hasThumbnail = item->HasThumbnail();
	m_hasIndexIcon = item->HasIndexIcon();

	for (size_t i = 0; i < item->GetToOnlineIdCount(); ++i) {
		const char *toId = item->GetToOnlineId(i);
		string toStr(toId != NULL ? toId : "");
		m_toOnlineIds.push_back(toStr);
	}

	if (item->GetAttachmentDetail() != NULL &&
	    item->GetAttachmentDetail()->GetUrl() != NULL) {
		const char *url = item->GetAttachmentDetail()->GetUrl();
		if (url != NULL)
			m_attachmentUrl = url;
	}

	if (item->GetNpTitleDetail() != NULL &&
	    item->GetNpTitleDetail()->GetNpTitleId() != NULL) {
		const char *tid = item->GetNpTitleDetail()->GetNpTitleId();
		if (tid != NULL)
			m_titleIconPath = tid;
	}
}

GameDataDetail::~GameDataDetail()
{
}

int32_t GameDataDetail::RequestThumbnail(Widget *widget)
{
	if (widget == NULL)
		return MAIL_ERROR_GENERIC;
	ImageSurfacePool *pool = PsnMailPlugin::GetInstance()->m_imagePool;
	pool->RequestImage(widget, 2, m_itemId, FetchThumbnailCallback);
	return 0;
}

SharedPtr<File> GameDataDetail::FetchThumbnailCallback(const char *cacheKey,
						       void *userData, int32_t *outErr)
{
	(void)userData;
	(void)outErr;
	SharedPtr<File> result;
	intrusive_ptr<Account> acc = PsnMailPlugin::GetInstance()->GetAccount();
	intrusive_ptr<GameDataDetail> detail = acc->m_gameDataDetail;
	if (detail.get() == NULL)
		return result;

	ImageSurfacePool *pool = PsnMailPlugin::GetInstance()->m_imagePool;
	string itemId = pool->ExtractKey(cacheKey);
	if (detail->m_itemId == itemId) {
		int32_t reqId = -1;
		string idCopy(itemId);
		GameDataRequestManager *mgr =
			&PsnMailPlugin::GetInstance()->m_gameDataRequestMgr;
		result = mgr->RequestThumbnail(&reqId, idCopy);
	}
	return result;
}

} /* namespace mail */
