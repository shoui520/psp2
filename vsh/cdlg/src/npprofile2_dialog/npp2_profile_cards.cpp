/*
 * SceNpProfile2DialogPlugin - MainPageItemFactory and all 9 MainPage profile cards
 * (0x81018b58..0x81019f34, 0x8101a804..0x81020506)
 *
 * Implements MainPageItemFactory (top header + 9 profile card segments:
 *   0: Presence / Friend Request / Blocked
 *   1: Game / Joinable Session
 *   2: Party
 *   3: Activity
 *   4: Trophy
 *   5: Near
 *   6: Friends / Played Together
 *   7: About Me
 *   8: Languages)
 */

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/list>
#include <std/string>
#include <std/vector>
#include <common/string_util.h>
#include <graphics/drawobj/draw_obj.h>
#include <graphics/surface/surface.h>
#include <graphics/text/text_layout.h>
#include <math/ngp/v4.h>
#include <plugin.h>
#include <rtc/rtc.h>
#include <timer/timer.h>
#include <versatileparam/idparam.h>
#include <widget/core/event.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include <widget/w_button_base.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_plane.h>
#include <widget/w_progress_bar.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>

#include "npp2_common.h"

paf::wstring shellFormatText(const wchar_t *format, const wchar_t *first = L"",
			     const wchar_t *second = L"", const wchar_t *third = L"",
			     const wchar_t *fourth = L"", const wchar_t *fifth = L"",
			     const wchar_t *sixth = L"", const wchar_t *seventh = L"",
			     const wchar_t *eighth = L"", const wchar_t *ninth = L"",
			     const wchar_t *tenth = L"", const wchar_t *eleventh = L"");
paf::wstring shellTickText(const paf::rtc::Tick *tick, bool flag);

namespace npp2 {

using paf::IDParam;
using paf::Plugin;
using paf::Timer;
using paf::common::Utf8ToUtf16;
using paf::graph::Surface;
using paf::intrusive_ptr;
using paf::math::v2;
using paf::math::v4;
using paf::string;
using paf::ui::ButtonBase;
using paf::ui::Event;
using paf::ui::EventListener;
using paf::ui::FocusShape;
using paf::ui::Handler;
using paf::ui::ListItem;
using paf::ui::ListView;
using paf::ui::Plane;
using paf::ui::ProgressBar;
using paf::ui::Text;
using paf::ui::Widget;
using paf::ui::listview::ItemFactory;
using paf::wstring;

namespace {

enum {
	/* Common RCO IDs */
	kRcoItemRoot              = 0x63678FEEu,
	kRcoPageGroupTop          = 0x594FD161u,
	kRcoTopHeaderRoot         = 0x00B4A6DCu,
	kRcoCardButton            = 0x68EF628Au,

	/* Top header template & children */
	kRcoTmplTopHeader         = 0x58628F56u,
	kRcoTopSelfBadge          = 0x535B071Au,
	kRcoTopPlusBadge          = 0x80B51B46u,
	kRcoTopAvatar             = 0x9C3BB49Fu,
	kRcoTopStatusIcon         = 0x1BEAB329u,
	kRcoTopOnlineId           = 0x965B8EA1u,
	kRcoTopFriendBtn          = 0x5B00CE38u,
	kRcoTopLockIcon           = 0x69464228u,
	kRcoTopFriendCount        = 0x440BBF87u,
	kRcoTopActionBtn          = 0x24E53338u,
	kRcoTexDefaultAvatar      = 0xAA3E58D1u,
	kRcoTexStatusOnline       = 0x5192B4C9u,
	kRcoTexStatusAway         = 0xE9C9F599u,
	kRcoTexStatusOffline      = 0xE0BAFF88u,
	kRcoTexStatusUnknown      = 0x03E4E78Du,
	kRcoTexStatusBlocked      = 0x731FF63Bu,

	/* Segment 7: About Me */
	kRcoTmplAboutMeCard       = 0x02A6E570u,
	kRcoAboutMeText           = 0xFBF54C6Cu,

	/* Segment 8: Languages */
	kRcoTmplLanguagesCard     = 0xA8567CC9u,
	kRcoLanguagesText         = 0x05E76B19u,

	/* Segment 3: Activity */
	kRcoTmplActivityCard      = 0x9E3C741Cu,
	kRcoActivityTimeText      = 0xE95C75F4u,
	kRcoStrActivityNoData     = 0xF7B00E5Du,
	kRcoStrActivityPrivate    = 0x24B454EAu,

	/* Segment 6: Friends / Played Together */
	kRcoTmplFriendsCard       = 0x3C865F8Fu,

	/* Segments 1 & 2: Session / Party shared templates & children */
	kRcoTmplSessionCardOther  = 0x5056EF8Au,
	kRcoTmplSessionCardSelf   = 0xF1081880u,
	kRcoTmplSessionInnerOther = 0x91E233FCu,
	kRcoTmplSessionInnerSelf  = 0xA08327DEu,
	kRcoSessionCardHeader     = 0x64C65374u,
	kRcoSessionCardTitle      = 0x3C6DE1B7u,
	kRcoSessionCardSubText    = 0x48A3661Du,
	kRcoSessionCardPlatforms  = 0xB695629Du,
	kRcoSessionCardIcon       = 0xF8995BA5u,
	kRcoSessionCardJoinBtn    = 0x484C7041u,
	kRcoStylePlaneIcon        = 0x75FE59F6u,
	kRcoStrSessionHeaderSelf  = 0xA2FC2E2Du,
	kRcoStrSessionHeaderOther = 0x8B86CCB8u,
	kRcoStrPartyHeaderSelf    = 0xEFAA9D1Cu,
	kRcoStrPartyHeaderOther   = 0xCDE7624Du,
	kRcoStrPartyMembersFmt    = 0xAC30F199u,
	kRcoTexGameDefaultVita    = 0x9EA236FCu,
	kRcoTexGameDefaultOther   = 0x9EBB8931u,
	kRcoTexPartyDefaultIcon   = 0xBB9CC0C5u,

	/* Segment 5: Near */
	kRcoTmplNearCard          = 0x5928C5BCu,
	kRcoTmplNearEmpty         = 0xAE05A62Au,
	kRcoTmplNearMessage       = 0x3B5632ABu,
	kRcoTmplNearStats         = 0xC305C3BFu,
	kRcoTmplNearStars         = 0xA1882F84u,
	kRcoTmplNearNoStars       = 0xFD75CCEFu,
	kRcoCardMsgTitle          = 0x19F34EE1u,
	kRcoNearMsgBody           = 0xDEB80331u,
	kRcoNearGamePlus          = 0xCC9FDF64u,
	kRcoNearGameCount         = 0xDB70186Du,
	kRcoNearGameUnit          = 0x69F93A42u,
	kRcoStrNearGameSingular   = 0x6F56903Fu,
	kRcoStrNearGamePlural     = 0x4302EB8Fu,
	kRcoTexNearStarFull       = 0x9D0D58B5u,

	/* Near error codes & message string IDs */
	kErrNearPrivacyHidden     = (int32_t)0x80105504u,
	kErrNearNoData            = (int32_t)0x80105505u,
	kErrNearUserDisabled      = (int32_t)0x80105506u,
	kErrNearLocationDisabled  = (int32_t)0x80105509u,
	kRcoStrNearSelfOkTitle    = 0xB16D951Bu,
	kRcoStrNearSelfOkBody     = 0x0B3A6339u,
	kRcoStrNearLocTitle       = 0x915A7A5Au,
	kRcoStrNearLocBody        = 0x5C5B377Du,
	kRcoStrNearSelfNoDataT    = 0x94DAF8E3u,
	kRcoStrNearSelfNoDataB    = 0xCE9D6A0Cu,
	kRcoStrNearPrivacyTitle   = 0xE1C44AFAu,
	kRcoStrNearPrivacyBody    = 0x1AADC511u,
	kRcoStrNearDisabledTitle  = 0xD4D04964u,
	kRcoStrNearDisabledBody   = 0xF2BAB300u,
	kRcoStrNearOtherNoDataT   = 0x194AADA7u,
	kRcoStrNearOtherNoDataB   = 0x2668071Eu,

	/* Segment 0: Presence / Friend Request / Blocked */
	kRcoTmplFriendReqNoMsg    = 0xCA8AC238u,
	kRcoTmplFriendReqWithMsg  = 0x094CAAC2u,
	kRcoTmplAddFriendCard     = 0xC1B66DA9u,
	kRcoTmplPendingBlocked    = 0xAED83EA5u,
	kRcoTmplOnlinePresence    = 0x2DE643A0u,
	kRcoFriendReqMsgText      = 0x7AAEA7E0u,
	kRcoFriendReqAcceptBtn    = 0x92DD3BD1u,
	kRcoFriendReqDeleteBtn    = 0xF1DC3150u,
	kRcoAddFriendBtn          = 0x7B7FCC78u,
	kRcoPresenceTitleText     = 0x0152ED47u,
	kRcoPresenceCommentText   = 0x1F2F5FEDu,
	kRcoStrFriendReqTitle     = 0xB3A3DFB4u,
	kRcoStrFriendReqAccept    = 0xEDC14D3Bu,
	kRcoStrFriendReqDelete    = 0x3C990E33u,
	kRcoStrAddFriendMsg       = 0x56063142u,
	kRcoStrAddFriendBtn       = 0xDD3F9504u,
	kRcoStrReqPendingMsg      = 0x12133A03u,
	kRcoStrBlockedMsg         = 0x3667EE95u,

