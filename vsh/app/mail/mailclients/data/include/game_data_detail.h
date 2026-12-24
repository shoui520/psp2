/*
 * GameDataDetail: parsed game custom data item detail (92B, 0x8103AAE0..0x8103B1C8).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_DATA_GAME_DATA_DETAIL_H
#define VSH_APP_MAIL_MAILCLIENTS_DATA_GAME_DATA_DETAIL_H

#include <stdint.h>
#include <std/string>
#include <std/vector>
#include <std/memory>
#include <common/ref_obj.h>
#include <common/shared_ptr.h>
#include <file/file.h>
#include <widget/core/widget.h>
#include "vsh/cdlg/src/game_custom_data_impl_dialog/gcd_core.h"

namespace mail {

class GameDataDetail : public paf::common::RefObj {
public:
	explicit GameDataDetail(const gcd_core::GcdItem *item);
	virtual ~GameDataDetail();

	int32_t RequestThumbnail(paf::ui::Widget *widget);
	static paf::common::SharedPtr<paf::File> FetchThumbnailCallback(
		const char *cacheKey, void *userData, int32_t *outErr);

	paf::vector<paf::string> GetToOnlineIds() const { return m_toOnlineIds; }

	uint32_t m_objectId;				/* +0x08 */
	paf::string m_itemId;				/* +0x0C (12B) */
	paf::string m_dataName;			/* +0x18 (12B) */
	paf::string m_dataDescription;			/* +0x24 (12B) */
	bool m_hasThumbnail;				/* +0x30 */
	bool m_hasIndexIcon;				/* +0x31 */
	paf::vector<paf::string> m_toOnlineIds;		/* +0x34 (16B) */
	paf::string m_attachmentUrl;			/* +0x44 (12B) */
	paf::string m_titleIconPath;			/* +0x50 (12B) */
};

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_DATA_GAME_DATA_DETAIL_H */
