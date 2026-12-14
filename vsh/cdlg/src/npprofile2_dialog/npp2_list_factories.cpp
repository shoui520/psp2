/*
 * npp2_list_factories.cpp: ListView item factories, platform icon helpers, and
 * row creators/binders/disposers for SceNpProfile2DialogPlugin
 * (0x81013314..0x81018b58).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/list>
#include <std/string>
#include <std/vector>
#include <common/string_util.h>
#include <graphics/drawobj/draw_obj.h>
#include <graphics/surface/surface.h>
#include <graphics/text/text_layout.h>
#include <math/using_vectormath/v4.h>
#include <plugin.h>
#include <rtc/rtc.h>
#include <timer/timer.h>
#include <versatileparam/idparam.h>
#include <widget/core/event.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include <widget/w_button_base.h>
#include <widget/w_list_item.h>
#include "lsdb_keys.h"
#include <widget/w_list_view.h>
#include <widget/w_plane.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>

#include "npp2_common.h"

/* Relative timestamp formatter in vsh/app/shell/shell_text_util.cpp (0x81053d42) */
paf::wstring shellTickText(const paf::rtc::Tick *tick, bool flag);

using namespace paf;
using namespace paf::common;
using namespace paf::graph;
using namespace paf::math;
using namespace paf::ui;

namespace npp2 {

namespace {

enum {
	kRcoPageGroupTop          = 0x594FD161u,
	kRcoListView              = 0x38B62BE4u,

	/* List item templates & root container */
	kRcoTmplFriendListItem    = 0xF5104A7Du,
	kRcoTmplHistoryItem       = 0x54F181D4u,
	kRcoTmplMyHistoryItem     = 0x50C1F0C2u,
	kRcoTmplSessionTop        = 0x08EFE9C2u,
	kRcoTmplSession1Detail    = 0xF795DF25u,
	kRcoTmplSession2DetailImg = 0xC8208FBCu,
	kRcoTmplSession2Detail    = 0x637A84EDu,
	kRcoTmplSessionJoin       = 0x5C2D7786u,
	kRcoTmplSessionHeader     = 0x3F8B877Bu,
	kRcoTmplSessionMemberItem = 0x4D25BFA9u,
	kRcoItemRoot              = 0x63678FEEu,

	/* FriendList / History / MyHistory / Member item child widgets */
	kRcoItemPanelImage        = 0x7061C2A1u,
	kRcoItemSelfBadge         = 0x86BBD400u,
	kRcoItemPlusIcon          = 0xDFC31E9Cu,
	kRcoItemAvatar            = 0xEF8E97ACu,
	kRcoItemOnlineId          = 0x0C2FED06u,
	kRcoItemStatusIcon        = 0xB01C9CF6u,
	kRcoItemPresenceGroup     = 0x1C7FA71Du,
	kRcoItemPresenceText      = 0x52DA255Eu,
	kRcoItemPlatformIcon      = 0xA80C310Cu,
	kRcoItemTrophyIcon        = 0x421D32D1u,
	kRcoItemTrophyText        = 0xD1FEA5F5u,
	kRcoItemRelationText      = 0x0ABD0555u,
	kRcoItemFriendBadge       = 0x5B828093u,
	kRcoItemTimeText          = 0x6DB67246u,
	kRcoItemTitleName         = 0x14FE29FDu,
	kRcoItemGameIcon          = 0x697BCB23u,
	kRcoItemMemberPlatform    = 0xCA323054u,

	/* Session top / detail / join / header child widgets */
	kRcoSessionTopRoot        = 0x00B4A6DCu,
	kRcoSessionTopIcon        = 0xF8995BA5u,
	kRcoSessionTopTitle       = 0x3C6DE1B7u,
	kRcoSessionTopName        = 0x3C6FA28Eu,
	kRcoSessionTopPlatforms   = 0xB695629Du,
	kRcoSessionJoinBtn        = 0xB94E7A1Cu,
	kRcoSessionElapsedTime    = 0xD450D807u,
	kRcoSessionMemberCount    = 0x9B7C1FECu,
	kRcoSessionStatusText     = 0x48A3661Du,
	kRcoSessionImage          = 0x0E762927u,
	kRcoSessionHeaderText     = 0x7BB5BAA2u,