	/* Segment 4: Trophy */
	kRcoTmplTrophyCard        = 0xE0B1250Cu,
	kRcoTrophyLevelText       = 0xAD60C535u,
	kRcoTrophyProgressBar     = 0x026B1BB7u,
	kRcoTrophyProgressLabel   = 0x5AAF8905u,
	kRcoTrophyPlatCount       = 0x4F5C2491u,
	kRcoTrophyGoldCount       = 0x30344DECu,
	kRcoTrophySilverCount     = 0x690ED410u,
	kRcoTrophyBronzeCount     = 0xBBE97224u,
	kRcoTrophyTotalCount      = 0x9361933Au,
	kRcoStrTrophyDash         = 0xAF471967u,
	kRcoStrTrophyPercentFmt   = 0xFA3A46EEu,

	/* Event IDs & flags */
	kEventTopActionPress      = 0x10000001u,
	kEventMaskInteractive     = 0x00000450u,
	kEventMaskDisableAll      = 0x0000AFF0u
};

/* 0x81087b88: language string resource IDs */
static const uint32_t s_languageStrIds[22] = {
	0x904C585Au, 0x0FF67B24u, 0x62E6FE16u, 0x5369E4E9u,
	0x49C27C58u, 0x13920C03u, 0xB1252AFCu, 0xF7936AB3u,
	0xB7343627u, 0xE8B1B5D7u, 0xA14BA7B6u, 0xF4A1BECEu,
	0xCA92AD66u, 0xC37070EFu, 0x3D6973F3u, 0x5DE49FACu,
	0x66063D05u, 0xBF8C3FC0u, 0x9A2E8D18u, 0xB37F4301u,
	0x2E6697B4u, 0xB3AA9CC8u
};

/* 0x81087c30: Near star indicator widget IDs */
static const uint32_t s_nearStarWidgetIds[5] = {
	0xDE8B1DB8u, 0x23EE8944u, 0xCB81664Cu, 0x1FFAF047u, 0x593E3ADDu
};

/* 0x81087c44: Near partial star texture IDs (1..5 fifths) */
static const uint32_t s_nearStarTexIds[5] = {
	0x0D833A78u, 0xBEC6302Eu, 0x0A3A18EBu, 0xCC5A873Fu, 0x9D0D58B5u
};

} /* namespace */

/* ---------------- MainPageItemFactory Core (0x81018b58..0x81019f34) ---------------- */

/* 0x81018b58 */
MainPageItemFactory::MainPageItemFactory(Callback1<int32_t> *actionCb)
	: m_actionCb(actionCb),
	  m_reserved(0),
	  m_stopped(false)
{
}

/* 0x81018b70 / 0x81018b98 */
MainPageItemFactory::~MainPageItemFactory()
{
	if (m_actionCb != NULL)
		delete m_actionCb;
}

/* 0x81018bc4 */
void MainPageItemFactory::BindTopHeader(Widget *topGroup)
{
	ProfileTargetStack *stack = g_targetStack;
	if (stack == NULL)
		return;
	ProfileTargetInfo &cur = stack->m_current;

	if (OpenProfileTemplate(topGroup, IDParam(kRcoTmplTopHeader),
				Plugin::TemplateOpenParam()) < 0)
		return;

	Widget *selfBadge = topGroup->FindChild(IDParam(kRcoTopSelfBadge), 0);
	if (selfBadge != NULL) {
		if (cur.m_relation == 1) {
			selfBadge->Show(0xFF, NULL, NULL, 0.0f);
			if (!cur.m_isPlus) {
				selfBadge->SetPos(v4(-360.0f, 0.0f, 0.0f, 0.0f),
						  NULL, 0x10000, 0, 0.0f, NULL, NULL);
			}
		} else {
			selfBadge->Hide(0xFF, NULL, NULL, 0.0f);
		}
	}

	Widget *plusBadge = topGroup->FindChild(IDParam(kRcoTopPlusBadge), 0);
	if (plusBadge != NULL) {
		if (cur.m_isPlus)
			plusBadge->Show(0xFF, NULL, NULL, 0.0f);
		else
			plusBadge->Hide(0xFF, NULL, NULL, 0.0f);
	}

	Widget *avatar = topGroup->FindChild(IDParam(kRcoTopAvatar), 0);
	if (avatar != NULL) {
		intrusive_ptr<Surface> curTex;
		avatar->GetTexture(curTex);
		if (curTex.get() == NULL)
			avatar->SetTexture(GetProfileTexture(kRcoTexDefaultAvatar));
		if (!cur.m_avatarUrl.empty())
			FriendLibRequestWidgetImage(cur.m_avatarUrl.c_str(), avatar);
	}

	Widget *statusIcon = topGroup->FindChild(IDParam(kRcoTopStatusIcon), 0);
	if (statusIcon != NULL) {
		uint32_t texId = 0;
		bool showStatus = false;
		if (cur.m_relation == 5) {
			texId = kRcoTexStatusBlocked;
			showStatus = true;
		} else if (cur.m_relation == 1 || cur.m_relation == 2) {
			switch (cur.m_onlineStatus) {
			case 0:
				texId = kRcoTexStatusOnline;
				showStatus = true;
				break;
			case 1:
				texId = kRcoTexStatusAway;
				showStatus = true;
				break;
			case 2:
				texId = kRcoTexStatusOffline;
				showStatus = true;
				break;
			case 3:
				texId = kRcoTexStatusUnknown;
				showStatus = true;
				break;
			default:
				break;
			}
		}
		if (showStatus) {
			statusIcon->SetTexture(GetProfileTexture(texId));
			statusIcon->Show(0xFF, NULL, NULL, 0.0f);
		} else {
			statusIcon->Hide(0xFF, NULL, NULL, 0.0f);
		}
	}

	Widget *onlineIdText = topGroup->FindChild(IDParam(kRcoTopOnlineId), 0);
	if (onlineIdText != NULL) {
		wstring idStr;
		Utf8ToUtf16(cur.m_npId.handle.data, &idStr);
		onlineIdText->SetString(wstring(idStr.c_str()));
	}

	Widget *friendBtn = topGroup->FindChild(IDParam(kRcoTopFriendBtn), 0);
	Widget *lockIcon = topGroup->FindChild(IDParam(kRcoTopLockIcon), 0);
	Widget *countText = topGroup->FindChild(IDParam(kRcoTopFriendCount), 0);
	if (friendBtn != NULL && lockIcon != NULL && countText != NULL) {
		if (cur.m_friendCount < 0) {
			lockIcon->Show(0xFF, NULL, NULL, 0.0f);
			countText->Hide(0xFF, NULL, NULL, 0.0f);
			friendBtn->DisableEvent(kEventMaskDisableAll);
		} else {
			lockIcon->Hide(0xFF, NULL, NULL, 0.0f);
			FriendLibSetNumberText(countText, cur.m_friendCount, 4);
			countText->Show(0xFF, NULL, NULL, 0.0f);
			friendBtn->AddEventListener(
				ButtonBase::CB_BTN_DECIDE,
				new CardEventListener<MainPageItemFactory>(
					this, &MainPageItemFactory::OnActionDecide,
					reinterpret_cast<void *>(0)),
				false);
		}
	}

	Widget *actionBtn = topGroup->FindChild(IDParam(kRcoTopActionBtn), 0);
	if (actionBtn != NULL) {
		int32_t rel = cur.m_relation;
		if (rel == 2 || rel == 3 || rel == 4 || rel == 6) {
			actionBtn->Show(0xFF, NULL, NULL, 0.0f);
			actionBtn->EnableEvent(kEventMaskInteractive);
			actionBtn->AddEventListener(
				kEventTopActionPress,
				new CardEventListener<MainPageItemFactory>(
					this, &MainPageItemFactory::OnActionDecide,
					reinterpret_cast<void *>(1)),
				false);
		} else {
			actionBtn->Hide(0xFF, NULL, NULL, 0.0f);
		}
	}
}

/* 0x81019616 */
void MainPageItemFactory::InsertAllCells(ListView *listView)
{
	ProfileTargetStack *stack = g_targetStack;
	if (stack == NULL)
		return;
	ProfileTargetInfo &cur = stack->m_current;

	Widget *topGroup = listView->m_scene->FindChild(IDParam(kRcoPageGroupTop), 0);
	if (topGroup != NULL)
		BindTopHeader(topGroup);

	int32_t rel = cur.m_relation;
	if (rel <= 0 || rel > 2 || !cur.m_gameTitleName.empty())
		listView->InsertCell(0, 0, 1);

	if (cur.HasJoinableOrSession())
		listView->InsertCell(1, 0, 1);

	if (cur.m_primarySession.m_maxUser > 0)
		listView->InsertCell(2, 0, 1);

	if (cur.m_activityPrivacy != 0)
		listView->InsertCell(3, 0, 1);

	listView->InsertCell(4, 0, 1);

	if (IsProfileHandheldModel())
		listView->InsertCell(5, 0, 1);

	listView->InsertCell(6, 0, 1);
	listView->InsertCell(7, 0, 1);
	listView->InsertCell(8, 0, 1);
}

/* 0x81019776 */
void MainPageItemFactory::DisposeTopHeader(Widget *topGroup)
{
	ProfileTargetStack *stack = g_targetStack;
	if (stack == NULL)
		return;
	ProfileTargetInfo &cur = stack->m_current;

	Widget *root = topGroup->FindChild(IDParam(kRcoTopHeaderRoot), 0);
	if (root == NULL)
		return;

	Widget *friendBtn = root->FindChild(IDParam(kRcoTopFriendBtn), 0);
	if (friendBtn != NULL)
		friendBtn->DeleteEventListener(ButtonBase::CB_BTN_DECIDE, NULL);

	Widget *actionBtn = root->FindChild(IDParam(kRcoTopActionBtn), 0);
	if (actionBtn != NULL)
		actionBtn->DeleteEventListener(kEventTopActionPress, NULL);

	if (!cur.m_avatarUrl.empty()) {
		Widget *avatar = root->FindChild(IDParam(kRcoTopAvatar), 0);
		if (avatar != NULL) {
			FriendLibCancelWidgetImage(cur.m_avatarUrl.c_str(), avatar);
			avatar->SetTexture(intrusive_ptr<Surface>());
		}
	}

	root->DestroyWidget();
}

/* 0x81019990 */
void MainPageItemFactory::ClearAllCells(ListView *listView)
{
	for (int32_t seg = 0; seg < 9; ++seg) {
		if (listView->GetCellNum(seg) != 0)
			listView->DeleteCell(seg, 0, 1);
	}

	Widget *topGroup = listView->m_scene->FindChild(IDParam(kRcoPageGroupTop), 0);
	if (topGroup != NULL)
		DisposeTopHeader(topGroup);
}

/* 0x81019a54 */
bool MainPageItemFactory::Stop()
{
	if (m_actionCb != NULL) {
		delete m_actionCb;
		m_actionCb = NULL;
	}
	m_stopped = true;
	return true;
}

/* 0x81019a70 */
ListItem *MainPageItemFactory::Create(CreateParam &param)
{
	if (m_stopped)
		return NULL;

	ListItem *item = NULL;
	switch (param.m_segment) {
	case 0:
		item = CreatePresenceCard(param);
		break;
	case 1:
		item = CreateSessionCard(param);
		break;
	case 2:
		item = CreatePartyCard(param);
		break;
	case 3:
		item = CreateActivityCard(param);
		break;
	case 4:
		item = CreateTrophyCard(param);
		break;
	case 5:
		item = CreateNearCard(param);
		break;
	case 6:
		item = CreateFriendsCard(param);
		break;
	case 7:
		item = CreateAboutMeCard(param);
		break;
	case 8:
		item = CreateLanguagesCard(param);
		break;
	default:
		return item;
	}

	if (item != NULL) {
		item->SetMetaAlpha(0.0f, NULL, 65539, 0, 0.0f, NULL, NULL);
		Timer *fadeTimer = new Timer(200.0f, 0, 0, -1, NULL);
		item->SetMetaAlpha(1.0f, fadeTimer, 65539, 0, 0.0f, NULL, NULL);
	}
	return item;
}

/* 0x81019b7a */
void MainPageItemFactory::Dispose(DisposeParam &param)
{
	if (!m_stopped) {
		switch (param.m_segment) {
		case 0:
			DisposePresenceCard(param);
			break;
		case 1:
			DisposeSessionCard(param);
			break;
		case 2:
			DisposePartyCard(param);
			break;
		case 3:
			DisposeActivityCard(param);
			break;
		case 4:
			DisposeTrophyCard(param);
			break;
		case 5:
			DisposeNearCard(param);
			break;
		case 6:
			DisposeFriendsCard(param);
			break;
		case 7:
			DisposeAboutMeCard(param);
			break;
		case 8:
			DisposeLanguagesCard(param);
			break;
		default:
			break;
		}
	}
	ItemFactory::Dispose(param);
}

/* 0x81019bfc */
void MainPageItemFactory::OnActionDecide(EventListener *listener, int32_t type,
					 Handler *self, Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	if (m_actionCb != NULL)
		m_actionCb->Invoke(static_cast<int32_t>(reinterpret_cast<intptr_t>(userData)));
}

/* 0x81019c0c */
void MainPageItemFactory::OnTextResize(EventListener *listener, int32_t type,
				       Handler *self, Event *e, void *userData)
{
	(void)type;
	(void)e;
	Text *textWidget = static_cast<Text *>(self);
	ListItem *item = static_cast<ListItem *>(userData);

	uint32_t lineCount = 0;
	if (textWidget->GetLineCount(lineCount) >= 0) {
		if (lineCount > 1) {
			float linePitch = 0.0f;
			textWidget->GetLayoutAttribute(
				static_cast<paf::graph::TextLayoutAttribute>(5), linePitch);
			v4 delta(0.0f, static_cast<float>(lineCount - 1) * linePitch, 0.0f, 0.0f);
			v4 newSize = *item->GetSize(0) + delta;
			item->SetSize(newSize, NULL, 65540, 0, 0.0f, NULL, NULL);

			Widget *cardBtn = item->FindChild(IDParam(kRcoCardButton), 0);
			if (cardBtn != NULL) {
				cardBtn->SetSize(newSize, NULL, 65540, 0, 0.0f, NULL, NULL);
				FocusShape shape;
				if (cardBtn->m_focus_shape != NULL)
					shape = *cardBtn->m_focus_shape;
				shape.m_size = v2(newSize.extract_x() - 16.0f,
						  newSize.extract_y() - 16.0f);
				ScePafWidget_13B246E0(cardBtn, &shape);
			}

			ListView *lv = item->GetListView();
			int32_t seg = item->GetSegmentIndex();
			lv->SetSegmentLayoutType(seg, ListView::LAYOUT_TYPE_LIST_VARIABLE);
			lv->SetCellSize(seg, 0, newSize);
		}
		textWidget->Show(0xFF, NULL, NULL, 0.0f);
		textWidget->DeleteEventListener(Handler::CB_STATE_READY, listener);
	}
}

/* ---------------- Segment 7: About Me Card (0x8101a804..0x8101aa4c) ---------------- */

/* 0x8101a804 */
ListItem *MainPageItemFactory::CreateAboutMeCard(CreateParam &param)
{
	ProfileTargetStack *stack = g_targetStack;
	if (stack == NULL)
		return NULL;
	ProfileTargetInfo &cur = stack->m_current;

	if (OpenProfileTemplate(param.m_parent, IDParam(kRcoTmplAboutMeCard),
				Plugin::TemplateOpenParam()) < 0)
		return NULL;

	ListItem *item = static_cast<ListItem *>(
		param.m_parent->FindChild(IDParam(kRcoItemRoot), 0));
	item->m_name.m_idhash = 0;

	Widget *aboutText = item->FindChild(IDParam(kRcoAboutMeText), 0);
	if (aboutText != NULL) {
		aboutText->Hide(0xFF, NULL, NULL, 0.0f);
		wstring aboutW;
		Utf8ToUtf16(cur.m_aboutMe, &aboutW);
		aboutText->SetString(aboutW);
		aboutText->AddEventListener(
			Handler::CB_STATE_READY,
			new CardEventListener<MainPageItemFactory>(
				this, &MainPageItemFactory::OnTextResize, item),
			false);
	}
	return item;
}

/* 0x8101aa4a */
void MainPageItemFactory::DisposeAboutMeCard(DisposeParam &param)
{
	(void)param;
}

/* ---------------- Segment 8: Languages Card (0x8101aa4c..0x8101acd4) ---------------- */

/* 0x8101aa4c */
ListItem *MainPageItemFactory::CreateLanguagesCard(CreateParam &param)
{
	ProfileTargetStack *stack = g_targetStack;
	if (stack == NULL)
		return NULL;
	ProfileTargetInfo &cur = stack->m_current;

	if (OpenProfileTemplate(param.m_parent, IDParam(kRcoTmplLanguagesCard),
				Plugin::TemplateOpenParam()) < 0)
		return NULL;

	ListItem *item = static_cast<ListItem *>(
		param.m_parent->FindChild(IDParam(kRcoItemRoot), 0));
	item->m_name.m_idhash = 0;

	Widget *langText = item->FindChild(IDParam(kRcoLanguagesText), 0);
	if (langText != NULL) {
		langText->Hide(0xFF, NULL, NULL, 0.0f);
		wstring joined;
		for (paf::list<int32_t>::iterator it = cur.m_languagesUsed.begin();
		     it != cur.m_languagesUsed.end(); ++it) {
			if (!joined.empty())
				joined.append(L"  ");
			const wchar_t *langName = GetProfileString(s_languageStrIds[*it]);
			joined.append(langName);
		}
		langText->SetString(joined);
		langText->AddEventListener(
			Handler::CB_STATE_READY,
			new CardEventListener<MainPageItemFactory>(
				this, &MainPageItemFactory::OnTextResize, item),
			false);
	}
	return item;
}

/* 0x8101acd2 */
void MainPageItemFactory::DisposeLanguagesCard(DisposeParam &param)
{
	(void)param;
}

/* ---------------- Segment 3: Activity Card (0x8101acd4..0x8101b288) ---------------- */

/* 0x8101acd4 */
ListItem *MainPageItemFactory::CreateActivityCard(CreateParam &param)
{
	ProfileTargetStack *stack = g_targetStack;
	if (stack == NULL)
		return NULL;
	ProfileTargetInfo &cur = stack->m_current;

	if (OpenProfileTemplate(param.m_parent, IDParam(kRcoTmplActivityCard),
				Plugin::TemplateOpenParam()) < 0)
		return NULL;

	ListItem *item = static_cast<ListItem *>(
		param.m_parent->FindChild(IDParam(kRcoItemRoot), 0));
	item->m_name.m_idhash = 0;

	int32_t privacy = cur.m_activityPrivacy;
	Widget *timeText = item->FindChild(IDParam(kRcoActivityTimeText), 0);
	Widget *lockIcon = item->FindChild(IDParam(kRcoTopLockIcon), 0);
	if (timeText != NULL && lockIcon != NULL) {
		if (privacy == 2) {
			paf::rtc::Tick tick = cur.m_lastActivityTimestamp;
			wstring text;
			if (tick != 0)
				text = shellTickText(&tick, true);
			if (text.empty())
				text = GetProfileString(kRcoStrActivityNoData);
			timeText->SetString(text);
			lockIcon->Hide(0xFF, NULL, NULL, 0.0f);
		} else {
			timeText->SetString(wstring(GetProfileString(kRcoStrActivityPrivate)));
			lockIcon->Show(0xFF, NULL, NULL, 0.0f);
		}
	}

	Widget *cardBtn = item->FindChild(IDParam(kRcoCardButton), 0);
	if (cardBtn != NULL) {
		if (privacy == 2) {
			cardBtn->AddEventListener(
				ButtonBase::CB_BTN_DECIDE,
				new CardEventListener<MainPageItemFactory>(
					this, &MainPageItemFactory::OnActionDecide,
					reinterpret_cast<void *>(11)),
				false);
		} else {
			cardBtn->DisableEvent(kEventMaskDisableAll);
		}
	}
	return item;
}

/* 0x8101b1de */
void MainPageItemFactory::DisposeActivityCard(DisposeParam &param)
{
	if (g_targetStack == NULL)
		return;
	Widget *cardBtn = param.m_item->FindChild(IDParam(kRcoCardButton), 0);
	if (cardBtn != NULL)
		cardBtn->DeleteEventListener(ButtonBase::CB_BTN_DECIDE, NULL);
}

/* ---------------- Segment 6: Friends / Played Together Card (0x8101b288..0x8101b66c) ---------------- */

/* 0x8101b288 */
ListItem *MainPageItemFactory::CreateFriendsCard(CreateParam &param)
{
	ProfileTargetStack *stack = g_targetStack;
	if (stack == NULL)
		return NULL;
	ProfileTargetInfo &cur = stack->m_current;

	if (OpenProfileTemplate(param.m_parent, IDParam(kRcoTmplFriendsCard),
				Plugin::TemplateOpenParam()) < 0)
		return NULL;

	ListItem *item = static_cast<ListItem *>(
		param.m_parent->FindChild(IDParam(kRcoItemRoot), 0));
	item->m_name.m_idhash = 0;

	Widget *timeText = item->FindChild(IDParam(kRcoActivityTimeText), 0);
	if (timeText != NULL) {
		paf::rtc::Tick tick = cur.m_lastPlayedTimestamp;
		if (tick != 0) {
			wstring text;
			text = shellTickText(&tick, true);
			timeText->SetString(text);
			timeText->Show(0xFF, NULL, NULL, 0.0f);
		} else {
			timeText->Hide(0xFF, NULL, NULL, 0.0f);
		}
	}

	Widget *cardBtn = item->FindChild(IDParam(kRcoCardButton), 0);
	if (cardBtn != NULL) {
		cardBtn->AddEventListener(
			ButtonBase::CB_BTN_DECIDE,
			new CardEventListener<MainPageItemFactory>(
				this, &MainPageItemFactory::OnActionDecide,
				reinterpret_cast<void *>(15)),
			false);
	}
	return item;
}

/* 0x8101b5c2 */
void MainPageItemFactory::DisposeFriendsCard(DisposeParam &param)
{
	if (g_targetStack == NULL)
		return;
	Widget *cardBtn = param.m_item->FindChild(IDParam(kRcoCardButton), 0);
	if (cardBtn != NULL)
		cardBtn->DeleteEventListener(ButtonBase::CB_BTN_DECIDE, NULL);
}

/* ---------------- Segment 1: Game / Joinable Session Card (0x8101b66c..0x8101c9f2) ---------------- */

/* 0x8101b66c */
void MainPageItemFactory::BindJoinableSessionCard(ListItem *item, Widget *container)
{
	ProfileTargetInfo &cur = g_targetStack->m_current;
	bool isSelf = (cur.m_relation == 1);

	IDParam innerTmpl(isSelf ? kRcoTmplSessionInnerSelf : kRcoTmplSessionInnerOther);
	if (OpenProfileTemplate(container, innerTmpl, Plugin::TemplateOpenParam()) < 0)
		return;

	Widget *headerText = container->FindChild(IDParam(kRcoSessionCardHeader), 0);
	if (headerText != NULL) {
		const wchar_t *hdrStr = GetProfileString(
			isSelf ? kRcoStrSessionHeaderSelf : kRcoStrSessionHeaderOther);
		headerText->SetString(wstring(hdrStr));
	}

	Widget *titleText = container->FindChild(IDParam(kRcoSessionCardTitle), 0);
	if (titleText != NULL) {
		titleText->Hide(0xFF, NULL, NULL, 0.0f);
		titleText->AddEventListener(
			Handler::CB_STATE_READY,
			new CardEventListener<MainPageItemFactory>(
				this, &MainPageItemFactory::OnTextResize, item),
			false);
		wstring titleW;
		Utf8ToUtf16(cur.m_joinableSession.m_titleName, &titleW);
		titleText->SetString(wstring(titleW.c_str()));
	}

	Widget *statusText = container->FindChild(IDParam(kRcoSessionCardSubText), 0);
	if (statusText != NULL) {
		statusText->Hide(0xFF, NULL, NULL, 0.0f);
		statusText->AddEventListener(
			Handler::CB_STATE_READY,
			new CardEventListener<MainPageItemFactory>(
				this, &MainPageItemFactory::OnTextResize, item),
			false);
		wstring statusW;
		Utf8ToUtf16(cur.m_joinableSession.m_sessionName, &statusW);
		statusText->SetString(wstring(statusW.c_str()));
	}

	Widget *platBox = container->FindChild(IDParam(kRcoSessionCardPlatforms), 0);
	if (platBox != NULL) {
		size_t count = cur.m_joinableSession.m_availablePlatforms.size();
		for (size_t i = 0; i < count; ++i)
			CreatePlatformIconPlane(platBox, cur.m_joinableSession.m_availablePlatforms[i]);
	}

	Widget *icon = container->FindChild(IDParam(kRcoSessionCardIcon), 0);
	if (icon != NULL) {
		if (cur.m_joinableSession.m_titlePlatform != 0 &&
		    icon->GetTypeName() != Plane::TypeName()) {
			Widget *plane = CreateProfileWidget(
				icon->m_parent, Plane::TypeName(),
				IDParam(kRcoSessionCardIcon), IDParam(kRcoStylePlaneIcon));
			if (plane != NULL) {
				v4 pos = icon->GetPos(0, NULL, v4(0.0f, 0.0f, 0.0f, 0.0f));
				plane->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
				plane->SetSize(*icon->GetSize(0), NULL, 65540, 0, 0.0f, NULL, NULL);
				icon->DestroyWidget();
				icon = plane;
			}
		}

		intrusive_ptr<Surface> curTex;
		icon->GetTexture(curTex);
		if (curTex.get() == NULL) {
			uint32_t defaultTex = (cur.m_joinableSession.m_titlePlatform != 0)
						      ? kRcoTexGameDefaultOther
						      : kRcoTexGameDefaultVita;
			icon->SetTexture(GetProfileTexture(defaultTex));
		}
		if (!cur.m_joinableSession.m_titleIconUrl.empty())
			FriendLibRequestWidgetImage(cur.m_joinableSession.m_titleIconUrl.c_str(), icon);
	}

	if (!isSelf) {
		Widget *joinBtn = container->FindChild(IDParam(kRcoSessionCardJoinBtn), 0);
		if (joinBtn != NULL) {
			joinBtn->AddEventListener(
				ButtonBase::CB_BTN_DECIDE,
				new CardEventListener<MainPageItemFactory>(
					this, &MainPageItemFactory::OnActionDecide,
					reinterpret_cast<void *>(8)),
				false);
			container->SetFocusDirectionWidget(3, joinBtn);
			joinBtn->SetFocusDirectionWidget(3, ProfileHeaderBarGetButton(2));
		}
	}
}

/* 0x8101bf4c */
void MainPageItemFactory::BindBasicPresenceCard(ListItem *item, Widget *container)
{
	ProfileTargetInfo &cur = g_targetStack->m_current;

	if (OpenProfileTemplate(container, IDParam(kRcoTmplSessionInnerSelf),
				Plugin::TemplateOpenParam()) < 0)
		return;

	Widget *headerText = container->FindChild(IDParam(kRcoSessionCardHeader), 0);
	if (headerText != NULL) {
		const wchar_t *hdrStr = GetProfileString(
			(cur.m_relation == 1) ? kRcoStrSessionHeaderSelf
					      : kRcoStrSessionHeaderOther);
		headerText->SetString(wstring(hdrStr));
	}

	Widget *titleText = container->FindChild(IDParam(kRcoSessionCardTitle), 0);
	if (titleText != NULL) {
		titleText->Hide(0xFF, NULL, NULL, 0.0f);
		titleText->AddEventListener(
			Handler::CB_STATE_READY,
			new CardEventListener<MainPageItemFactory>(
				this, &MainPageItemFactory::OnTextResize, item),
			false);
		wstring titleW;
		Utf8ToUtf16(cur.m_basicTitle, &titleW);
		titleText->SetString(wstring(titleW.c_str()));
	}

	Widget *statusText = container->FindChild(IDParam(kRcoSessionCardSubText), 0);
	if (statusText != NULL) {
		statusText->Hide(0xFF, NULL, NULL, 0.0f);
		if (!cur.m_basicStatus.empty()) {
			statusText->AddEventListener(
				Handler::CB_STATE_READY,
				new CardEventListener<MainPageItemFactory>(
					this, &MainPageItemFactory::OnTextResize, item),
				false);
			wstring statusW;
			Utf8ToUtf16(cur.m_basicStatus, &statusW);
			statusText->SetString(wstring(statusW.c_str()));
		}
	}

	Widget *platBox = container->FindChild(IDParam(kRcoSessionCardPlatforms), 0);
	if (platBox != NULL)
		CreatePlatformIconPlane(platBox, 0);

	Widget *icon = container->FindChild(IDParam(kRcoSessionCardIcon), 0);
	if (icon != NULL) {
		intrusive_ptr<Surface> curTex;
		icon->GetTexture(curTex);
		if (curTex.get() == NULL)
			icon->SetTexture(GetProfileTexture(kRcoTexGameDefaultVita));
		if (!cur.m_basicIconPath.empty())
			FriendLibRequestWidgetImage(cur.m_basicIconPath.c_str(), icon);
	}
}

/* 0x8101c584 */
ListItem *MainPageItemFactory::CreateSessionCard(CreateParam &param)
{
	ProfileTargetStack *stack = g_targetStack;
	if (stack == NULL)
		return NULL;
	ProfileTargetInfo &cur = stack->m_current;

	IDParam cardTmpl((cur.m_relation == 1) ? kRcoTmplSessionCardSelf
					       : kRcoTmplSessionCardOther);
	if (OpenProfileTemplate(param.m_parent, cardTmpl, Plugin::TemplateOpenParam()) < 0)
		return NULL;

	ListItem *item = static_cast<ListItem *>(
		param.m_parent->FindChild(IDParam(kRcoItemRoot), 0));
	item->m_name.m_idhash = 0;

	param.m_list_view->SetSegmentLayoutType(1, ListView::LAYOUT_TYPE_LIST_VARIABLE);
	param.m_list_view->SetCellSize(1, 0, *item->GetSize(0));

	Widget *cardBtn = item->FindChild(IDParam(kRcoCardButton), 0);
	Widget *container = item;
	if (cardBtn != NULL) {
		int32_t actionId = 7;
		if (cur.m_joinableState == 1)
			actionId = 5;
		else if (cur.m_joinableState == 2)
			actionId = 6;
		cardBtn->AddEventListener(
			ButtonBase::CB_BTN_DECIDE,
			new CardEventListener<MainPageItemFactory>(
				this, &MainPageItemFactory::OnActionDecide,
				reinterpret_cast<void *>(static_cast<intptr_t>(actionId))),
			false);
		container = cardBtn;
	}

	if (cur.m_joinableState != 0)
		BindBasicPresenceCard(item, container);
	else
		BindJoinableSessionCard(item, container);

	return item;
}

/* 0x8101c7d2 */
void MainPageItemFactory::DisposeSessionCard(DisposeParam &param)
{
	ProfileTargetStack *stack = g_targetStack;
	if (stack == NULL)
		return;
	ProfileTargetInfo &cur = stack->m_current;

	Widget *cardBtn = param.m_item->FindChild(IDParam(kRcoCardButton), 0);
	if (cardBtn != NULL)
		cardBtn->DeleteEventListener(ButtonBase::CB_BTN_DECIDE, NULL);

	if (cur.m_joinableState != 0) {
		if (!cur.m_basicIconPath.empty()) {
			Widget *icon = param.m_item->FindChild(IDParam(kRcoSessionCardIcon), 0);
			if (icon != NULL) {
				FriendLibCancelWidgetImage(cur.m_basicIconPath.c_str(), icon);
				icon->SetTexture(intrusive_ptr<Surface>());
			}
		}
	} else if (!cur.m_joinableSession.m_titleIconUrl.empty()) {
		Widget *icon = param.m_item->FindChild(IDParam(kRcoSessionCardIcon), 0);
		if (icon != NULL) {
			FriendLibCancelWidgetImage(
				cur.m_joinableSession.m_titleIconUrl.c_str(), icon);
			icon->SetTexture(intrusive_ptr<Surface>());
			icon->Hide(0xFF, NULL, NULL, 0.0f);
		}
	}
}

/* ---------------- Segment 2: Party Card (0x8101c9f2..0x8101d428) ---------------- */

/* 0x8101c9f2 */
ListItem *MainPageItemFactory::CreatePartyCard(CreateParam &param)
{
	ProfileTargetStack *stack = g_targetStack;
	if (stack == NULL)
		return NULL;
	ProfileTargetInfo &cur = stack->m_current;
	bool isSelf = (cur.m_relation == 1);

	IDParam cardTmpl(isSelf ? kRcoTmplSessionCardSelf : kRcoTmplSessionCardOther);
	if (OpenProfileTemplate(param.m_parent, cardTmpl, Plugin::TemplateOpenParam()) < 0)
		return NULL;

	ListItem *item = static_cast<ListItem *>(
		param.m_parent->FindChild(IDParam(kRcoItemRoot), 0));
	item->m_name.m_idhash = 0;

	param.m_list_view->SetSegmentLayoutType(2, ListView::LAYOUT_TYPE_LIST_VARIABLE);
	param.m_list_view->SetCellSize(2, 0, *item->GetSize(0));

	Widget *cardBtn = item->FindChild(IDParam(kRcoCardButton), 0);
	Widget *container = item;
	if (cardBtn != NULL) {
		cardBtn->AddEventListener(
			ButtonBase::CB_BTN_DECIDE,
			new CardEventListener<MainPageItemFactory>(
				this, &MainPageItemFactory::OnActionDecide,
				reinterpret_cast<void *>(9)),
			false);
		container = cardBtn;
	}

	IDParam innerTmpl(isSelf ? kRcoTmplSessionInnerSelf : kRcoTmplSessionInnerOther);
	if (OpenProfileTemplate(container, innerTmpl, Plugin::TemplateOpenParam()) >= 0) {
		Widget *headerText = container->FindChild(IDParam(kRcoSessionCardHeader), 0);
		if (headerText != NULL) {
			const wchar_t *hdrStr = GetProfileString(
				isSelf ? kRcoStrPartyHeaderSelf : kRcoStrPartyHeaderOther);
			headerText->SetString(wstring(hdrStr));
		}

		Widget *titleText = container->FindChild(IDParam(kRcoSessionCardTitle), 0);
		if (titleText != NULL) {
			titleText->Hide(0xFF, NULL, NULL, 0.0f);
			titleText->AddEventListener(
				Handler::CB_STATE_READY,
				new CardEventListener<MainPageItemFactory>(
					this, &MainPageItemFactory::OnTextResize, item),
				false);
			wstring partyNameW;
			Utf8ToUtf16(cur.m_primarySession.m_sessionName, &partyNameW);
			titleText->SetString(wstring(partyNameW.c_str()));
		}

		Widget *countText = container->FindChild(IDParam(kRcoSessionCardSubText), 0);
		if (countText != NULL) {
			countText->Hide(0xFF, NULL, NULL, 0.0f);
			countText->AddEventListener(
				Handler::CB_STATE_READY,
				new CardEventListener<MainPageItemFactory>(
					this, &MainPageItemFactory::OnTextResize, item),
				false);
			wchar_t fracBuf[18];
			sce_paf_swprintf(fracBuf, 17, L"%d / %d",
					 static_cast<int32_t>(cur.m_primarySession.m_members.size()),
					 cur.m_primarySession.m_maxUser);
			wstring formatted = shellFormatText(
				GetProfileString(kRcoStrPartyMembersFmt), fracBuf);
			countText->SetString(formatted);
		}

		Widget *platBox = container->FindChild(IDParam(kRcoSessionCardPlatforms), 0);
		if (platBox != NULL) {
			size_t count = cur.m_primarySession.m_availablePlatforms.size();
			for (size_t i = 0; i < count; ++i) {
				CreatePlatformIconPlane(
					platBox, cur.m_primarySession.m_availablePlatforms[i]);
			}
		}

		Widget *icon = container->FindChild(IDParam(kRcoSessionCardIcon), 0);
		if (icon != NULL)
			icon->SetTexture(GetProfileTexture(kRcoTexPartyDefaultIcon));

		if (!isSelf) {
			Widget *joinBtn = container->FindChild(IDParam(kRcoSessionCardJoinBtn), 0);
			if (joinBtn != NULL) {
				joinBtn->AddEventListener(
					ButtonBase::CB_BTN_DECIDE,
					new CardEventListener<MainPageItemFactory>(
						this, &MainPageItemFactory::OnActionDecide,
						reinterpret_cast<void *>(10)),
					false);
				cardBtn->SetFocusDirectionWidget(3, joinBtn);
				joinBtn->SetFocusDirectionWidget(3, ProfileHeaderBarGetButton(2));
			}
		}
	}
	return item;
}

/* 0x8101d380 */
void MainPageItemFactory::DisposePartyCard(DisposeParam &param)
{
	if (g_targetStack == NULL)
		return;
	Widget *cardBtn = param.m_item->FindChild(IDParam(kRcoCardButton), 0);
	if (cardBtn != NULL)
		cardBtn->DeleteEventListener(ButtonBase::CB_BTN_DECIDE, NULL);
}

/* ---------------- Segment 5: Near Card (0x8101d428..0x8101e308) ---------------- */

/* 0x8101d428 */
void MainPageItemFactory::BindNearEmptyContent(ListItem *item)
{
	Widget *cardBtn = item->FindChild(IDParam(kRcoCardButton), 0);
	OpenProfileTemplate(cardBtn, IDParam(kRcoTmplNearEmpty), Plugin::TemplateOpenParam());
}

/* 0x8101d50c */
void MainPageItemFactory::BindNearMessageContent(ListItem *item, int32_t nearErr, bool isSelf)
{
	Widget *cardBtn = item->FindChild(IDParam(kRcoCardButton), 0);
	if (OpenProfileTemplate(cardBtn, IDParam(kRcoTmplNearMessage),
				Plugin::TemplateOpenParam()) < 0)
		return;

	Widget *titleText = item->FindChild(IDParam(kRcoCardMsgTitle), 0);
	Widget *bodyText = item->FindChild(IDParam(kRcoNearMsgBody), 0);
	if (titleText == NULL || bodyText == NULL)
		return;

	titleText->Hide(0xFF, NULL, NULL, 0.0f);
	bodyText->Hide(0xFF, NULL, NULL, 0.0f);
	titleText->AddEventListener(
		Handler::CB_STATE_READY,
		new CardEventListener<MainPageItemFactory>(
			this, &MainPageItemFactory::OnTextResize, item),
		false);
	bodyText->AddEventListener(
		Handler::CB_STATE_READY,
		new CardEventListener<MainPageItemFactory>(
			this, &MainPageItemFactory::OnTextResize, item),
		false);

	uint32_t titleId = 0;
	uint32_t bodyId = 0;
	if (isSelf) {
		if (nearErr == 0) {
			titleId = kRcoStrNearSelfOkTitle;
			bodyId = kRcoStrNearSelfOkBody;
		} else {
			switch (nearErr) {
			case kErrNearLocationDisabled:
				titleId = kRcoStrNearLocTitle;
				bodyId = kRcoStrNearLocBody;
				break;
			case kErrNearNoData:
				titleId = kRcoStrNearSelfNoDataT;
				bodyId = kRcoStrNearSelfNoDataB;
				break;
			case kErrNearPrivacyHidden:
				titleId = kRcoStrNearPrivacyTitle;
				bodyId = kRcoStrNearPrivacyBody;
				break;
			default:
				break;
			}
		}
	} else {
		switch (nearErr) {
		case kErrNearLocationDisabled:
			titleId = kRcoStrNearLocTitle;
			bodyId = kRcoStrNearLocBody;
			break;
		case kErrNearUserDisabled:
			titleId = kRcoStrNearDisabledTitle;
			bodyId = kRcoStrNearDisabledBody;
			break;
		case kErrNearNoData:
			titleId = kRcoStrNearOtherNoDataT;
			bodyId = kRcoStrNearOtherNoDataB;
			break;
		case kErrNearPrivacyHidden:
			titleId = kRcoStrNearPrivacyTitle;
			bodyId = kRcoStrNearPrivacyBody;
			break;
		default:
			break;
		}
	}

	titleText->SetString(wstring(GetProfileString(titleId)));
	bodyText->SetString(wstring(GetProfileString(bodyId)));
}

/* 0x8101da36 */
void MainPageItemFactory::BindNearStatsContent(ListItem *item, int32_t meetCount, int32_t gameCount)
{
	Widget *cardBtn = item->FindChild(IDParam(kRcoCardButton), 0);
	if (OpenProfileTemplate(cardBtn, IDParam(kRcoTmplNearStats),
				Plugin::TemplateOpenParam()) < 0)
		return;

	if (gameCount > 99) {
		Widget *plusText = cardBtn->FindChild(IDParam(kRcoNearGamePlus), 0);
		if (plusText != NULL)
			plusText->SetString(wstring(L"+"));
		gameCount = 99;
	}

	Widget *countText = cardBtn->FindChild(IDParam(kRcoNearGameCount), 0);
	if (countText != NULL)
		FriendLibSetNumberText(countText, gameCount, 2);

	Widget *unitText = cardBtn->FindChild(IDParam(kRcoNearGameUnit), 0);
	if (unitText != NULL) {
		uint32_t unitId = (gameCount == 1) ? kRcoStrNearGameSingular
						   : kRcoStrNearGamePlural;
		unitText->SetString(wstring(GetProfileString(unitId)));
	}

	if (meetCount >= 0) {
		if (OpenProfileTemplate(cardBtn, IDParam(kRcoTmplNearStars),
					Plugin::TemplateOpenParam()) >= 0) {
			int32_t capped = (meetCount < 50) ? meetCount : 50;
			int32_t fullStars = capped / 10;
			for (int32_t i = 0; i < fullStars; ++i) {
				Widget *starW = cardBtn->FindChild(
					IDParam(s_nearStarWidgetIds[i]), 0);
				if (starW != NULL) {
					starW->SetTexture(GetProfileTexture(kRcoTexNearStarFull));
					starW->SetMetaAlpha(1.0f, NULL, 65539, 0, 0.0f, NULL, NULL);
				}
			}

			int32_t partialIdx = (capped % 10 - 1) / 2;
			if (partialIdx >= 0 && fullStars < 5) {
				Widget *starW = cardBtn->FindChild(
					IDParam(s_nearStarWidgetIds[fullStars]), 0);
				if (starW != NULL) {
					starW->SetTexture(
						GetProfileTexture(s_nearStarTexIds[partialIdx]));
					starW->SetMetaAlpha(1.0f, NULL, 65539, 0, 0.0f, NULL, NULL);
				}
			}
		}
	} else {
		OpenProfileTemplate(cardBtn, IDParam(kRcoTmplNearNoStars),
				    Plugin::TemplateOpenParam());
	}
}

/* 0x8101dfa4 */
ListItem *MainPageItemFactory::CreateNearCard(CreateParam &param)
{
	ProfileTargetStack *stack = g_targetStack;
	if (stack == NULL)
		return NULL;
	ProfileTargetInfo &cur = stack->m_current;

	if (OpenProfileTemplate(param.m_parent, IDParam(kRcoTmplNearCard),
				Plugin::TemplateOpenParam()) < 0)
		return NULL;

	ListItem *item = static_cast<ListItem *>(
		param.m_parent->FindChild(IDParam(kRcoItemRoot), 0));
	item->m_name.m_idhash = 0;

	bool isSelf = (cur.m_relation == 1);
	int32_t nearErr = cur.m_nearResult;
	int32_t actionId = -1;

	if (isSelf) {
		if (nearErr == 0 || nearErr == kErrNearNoData) {
			BindNearMessageContent(item, nearErr, true);
			actionId = 14;
		} else if (nearErr == kErrNearLocationDisabled ||
			   nearErr == kErrNearPrivacyHidden) {
			BindNearMessageContent(item, nearErr, true);
			actionId = 13;
		} else {
			BindNearEmptyContent(item);
		}
	} else {
		if (nearErr == 0) {
			BindNearStatsContent(item, cur.m_nearMeetCount, cur.m_nearGameCount);
			actionId = 14;
		} else if (nearErr == kErrNearLocationDisabled ||
			   nearErr == kErrNearUserDisabled ||
			   nearErr == kErrNearNoData ||
			   nearErr == kErrNearPrivacyHidden) {
			BindNearMessageContent(item, nearErr, false);
			actionId = 13;
		} else {
			BindNearEmptyContent(item);
		}
	}

	Widget *cardBtn = item->FindChild(IDParam(kRcoCardButton), 0);
	if (cardBtn != NULL) {
		if (actionId < 0) {
			cardBtn->DisableEvent(kEventMaskDisableAll);
		} else {
			cardBtn->AddEventListener(
				ButtonBase::CB_BTN_DECIDE,
				new CardEventListener<MainPageItemFactory>(
					this, &MainPageItemFactory::OnActionDecide,
					reinterpret_cast<void *>(static_cast<intptr_t>(actionId))),
				false);
		}
	}
	return item;
}

/* 0x8101e25e */
void MainPageItemFactory::DisposeNearCard(DisposeParam &param)
{
	if (g_targetStack == NULL)
		return;
	Widget *cardBtn = param.m_item->FindChild(IDParam(kRcoCardButton), 0);
	if (cardBtn != NULL)
		cardBtn->DeleteEventListener(ButtonBase::CB_BTN_DECIDE, NULL);
}

/* ---------------- Segment 0: Presence / Friend Request / Blocked (0x8101e308..0x8101f90c) ---------------- */

/* 0x8101e308 */
ListItem *MainPageItemFactory::CreateFriendRequestCard(CreateParam &param)
{
	ProfileTargetInfo &cur = g_targetStack->m_current;

	IDParam tmplId(!cur.m_requestMessage.empty() ? kRcoTmplFriendReqWithMsg
						     : kRcoTmplFriendReqNoMsg);
	if (OpenProfileTemplate(param.m_parent, tmplId, Plugin::TemplateOpenParam()) < 0)
		return NULL;

	ListItem *item = static_cast<ListItem *>(
		param.m_parent->FindChild(IDParam(kRcoItemRoot), 0));
	item->m_name.m_idhash = 0;

	param.m_list_view->SetSegmentLayoutType(0, ListView::LAYOUT_TYPE_LIST_VARIABLE);
	param.m_list_view->SetCellSize(0, 0, *item->GetSize(0));

	Widget *titleText = item->FindChild(IDParam(kRcoCardMsgTitle), 0);
	if (titleText != NULL) {
		titleText->Hide(0xFF, NULL, NULL, 0.0f);
		titleText->AddEventListener(
			Handler::CB_STATE_READY,
			new CardEventListener<MainPageItemFactory>(
				this, &MainPageItemFactory::OnTextResize, item),
			false);
		titleText->SetString(wstring(GetProfileString(kRcoStrFriendReqTitle)));
	}

	Widget *msgText = item->FindChild(IDParam(kRcoFriendReqMsgText), 0);
	if (msgText != NULL) {
		msgText->Hide(0xFF, NULL, NULL, 0.0f);
		msgText->AddEventListener(
			Handler::CB_STATE_READY,
			new CardEventListener<MainPageItemFactory>(
				this, &MainPageItemFactory::OnRequestMsgResize, item),
			false);
		wstring msgW;
		Utf8ToUtf16(cur.m_requestMessage, &msgW);
		msgText->SetString(wstring(msgW.c_str()));
	}

	Widget *acceptBtn = item->FindChild(IDParam(kRcoFriendReqAcceptBtn), 0);
	if (acceptBtn != NULL) {
		acceptBtn->SetString(wstring(GetProfileString(kRcoStrFriendReqAccept)));
		acceptBtn->AddEventListener(
			ButtonBase::CB_BTN_DECIDE,
			new CardEventListener<MainPageItemFactory>(
				this, &MainPageItemFactory::OnActionDecide,
				reinterpret_cast<void *>(3)),
			false);
	}

	Widget *deleteBtn = item->FindChild(IDParam(kRcoFriendReqDeleteBtn), 0);
	if (deleteBtn != NULL) {
		deleteBtn->SetString(wstring(GetProfileString(kRcoStrFriendReqDelete)));
		deleteBtn->AddEventListener(
			ButtonBase::CB_BTN_DECIDE,
			new CardEventListener<MainPageItemFactory>(
				this, &MainPageItemFactory::OnActionDecide,
				reinterpret_cast<void *>(4)),
			false);
	}

	return item;
}

/* 0x8101ea3e */
ListItem *MainPageItemFactory::CreateAddFriendCard(CreateParam &param)
{
	if (OpenProfileTemplate(param.m_parent, IDParam(kRcoTmplAddFriendCard),
				Plugin::TemplateOpenParam()) < 0)
		return NULL;

	ListItem *item = static_cast<ListItem *>(
		param.m_parent->FindChild(IDParam(kRcoItemRoot), 0));
	item->m_name.m_idhash = 0;

	param.m_list_view->SetSegmentLayoutType(0, ListView::LAYOUT_TYPE_LIST_VARIABLE);
	param.m_list_view->SetCellSize(0, 0, *item->GetSize(0));

	Widget *titleText = item->FindChild(IDParam(kRcoCardMsgTitle), 0);
	if (titleText != NULL) {
		titleText->Hide(0xFF, NULL, NULL, 0.0f);
		titleText->AddEventListener(
			Handler::CB_STATE_READY,
			new CardEventListener<MainPageItemFactory>(
				this, &MainPageItemFactory::OnTextResize, item),
			false);
		titleText->SetString(wstring(GetProfileString(kRcoStrAddFriendMsg)));
	}

	Widget *addBtn = item->FindChild(IDParam(kRcoAddFriendBtn), 0);
	if (addBtn != NULL) {
		addBtn->SetString(wstring(GetProfileString(kRcoStrAddFriendBtn)));
		addBtn->AddEventListener(
			ButtonBase::CB_BTN_DECIDE,
			new CardEventListener<MainPageItemFactory>(
				this, &MainPageItemFactory::OnActionDecide,
				reinterpret_cast<void *>(2)),
			false);
	}
	return item;
}

/* 0x8101ee7a */
ListItem *MainPageItemFactory::CreatePendingOrBlockedCard(CreateParam &param)
{
	if (OpenProfileTemplate(param.m_parent, IDParam(kRcoTmplPendingBlocked),
				Plugin::TemplateOpenParam()) < 0)
		return NULL;

	ListItem *item = static_cast<ListItem *>(
		param.m_parent->FindChild(IDParam(kRcoItemRoot), 0));
	item->m_name.m_idhash = 0;

	ProfileTargetInfo &cur = g_targetStack->m_current;
	Widget *titleText = item->FindChild(IDParam(kRcoCardMsgTitle), 0);
	if (titleText != NULL) {
		titleText->Hide(0xFF, NULL, NULL, 0.0f);
		titleText->AddEventListener(
			Handler::CB_STATE_READY,
			new CardEventListener<MainPageItemFactory>(
				this, &MainPageItemFactory::OnTextResize, item),
			false);
		uint32_t msgId = 0;
		if (cur.m_relation == 3)
			msgId = kRcoStrReqPendingMsg;
		else if (cur.m_relation == 5)
			msgId = kRcoStrBlockedMsg;
		titleText->SetString(wstring(GetProfileString(msgId)));
	}
	return item;
}

/* 0x8101f14e */
ListItem *MainPageItemFactory::CreateOnlinePresenceCard(CreateParam &param)
{
	if (OpenProfileTemplate(param.m_parent, IDParam(kRcoTmplOnlinePresence),
				Plugin::TemplateOpenParam()) < 0)
		return NULL;

	ListItem *item = static_cast<ListItem *>(
		param.m_parent->FindChild(IDParam(kRcoItemRoot), 0));
	item->m_name.m_idhash = 0;

	ProfileTargetInfo &cur = g_targetStack->m_current;
	Widget *titleText = item->FindChild(IDParam(kRcoPresenceTitleText), 0);
	if (titleText != NULL) {
		titleText->Hide(0xFF, NULL, NULL, 0.0f);
		titleText->AddEventListener(
			Handler::CB_STATE_READY,
			new CardEventListener<MainPageItemFactory>(
				this, &MainPageItemFactory::OnTextResize, item),
			false);
		wstring titleW;
		Utf8ToUtf16(cur.m_gameTitleName, &titleW);
		if (cur.m_platform != 3) {
			wchar_t suffix[3];
			suffix[0] = L' ';
			suffix[1] = 0;
			suffix[2] = 0;
			if (cur.m_platform == 0)
				suffix[1] = static_cast<wchar_t>(0xF8E2);
			else if (cur.m_platform == 1)
				suffix[1] = static_cast<wchar_t>(0xF8E1);
			else if (cur.m_platform == 2)
				suffix[1] = static_cast<wchar_t>(0xF8E0);
			titleW.append(suffix);
		}
		titleText->SetString(wstring(titleW.c_str()));
	}

	Widget *commentText = item->FindChild(IDParam(kRcoPresenceCommentText), 0);
	if (commentText != NULL) {
		commentText->Hide(0xFF, NULL, NULL, 0.0f);
		if (!cur.m_gameStatus.empty()) {
			commentText->AddEventListener(
				Handler::CB_STATE_READY,
				new CardEventListener<MainPageItemFactory>(
					this, &MainPageItemFactory::OnTextResize, item),
				false);
			wstring commentW;
			Utf8ToUtf16(cur.m_gameStatus, &commentW);
			commentText->SetString(wstring(commentW.c_str()));
		}
	}
	return item;
}

/* 0x8101f59a */
ListItem *MainPageItemFactory::CreatePresenceCard(CreateParam &param)
{
	ProfileTargetStack *stack = g_targetStack;
	if (stack == NULL)
		return NULL;

	ListItem *item = NULL;
	switch (stack->m_current.m_relation) {
	case 1:
	case 2:
		item = CreateOnlinePresenceCard(param);
		break;
	case 3:
	case 5:
		item = CreatePendingOrBlockedCard(param);
		break;
	case 4:
		item = CreateFriendRequestCard(param);
		break;
	case 6:
		item = CreateAddFriendCard(param);
		break;
	default:
		break;
	}
	return item;
}

/* 0x8101f5e2 */
void MainPageItemFactory::DisposeFriendRequestCard(DisposeParam &param)
{
	Widget *acceptBtn = param.m_item->FindChild(IDParam(kRcoFriendReqAcceptBtn), 0);
	if (acceptBtn != NULL)
		acceptBtn->DeleteEventListener(ButtonBase::CB_BTN_DECIDE, NULL);

	Widget *deleteBtn = param.m_item->FindChild(IDParam(kRcoFriendReqDeleteBtn), 0);
	if (deleteBtn != NULL)
		deleteBtn->DeleteEventListener(ButtonBase::CB_BTN_DECIDE, NULL);
}

/* 0x8101f6f4 */
void MainPageItemFactory::DisposePresenceCard(DisposeParam &param)
{
	ProfileTargetStack *stack = g_targetStack;
	if (stack == NULL)
		return;

	switch (stack->m_current.m_relation) {
	case 4:
		DisposeFriendRequestCard(param);
		break;
	case 6: {
		Widget *addBtn = param.m_item->FindChild(IDParam(kRcoAddFriendBtn), 0);
		if (addBtn != NULL)
			addBtn->DeleteEventListener(ButtonBase::CB_BTN_DECIDE, NULL);
		break;
	}
	default:
		break;
	}
}

/* 0x8101f7b4 */
void MainPageItemFactory::OnRequestMsgResize(EventListener *listener, int32_t type,
					     Handler *self, Event *e, void *userData)
{
	(void)type;
	(void)e;
	Text *textWidget = static_cast<Text *>(self);
	ListItem *item = static_cast<ListItem *>(userData);

	uint32_t lineCount = 0;
	if (textWidget->GetLineCount(lineCount) >= 0) {
		if (lineCount > 1) {
			float linePitch = 0.0f;
			textWidget->GetLayoutAttribute(
				static_cast<paf::graph::TextLayoutAttribute>(5), linePitch);
			v4 delta(0.0f, static_cast<float>(lineCount - 1) * linePitch, 0.0f, 0.0f);
			v4 newSize = *item->GetSize(0) + delta;
			item->SetSize(newSize, NULL, 65540, 0, 0.0f, NULL, NULL);

			ListView *lv = item->GetListView();
			int32_t seg = item->GetSegmentIndex();
			lv->SetSegmentLayoutType(seg, ListView::LAYOUT_TYPE_LIST_VARIABLE);
			lv->SetCellSize(seg, 0, newSize);

			Widget *parent = textWidget->m_parent;
			if (parent != NULL) {
				v4 parentSize = *parent->GetSize(0) + delta;
				parent->SetSize(parentSize, NULL, 65540, 0, 0.0f, NULL, NULL);
			}
		}
		textWidget->Show(0xFF, NULL, NULL, 0.0f);
		textWidget->DeleteEventListener(Handler::CB_STATE_READY, listener);
	}
}

/* ---------------- Segment 4: Trophy Card (0x8101f90c..0x81020506) ---------------- */

/* 0x8101f90c */
ListItem *MainPageItemFactory::CreateTrophyCard(CreateParam &param)
{
	ProfileTargetStack *stack = g_targetStack;
	if (stack == NULL)
		return NULL;
	ProfileTargetInfo &cur = stack->m_current;

	if (OpenProfileTemplate(param.m_parent, IDParam(kRcoTmplTrophyCard),
				Plugin::TemplateOpenParam()) < 0)
		return NULL;

	ListItem *item = static_cast<ListItem *>(
		param.m_parent->FindChild(IDParam(kRcoItemRoot), 0));
	item->m_name.m_idhash = 0;

	int32_t level = cur.m_trophyLevel;

	Widget *levelText = item->FindChild(IDParam(kRcoTrophyLevelText), 0);
	if (levelText != NULL) {
		if (level > 0)
			FriendLibSetNumberText(levelText, level, 3);
		else
			levelText->SetString(wstring(GetProfileString(kRcoStrTrophyDash)));
	}

	ProgressBar *bar = static_cast<ProgressBar *>(
		item->FindChild(IDParam(kRcoTrophyProgressBar), 0));
	if (bar != NULL) {
		if (level > 0) {
			bar->SetLabelMode(ProgressBar::LABEL_MODE_PERCENTAGE);
			bar->SetMaxValue(static_cast<int32_t>(100));
		} else {
			bar->SetLabelMode(ProgressBar::LABEL_MODE_MANUAL);
			wstring dashPct = shellFormatText(
				GetProfileString(kRcoStrTrophyPercentFmt),
				GetProfileString(kRcoStrTrophyDash));
			Widget *labelW = bar->FindChild(IDParam(kRcoTrophyProgressLabel), 0);
			labelW->SetString(dashPct);
			bar->SetMaxValue(static_cast<int32_t>(100));
		}
		bar->SetValue(static_cast<int32_t>(cur.m_trophyProgress), false,
			      ProgressBar::BAR_FORE);
	}

	int32_t total = 0;

	Widget *platText = item->FindChild(IDParam(kRcoTrophyPlatCount), 0);
	if (platText != NULL) {
		if (level > 0) {
			int32_t val = cur.m_trophyPlatinum;
			total = val;
			if (val > 9999)
				val = 9999;
			FriendLibSetNumberText(platText, val, 9);
		} else {
			platText->SetString(wstring(GetProfileString(kRcoStrTrophyDash)));
			total = -1;
		}
	}

	Widget *goldText = item->FindChild(IDParam(kRcoTrophyGoldCount), 0);
	if (goldText != NULL) {
		if (level > 0) {
			int32_t val = cur.m_trophyGold;
			total += val;
			if (val > 99999)
				val = 99999;
			FriendLibSetNumberText(goldText, val, 9);
		} else {
			goldText->SetString(wstring(GetProfileString(kRcoStrTrophyDash)));
			total = -1;
		}
	}

	Widget *silverText = item->FindChild(IDParam(kRcoTrophySilverCount), 0);
	if (silverText != NULL) {
		if (level > 0) {
			int32_t val = cur.m_trophySilver;
			total += val;
			if (val > 99999)
				val = 99999;
			FriendLibSetNumberText(silverText, val, 9);
		} else {
			silverText->SetString(wstring(GetProfileString(kRcoStrTrophyDash)));
			total = -1;
		}
	}

	Widget *bronzeText = item->FindChild(IDParam(kRcoTrophyBronzeCount), 0);
	if (bronzeText != NULL) {
		if (level > 0) {
			int32_t val = cur.m_trophyBronze;
			total += val;
			if (val > 99999)
				val = 99999;
			FriendLibSetNumberText(bronzeText, val, 9);
		} else {
			bronzeText->SetString(wstring(GetProfileString(kRcoStrTrophyDash)));
			total = -1;
		}
	}

	Widget *totalText = item->FindChild(IDParam(kRcoTrophyTotalCount), 0);
	if (totalText != NULL) {
		if (level > 0) {
			if (total > 999999)
				total = 999999;
			FriendLibSetNumberText(totalText, total, 9);
		} else {
			totalText->SetString(wstring(GetProfileString(kRcoStrTrophyDash)));
		}
	}

	Widget *cardBtn = item->FindChild(IDParam(kRcoCardButton), 0);
	if (cardBtn != NULL) {
		cardBtn->AddEventListener(
			ButtonBase::CB_BTN_DECIDE,
			new CardEventListener<MainPageItemFactory>(
				this, &MainPageItemFactory::OnActionDecide,
				reinterpret_cast<void *>(12)),
			false);
	}
	return item;
}

/* 0x8102045c */
void MainPageItemFactory::DisposeTrophyCard(DisposeParam &param)
{
	if (g_targetStack == NULL)
		return;
	Widget *cardBtn = param.m_item->FindChild(IDParam(kRcoCardButton), 0);
	if (cardBtn != NULL)
		cardBtn->DeleteEventListener(ButtonBase::CB_BTN_DECIDE, NULL);
}

} /* namespace npp2 */