	/* Textures, styles & localized strings */
	kRcoStylePlatformPlane    = 0x30FF3FEEu,
	kRcoTexDefaultAvatar      = 0xAA3E58D1u,
	kRcoTexDefaultGameIcon    = 0x9EA236FCu,
	kRcoTexStatusUnknown      = 0x5192B4C9u,
	kRcoTexStatusOffline      = 0xE9C9F599u,
	kRcoTexStatusStandby      = 0xE0BAFF88u,
	kRcoTexStatusOnline       = 0x03E4E78Du,
	kRcoTexStatusBlocked      = 0x731FF63Bu,
	kRcoTexPlatVita           = 0x8EECD0B0u,
	kRcoTexPlatPs4            = 0xEA391626u,
	kRcoTexPlatPs3            = 0x6EEEA1DCu,
	kRcoTexPartyIcon          = 0x0E6B50B8u,
	kRcoTexSessionGameVita    = 0x47A33C41u,
	kRcoTexSessionGameOther   = 0x9EBB8931u,
	kRcoStrTrophyDash         = 0xAF471967u,
	kRcoStrRelationReqSent    = 0x12133A03u,
	kRcoStrRelationReqRecv    = 0x185AD731u,
	kRcoStrRelationBlocked    = 0x3667EE95u,
	kRcoStrPartyLabel         = 0xE4A744BBu
};

/* 0x81013314: Position platform icon right after rendered game-title text */
static void OnTextLineAdjust(int32_t type, Handler *self, Event *e, void *userData)
{
	(void)type;
	(void)e;
	(void)userData;
	Text *textWidget = static_cast<Text *>(self);
	TextLayoutLineInfo lineInfo;
	if (textWidget->GetLineInfo(0, lineInfo) >= 0) {
		Widget *platIcon = textWidget->GetChild(0);
		if (platIcon != NULL) {
			platIcon->SetPos(v4(lineInfo.frame.extract_z() + 8.0f, 0.0f, 0.0f, 0.0f),
					 NULL, 0x10000, 0, 0.0f, NULL, NULL);
			platIcon->Show(0xFF, NULL, NULL, 0.0f);
			textWidget->DeleteEventCallback(Handler::CB_STATE_READY,
							OnTextLineAdjust, NULL);
		}
	}
}

/* 0x810162dc: Expand Session2 detail cell height for multi-line session status */
static void OnSessionDescResize(int32_t type, Handler *self, Event *e, void *userData)
{
	(void)e;
	Text *textWidget = static_cast<Text *>(self);
	uint32_t lineCount = 0;
	if (textWidget->GetLineCount(lineCount) >= 0) {
		if (lineCount > 1u) {
			float linePitch = 0.0f;
			textWidget->GetLayoutAttribute(TextLayoutAttribute_LinePitch, linePitch);
			float targetH = static_cast<float>(lineCount - 1u) * linePitch + 227.0f;
			ListItem *item = static_cast<ListItem *>(userData);
			v4 sz = *item->GetSize(0);
			if (targetH > sz.extract_y()) {
				sz.set_y(targetH);
				item->SetSize(sz, NULL, 0x10004, 0, 0.0f, NULL, NULL);
				ListView *lv = item->GetListView();
				int32_t seg = item->GetSegmentIndex();
				lv->SetSegmentLayoutType(seg, ListView::LAYOUT_TYPE_LIST_VARIABLE);
				lv->SetCellSize(seg, 0, sz);
			}
		}
		textWidget->Show(0xFF, NULL, NULL, 0.0f);
		textWidget->DeleteEventCallback(type, OnSessionDescResize, userData);
	}
}

} /* namespace */

/* ---------------- FriendList Item Creator / Binder / Disposer (0x81013406..0x81014990) ---------------- */

/* 0x81013406 */
ListItem *CreateFriendListItem(Widget *parent)
{
	if (OpenProfileTemplate(parent, IDParam(kRcoTmplFriendListItem),
				Plugin::TemplateOpenParam()) < 0)
		return NULL;
	ListItem *item = static_cast<ListItem *>(parent->FindChild(IDParam(kRcoItemRoot), 0));
	item->m_name.m_idhash = 0;
	Widget *rowBtn = item->GetChild(0);
	rowBtn->SetHitBox(3, v4(900.0f, 80.0f, 0.0f, 0.0f),
			  v4(-30.0f, 0.0f, 0.0f, 0.0f));
	return item;
}

/* 0x8101359c */
void BindFriendListItem(Widget *widget, const FriendUserProfile &profile)
{
	int32_t relation = profile.m_relation;
	DrawObj *bgObj = widget->GetDrawObj(0);
	if (bgObj != NULL) {
		uint32_t bgColor = profile.m_panelBgColor;
		if (bgObj->m_color != bgColor && bgColor != FRIEND_SELECT_DEFAULT_PANEL_COLOR) {
			widget->SetMetaAlpha(0.5f, NULL, 65539, 0, 0.0f, NULL, NULL);
			Timer *fadeTimer = new Timer(200.0f, 0, 0, -1, NULL);
			widget->SetMetaAlpha(1.0f, fadeTimer, 65539, 0, 0.0f, NULL, NULL);
		}
		bgObj->m_color = bgColor;
	}

	Widget *panelImg = widget->FindChild(IDParam(kRcoItemPanelImage), 0);
	if (panelImg != NULL) {
		intrusive_ptr<Surface> curTex;
		panelImg->GetTexture(curTex);
		if (curTex.get() == NULL)
			panelImg->Hide(0xFF, NULL, NULL, 0.0f);
		if (!profile.m_panelUrl.empty())
			FriendLibRequestWidgetImage(profile.m_panelUrl.c_str(), panelImg);
	}

	Widget *selfBadge = widget->FindChild(IDParam(kRcoItemSelfBadge), 0);
	if (selfBadge != NULL) {
		if (relation == FRIEND_RELATION_SELF) {
			selfBadge->Show(0xFF, NULL, NULL, 0.0f);
			v4 pos = profile.m_isPlus ? v4(-400.0f, 0.0f, 0.0f, 0.0f)
						  : v4(-360.0f, 0.0f, 0.0f, 0.0f);
			selfBadge->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
		} else {
			selfBadge->Hide(0xFF, NULL, NULL, 0.0f);
		}
	}

	Widget *plusIcon = widget->FindChild(IDParam(kRcoItemPlusIcon), 0);
	if (plusIcon != NULL) {
		if (profile.m_isPlus)
			plusIcon->Show(0xFF, NULL, NULL, 0.0f);
		else
			plusIcon->Hide(0xFF, NULL, NULL, 0.0f);
	}

	Widget *avatar = widget->FindChild(IDParam(kRcoItemAvatar), 0);
	if (avatar != NULL) {
		intrusive_ptr<Surface> curTex;
		avatar->GetTexture(curTex);
		if (curTex.get() == NULL)
			avatar->SetTexture(GetProfileTexture(kRcoTexDefaultAvatar));
		if (!profile.m_avatarUrl.empty())
			FriendLibRequestWidgetImage(profile.m_avatarUrl.c_str(), avatar);
	}

	Widget *onlineIdText = widget->FindChild(IDParam(kRcoItemOnlineId), 0);
	if (onlineIdText != NULL) {
		wstring idStr;
		Utf8ToUtf16(profile.m_npId.handle.data, &idStr);
		onlineIdText->SetString(wstring(idStr.c_str()));
	}

	Widget *statusIcon = widget->FindChild(IDParam(kRcoItemStatusIcon), 0);
	if (statusIcon != NULL) {
		uint32_t statusTexHash = 0;
		bool showStatus = false;
		if (relation == 5) {
			statusTexHash = kRcoTexStatusBlocked;
			showStatus = true;
		} else if (relation >= FRIEND_RELATION_SELF && relation <= FRIEND_RELATION_FRIEND) {
			if (profile.m_onlineStatus == FRIEND_STATUS_UNKNOWN) {
				statusTexHash = kRcoTexStatusUnknown;
				showStatus = true;
			} else if (profile.m_onlineStatus == FRIEND_STATUS_OFFLINE) {
				statusTexHash = kRcoTexStatusOffline;
				showStatus = true;
			} else if (profile.m_onlineStatus == FRIEND_STATUS_STANDBY) {
				statusTexHash = kRcoTexStatusStandby;
				showStatus = true;
			} else if (profile.m_onlineStatus == FRIEND_STATUS_ONLINE) {
				statusTexHash = kRcoTexStatusOnline;
				showStatus = true;
			}
		}
		if (showStatus) {
			statusIcon->SetTexture(GetProfileTexture(statusTexHash));
			statusIcon->Show(0xFF, NULL, NULL, 0.0f);
		} else {
			statusIcon->Hide(0xFF, NULL, NULL, 0.0f);
		}
	}

	Widget *presGroup = widget->FindChild(IDParam(kRcoItemPresenceGroup), 0);
	Widget *presText = widget->FindChild(IDParam(kRcoItemPresenceText), 0);
	Widget *platIcon = widget->FindChild(IDParam(kRcoItemPlatformIcon), 0);
	if (presGroup != NULL && presText != NULL && platIcon != NULL) {
		if ((relation == FRIEND_RELATION_SELF || relation == FRIEND_RELATION_FRIEND) &&
		    !profile.m_gameTitleName.empty()) {
			presGroup->Show(0xFF, NULL, NULL, 0.0f);
			SetPlatformIconWidget(platIcon, profile.m_platform);
			platIcon->Show(0xFF, NULL, NULL, 0.0f);
			wstring titleW;
			Utf8ToUtf16(profile.m_gameTitleName, &titleW);
			presText->SetString(wstring(titleW.c_str()));
			presText->Show(0xFF, NULL, NULL, 0.0f);
			if (presText->m_state != 0) {
				platIcon->Hide(0xFF, NULL, NULL, 0.0f);
				presText->AddEventListener(
					Handler::CB_STATE_READY,
					new EventCBListener(OnTextLineAdjust, NULL), false);
			}
		} else {
			presGroup->Hide(0xFF, NULL, NULL, 0.0f);
			platIcon->Hide(0xFF, NULL, NULL, 0.0f);
			presText->SetString(wstring());
			presText->Hide(0xFF, NULL, NULL, 0.0f);
		}
	}

	int32_t trophyLevel = profile.m_trophyLevel;
	Widget *trophyIcon = widget->FindChild(IDParam(kRcoItemTrophyIcon), 0);
	Widget *trophyText = widget->FindChild(IDParam(kRcoItemTrophyText), 0);
	if (trophyIcon != NULL && trophyText != NULL) {
		if ((relation == FRIEND_RELATION_SELF || relation == FRIEND_RELATION_FRIEND) &&
		    trophyLevel >= 0) {
			trophyIcon->Show(0xFF, NULL, NULL, 0.0f);
			if (trophyLevel != 0) {
				FriendLibSetNumberText(trophyText, trophyLevel, 3);
			} else {
				const wchar_t *dash = GetProfileString(kRcoStrTrophyDash);
				trophyText->SetString(wstring(dash));
			}
			trophyText->Show(0xFF, NULL, NULL, 0.0f);
		} else {
			trophyIcon->Hide(0xFF, NULL, NULL, 0.0f);
			trophyText->SetString(wstring());
			trophyText->Hide(0xFF, NULL, NULL, 0.0f);
		}
	}

	Widget *relationText = widget->FindChild(IDParam(kRcoItemRelationText), 0);
	if (relationText != NULL) {
		uint32_t relHash = 0;
		if (relation == 3)
			relHash = kRcoStrRelationReqSent;
		else if (relation == 4)
			relHash = kRcoStrRelationReqRecv;
		else if (relation == 5)
			relHash = kRcoStrRelationBlocked;

		if (relHash != 0) {
			const wchar_t *relStr = GetProfileString(relHash);
			relationText->SetString(wstring(relStr));
			relationText->Show(0xFF, NULL, NULL, 0.0f);
		} else {
			relationText->SetString(wstring());
			relationText->Hide(0xFF, NULL, NULL, 0.0f);
		}
	}
}

/* 0x810145c4 */
void DisposeFriendListItem(Widget *widget, const FriendUserProfile &profile)
{
	if (!profile.m_panelUrl.empty()) {
		Widget *panelImg = widget->FindChild(IDParam(kRcoItemPanelImage), 0);
		if (panelImg != NULL) {
			FriendLibCancelWidgetImage(profile.m_panelUrl.c_str(), panelImg);
			panelImg->SetTexture(intrusive_ptr<Surface>());
		}
	}
	if (!profile.m_avatarUrl.empty()) {
		Widget *avatar = widget->FindChild(IDParam(kRcoItemAvatar), 0);
		if (avatar != NULL) {
			FriendLibCancelWidgetImage(profile.m_avatarUrl.c_str(), avatar);
			avatar->SetTexture(intrusive_ptr<Surface>());
		}
	}
	Widget *onlineIdText = widget->FindChild(IDParam(kRcoItemOnlineId), 0);
	if (onlineIdText != NULL)
		onlineIdText->SetString(wstring());

	Widget *presText = widget->FindChild(IDParam(kRcoItemPresenceText), 0);
	if (presText != NULL)
		presText->SetString(wstring());

	Widget *trophyText = widget->FindChild(IDParam(kRcoItemTrophyText), 0);
	if (trophyText != NULL)
		trophyText->SetString(wstring());

	Widget *relationText = widget->FindChild(IDParam(kRcoItemRelationText), 0);
	if (relationText != NULL)
		relationText->SetString(wstring());
}

/* ---------------- History (Played With) Item Creator / Binder / Disposer (0x81014990..0x810155e6) ---------------- */

/* 0x81014990 */
ListItem *CreateHistoryItem(Widget *parent)
{
	if (OpenProfileTemplate(parent, IDParam(kRcoTmplHistoryItem),
				Plugin::TemplateOpenParam()) < 0)
		return NULL;
	ListItem *item = static_cast<ListItem *>(parent->FindChild(IDParam(kRcoItemRoot), 0));
	item->m_name.m_idhash = 0;
	Widget *rowBtn = item->GetChild(0);
	rowBtn->SetHitBox(3, v4(900.0f, 80.0f, 0.0f, 0.0f),
			  v4(-30.0f, 0.0f, 0.0f, 0.0f));
	return item;
}

/* 0x81014b24 */
void BindHistoryItem(Widget *widget, const MyHistoryListItem &item)
{
	DrawObj *bgObj = widget->GetDrawObj(0);
	if (bgObj != NULL) {
		uint32_t bgColor = item.m_panelBgColor;
		if (bgObj->m_color != bgColor && bgColor != FRIEND_SELECT_DEFAULT_PANEL_COLOR) {
			widget->SetMetaAlpha(0.5f, NULL, 65539, 0, 0.0f, NULL, NULL);
			Timer *fadeTimer = new Timer(200.0f, 0, 0, -1, NULL);
			widget->SetMetaAlpha(1.0f, fadeTimer, 65539, 0, 0.0f, NULL, NULL);
		}
		bgObj->m_color = bgColor;
	}

	Widget *panelImg = widget->FindChild(IDParam(kRcoItemPanelImage), 0);
	if (panelImg != NULL) {
		intrusive_ptr<Surface> curTex;
		panelImg->GetTexture(curTex);
		if (curTex.get() == NULL)
			panelImg->Hide(0xFF, NULL, NULL, 0.0f);
		if (!item.m_panelUrl.empty())
			FriendLibRequestWidgetImage(item.m_panelUrl.c_str(), panelImg);
	}

	Widget *plusIcon = widget->FindChild(IDParam(kRcoItemPlusIcon), 0);
	if (plusIcon != NULL) {
		if (item.m_isPlus)
			plusIcon->Show(0xFF, NULL, NULL, 0.0f);
		else
			plusIcon->Hide(0xFF, NULL, NULL, 0.0f);
	}

	Widget *avatar = widget->FindChild(IDParam(kRcoItemAvatar), 0);
	if (avatar != NULL) {
		intrusive_ptr<Surface> curTex;
		avatar->GetTexture(curTex);
		if (curTex.get() == NULL)
			avatar->SetTexture(GetProfileTexture(kRcoTexDefaultAvatar));
		if (!item.m_avatarUrl.empty())
			FriendLibRequestWidgetImage(item.m_avatarUrl.c_str(), avatar);
	}

	Widget *onlineIdText = widget->FindChild(IDParam(kRcoItemOnlineId), 0);
	Widget *friendBadge = widget->FindChild(IDParam(kRcoItemFriendBadge), 0);
	if (onlineIdText != NULL && friendBadge != NULL) {
		if (item.m_relation == FRIEND_RELATION_FRIEND) {
			friendBadge->Show(0xFF, NULL, NULL, 0.0f);
			onlineIdText->SetPos(v4(-223.0f, 14.0f, 0.0f, 0.0f), NULL,
					     0x10000, 0, 0.0f, NULL, NULL);
		} else {
			friendBadge->Hide(0xFF, NULL, NULL, 0.0f);
			onlineIdText->SetPos(v4(-248.0f, 14.0f, 0.0f, 0.0f), NULL,
					     0x10000, 0, 0.0f, NULL, NULL);
		}
		wstring idStr;
		Utf8ToUtf16(item.m_npId.handle.data, &idStr);
		onlineIdText->SetString(wstring(idStr.c_str()));
	}

	Widget *timeText = widget->FindChild(IDParam(kRcoItemTimeText), 0);
	if (timeText != NULL) {
		paf::rtc::Tick tick = item.m_timestamp;
		wstring timeW = shellTickText(&tick, true);
		timeText->SetString(timeW);
	}

	Widget *titleText = widget->FindChild(IDParam(kRcoItemTitleName), 0);
	if (titleText != NULL) {
		wstring titleW;
		Utf8ToUtf16(item.m_titleName, &titleW);
		titleText->SetString(wstring(titleW.c_str()));
	}
}

/* 0x810152be */
void DisposeHistoryItem(Widget *widget, const MyHistoryListItem &item)
{
	if (!item.m_panelUrl.empty()) {
		Widget *panelImg = widget->FindChild(IDParam(kRcoItemPanelImage), 0);
		if (panelImg != NULL) {
			FriendLibCancelWidgetImage(item.m_panelUrl.c_str(), panelImg);
			panelImg->SetTexture(intrusive_ptr<Surface>());
		}
	}
	if (!item.m_avatarUrl.empty()) {
		Widget *avatar = widget->FindChild(IDParam(kRcoItemAvatar), 0);
		if (avatar != NULL) {
			FriendLibCancelWidgetImage(item.m_avatarUrl.c_str(), avatar);
			avatar->SetTexture(intrusive_ptr<Surface>());
		}
	}
	Widget *onlineIdText = widget->FindChild(IDParam(kRcoItemOnlineId), 0);
	if (onlineIdText != NULL)
		onlineIdText->SetString(wstring());

	Widget *timeText = widget->FindChild(IDParam(kRcoItemTimeText), 0);
	if (timeText != NULL)
		timeText->SetString(wstring());

	Widget *titleText = widget->FindChild(IDParam(kRcoItemTitleName), 0);
	if (titleText != NULL)
		titleText->SetString(wstring());
}

/* ---------------- MyHistory Item Creator / Binder / Disposer (0x810155e6..0x81015c64) ---------------- */

/* 0x810155e6 */
ListItem *CreateMyHistoryItem(Widget *parent)
{
	if (OpenProfileTemplate(parent, IDParam(kRcoTmplMyHistoryItem),
				Plugin::TemplateOpenParam()) < 0)
		return NULL;
	ListItem *item = static_cast<ListItem *>(parent->FindChild(IDParam(kRcoItemRoot), 0));
	item->m_name.m_idhash = 0;
	Widget *rowBtn = item->GetChild(0);
	rowBtn->SetHitBox(3, v4(900.0f, 80.0f, 0.0f, 0.0f),
			  v4(-30.0f, 0.0f, 0.0f, 0.0f));
	return item;
}

/* 0x8101577c */
void BindMyHistoryItem(Widget *widget, const HistoryListItem &item)
{
	Widget *gameIcon = widget->FindChild(IDParam(kRcoItemGameIcon), 0);
	if (gameIcon != NULL) {
		intrusive_ptr<Surface> curTex;
		gameIcon->GetTexture(curTex);
		if (curTex.get() == NULL)
			gameIcon->SetTexture(GetProfileTexture(kRcoTexDefaultGameIcon));
		if (!item.m_iconPath.empty())
			FriendLibRequestWidgetImage(item.m_iconPath.c_str(), gameIcon);
	}

	Widget *titleText = widget->FindChild(IDParam(kRcoItemTitleName), 0);
	if (titleText != NULL) {
		wstring titleW;
		Utf8ToUtf16(item.m_titleName, &titleW);
		titleText->SetString(wstring(titleW.c_str()));
	}

	Widget *timeText = widget->FindChild(IDParam(kRcoItemTimeText), 0);
	if (timeText != NULL) {
		paf::rtc::Tick tick = item.m_timestamp;
		wstring timeW = shellTickText(&tick, true);
		timeText->SetString(timeW);
	}
}

/* 0x81015a6a */
void DisposeMyHistoryItem(Widget *widget, const HistoryListItem &item)
{
	if (!item.m_iconPath.empty()) {
		Widget *gameIcon = widget->FindChild(IDParam(kRcoItemGameIcon), 0);
		if (gameIcon != NULL) {
			FriendLibCancelWidgetImage(item.m_iconPath.c_str(), gameIcon);
			gameIcon->SetTexture(intrusive_ptr<Surface>());
		}
	}
	Widget *titleText = widget->FindChild(IDParam(kRcoItemTitleName), 0);
	if (titleText != NULL)
		titleText->SetString(wstring());

	Widget *timeText = widget->FindChild(IDParam(kRcoItemTimeText), 0);
	if (timeText != NULL)
		timeText->SetString(wstring());
}

/* ---------------- ProfileListItemFactory (0x81015c64..0x81016004) ---------------- */

/* 0x81015c64 */
ProfileListItemFactory::ProfileListItemFactory(
	FuncCallback1<ListItem *, Widget *> *createCb,
	Callback2<Widget *, int32_t> *bindCb,
	Callback2<Widget *, int32_t> *disposeCb,
	Callback1<int32_t> *selectCb)
	: m_createCb(createCb),
	  m_bindCb(bindCb),
	  m_disposeCb(disposeCb),
	  m_selectCb(selectCb),
	  m_recycled(),
	  m_stopped(false)
{
}

/* 0x81015cc8 / 0x81015d36 */
ProfileListItemFactory::~ProfileListItemFactory()
{
	if (m_createCb != NULL)
		delete m_createCb;
	if (m_bindCb != NULL)
		delete m_bindCb;
	if (m_disposeCb != NULL)
		delete m_disposeCb;
	if (m_selectCb != NULL)
		delete m_selectCb;
}

/* 0x81015d46 */
void ProfileListItemFactory::Stop()
{
	if (m_createCb != NULL) {
		delete m_createCb;
		m_createCb = NULL;
	}
	if (m_bindCb != NULL) {
		delete m_bindCb;
		m_bindCb = NULL;
	}
	if (m_disposeCb != NULL) {
		delete m_disposeCb;
		m_disposeCb = NULL;
	}
	if (m_selectCb != NULL) {
		delete m_selectCb;
		m_selectCb = NULL;
	}
	m_stopped = true;
}

/* 0x81015d8a */
ListItem *ProfileListItemFactory::Create(ItemFactory::CreateParam &param)
{
	if (m_stopped)
		return NULL;

	ListItem *item = NULL;
	if (m_recycled.size() != 0) {
		item = m_recycled.front();
		m_recycled.pop_front();
		item->SetParent(param.m_parent, NULL, 0);
		item->Show(0xFF, NULL, NULL, 0.0f);
	} else if (m_createCb != NULL) {
		item = m_createCb->Invoke(param.m_parent);
	}
	if (item == NULL)
		return NULL;

	Widget *rowBtn = item->GetChild(0);
	int32_t cellIdx = param.m_cell;
	rowBtn->AddEventListener(
		ButtonBase::CB_BTN_DECIDE,
		new MemberEventListener<ProfileListItemFactory>(
			this, &ProfileListItemFactory::OnItemDecide,
			reinterpret_cast<void *>(static_cast<intptr_t>(cellIdx))),
		false);

	if (m_bindCb != NULL)
		m_bindCb->Invoke(rowBtn, cellIdx);

	item->SetMetaAlpha(0.0f, NULL, 65539, 0, 0.0f, NULL, NULL);
	Timer *fadeTimer = new Timer(200.0f, 0, 0, -1, NULL);
	item->SetMetaAlpha(1.0f, fadeTimer, 65539, 0, 0.0f, NULL, NULL);
	return item;
}

/* 0x81015f1c */
void ProfileListItemFactory::Dispose(ItemFactory::DisposeParam &param)
{
	if (m_stopped)
		return;
	int32_t cellIdx = param.m_cell;
	ListItem *item = param.m_item;
	Widget *rowBtn = item->GetChild(0);
	if (m_disposeCb != NULL)
		m_disposeCb->Invoke(rowBtn, cellIdx);

	rowBtn->DeleteEventListener(ButtonBase::CB_BTN_DECIDE, NULL);
	item->SetPos(v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
	item->Hide(0xFF, NULL, NULL, 0.0f);
	item->SetParent(item->m_scene, NULL, 0);
	m_recycled.push_back(item);
}

/* 0x81015ff4 */
void ProfileListItemFactory::OnItemDecide(int32_t type, Handler *self, Event *e, void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	if (m_selectCb != NULL)
		m_selectCb->Invoke(static_cast<int32_t>(reinterpret_cast<intptr_t>(userData)));
}

/* ---------------- Shared Platform Icon Helpers (0x81016004..0x810162dc) ---------------- */

/* 0x81016004 */
Widget *CreatePlatformIconPlane(Widget *parent, int32_t platform)
{
	uint32_t texHash = 0;
	if (platform == FRIEND_PLATFORM_PSVITA)
		texHash = kRcoTexPlatVita;
	else if (platform == FRIEND_PLATFORM_PS4)
		texHash = kRcoTexPlatPs4;
	else if (platform == FRIEND_PLATFORM_PS3)
		texHash = kRcoTexPlatPs3;
	else
		return NULL;

	Widget *plane = CreateProfileWidget(parent, Plane::TypeName(),
					    IDParam(0u), IDParam(kRcoStylePlatformPlane));
	if (plane == NULL)
		return NULL;
	plane->SetAdjust(2, 2, 2);
	plane->SetTexture(GetProfileTexture(texHash));
	return plane;
}

/* 0x810161c0 */
void SetPlatformIconWidget(Widget *widget, int32_t platform)
{
	uint32_t texHash = 0;
	if (platform == FRIEND_PLATFORM_PSVITA)
		texHash = kRcoTexPlatVita;
	else if (platform == FRIEND_PLATFORM_PS4)
		texHash = kRcoTexPlatPs4;
	else if (platform == FRIEND_PLATFORM_PS3)
		texHash = kRcoTexPlatPs3;

	if (texHash != 0) {
		widget->SetTexture(GetProfileTexture(texHash));
		widget->SetMetaAlpha(1.0f, NULL, 65539, 0, 0.0f, NULL, NULL);
	} else {
		widget->SetTexture(intrusive_ptr<Surface>());
		widget->SetMetaAlpha(0.0f, NULL, 65539, 0, 0.0f, NULL, NULL);
	}
}

/* ---------------- SessionListItemFactory (0x8101641c..0x81016aca) ---------------- */

/* 0x8101641c */
SessionListItemFactory::SessionListItemFactory(
	FuncCallback2<ListItem *, Widget *, int32_t> *createCb,
	Callback3<Widget *, int32_t, int32_t> *bindCb,
	Callback3<Widget *, int32_t, int32_t> *disposeCb,
	Callback1<int32_t> *selectCb)
	: m_createCb(createCb),
	  m_bindCb(bindCb),
	  m_disposeCb(disposeCb),
	  m_selectCb(selectCb),
	  m_recycled(),
	  m_stopped(false)
{
}

/* 0x81016480 / 0x810164ee */
SessionListItemFactory::~SessionListItemFactory()
{
	if (m_createCb != NULL)
		delete m_createCb;
	if (m_bindCb != NULL)
		delete m_bindCb;
	if (m_disposeCb != NULL)
		delete m_disposeCb;
	if (m_selectCb != NULL)
		delete m_selectCb;
}

/* 0x810164fe */
void SessionListItemFactory::InsertAllCells(ListView *listView, const ProfileSessionBase *session)
{
	if (session == NULL)
		return;
	Widget *topGroup = listView->m_scene->FindChild(IDParam(kRcoPageGroupTop), 0);
	if (topGroup != NULL && m_bindCb != NULL)
		m_bindCb->Invoke(topGroup, -1, 0);

	listView->InsertCell(0, 0, 1);
	listView->InsertCell(1, 0, 1);
	listView->InsertCell(2, 0, 1);
	listView->InsertCell(3, 0, static_cast<uint32_t>(session->m_members.size()));
}

/* 0x810165e0 */
void SessionListItemFactory::ClearAllCells(ListView *listView)
{
	for (int32_t seg = 0; seg < 4; ++seg)
		listView->DeleteCell(seg, 0, listView->GetCellNum(seg));

	Widget *topGroup = listView->m_scene->FindChild(IDParam(kRcoPageGroupTop), 0);
	if (topGroup != NULL && m_disposeCb != NULL)
		m_disposeCb->Invoke(topGroup, -1, 0);
}

/* 0x810166aa */
void SessionListItemFactory::Stop()
{
	if (m_createCb != NULL) {
		delete m_createCb;
		m_createCb = NULL;
	}
	if (m_bindCb != NULL) {
		delete m_bindCb;
		m_bindCb = NULL;
	}
	if (m_disposeCb != NULL) {
		delete m_disposeCb;
		m_disposeCb = NULL;
	}
	if (m_selectCb != NULL) {
		delete m_selectCb;
		m_selectCb = NULL;
	}
	m_stopped = true;
}

/* 0x810166ee */
ListItem *SessionListItemFactory::CreateMemberCell(Widget *parent, int32_t segment, int32_t cell)
{
	ListItem *item = NULL;
	if (m_recycled.size() != 0) {
		item = m_recycled.front();
		m_recycled.pop_front();
		item->SetParent(parent, NULL, 0);
		item->Show(0xFF, NULL, NULL, 0.0f);
	} else {
		if (m_createCb == NULL)
			return NULL;
		item = m_createCb->Invoke(parent, segment);
		if (item == NULL)
			return NULL;
	}

	Widget *rowBtn = item->GetChild(0);
	rowBtn->AddEventListener(
		ButtonBase::CB_BTN_DECIDE,
		new MemberEventListener<SessionListItemFactory>(
			this, &SessionListItemFactory::OnMemberDecide,
			reinterpret_cast<void *>(static_cast<intptr_t>(cell))),
		false);

	if (m_bindCb != NULL)
		m_bindCb->Invoke(rowBtn, segment, cell);
	return item;
}

/* 0x810167ea */
ListItem *SessionListItemFactory::CreateFixedCell(Widget *parent, int32_t segment, int32_t cell)
{
	if (m_createCb == NULL)
		return NULL;
	ListItem *item = m_createCb->Invoke(parent, segment);
	if (item == NULL)
		return NULL;

	if (m_bindCb != NULL)
		m_bindCb->Invoke(item, segment, cell);

	ListView *lv = static_cast<ListView *>(
		parent->m_scene->FindChild(IDParam(kRcoListView), 0));
	lv->SetSegmentLayoutType(segment, ListView::LAYOUT_TYPE_LIST_VARIABLE);
	lv->SetCellSize(segment, 0, *item->GetSize(0));
	return item;
}

/* 0x810168cc */
ListItem *SessionListItemFactory::Create(ItemFactory::CreateParam &param)
{
	if (m_stopped)
		return NULL;

	ListItem *item = NULL;
	int32_t seg = param.m_segment;
	int32_t cell = param.m_cell;
	if (seg >= 0 && seg <= 2)
		item = CreateFixedCell(param.m_parent, seg, cell);
	else if (seg == 3)
		item = CreateMemberCell(param.m_parent, seg, cell);
	else
		return NULL;

	if (item == NULL)
		return NULL;

	item->SetMetaAlpha(0.0f, NULL, 65539, 0, 0.0f, NULL, NULL);
	Timer *fadeTimer = new Timer(200.0f, 0, 0, -1, NULL);
	item->SetMetaAlpha(1.0f, fadeTimer, 65539, 0, 0.0f, NULL, NULL);
	return item;
}

/* 0x8101699e */
void SessionListItemFactory::DisposeMemberCell(ListItem *item, int32_t segment, int32_t cell)
{
	Widget *rowBtn = item->GetChild(0);
	if (m_disposeCb != NULL)
		m_disposeCb->Invoke(rowBtn, segment, cell);

	rowBtn->DeleteEventListener(ButtonBase::CB_BTN_DECIDE, NULL);
	item->SetPos(v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
	item->Hide(0xFF, NULL, NULL, 0.0f);
	item->SetParent(item->m_scene, NULL, 0);
	m_recycled.push_back(item);
}

/* 0x81016a7a */
void SessionListItemFactory::Dispose(ItemFactory::DisposeParam &param)
{
	if (m_stopped)
		return;
	int32_t seg = param.m_segment;
	if (seg >= 0 && seg <= 2) {
		if (m_disposeCb != NULL)
			m_disposeCb->Invoke(param.m_item, seg, param.m_cell);
		param.m_item->DestroyWidget();
	} else if (seg == 3) {
		DisposeMemberCell(param.m_item, seg, param.m_cell);
	}
}

/* 0x81016aba */
void SessionListItemFactory::OnMemberDecide(int32_t type, Handler *self, Event *e, void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	if (m_selectCb != NULL)
		m_selectCb->Invoke(static_cast<int32_t>(reinterpret_cast<intptr_t>(userData)));
}

/* ---------------- Session1 Top & Detail Binders (0x81016aca..0x81017256) ---------------- */

/* 0x81016aca */
void BindSession1Top(Widget *parent, const ProfileSessionBase &session)
{
	Plugin::TemplateOpenParam tmplParam;
	if (OpenProfileTemplate(parent, IDParam(kRcoTmplSessionTop), tmplParam) < 0)
		return;

	Widget *root = parent->FindChild(IDParam(kRcoSessionTopRoot), 0);
	Widget *icon = root->FindChild(IDParam(kRcoSessionTopIcon), 0);
	if (icon != NULL)
		icon->SetTexture(GetProfileTexture(kRcoTexPartyIcon));

	Widget *title = root->FindChild(IDParam(kRcoSessionTopTitle), 0);
	if (title != NULL)
		title->SetString(wstring(GetProfileString(kRcoStrPartyLabel)));

	Widget *nameText = root->FindChild(IDParam(kRcoSessionTopName), 0);
	if (nameText != NULL) {
		wstring nameW;
		Utf8ToUtf16(session.m_sessionName, &nameW);
		nameText->SetString(wstring(nameW.c_str()));
	}

	Widget *platBox = root->FindChild(IDParam(kRcoSessionTopPlatforms), 0);
	if (platBox != NULL) {
		size_t count = session.m_availablePlatforms.size();
		for (size_t i = 0; i < count; ++i)
			CreatePlatformIconPlane(platBox, session.m_availablePlatforms[i]);
	}
}

/* 0x81016f32 */
void DisposeSession1Top(Widget *parent)
{
	Widget *root = parent->FindChild(IDParam(kRcoSessionTopRoot), 0);
	if (root != NULL) {
		Widget *joinBtn = root->FindChild(IDParam(kRcoSessionJoinBtn), 0);
		if (joinBtn != NULL)
			joinBtn->DeleteEventListener(ButtonBase::CB_BTN_DECIDE, NULL);
		root->DestroyWidget();
	}
}

/* 0x81017036 */
ListItem *CreateSession1DetailCell(Widget *parent)
{
	Plugin::TemplateOpenParam tmplParam;
	if (OpenProfileTemplate(parent, IDParam(kRcoTmplSession1Detail), tmplParam) < 0)
		return NULL;
	ListItem *item = static_cast<ListItem *>(parent->FindChild(IDParam(kRcoItemRoot), 0));
	item->m_name.m_idhash = 0;
	return item;
}

/* 0x81017134 */
void BindSession1Detail(Widget *widget, const ProfileSessionBase &session)
{
	Widget *timeText = widget->FindChild(IDParam(kRcoSessionElapsedTime), 0);
	if (timeText != NULL) {
		paf::rtc::DateTime dt;
		FriendLibCalcElapsedDateTime(&dt, &session.m_createTimestamp);
		FriendLibSetTimeText(timeText, &dt);
	}

	Widget *countText = widget->FindChild(IDParam(kRcoSessionMemberCount), 0);
	if (countText != NULL) {
		FriendLibSetFractionText(countText, session.m_maxUser,
					 static_cast<int32_t>(session.m_members.size()), 3);
	}
}

/* 0x81017254 */
void DisposeSession1Detail(Widget *widget)
{
	(void)widget;
}

/* ---------------- Session2 Top & Detail Binders (0x81017256..0x81017c72) ---------------- */

/* 0x81017256 */
void BindSession2Top(Widget *parent, const ProfileSessionInfo &session)
{
	Plugin::TemplateOpenParam tmplParam;
	if (OpenProfileTemplate(parent, IDParam(kRcoTmplSessionTop), tmplParam) < 0)
		return;

	Widget *root = parent->FindChild(IDParam(kRcoSessionTopRoot), 0);
	Widget *icon = root->FindChild(IDParam(kRcoSessionTopIcon), 0);
	if (icon != NULL) {
		intrusive_ptr<Surface> curTex;
		icon->GetTexture(curTex);
		if (curTex.get() == NULL) {
			uint32_t defTex = (session.m_titlePlatform == FRIEND_PLATFORM_PSVITA)
						  ? kRcoTexSessionGameVita
						  : kRcoTexSessionGameOther;
			icon->SetTexture(GetProfileTexture(defTex));
		}
		if (!session.m_titleIconUrl.empty())
			FriendLibRequestWidgetImage(session.m_titleIconUrl.c_str(), icon);
	}

	Widget *title = root->FindChild(IDParam(kRcoSessionTopTitle), 0);
	if (title != NULL) {
		wstring titleW;
		Utf8ToUtf16(session.m_titleName, &titleW);
		title->SetString(wstring(titleW.c_str()));
	}

	Widget *nameText = root->FindChild(IDParam(kRcoSessionTopName), 0);
	if (nameText != NULL) {
		wstring nameW;
		Utf8ToUtf16(session.m_sessionName, &nameW);
		nameText->SetString(wstring(nameW.c_str()));
	}

	Widget *platBox = root->FindChild(IDParam(kRcoSessionTopPlatforms), 0);
	if (platBox != NULL) {
		size_t count = session.m_availablePlatforms.size();
		for (size_t i = 0; i < count; ++i)
			CreatePlatformIconPlane(platBox, session.m_availablePlatforms[i]);
	}
}

/* 0x810176bc */
void DisposeSession2Top(Widget *parent, const ProfileSessionInfo &session)
{
	Widget *root = parent->FindChild(IDParam(kRcoSessionTopRoot), 0);
	if (root != NULL) {
		Widget *joinBtn = root->FindChild(IDParam(kRcoSessionJoinBtn), 0);
		if (joinBtn != NULL)
			joinBtn->DeleteEventListener(ButtonBase::CB_BTN_DECIDE, NULL);
		if (!session.m_titleIconUrl.empty()) {
			Widget *icon = root->FindChild(IDParam(kRcoSessionTopIcon), 0);
			if (icon != NULL) {
				FriendLibCancelWidgetImage(session.m_titleIconUrl.c_str(), icon);
				icon->SetTexture(intrusive_ptr<Surface>());
			}
		}
		root->DestroyWidget();
	}
}

/* 0x81017852 */
ListItem *CreateSession2DetailCell(Widget *parent, const ProfileSessionInfo &session)
{
	uint32_t tmplHash = (session.m_sessionImage.get() != NULL)
				    ? kRcoTmplSession2DetailImg
				    : kRcoTmplSession2Detail;
	Plugin::TemplateOpenParam tmplParam;
	if (OpenProfileTemplate(parent, IDParam(tmplHash), tmplParam) < 0)
		return NULL;
	ListItem *item = static_cast<ListItem *>(parent->FindChild(IDParam(kRcoItemRoot), 0));
	item->m_name.m_idhash = 0;
	return item;
}

/* 0x81017970 */
void BindSession2Detail(Widget *widget, const ProfileSessionInfo &session)
{
	Widget *timeText = widget->FindChild(IDParam(kRcoSessionElapsedTime), 0);
	if (timeText != NULL) {
		paf::rtc::DateTime dt;
		FriendLibCalcElapsedDateTime(&dt, &session.m_createTimestamp);
		FriendLibSetTimeText(timeText, &dt);
	}

	Widget *countText = widget->FindChild(IDParam(kRcoSessionMemberCount), 0);
	if (countText != NULL) {
		FriendLibSetFractionText(countText, session.m_maxUser,
					 static_cast<int32_t>(session.m_members.size()), 3);
	}

	Widget *statusText = widget->FindChild(IDParam(kRcoSessionStatusText), 0);
	if (statusText != NULL) {
		statusText->Hide(0xFF, NULL, NULL, 0.0f);
		statusText->AddEventListener(
			Handler::CB_STATE_READY,
			new EventCBListener(OnSessionDescResize, widget), true);
		wstring statusW;
		Utf8ToUtf16(session.m_sessionStatus, &statusW);
		statusText->SetString(wstring(statusW.c_str()));
	}

	Widget *imgWidget = widget->FindChild(IDParam(kRcoSessionImage), 0);
	if (imgWidget != NULL)
		imgWidget->SetTexture(session.m_sessionImage);
}

/* 0x81017c70 */
void DisposeSession2Detail(Widget *widget)
{
	(void)widget;
}

/* ---------------- Shared Session Join, Header & Member Binders (0x81017c72..0x81018b58) ---------------- */

/* 0x81017c72 */
ListItem *CreateSessionJoinCell(Widget *parent)
{
	if (OpenProfileTemplate(parent, IDParam(kRcoTmplSessionJoin),
				Plugin::TemplateOpenParam()) < 0)
		return NULL;
	ListItem *item = static_cast<ListItem *>(parent->FindChild(IDParam(kRcoItemRoot), 0));
	item->m_name.m_idhash = 0;
	return item;
}

/* 0x81017d70 */
void BindSessionJoinBtn(Widget *widget, EventListener *listener)
{
	Widget *joinBtn = widget->FindChild(IDParam(kRcoSessionJoinBtn), 0);
	if (joinBtn != NULL && listener != NULL)
		joinBtn->AddEventListener(ButtonBase::CB_BTN_DECIDE, listener, false);
}

/* 0x81017e10 */
void DisposeSessionJoinBtn(Widget *widget)
{
	Widget *joinBtn = widget->FindChild(IDParam(kRcoSessionJoinBtn), 0);
	if (joinBtn != NULL)
		joinBtn->DeleteEventListener(ButtonBase::CB_BTN_DECIDE, NULL);
}

/* 0x81017eaa */
ListItem *CreateSessionHeaderCell(Widget *parent)
{
	if (OpenProfileTemplate(parent, IDParam(kRcoTmplSessionHeader),
				Plugin::TemplateOpenParam()) < 0)
		return NULL;
	ListItem *item = static_cast<ListItem *>(parent->FindChild(IDParam(kRcoItemRoot), 0));
	item->m_name.m_idhash = 0;
	return item;
}

/* 0x81017fa8 */
void BindSessionHeaderText(Widget *widget, const IDParam &textId)
{
	Widget *headerText = widget->FindChild(IDParam(kRcoSessionHeaderText), 0);
	if (headerText != NULL) {
		const wchar_t *str = GetProfileString(textId);
		headerText->SetString(wstring(str));
	}
}

/* 0x81018082 */
void DisposeSessionHeader(Widget *widget)
{
	(void)widget;
}

/* 0x81018084 */
ListItem *CreateSessionMemberItem(Widget *parent)
{
	if (OpenProfileTemplate(parent, IDParam(kRcoTmplSessionMemberItem),
				Plugin::TemplateOpenParam()) < 0)
		return NULL;
	ListItem *item = static_cast<ListItem *>(parent->FindChild(IDParam(kRcoItemRoot), 0));
	item->m_name.m_idhash = 0;
	Widget *rowBtn = item->GetChild(0);
	rowBtn->SetHitBox(3, v4(900.0f, 80.0f, 0.0f, 0.0f),
			  v4(-30.0f, 0.0f, 0.0f, 0.0f));
	return item;
}

/* 0x81018218 */
void BindSessionMemberFull(Widget *widget, const SessionMemberListItem &member)
{
	DrawObj *bgObj = widget->GetDrawObj(0);
	if (bgObj != NULL) {
		uint32_t bgColor = member.m_panelBgColor;
		if (bgObj->m_color != bgColor && bgColor != FRIEND_SELECT_DEFAULT_PANEL_COLOR) {
			widget->SetMetaAlpha(0.5f, NULL, 65539, 0, 0.0f, NULL, NULL);
			Timer *fadeTimer = new Timer(200.0f, 0, 0, -1, NULL);
			widget->SetMetaAlpha(1.0f, fadeTimer, 65539, 0, 0.0f, NULL, NULL);
		}
		bgObj->m_color = bgColor;
	}

	Widget *panelImg = widget->FindChild(IDParam(kRcoItemPanelImage), 0);
	if (panelImg != NULL) {
		intrusive_ptr<Surface> curTex;
		panelImg->GetTexture(curTex);
		if (curTex.get() == NULL)
			panelImg->Hide(0xFF, NULL, NULL, 0.0f);
		if (!member.m_panelUrl.empty())
			FriendLibRequestWidgetImage(member.m_panelUrl.c_str(), panelImg);
	}

	Widget *avatar = widget->FindChild(IDParam(kRcoItemAvatar), 0);
	if (avatar != NULL) {
		intrusive_ptr<Surface> curTex;
		avatar->GetTexture(curTex);
		if (curTex.get() == NULL)
			avatar->SetTexture(GetProfileTexture(kRcoTexDefaultAvatar));
		if (!member.m_avatarUrl.empty())
			FriendLibRequestWidgetImage(member.m_avatarUrl.c_str(), avatar);
	}

	Widget *onlineIdText = widget->FindChild(IDParam(kRcoItemOnlineId), 0);
	if (onlineIdText != NULL) {
		wstring idStr;
		Utf8ToUtf16(member.m_npId.handle.data, &idStr);
		onlineIdText->SetString(wstring(idStr.c_str()));
	}

	Widget *platIcon = widget->FindChild(IDParam(kRcoItemMemberPlatform), 0);
	if (platIcon != NULL)
		SetPlatformIconWidget(platIcon, member.m_platform);
}

/* 0x8101863c */
void BindSessionMemberBasic(Widget *widget, const ProfileSessionMemberBasic &member)
{
	DrawObj *bgObj = widget->GetDrawObj(0);
	if (bgObj != NULL)
		bgObj->m_color = FRIEND_SELECT_DEFAULT_PANEL_COLOR;

	Widget *panelImg = widget->FindChild(IDParam(kRcoItemPanelImage), 0);
	if (panelImg != NULL) {
		panelImg->SetTexture(intrusive_ptr<Surface>());
		panelImg->Hide(0xFF, NULL, NULL, 0.0f);
	}

	Widget *avatar = widget->FindChild(IDParam(kRcoItemAvatar), 0);
	if (avatar != NULL)
		avatar->SetTexture(GetProfileTexture(kRcoTexDefaultAvatar));

	Widget *onlineIdText = widget->FindChild(IDParam(kRcoItemOnlineId), 0);
	if (onlineIdText != NULL) {
		wstring idStr;
		Utf8ToUtf16(member.m_onlineId, &idStr);
		onlineIdText->SetString(wstring(idStr.c_str()));
	}

	Widget *platIcon = widget->FindChild(IDParam(kRcoItemMemberPlatform), 0);
	if (platIcon != NULL)
		SetPlatformIconWidget(platIcon, member.m_platform);
}

/* 0x8101897a */
void DisposeSessionMember(Widget *widget, const SessionMemberListItem &member)
{
	if (!member.m_panelUrl.empty()) {
		Widget *panelImg = widget->FindChild(IDParam(kRcoItemPanelImage), 0);
		if (panelImg != NULL) {
			FriendLibCancelWidgetImage(member.m_panelUrl.c_str(), panelImg);
			panelImg->SetTexture(intrusive_ptr<Surface>());
		}
	}
	if (!member.m_avatarUrl.empty()) {
		Widget *avatar = widget->FindChild(IDParam(kRcoItemAvatar), 0);
		if (avatar != NULL) {
			FriendLibCancelWidgetImage(member.m_avatarUrl.c_str(), avatar);
			avatar->SetTexture(intrusive_ptr<Surface>());
		}
	}
	Widget *onlineIdText = widget->FindChild(IDParam(kRcoItemOnlineId), 0);
	if (onlineIdText != NULL)
		onlineIdText->SetString(wstring());
}

} /* namespace npp2 */
