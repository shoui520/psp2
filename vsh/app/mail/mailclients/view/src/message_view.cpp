/*
 * MessageView (0x8101A4B0..0x810239DA).
 */
#include "psn_mail_main/psn_mail_plugin.h"
#include <kernel/appmgr.h>
#include <common/char_encoding.h>
#include <common/string_util.h>
#include <graphics/drawobj/plane_obj.h>
#include <rtc/rtc.h>
#include <std/math.h>
#include <std/stdio.h>
#include <widget/w_appicon_simple.h>
#include <widget/w_box.h>
#include <widget/w_button.h>
#include <widget/w_composite_drawer.h>
#include <widget/w_plane.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_text_box.h>
#include "common/include/mail_dialogs_ext.h"
#include "common/include/util.h"
#include "controller/include/mail_tasks.h"
#include "manager/include/account.h"
#include "manager/include/group_info.h"
#include "manager/include/image_surface_pool.h"
#include "view/include/header_footer_view.h"
#include "view/include/message_list_view.h"
#include "view/include/message_view.h"
#include "view/include/root_view.h"
#include "vsh/app/shell/shell_text_util.h"

using namespace paf;
using namespace paf::common;

namespace mail {

/* the parts of the page */
static const uint32_t ID_GAME_BOX = 0xA8AF1737u;
static const uint32_t ID_GAME_ICON_BUSY = 0x00BAD52Bu;
static const uint32_t ID_DETAIL_NAME = 0xC149F8ACu;
static const uint32_t ID_DETAIL_DESCRIPTION = 0x81D69D39u;
static const uint32_t ID_DETAIL_IMAGE = 0x16818B54u;
static const uint32_t ID_DETAIL_BOX = 0x132158BDu;
static const uint32_t ID_PLAYERS_BUTTON = 0x25156420u;
static const uint32_t ID_NOTICE_BOX = 0xE302B027u;
static const uint32_t ID_NOTICE_TEXT = 0xEAF33055u;
static const uint32_t ID_GAME_TITLE = 0xB22543A2u;
static const uint32_t ID_ACTION_TEXT = 0x211CD17Eu;
static const uint32_t ID_EXPIRATION_TEXT = 0x440D46EEu;
static const uint32_t ID_ACTION_BUTTON = 0x46E144C3u;
static const uint32_t ID_ATTACHMENT_BUTTON = 0x4E349230u;
static const uint32_t ID_ATTACHMENT_IMAGE = 0xCC2B6FC3u;
static const uint32_t ID_PLATFORM_ICON_BOX = 0x92D7F4EFu;
static const uint32_t ID_PARTY_BOX = 0x9683F0FAu;
static const uint32_t ID_PARTY_NAME = 0x63000D9Fu;
static const uint32_t ID_PARTY_ELAPSED_LABEL = 0xBEE5F3CCu;
static const uint32_t ID_PARTY_PLAYERS_LABEL = 0x02403BA6u;
static const uint32_t ID_PARTY_MEMBERS_LABEL = 0x932FD373u;
static const uint32_t ID_SESSION_ELAPSED = 0x9B68DF44u;
static const uint32_t ID_SESSION_PLAYER_NUM = 0x4757EA47u;
static const uint32_t ID_SESSION_STATUS_BOX = 0x550696ACu;
static const uint32_t ID_SESSION_STATUS_LABEL = 0x5979DA8Au;
static const uint32_t ID_SESSION_STATUS_TEXT = 0x20A75F2Cu;
static const uint32_t ID_SESSION_PLAYER_BOX = 0x12C2C7A7u;
static const uint32_t ID_PLAYER_NAME = 0xBC928D69u;
static const uint32_t ID_VOICE_TIME = 0x2AE9B9F7u;
static const uint32_t ID_BODY_BUSY = 0x531E99E7u;
static const uint32_t ID_BODY_STATUS_TEXT = 0x02D70DB5u;
static const uint32_t ID_SUBJECT = 0x9A52A24Cu;
static const uint32_t ID_SUBJECT_BOX = 0xE3D0B55Eu;
static const uint32_t ID_TEXT_BOX_BELOW = 0xDC4E39ABu;
static const uint32_t ID_TEXT_BOX_SIDE = 0x9E8C9E67u;
static const uint32_t ID_MEMBERS_BUTTON = 0x12122FBAu;
/* the panels for what is attached, and the boxes in two of them */
static const uint32_t ID_PANEL_ATTACHMENT = 0xA1E0E4C9u;
static const uint32_t ID_PANEL_GAME = 0x9F3AFC0Fu;
static const uint32_t ID_PANEL_GAME_BOX = 0x64F08133u;
static const uint32_t ID_PANEL_PARTY = 0xB6C4B5EBu;
static const uint32_t ID_PANEL_TITLE_ONLY = 0x6E18B806u;
static const uint32_t ID_PANEL_TITLE_BOX = 0x42F4ACC7u;
/* the templates */
static const uint32_t ID_TEMPLATE_SESSION = 0x5948F915u;
static const uint32_t ID_TEMPLATE_SESSION_PLAYERS = 0xC356556Cu;
static const uint32_t ID_TEMPLATE_SESSION_STATUS = 0x21835295u;
static const uint32_t ID_TEMPLATE_PLAYER = 0x2D5E8B1Bu;
static const uint32_t ID_TEMPLATE_GAME_DATA = 0xC1752AD6u;
static const uint32_t ID_TEMPLATE_NOTICE = 0x97B06F88u;
static const uint32_t ID_TEMPLATE_PARTY = 0xBA5E7559u;
static const uint32_t ID_TEMPLATE_GAME_MESSAGE = 0x22BE53C1u;
static const uint32_t ID_TEMPLATE_TEXT = 0xAA64A231u;
/* the textures */
static const uint32_t ID_TEX_NO_IMAGE = 0xE7344030u;
static const uint32_t ID_TEX_GAME = 0x208BD7FFu;
static const uint32_t ID_TEX_PARTY = 0xFC10A100u;
static const uint32_t ID_TEX_VOICE = 0x84036AA5u;
static const uint32_t ID_TEX_CALENDAR = 0x26624524u;
/* the strings, after the English ones */
static const uint32_t ID_MSG_EXTERNAL_WEBSITE = 0x6C471988u;
static const uint32_t ID_MSG_ACCEPT = 0xF61D18D6u;
static const uint32_t ID_MSG_CANNOT_ACCEPT = 0xAAF5E15Du;
static const uint32_t ID_MSG_JOIN = 0x8B86CCB8u;
static const uint32_t ID_MSG_CANNOT_JOIN = 0xCDB7ACFAu;
static const uint32_t ID_MSG_PARTY_MEMBERS = 0x9363C04Au;
static const uint32_t ID_MSG_SECONDS = 0xD956A0D8u;
static const uint32_t ID_MSG_REPORT = 0x5B1457ADu;

enum {
	TIMER_VOICE_TIME = 1
};

MessageView::MessageView()
	: m_header(NULL)
	, m_avatar(NULL)
	, m_bodyText(NULL)
	, m_scrollView(NULL)
	, m_message()
	, m_imageRequest()
	, m_scrollPos(0.0f)
	, m_progressDialogId("SceMailRead_ProgressDialog")
	, m_voiceDuration(0)
{
	/* the edges of the buttons' pictures that are not stretched with them */
	intrusive_ptr<graph::Surface> texture =
		PsnMailPlugin::GetInstance()->m_plugin->GetTexture(IDParam(0x7BB10D96u));
	texture->SetMargin(14, 0, 0, 0);
	texture = PsnMailPlugin::GetInstance()->m_plugin->GetTexture(IDParam(0xB13EACA0u));
	texture->SetMargin(0, 0, 14, 0);
}

MessageView::~MessageView()
{
}

/* The session an invitation is for, once the game's title is known */
void MessageView::RequestSessionDetail(const string &sessionId)
{
	intrusive_ptr<MessageInfo> msg = m_message;

	if ((m_viewFlags & 1) != 0 && msg.get() != NULL && msg->m_messageKind == 11 &&
	    (msg->m_stateFlags & 0x80) != 0)
		GetSessionDetailTask::Submit(msg, string(sessionId));
}

/* The name and the picture of the data attached to a game alert */
inline void MessageView::RequestGameDataDetail()
{
	intrusive_ptr<MessageInfo> msg = m_message;

	if ((m_viewFlags & 1) != 0 && msg.get() != NULL && m_message->m_messageKind == 10)
		GetGameDataDetailTask::Submit(msg);
}

/* What the message is for is over: the server is told, and the page shows it */
inline void MessageView::SetExpired()
{
	if (m_message.get() != NULL) {
		if ((m_message->m_flags & 8) == 0)
			SyncServerTask::Submit(true, false, 4);
		m_message->UpdateFlags(8, 0);
		RefreshGameInfo();
	}
}

/* Another message in the page's place */
void MessageView::ChangeMessage(intrusive_ptr<MessageInfo> msg)
{
	if (msg.get() == NULL || m_page == NULL)
		return;
	if (m_message.get() != NULL && m_message->m_groupId == msg->m_groupId &&
	    m_message->m_messageId == msg->m_messageId)
		return;

	intrusive_ptr<MessageDetail> detail =
		PsnMailPlugin::GetInstance()->GetAccount()->GetMessageDetail(msg->m_key, false);
	if (detail.get() != NULL)
		detail->SetState(0);

	OnClose(VIEW_ID);
	m_page->DestroyWidget();
	OnOpen(VIEW_ID, 0, msg);
	OnOpenDone();
	m_page->Hide(transition::Type_Reset, NULL, NULL, 0.0f);
	m_page->Show(transition::Type_Reset, new Timer(500.0f), NULL, 0.0f);
}

/* The game's icon, asked for if it is not here yet */
void MessageView::UpdateGameIcon()
{
	if (m_message->m_localAttachmentPath.size() == 0) {
		if ((m_message->m_stateFlags & 0x80) == 0)
			PsnMailPlugin::GetInstance()->m_networkMgr.RequestGetTitleInfo(
				m_message->m_titleId, true);
		return;
	}

	ui::Box *box = FindWidget<ui::Box>(m_page, IDParam(ID_GAME_BOX));
	if (box == NULL)
		return;
	ui::Plane *icon = FindWidget<ui::Plane>(box, IDParam(rco::plane_game_icon));
	if (icon == NULL)
		return;
	ui::Plane *busy = FindWidget<ui::Plane>(box, IDParam(ID_GAME_ICON_BUSY));
	if (busy == NULL)
		return;

	if ((m_message->m_stateFlags & 0x80) != 0) {
		LoadImageToWidget(icon, string(m_message->m_localAttachmentPath), OnGameIconLoaded,
				  busy);
	} else {
		ui::Widget *appIcon = icon->GetChild(0);
		if (appIcon != NULL)
			LoadImageToWidget(appIcon, string(m_message->m_localAttachmentPath),
					  OnGameIconLoaded, busy);
	}
}

/* The name, the description and the picture of the data attached to a game alert */
void MessageView::UpdateGameDataDetail()
{
	if (m_message->m_messageKind == 10 && (m_message->m_stateFlags & 0x80) != 0) {
		intrusive_ptr<GameDataDetail> detail =
			PsnMailPlugin::GetInstance()->GetAccount()->GetGameDataDetail();

		if (detail.get() != NULL) {
			if (m_message->CheckExpiration(0) ==
			    static_cast<int32_t>(MAIL_ERROR_INVALID_FILE)) {
				SetWidgetString<ui::Text>(m_page, IDParam(ID_DETAIL_NAME), wstring(L""));
				SetWidgetString<ui::Text>(m_page, IDParam(ID_DETAIL_DESCRIPTION),
							  wstring(L""));
				SetWidgetTextureOf<ui::Plane>(m_page, IDParam(ID_DETAIL_IMAGE),
						      PsnMailPlugin::GetInstance()->m_plugin->GetTexture(
							      IDParam(ID_TEX_NO_IMAGE)));
			} else {
				SetWidgetString<ui::Text>(m_page, IDParam(ID_DETAIL_NAME),
							  Utf8ToWString(detail->m_dataName));
				SetWidgetString<ui::Text>(m_page, IDParam(ID_DETAIL_DESCRIPTION),
							  Utf8ToWString(detail->m_dataDescription));
				ui::Plane *image = FindWidget<ui::Plane>(m_page, IDParam(ID_DETAIL_IMAGE));
				detail->RequestThumbnail(image);
			}

			if ((m_viewFlags & 0x1000) != 0 && (m_message->m_stateFlags & 0x100) != 0) {
				m_viewFlags &= ~0x1000u;
				LaunchOfferUrl(m_message);
			}
			m_message->SetLocalAttachmentPath(detail->m_titleIconPath);
			UpdateGameIcon();
		}
	}
}

/* What an invitation or a game alert is for, and whether it can still be answered */
void MessageView::UpdateGameInfo(const IDParam &iconId, bool isOpening)
{
	bool isPartyInvitation = m_message->IsPartyInvitation();

	if (isOpening == true && (m_message->m_stateFlags & 0x80) != 0 && !isPartyInvitation) {
		ui::Box *box = FindWidget<ui::Box>(m_page, IDParam(ID_DETAIL_BOX));
		if (box == NULL)
			return;

		switch (m_message->m_messageKind) {
		case 11:
			if (OpenTemplate(box, IDParam(ID_TEMPLATE_SESSION)) != 0)
				return;
			if (OpenTemplate(box, IDParam(ID_TEMPLATE_SESSION_PLAYERS)) != 0)
				return;
			EnableButton(box, IDParam(ID_PLAYERS_BUTTON), false);
			break;
		case 10:
			if (OpenTemplate(box, IDParam(ID_TEMPLATE_GAME_DATA)) != 0)
				return;
			break;
		}

		if ((m_message->m_stateFlags & 0x100) != 0) {
			ui::Box *noticeBox = FindWidget<ui::Box>(m_page, IDParam(ID_NOTICE_BOX));
			if (OpenTemplate(noticeBox, IDParam(ID_TEMPLATE_NOTICE)) != 0)
				return;
			SetWidgetString<ui::Text>(
				noticeBox, IDParam(ID_NOTICE_TEXT),
				wstring(PsnMailPlugin::GetInstance()->m_plugin->GetString(
					IDParam(ID_MSG_EXTERNAL_WEBSITE))));
		}
	}

	ui::Box *gameBox = FindWidget<ui::Box>(m_page, IDParam(ID_GAME_BOX));
	if (gameBox == NULL)
		return;
	ui::Text *titleText = FindWidget<ui::Text>(gameBox, IDParam(ID_GAME_TITLE));
	if (titleText == NULL)
		return;
	titleText->AddEventListener(EVENT_TEXT_LAYOUT, this, true);

	wstring title;
	Utf8ToUtf16(m_message->m_titleNameUtf8, &title, 0);
	if ((m_message->m_stateFlags & 0x80) != 0 && !isPartyInvitation && title.size() != 0) {
		/* a title of two lines goes on one here */
		for (size_t i = 0; i < title.size(); ++i) {
			if (title.at(i) == L'\n')
				title.at(i) = L' ';
		}
	}
	SetWidgetString<ui::Text>(gameBox, IDParam(ID_GAME_TITLE), title);

	wstring action(L"");
	switch (m_message->m_messageKind) {
	case 11:
		if (isPartyInvitation)
			action = PsnMailPlugin::GetInstance()->m_plugin->GetString(
				IDParam(rco::msg_join_this_party));
		else if (m_message->IsPs4Supported() && !m_message->IsVitaSupported())
			action = PsnMailPlugin::GetInstance()->m_plugin->GetString(
				IDParam(ID_MSG_CANNOT_JOIN));
		else
			action = PsnMailPlugin::GetInstance()->m_plugin->GetString(IDParam(ID_MSG_JOIN));
		break;
	case 10:
	case 13:
		if (m_message->IsPs4Supported() && !m_message->IsVitaSupported())
			action = PsnMailPlugin::GetInstance()->m_plugin->GetString(
				IDParam(ID_MSG_CANNOT_ACCEPT));
		else
			action = PsnMailPlugin::GetInstance()->m_plugin->GetString(
				IDParam(ID_MSG_ACCEPT));
		break;
	}
	SetWidgetString<ui::Text>(gameBox, IDParam(ID_ACTION_TEXT), action);

	wstring expiration(L"");
	if (m_message->CheckExpiration(0) != static_cast<int32_t>(MAIL_ERROR_NO_EXPIRE)) {
		if (m_message->CheckExpiration(0) == static_cast<int32_t>(MAIL_ERROR_INVALID_FILE))
			expiration = PsnMailPlugin::GetInstance()->m_plugin->GetString(
				IDParam(rco::msg_expired));
		else
			expiration = shellFormatText(
				PsnMailPlugin::GetInstance()->m_plugin->GetString(
					IDParam(rco::msg_expire_variable)),
				FormatDateTime(m_message->m_expireDate).c_str());
	}
	SetWidgetString<ui::Text>(gameBox, IDParam(ID_EXPIRATION_TEXT), expiration);

	if (isOpening) {
		if ((m_message->m_stateFlags & 0x80) != 0 && !isPartyInvitation) {
			UpdateGameIcon();
		} else {
			SetWidgetTextureOf<ui::Plane>(gameBox, IDParam(rco::plane_index_icon),
					      PsnMailPlugin::GetInstance()->m_plugin->GetTexture(iconId));
			if (!isPartyInvitation) {
				if (!m_message->IsVitaSupported() && !m_message->IsPs4Supported()) {
					SetWidgetVisible(gameBox, IDParam(ID_GAME_ICON_BUSY), false);
					SetWidgetVisible(gameBox, IDParam(rco::plane_game_icon), false);
				} else if (m_message->IsVitaSupported()) {
					ui::AppIconSimple *icon = new ui::AppIconSimple(
						FindWidget<ui::Plane>(gameBox,
								      IDParam(rco::plane_game_icon)),
						NULL);
					if (icon == NULL)
						return;
					icon->SetSize(GetWidgetSizeOf<ui::Plane>(
						gameBox, IDParam(rco::plane_game_icon)));
					icon->Hide(transition::Type_Reset, NULL, NULL, 0.0f);
					UpdateGameIcon();
				}
			}
		}
	}
	SetPlatformIcons(m_message, gameBox);

	m_message->UpdateActionable(0);
	if (!m_message->m_isActionable) {
		{
			ui::Button *button = FindWidget<ui::Button>(gameBox, IDParam(ID_ACTION_BUTTON));
			if (button != NULL)
				button->Disable(false);
		}
		math::v4 color(0.0f, 0.0f, 0.0f, 1.0f);
		graph::DrawObj *drawObj =
			GetDrawObjOf<ui::Button>(gameBox, IDParam(ID_ACTION_BUTTON), 0);
		if (drawObj != NULL)
			drawObj->SetColor(color);
		drawObj = GetDrawObjOf<ui::Button>(gameBox, IDParam(ID_ACTION_BUTTON), 67);
		if (drawObj != NULL)
			drawObj->SetColor(color);
		drawObj = GetDrawObjOf<ui::Button>(gameBox, IDParam(ID_ACTION_BUTTON), 68);
		if (drawObj != NULL)
			drawObj->SetColor(color);
	} else {
		ui::Button *button = FindWidget<ui::Button>(gameBox, IDParam(ID_ACTION_BUTTON));
		if (button != NULL)
			button->Enable(false);
	}

	if (m_message->IsVitaSupported()) {
		if (m_message->CheckExpiration(0) == static_cast<int32_t>(MAIL_ERROR_INVALID_FILE) ||
		    (m_message->m_flags & 4) != 0) {
			SetWidgetString<ui::Text>(gameBox, IDParam(ID_ACTION_TEXT), wstring(L""));
			HideWidgetOf<ui::Text>(gameBox, IDParam(ID_ACTION_TEXT), true);
		} else {
			ShowWidget(gameBox, IDParam(ID_ACTION_TEXT), true);
		}
	}

	if (isPartyInvitation && isOpening) {
		ui::Box *partyBox = FindWidget<ui::Box>(m_page, IDParam(ID_PARTY_BOX));
		if (partyBox == NULL)
			return;
		if (OpenTemplate(partyBox, IDParam(ID_TEMPLATE_PARTY)) != 0)
			return;

		SetWidgetString<ui::Text>(
			partyBox, IDParam(ID_PARTY_ELAPSED_LABEL),
			shellFormatText(PsnMailPlugin::GetInstance()->m_plugin->GetString(
						IDParam(rco::msg_elapsed_time)),
					L""));
		SetWidgetString<ui::Text>(
			partyBox, IDParam(ID_PARTY_PLAYERS_LABEL),
			shellFormatText(PsnMailPlugin::GetInstance()->m_plugin->GetString(
						IDParam(rco::msg_title_player)),
					L""));
		SetWidgetString<ui::Text>(
			partyBox, IDParam(ID_PARTY_MEMBERS_LABEL),
			shellFormatText(PsnMailPlugin::GetInstance()->m_plugin->GetString(
						IDParam(ID_MSG_PARTY_MEMBERS)),
					L""));
	}
	UpdateGameDataDetail();
}

void MessageView::RefreshGameInfo()
{
	if (m_message.get() == NULL)
		return;

	switch (m_message->m_messageKind) {
	case 10:
	case 11:
	case 13: {
		IDParam iconId(ID_TEX_GAME);
		if (m_message->IsPartyInvitation())
			iconId.SetIDHash(ID_TEX_PARTY);
		UpdateGameInfo(iconId, false);
		break;
	}
	}
}

/* The session an invitation is for: its name, how long it has gone on and who is in it */
void MessageView::UpdateSessionDetail()
{
	intrusive_ptr<SessionInviteDetail> detail =
		PsnMailPlugin::GetInstance()->GetAccount()->GetSessionDetail();
	if (detail.get() == NULL)
		return;

	if (detail->m_invitationId == m_message->m_messageId) {
		m_message->SetLocalAttachmentPath(detail->m_titleIconPath);
		UpdateGameIcon();
	} else {
		detail->SetSessionImage(SharedPtr<File>());
		return;
	}

	if (detail->m_sessionId == "") {
		/* the session is over */
		if (detail->m_isUsed) {
			SetExpired();
		}

		SetWidgetString<ui::Text>(m_page, IDParam(ID_DETAIL_NAME), wstring(L""));
		SetWidgetString<ui::Text>(m_page, IDParam(ID_PARTY_NAME), wstring(L""));
		SetWidgetString<ui::Text>(m_page, IDParam(ID_SESSION_ELAPSED), wstring(L""));
		SetWidgetString<ui::Text>(m_page, IDParam(ID_SESSION_PLAYER_NUM), wstring(L""));
		SetWidgetTextureOf<ui::Plane>(m_page, IDParam(ID_DETAIL_IMAGE),
				      PsnMailPlugin::GetInstance()->m_plugin->GetTexture(
					      IDParam(ID_TEX_NO_IMAGE)));
		EnableButton(m_page, IDParam(ID_PLAYERS_BUTTON), false);

		ui::Widget *statusBox = m_page->FindChild(IDParam(ID_SESSION_STATUS_BOX), 0);
		if (statusBox == NULL)
			return;
		for (int32_t i = 0; i < static_cast<int32_t>(statusBox->m_children.size()); ++i) {
			if (statusBox->GetChild(i) != NULL)
				statusBox->GetChild(i)->DestroyWidget();
		}

		ui::Widget *playerBox = m_page->FindChild(IDParam(ID_SESSION_PLAYER_BOX), 0);
		if (playerBox == NULL)
			return;
		playerBox->DeleteEventListener(EVENT_TEXT_LAYOUT, NULL);
		playerBox->m_user_data[0] = NULL;
		for (int32_t i = 0; i < static_cast<int32_t>(playerBox->m_children.size()); ++i) {
			if (playerBox->GetChild(i) != NULL)
				playerBox->GetChild(i)->DestroyWidget();
		}
		return;
	}

	if (m_message->IsPartyInvitation()) {
		SetWidgetString<ui::Text>(m_page, IDParam(ID_PARTY_NAME),
					  Utf8ToWString(detail->m_sessionName.c_str()));
	} else {
		SetWidgetString<ui::Text>(m_page, IDParam(ID_DETAIL_NAME),
					  Utf8ToWString(detail->m_sessionName.c_str()));
	}

	uint64_t now;
	rtc::GetCurrentNetworkTick(&now);
	uint32_t elapsed = 0;
	if (now > detail->m_createTick)
		elapsed = (now - detail->m_createTick) / 1000000;
	uint32_t hours = 99;
	uint32_t minutes = 59;
	uint32_t seconds = 59;
	if (elapsed < 100 * 60 * 60) {
		uint64_t time = elapsed;
		seconds = time % 60;
		minutes = static_cast<uint64_t>(sce_paf_floor(static_cast<double>(time / 60))) % 60;
		hours = static_cast<uint64_t>(sce_paf_floor(static_cast<double>(time / 3600))) % 100;
	}
	SetWidgetString<ui::Text>(m_page, IDParam(ID_SESSION_ELAPSED),
				  Utf8ToWString(FormatString("%02d:%02d:%02d", hours, minutes, seconds)));
	SetWidgetString<ui::Text>(m_page, IDParam(ID_SESSION_PLAYER_NUM),
				  Utf8ToWString(FormatString("%d/%d", detail->m_members.size(), detail->m_maxUsers)));

	ui::Widget *statusBox = m_page->FindChild(IDParam(ID_SESSION_STATUS_BOX), 0);
	if (statusBox == NULL)
		return;
	if (detail->m_sessionStatus.size() == 0) {
		for (int32_t i = 0; i < static_cast<int32_t>(statusBox->m_children.size()); ++i) {
			if (statusBox->GetChild(i) != NULL)
				statusBox->GetChild(i)->DestroyWidget();
		}
	} else {
		if (statusBox->m_children.size() == 0) {
			if (OpenTemplate(statusBox, IDParam(ID_TEMPLATE_SESSION_STATUS)) != 0)
				return;
		}
		SetWidgetString<ui::Text>(
			m_page, IDParam(ID_SESSION_STATUS_LABEL),
			shellFormatText(PsnMailPlugin::GetInstance()->m_plugin->GetString(
						IDParam(rco::msg_status)),
					L""));

		SetWidgetString<ui::Text>(m_page, IDParam(ID_SESSION_STATUS_TEXT),
					  Utf8ToWString(detail->m_sessionStatus));
	}

	ui::Widget *playerBox = m_page->FindChild(IDParam(ID_SESSION_PLAYER_BOX), 0);
	if (playerBox == NULL)
		return;
	playerBox->AddEventListener(EVENT_TEXT_LAYOUT, this, true);
	playerBox->m_user_data[0] = NULL;

	vector<intrusive_ptr<Address> > players(detail->GetMembers());
	for (int32_t i = players.size(); i < static_cast<int32_t>(playerBox->m_children.size()); ++i) {
		if (playerBox->GetChild(i) != NULL)
			playerBox->GetChild(i)->DestroyWidget();
	}

	int32_t playerNum;
	if (m_message->IsPartyInvitation()) {
		playerNum = players.size();
	} else {
		playerNum = 6;
		if (static_cast<int32_t>(players.size()) <= 6)
			playerNum = players.size();
	}

	bool isChanged = false;
	for (int32_t i = 0; i < playerNum; ++i) {
		if (playerBox->GetChild(i) == NULL) {
			isChanged = true;
			if (OpenTemplate(playerBox, IDParam(ID_TEMPLATE_PLAYER)) != 0)
				return;
		}

		ui::Widget *plane = playerBox->GetChild(i);
		if (plane == NULL)
			return;
		ui::Widget *avatar = plane->FindChild(IDParam(rco::plane_member_avatar_icon), 0);
		if (avatar == NULL)
			return;
		if (players[i]->m_onlineId != plane->m_name.GetID()) {
			isChanged = true;
			players[i]->SetAvatarWidget(avatar, intrusive_ptr<GroupInfo>(NULL));
			SetWidgetString<ui::Text>(plane, IDParam(ID_PLAYER_NAME),
						  Utf8ToWString(players[i]->m_onlineId.c_str()));
			SetWidgetSizeOf<ui::Text>(plane, IDParam(ID_PLAYER_NAME),
						  math::v4(0.0f, 48.0f, 0.0f, 0.0f));
			plane->SetName(players[i]->m_onlineId.c_str());
		}
	}
	if (playerNum > 0)
		EnableButton(m_page, IDParam(ID_PLAYERS_BUTTON), true);
	else
		EnableButton(m_page, IDParam(ID_PLAYERS_BUTTON), false);

	if (isChanged) {
		for (int32_t i = 0; i < static_cast<int32_t>(playerBox->m_children.size()); ++i) {
			ui::Widget *plane = playerBox->GetChild(i);
			if (plane == NULL)
				return;
			HideWidgetOf<ui::Plane>(plane, IDParam(rco::plane_member_avatar_icon), true);
			HideWidgetOf<ui::Text>(plane, IDParam(ID_PLAYER_NAME), true);
		}
	}

	ui::Plane *image = FindWidget<ui::Plane>(m_page, IDParam(ID_DETAIL_IMAGE));
	if (image != NULL && detail->GetSessionImage().get() != NULL)
		detail->RequestSessionImage(image);
}

/* False, and back to the list, where the message or its group is gone */
bool MessageView::CheckMessageExists()
{
	if (m_message.get() == NULL)
		return false;

	intrusive_ptr<GroupInfo> group = GetCurrentGroup();
	if (group.get() == NULL)
		return false;

	intrusive_ptr<MessageInfo> msg =
		PsnMailPlugin::GetInstance()->GetAccount()->FindMessage(m_message->m_key);
	intrusive_ptr<GroupInfo> found =
		PsnMailPlugin::GetInstance()->GetAccount()->FindGroup(group->m_groupId);
	if (msg.get() == NULL || found.get() == NULL || msg->m_isDeleted) {
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			11, 7, 0, intrusive_ptr<RefObj>(GetCurrentGroup().get()));
		return false;
	}
	return true;
}

void MessageView::SetAttachmentSurface(intrusive_ptr<ValueBox<intrusive_ptr<graph::Surface> > > box)
{
	if (box.get() == NULL)
		return;

	intrusive_ptr<graph::Surface> surface = box->m_value;
	if (surface.get() == NULL)
		return;
	if (m_message.get() == NULL || (m_message->m_stateFlags & 0x80) != 0)
		return;

	switch (m_message->m_messageKind) {
	case 3:
	case 15:
	case 16:
	case 17:
	case 18:
	case 22: {
		ui::Plane *plane = FindWidget<ui::Plane>(m_page, IDParam(ID_ATTACHMENT_IMAGE));
		if (plane != NULL)
			plane->SetTexture(surface);
		break;
	}
	case 10:
	case 11:
	case 13: {
		ui::Plane *plane = FindWidget<ui::Plane>(m_page, IDParam(rco::plane_index_icon));
		if (plane != NULL)
			plane->SetTexture(surface);
		break;
	}
	}
}

/* A session player's avatar has come */
void MessageView::UpdatePlayerAvatar(intrusive_ptr<Address> member)
{
	if (member.get() == NULL)
		return;

	intrusive_ptr<SessionInviteDetail> detail =
		PsnMailPlugin::GetInstance()->GetAccount()->GetSessionDetail();
	if (detail.get() == NULL)
		return;

	ui::Widget *playerBox = m_page->FindChild(IDParam(ID_SESSION_PLAYER_BOX), 0);
	if (playerBox == NULL)
		return;
	for (int32_t i = 0; i < static_cast<int32_t>(playerBox->m_children.size()); ++i) {
		ui::Widget *plane = playerBox->GetChild(i);

		if (plane != NULL && plane->m_name.GetID() == member->m_onlineId) {
			ui::Widget *avatar =
				plane->FindChild(IDParam(rco::plane_member_avatar_icon), 0);
			if (avatar != NULL)
				member->SetAvatarWidget(avatar, intrusive_ptr<GroupInfo>(NULL));
		}
	}
}

void MessageView::UpdateSender(intrusive_ptr<Address> member)
{
	UpdateMessageSender(m_page, member, m_message);
	UpdateHeaderAvatar(m_header, member, GetCurrentGroup());
}

void MessageView::SetVoiceTime(int32_t seconds)
{
	wchar_t number[8];
	sce_paf_swprintf(number, 8, L"%d", seconds);
	SetWidgetText(m_page, IDParam(ID_VOICE_TIME),
		      shellFormatText(PsnMailPlugin::GetInstance()->m_plugin->GetString(
					      IDParam(ID_MSG_SECONDS)),
				      number));
}

int32_t MessageView::OnEvent(intrusive_ptr<MailEvent> event)
{
	MailView::OnEvent(event);

	switch (event->m_eventId) {
	case 3:
		if ((m_viewFlags & 1) != 0 && m_page != NULL) {
			intrusive_ptr<NetworkRequest> request = static_pointer_cast<NetworkRequest>(event->GetObj());
			int32_t result = static_cast<int32_t>(event->m_valueA);

			switch (request->m_reqType) {
			case NetworkRequest::REQ_GET_TITLE_INFO:
				if (result == 0) {
					string iconPath = request->m_strArgs[1];

					m_message->SetLocalAttachmentPath(iconPath);
					if ((m_viewFlags & 1) != 0)
						UpdateGameIcon();
				}
				break;
			case NetworkRequest::REQ_LOAD_THUMB_SURFACE:
				if (request.get() == m_imageRequest.get()) {
					switch (static_cast<uint32_t>(result)) {
					case 0: {
						intrusive_ptr<ValueBox<intrusive_ptr<graph::Surface> > >
							box(static_cast<ValueBox<
								    intrusive_ptr<graph::Surface> > *>(
								m_imageRequest->GetObjArg(1).get()));
						SetAttachmentSurface(box);
						break;
					}
					case MAIL_ERROR_OUT_OF_MEMORY:
						ResetActionFlagsWithError((m_viewFlags & 0x1000) != 0,
									  MAIL_ERROR_OUT_OF_MEMORY);
						break;
					case MAIL_ERROR_PLAY_IMAGE:
						ResetActionFlagsWithError((m_viewFlags & 0x1000) != 0,
									  MAIL_ERROR_PLAY_IMAGE);
						ShowAttachmentErrorIcon(MAIL_ERROR_PLAY_IMAGE);
						break;
					case MAIL_ERROR_UNSUPPORTED_FILE:
						ResetActionFlagsWithError((m_viewFlags & 0x1000) != 0,
									  MAIL_ERROR_UNSUPPORTED_FILE);
						ShowAttachmentErrorIcon(MAIL_ERROR_UNSUPPORTED_FILE);
						break;
					}
				}
				break;
			}
		}
		break;
	case 4: {
		if ((m_viewFlags & 1) == 0)
			break;
		intrusive_ptr<MailTask> task = static_pointer_cast<MailTask>(event->GetObj());
		if (task.get() == NULL)
			break;

		int32_t result = static_cast<int32_t>(event->m_valueA);
		switch (task->GetTaskType()) {
		case 2:
			if ((m_viewFlags & 1) != 0) {
				intrusive_ptr<GroupInfo> group =
					PsnMailPlugin::GetInstance()->GetAccount()->FindGroup(
						GetCurrentGroup()->m_groupId);

				if (group.get() != NULL) {
					UpdateReadStateTask::Submit(GetCurrentGroup());
					UpdateGroupHeader(group, GetViewId(), m_header, this);
				} else {
					CheckMessageExists();
				}
			}
			break;
		case 3:
			if (CheckMessageExists()) {
				UpdateMessageItemWidget(m_message, m_page, 0, m_avatar);
				RefreshGameInfo();
			}
			break;
		case 4: {
			intrusive_ptr<MessageDetail> detail =
				PsnMailPlugin::GetInstance()->GetAccount()->GetMessageDetail(
					intrusive_ptr<MessageInfo>(task->m_message)->m_key, false);
			if (detail.get() == NULL)
				break;

			if (result == 0) {
				PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
					35, 100, 0, intrusive_ptr<RefObj>(NULL));
				if (detail->m_owner->m_messageId == m_message->m_messageId)
					OpenOrFetchMessageDetail(m_message, m_bodyText, m_scrollView);
				if (m_message->m_messageKind != 2 && m_message->m_messageKind != 14 &&
				    m_message->m_messageKind != 21 && m_message->m_messageKind != 4 &&
				    m_message->m_messageKind != 5 && (m_message->m_stateFlags & 2) == 0)
					m_viewFlags &= ~0x10000u;
			} else if (result != static_cast<int32_t>(MAIL_ERROR_PENDING) &&
				   result != static_cast<int32_t>(MAIL_ERROR_ABORTED)) {
				if (m_message->m_messageKind == 19) {
					StopBusyIndicator(m_page, IDParam(ID_BODY_BUSY));
					HideWidget(m_page, IDParam(ID_BODY_BUSY), true);
					SetWidgetText(
						m_page, IDParam(ID_BODY_STATUS_TEXT),
						wstring(PsnMailPlugin::GetInstance()->m_plugin->GetString(
							IDParam(rco::msg_error_download))));
					m_scrollView->AddEventListener(
						ui::ScrollViewBase::CB_SCROLL_VIEW_BASE_FOCUS_CHANGED,
						new ui::EventCBListener(OnScroll, this), true);
				} else if ((m_viewFlags & 0x1000) != 0) {
					/* those that are a link are not got from the message server */
					bool isLink = false;
					switch (m_message->m_messageKind) {
					case 3:
					case 15:
					case 16:
					case 17:
					case 18:
					case 22:
						isLink = true;
						break;
					}

					int32_t error = MAIL_ERROR_NOT_FOUND;
					if (isLink)
						error = MAIL_ERROR_NET_DISCONNECTED;
					if (result == static_cast<int32_t>(MAIL_ERROR_INVALID_FILE)) {
						error = MAIL_ERROR_INVALID_FILE;
						if (m_message->IsPartyInvitation())
							error = MAIL_ERROR_NO_PARTY;
					}
					ResetActionFlagsWithError(true, error);
				}
				if (result == static_cast<int32_t>(MAIL_ERROR_INVALID_FILE))
					SetExpired();
				m_viewFlags &= ~0x11000u;
			}
			break;
		}
		case 5: {
			uint32_t viewId = static_cast<uint32_t>(event->m_valueB);
			int32_t purpose = static_cast<int32_t>(event->m_valueC);
			if (viewId != GetViewId())
				break;

			m_viewFlags &= ~0x10000u;
			switch (purpose) {
			case 0:
				if (m_message->m_attachmentState ==
				    static_cast<int32_t>(MAIL_ERROR_UNSUPPORTED_FILE)) {
					PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
						27, 0, 0, m_message);
					ShowAttachmentErrorIcon(MAIL_ERROR_UNSUPPORTED_FILE);
				} else if (result == 0) {
					CreateThumbnailTask::Submit(m_message, GetViewId());
				}
				if ((m_viewFlags & 0x1000) != 0) {
					if (result == 0)
						OnAttachmentAction(m_message, m_bodyText, m_scrollView,
								   m_progressDialogId);
					else
						ResetActionFlagsWithError(true, MAIL_ERROR_NOT_FOUND);
				}
				break;
			case 1:
			case 2:
				if ((m_viewFlags & 0x1000) != 0) {
					if (result == 0)
						OnAttachmentAction(m_message, m_bodyText, m_scrollView,
								   m_progressDialogId);
					else
						ResetActionFlagsWithError(true, MAIL_ERROR_NOT_FOUND);
				}
				break;
			case 3:
				if (result == 0)
					m_imageRequest =
						PsnMailPlugin::GetInstance()
							->m_networkMgr.RequestLoadThumbSurface(
								JoinPath(GetAttachDirPath().c_str(),
									 string("indexIcon.png")),
								true);
				break;
			}
			m_viewFlags &= ~0x1000u;
			break;
		}
		case 6:
			if (m_message->m_thumbnailKey.size() != 0) {
				ui::Plane *plane =
					FindWidget<ui::Plane>(m_page, IDParam(ID_ATTACHMENT_IMAGE));
				if (plane != NULL)
					m_message->LoadThumbnail(plane);
			}
			break;
		case 9:
			if ((m_viewFlags & 1) != 0) {
				CloseAllPopupsOrDispatch();
				MailDialogBase::CloseDialogById(0x201);
				if (static_cast<int32_t>(event->m_valueA) ==
				    static_cast<int32_t>(MAIL_ERROR_DELETE_SOME))
					PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
						10, MAIL_ERROR_DELETE_MESSAGE, 0,
						intrusive_ptr<RefObj>(NULL));
				else
					CheckMessageExists();
			}
			break;
		case 10:
			ClearReportTask();
			if (result != 0)
				ResetActionFlagsWithError(true, result);
			CloseAllPopupsOrDispatch();
			MailDialogBase::CloseDialogById(0x201);
			EnableInputWithHeader();
			break;
		case 17:
			if ((m_viewFlags & 1) != 0 && result == 0)
				UpdateSessionDetail();
			break;
		case 18:
			if ((m_viewFlags & 1) != 0 && result == 0)
				UpdateGameDataDetail();
			break;
		case 19:
			if ((m_viewFlags & 1) != 0) {
				CloseAllPopupsOrDispatch();
				MailDialogBase::CloseDialogById(0x201);
				if (result != 0 && result != static_cast<int32_t>(MAIL_ERROR_ABORTED))
					PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
						10, result, 0, intrusive_ptr<RefObj>(NULL));
				if (result == static_cast<int32_t>(MAIL_ERROR_INVALID_FILE) ||
				    result == static_cast<int32_t>(MAIL_ERROR_NO_SESSION))
					SetExpired();
			}
			break;
		}
		break;
	}
	case 13:
		if (event->m_valueA == GetViewId() && event->m_valueB == 2) {
			intrusive_ptr<MessageInfo> msg = static_pointer_cast<MessageInfo>(event->GetObj());
			ChangeMessage(msg);
		}
		break;
	case 28:
		PsnMailPlugin::GetInstance()->m_receiveTaskMgr->CancelTasksByType(4);
		m_viewFlags &= ~0x11000u;
		break;
	case 29: {
		int32_t result = static_cast<int32_t>(event->m_valueA);
		intrusive_ptr<RefObj> msg = event->GetObj();
		ReportMessage(static_cast<MessageInfo *>(msg.get()), result);
		break;
	}
	case 30:
		CancelReportTask();
		break;
	case 31:
		if (ProgressDialog::Show(SceCommonGuiDialog_2A68B4A4, rco::msg_wait, 0, 0, 0, 0, false, 0,
					 100, 0) != static_cast<int32_t>(MAIL_ERROR_GENERIC)) {
			vector<intrusive_ptr<MessageInfo> > messages;
			messages.push_back(m_message);
			DeleteMessagesTask::Submit(messages);
		}
		break;
	case 32:
		PsnMailPlugin::GetInstance()->m_receiveTaskMgr->CancelTasksByType(19);
		break;
	case 33:
		m_viewFlags &= ~0x1000u;
		break;
	case 35:
		if ((m_viewFlags & 1) != 0)
			ProgressDialog::UpdateProgress(m_progressDialogId,
						       static_cast<int32_t>(event->m_valueA), true,
						       static_cast<int32_t>(event->m_valueA) == 100);
		break;
	case 37:
		if ((m_viewFlags & 1) != 0) {
			int32_t position = static_cast<int32_t>(event->m_valueA);
			if (position != 0)
				SetVoiceTime(CalcVoiceDurationSeconds(m_voiceDuration - position));
		}
		break;
	case 42:
		if ((m_viewFlags & 1) != 0) {
			sceAppMgrReleaseBgmPort();
			KillWidgetInterval(m_page, IDParam(ID_VOICE_TIME), TIMER_VOICE_TIME);

			int32_t rest = m_voiceDuration - static_cast<int32_t>(event->m_valueA);
			if (rest <= 0) {
				SetVoiceTime(0);
				m_page->SetTimerListener(
					ui::Handler::CB_TIMEOUT | TIMER_VOICE_TIME, 1000.0f,
					new ui::EventCBListener(OnVoiceTimeTimer, this));
			} else {
				SetVoiceTime(CalcVoiceDurationSeconds(rest));
			}
		}
		break;
	case 43:
		if ((m_viewFlags & 1) != 0) {
			sceAppMgrAcquireBgmPortWithPriority(0x10000);
			int32_t isPlaying = static_cast<int32_t>(event->m_valueB);
			m_voiceDuration = static_cast<int32_t>(event->m_valueA);
			m_page->KillTimer(ui::Handler::CB_TIMEOUT | TIMER_VOICE_TIME);
			SetWidgetInterval(m_page, IDParam(ID_VOICE_TIME), TIMER_VOICE_TIME, 10.0f,
					  VoiceMessageManager::OnTimerUpdate,
					  reinterpret_cast<void *>(isPlaying));
		}
		break;
	case 49:
		if ((m_viewFlags & 1) != 0) {
			int32_t error = static_cast<int32_t>(event->m_valueA);
			switch (error) {
			case 0:
			case 1:
			case 2:
				break;
			case static_cast<int32_t>(PHOTO_REVIEW_ERROR_UNSUPPORTED_FILE):
				m_message->SetAttachmentState(MAIL_ERROR_UNSUPPORTED_FILE);
				PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
					27, 0, 0, m_message);
				ShowAttachmentErrorIcon(MAIL_ERROR_UNSUPPORTED_FILE);
				break;
			case static_cast<int32_t>(PHOTO_REVIEW_ERROR_DECODE):
			case static_cast<int32_t>(PHOTO_REVIEW_ERROR_NO_SPACE):
				m_message->SetAttachmentState(MAIL_ERROR_PLAY_IMAGE);
				PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
					27, 0, 0, m_message);
				ShowAttachmentErrorIcon(MAIL_ERROR_PLAY_IMAGE);
				break;
			default:
				ResetActionFlagsWithError(true, error);
				break;
			}
		}
		break;
	case 50:
		if ((m_viewFlags & 1) != 0) {
			int32_t error = static_cast<int32_t>(event->m_valueA);
			switch (error) {
			case 0:
			case 1:
			case 2:
				break;
			case static_cast<int32_t>(CALENDAR_REVIEW_ERROR_FILE_FIRST):
			case static_cast<int32_t>(CALENDAR_REVIEW_ERROR_FILE_FIRST + 1):
			case static_cast<int32_t>(CALENDAR_REVIEW_ERROR_FILE_LAST - 2):
			case static_cast<int32_t>(CALENDAR_REVIEW_ERROR_FILE_LAST - 1):
			case static_cast<int32_t>(CALENDAR_REVIEW_ERROR_FILE_LAST):
				ResetActionFlagsWithError(true, error);
				break;
			default:
				ResetActionFlagsWithError(true, error);
				break;
			}
		}
		break;
	case 53:
		if ((m_viewFlags & 1) != 0) {
			{
				intrusive_ptr<RefObj> member = event->GetObj();
				UpdateSender(static_cast<Address *>(member.get()));
			}
			{
				intrusive_ptr<RefObj> member = event->GetObj();
				UpdatePlayerAvatar(static_cast<Address *>(member.get()));
			}
		}
		break;
	case 54:
		if ((m_viewFlags & 1) != 0) {
			m_avatar->EnableEvent(0x440);
			m_message->ApplyAvatarBg(m_avatar);
		}
		break;
	case 64: {
		string sessionId = intrusive_ptr<ValueBox<string> >(
			static_cast<ValueBox<string> *>(event->GetObj().get()))->m_value;
		RequestSessionDetail(string(sessionId));
		break;
	}
	}
	return 0;
}

/* The focus goes to what the message has with it, or else to its links */
void MessageView::SetInitialFocus(ui::Widget *page, intrusive_ptr<MessageInfo> msg,
				  bool isUpdating)
{
	if (page == NULL || msg.get() == NULL)
		return;

	switch (msg->m_messageKind) {
	case 2:
	case 3:
	case 4:
	case 5:
	case 14:
	case 15:
	case 16:
	case 17:
	case 18:
	case 21:
	case 22: {
		ui::Box *box = FindWidget<ui::Box>(page, IDParam(ID_GAME_BOX));
		if (box != NULL) {
			ui::Button *button =
				FindWidget<ui::Button>(box, IDParam(ID_ATTACHMENT_BUTTON));
			if (button != NULL)
				button->SetFocus(NULL);
		}
		break;
	}
	case 10:
	case 11:
	case 13: {
		ui::Box *box = FindWidget<ui::Box>(page, IDParam(ID_GAME_BOX));
		if (box != NULL) {
			ui::Button *button = FindWidget<ui::Button>(box, IDParam(ID_ACTION_BUTTON));
			if (button != NULL)
				button->SetFocus(NULL);
		}
		break;
	}
	default:
		if (m_bodyText != NULL && m_bodyText->IsTextEventEnabled()) {
			m_bodyText->SetFocus(NULL);
		} else if (GetCurrentGroup()->IsNormalOrGroup()) {
			ui::Button *avatar =
				FindWidget<ui::Button>(page, IDParam(rco::plane_avatar_icon));
			if (avatar != NULL)
				avatar->SetFocus(NULL);
		} else if (isUpdating) {
			intrusive_ptr<HeaderFooterView> view =
				static_pointer_cast<HeaderFooterView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(HeaderFooterView::VIEW_ID));
			ui::Button *back = FindWidget<ui::Button>(view->GetSidebar(),
								  IDParam(rco::button_Email_Back));
			if (back != NULL)
				back->SetFocus(NULL);
		}
		break;
	}
}

/* Whether there is more of the message to be got from the server */
bool MessageView::HasDetail()
{
	switch (m_message->m_messageKind) {
	case 2:
	case 3:
	case 4:
	case 10:
	case 11:
	case 13:
	case 14:
	case 15:
	case 16:
	case 17:
	case 18:
	case 19:
	case 21:
	case 22:
		return true;
	default:
		return false;
	}
}

/* The players go side by side, over as many lines as they take where it is a party */
void MessageView::LayoutPlayers()
{
	intrusive_ptr<SessionInviteDetail> detail =
		PsnMailPlugin::GetInstance()->GetAccount()->GetSessionDetail();
	if (detail.get() == NULL)
		return;
	if (m_message.get() == NULL)
		return;

	intrusive_ptr<MessageInfo> msg = m_message;
	ui::Widget *playerBox = m_page->FindChild(IDParam(ID_SESSION_PLAYER_BOX), 0);
	if (playerBox == NULL)
		return;
	if (playerBox->m_user_data[0] == reinterpret_cast<void *>(1))
		return;
	playerBox->m_user_data[0] = reinterpret_cast<void *>(1);

	float x = 0.0f;
	int32_t line = 0;
	for (int32_t i = 0; i < static_cast<int32_t>(playerBox->m_children.size()); ++i) {
		ui::Widget *plane = playerBox->GetChild(i);
		if (plane == NULL)
			return;

		float width = plane->GetSize(0)->extract_x();
		if (x + width > 678.0f) {
			if (msg->IsPartyInvitation()) {
				x = 0.0f;
				++line;
			} else {
				for (; i < static_cast<int32_t>(playerBox->m_children.size()); ++i) {
					ui::Widget *rest = playerBox->GetChild(i);
					if (rest != NULL)
						rest->DestroyWidget();
				}
				return;
			}
		}
		if (x != 0.0f)
			x += 12.0f;
		plane->SetPos(math::v4(x, line * -52.0f, 0.0f, 0.0f));
		x += width;
		ShowWidget(plane, IDParam(rco::plane_member_avatar_icon), true);
		ShowWidget(plane, IDParam(ID_PLAYER_NAME), true);
	}
}

inline bool MessageView::IsOwnMessage()
{
	intrusive_ptr<Address> self = PsnMailPlugin::GetInstance()->GetAccount()->GetSelfAddress();
	intrusive_ptr<Address> sender = m_message->m_sender;

	return self->m_onlineId == sender->m_onlineId;
}

int32_t MessageView::Do(int32_t type, ui::Handler *handler, ui::Event *ev)
{
	ui::Widget *widget = static_cast<ui::Widget *>(handler);

	switch (type) {
	case EVENT_TEXT_LAYOUT:
		switch (widget->m_name.GetIDHash()) {
		case rco::mail_read_main_text:
			if (m_message.get() == NULL)
				break;
			if (m_message->m_messageKind == 19) {
				intrusive_ptr<MessageDetail> detail =
					PsnMailPlugin::GetInstance()->GetAccount()->GetMessageDetail(
						m_message->m_key, false);
				uint32_t lineCount;
				m_bodyText->GetLineCount(lineCount);
				if (lineCount < 14 &&
				    (detail.get() == NULL || detail->m_state != 2)) {
					math::v4 size = *m_bodyText->GetSize(0);
					size.set_y(370.0f);
					m_bodyText->SetAdjustY(0);
					m_bodyText->SetSize(size);
				}
			}
			SetInitialFocus(m_page, m_message,
					PsnMailPlugin::GetInstance()->m_receiveTaskMgr->HasBlockingTask());
			break;
		case rco::box_balloon_panel: {
			float height = widget->GetSize(0)->extract_y();
			ui::CompositeDrawer *balloon = FindWidget<ui::CompositeDrawer>(
				m_page, IDParam(rco::speech_balloon_panel));
			if (balloon != NULL) {
				math::v4 size = *balloon->GetSize(0);
				size.set_y(height);
				balloon->SetSize(size);
			}
			break;
		}
		case ID_GAME_TITLE: {
			ui::Box *box = FindWidget<ui::Box>(m_page, IDParam(ID_GAME_BOX));
			if (box == NULL)
				break;
			/* a title of two lines leaves the marks of the platforms less room */
			ui::Plane *panel = FindWidget<ui::Plane>(box, IDParam(ID_PANEL_TITLE_ONLY));
			if (panel != NULL && widget != NULL) {
				uint32_t lineCount = 0;
				static_cast<ui::Text *>(widget)->GetLineCount(lineCount);
				if (lineCount > 1) {
					ui::Box *iconBox =
						FindWidget<ui::Box>(box, IDParam(ID_PLATFORM_ICON_BOX));
					if (iconBox != NULL) {
						math::v4 size = *iconBox->GetSize(0);
						size.set_y(40.0f);
						iconBox->SetSize(size);
					}
				}
			}
			break;
		}
		case ID_PANEL_TITLE_BOX: {
			math::v4 size = *widget->GetSize(0);
			SetWidgetSizeOf<ui::Plane>(m_page, IDParam(ID_PANEL_TITLE_ONLY), size);
			break;
		}
		case ID_PANEL_GAME_BOX: {
			math::v4 size = *widget->GetSize(0);
			SetWidgetSizeOf<ui::Plane>(m_page, IDParam(ID_PANEL_GAME), size);
			size.set_y(size.extract_y() + 30.0f);
			SetWidgetSizeOf<ui::Box>(m_page, IDParam(ID_GAME_BOX), size);
			break;
		}
		case ID_SESSION_PLAYER_BOX:
			LayoutPlayers();
			break;
		}
		break;
	case EVENT_MEMBER_LAYOUT:
		if (widget->m_name.GetIDHash() == rco::plane_member) {
			if (GetCurrentGroup()->m_title.size() != 0 &&
			    GetCurrentGroup()->IsNormalOrGroup())
				SetGroupTitleWidget(widget, GetCurrentGroup());
			else
				LayoutMemberNames(widget, GetCurrentGroup()->GetMemberIdCount() - 1,
						  widget->m_children.size() - 1, 6);
		}
		break;
	case ui::Text::CB_TEXT_LINK:
		if (ev != NULL) {
			wstring body;
			m_bodyText->GetString(body);
			wstring link = body.substr(ev->m_data[0], ev->m_data[1]);
			if (ev->m_data[2] == 1) {
				string uri;
				Utf16ToUtf8(wstring(link.c_str()), &uri);
				LaunchUriDeferred(uri);
			}
		}
		break;
	case ui::ButtonBase::CB_BTN_DECIDE:
		switch (widget->m_name.GetIDHash()) {
		case rco::button_update_indicator_base: {
			intrusive_ptr<MessageDetail> detail =
				PsnMailPlugin::GetInstance()->GetAccount()->GetMessageDetail(
					m_message->m_key, false);
			if (detail.get() != NULL && HasDetail())
				OpenOrFetchMessageDetail(m_message, m_bodyText, m_scrollView);
			SyncServerTask::Submit(true, true, 31);
			{
				intrusive_ptr<MessageInfo> msg = m_message;
				SetInitialFocus(m_page, msg, true);
			}
			if (PsnMailPlugin::GetInstance()->GetAccount()->GetGameDataDetail().get() == NULL)
				RequestGameDataDetail();
			break;
		}
		case rco::button_Email_Back:
			if ((m_viewFlags & 0x10000) != 0)
				PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
					28, 0, 0, intrusive_ptr<RefObj>(NULL));
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
				11, 7, 0, intrusive_ptr<RefObj>(GetCurrentGroup().get()));
			break;
		case rco::button_Email_Option: {
			vector<uint32_t> textIds;
			if ((GetCurrentGroup()->IsNormalOrGroup() ||
			     GetCurrentGroup()->IsInvitationGroup() ||
			     GetCurrentGroup()->IsGameDataGroup()) &&
			    !IsOwnMessage())
				textIds.push_back(ID_MSG_REPORT);
			if (!GetCurrentGroup()->IsNormalOrGroup())
				textIds.push_back(rco::msg_delete);
			textIds.push_back(rco::msg_settings);

			vector<PopupListItemData> items;
			for (size_t i = 0; i < textIds.size(); ++i) {
				PopupListItemData data;

				data.label = PsnMailPlugin::GetInstance()->m_plugin->GetString(
					IDParam(textIds[i]));
				data.userValue = textIds[i];
				items.push_back(data);
			}
			OpenPopupMenu(this, widget, items, 3,
				      wstring(static_cast<const wchar_t *>(NULL), 0), -1, 50.0f, 0);
			break;
		}
		case rco::plane_avatar_icon:
			PsnMailPlugin::GetInstance()->m_voiceMgr.Stop();
			sceAppMgrReleaseBgmPort();
			OpenSenderProfile(m_message, WidgetCast<ui::Button>(widget));
			break;
		case ID_ATTACHMENT_BUTTON:
		case ID_ACTION_BUTTON:
			OnAttachmentAction(m_message, m_bodyText, m_scrollView, m_progressDialogId);
			break;
		case ID_MEMBERS_BUTTON:
			if (GetCurrentGroup()->IsNormalOrGroup())
				PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
					11, 6, 0, m_message);
			break;
		case ID_PLAYERS_BUTTON:
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
				11, 6, 1, m_message);
			break;
		}
		break;
	}
	return 0;
}

/* The panel for what is attached, with an icon after its kind */
void MessageView::OpenAttachmentPanel(const IDParam &iconId, const IDParam &panelId)
{
	IDParam templateId;
	switch (panelId.GetIDHash()) {
	case ID_PANEL_ATTACHMENT:
		templateId.SetIDHash(0x05919CA6u);
		break;
	case ID_PANEL_GAME:
		templateId.SetIDHash(0xB080DA6Fu);
		break;
	case ID_PANEL_PARTY:
		templateId.SetIDHash(0x2FBB3072u);
		break;
	case ID_PANEL_TITLE_ONLY:
		templateId.SetIDHash(0x6CC33570u);
		break;
	}

	ui::Box *box = FindWidget<ui::Box>(m_page, IDParam(ID_GAME_BOX));
	if (box == NULL)
		return;
	if (OpenTemplate(box, templateId) != 0)
		return;

	math::v4 size = GetWidgetSizeOf<ui::Box>(m_page, IDParam(ID_GAME_BOX));
	size.set_y(GetWidgetSizeOf<ui::Plane>(box, panelId).extract_y() + 10.0f + 10.0f);
	SetWidgetSizeOf<ui::Box>(m_page, IDParam(ID_GAME_BOX), size);

	if (panelId.GetIDHash() == ID_PANEL_TITLE_ONLY) {
		SetWidgetTextureOf<ui::Plane>(box, IDParam(ID_GAME_ICON_BUSY),
				      PsnMailPlugin::GetInstance()->m_plugin->GetTexture(iconId));
		SetWidgetTextureOf<ui::Plane>(m_page, IDParam(ID_DETAIL_IMAGE),
				      PsnMailPlugin::GetInstance()->m_plugin->GetTexture(
					      IDParam(ID_TEX_NO_IMAGE)));
		ui::Box *titleBox = FindWidget<ui::Box>(m_page, IDParam(ID_PANEL_TITLE_BOX));
		if (titleBox != NULL)
			titleBox->AddEventListener(EVENT_TEXT_LAYOUT, this, true);
	} else {
		SetWidgetTextureOf<ui::Plane>(box, IDParam(ID_ATTACHMENT_IMAGE),
				      PsnMailPlugin::GetInstance()->m_plugin->GetTexture(iconId));
		if (panelId.GetIDHash() == ID_PANEL_GAME) {
			ui::Box *gameBox = FindWidget<ui::Box>(m_page, IDParam(ID_PANEL_GAME_BOX));
			if (gameBox != NULL)
				gameBox->AddEventListener(EVENT_TEXT_LAYOUT, this, true);
		}
	}
}

void MessageView::OpenAttachmentPanels()
{
	if (m_message.get() == NULL)
		return;

	switch (m_message->m_messageKind) {
	case 2:
	case 14:
	case 21:
		OpenAttachmentPanel(IDParam(rco::Messages_Attached_Photo), IDParam(ID_PANEL_ATTACHMENT));
		break;
	case 4:
		OpenAttachmentPanel(IDParam(ID_TEX_VOICE), IDParam(ID_PANEL_ATTACHMENT));
		SetVoiceTime(m_message->m_voiceDuration);
		break;
	case 5:
		OpenAttachmentPanel(IDParam(ID_TEX_CALENDAR), IDParam(ID_PANEL_ATTACHMENT));
		break;
	case 17:
		OpenAttachmentPanel(IDParam(rco::Messages_Attached_Url), IDParam(ID_PANEL_ATTACHMENT));
		break;
	case 3:
	case 15:
	case 16:
	case 18:
	case 22:
		OpenAttachmentPanel(IDParam(rco::Messages_Attached_Store), IDParam(ID_PANEL_ATTACHMENT));
		break;
	case 10:
	case 11:
	case 13:
		if (m_message->IsPartyInvitation()) {
			IDParam iconId(ID_TEX_PARTY);
			OpenAttachmentPanel(iconId, IDParam(ID_PANEL_PARTY));
			UpdateGameInfo(iconId, true);
		} else {
			IDParam iconId(ID_TEX_GAME);
			if ((m_message->m_stateFlags & 0x80) != 0) {
				OpenAttachmentPanel(iconId, IDParam(ID_PANEL_TITLE_ONLY));
				UpdateGameInfo(iconId, true);
			} else {
				OpenAttachmentPanel(iconId, IDParam(ID_PANEL_GAME));
				UpdateGameInfo(iconId, true);
			}
		}
		break;
	default:
		if (GetCurrentGroup()->IsNormalOrGroup()) {
			ui::Widget *header = GetHeaderWidget();
			ui::Button *members =
				FindWidget<ui::Button>(header, IDParam(ID_MEMBERS_BUTTON));
			if (members != NULL)
				members->SetFocusDirectionWidget(
					1, m_page->FindChild(IDParam(rco::plane_avatar_icon), 0));
		}
		break;
	}
}

/* A message with a subject has it over the attached panel, or at its side */
void MessageView::LayoutSubject()
{
	if (m_message->m_subject.size() == 0) {
		ui::Text *subject = FindWidget<ui::Text>(m_page, IDParam(ID_SUBJECT));
		if (subject != NULL) {
			subject->DestroyWidget();
			switch (m_message->m_messageKind) {
			case 2:
			case 3:
			case 4:
			case 5:
			case 10:
			case 11:
			case 13:
			case 14:
			case 15:
			case 16:
			case 17:
			case 18:
			case 21:
			case 22: {
				ui::Box *box = FindWidget<ui::Box>(m_page, IDParam(ID_SUBJECT_BOX));
				if (box != NULL)
					box->SetLayoutType(ui::Box::LAYOUT_VERTICAL);
				break;
			}
			}
		}
	} else {
		math::v4 size(0.0f, 0.0f, 0.0f, 0.0f);

		switch (m_message->m_messageKind) {
		case 2:
		case 3:
		case 4:
		case 5:
		case 14:
		case 15:
		case 16:
		case 17:
		case 18:
		case 21:
		case 22: {
			ui::Box *box = FindWidget<ui::Box>(m_page, IDParam(ID_SUBJECT_BOX));
			if (box != NULL) {
				ui::Box::LayoutVars layout = box->GetLayoutVars();
				layout.min_size.set_y(130.0f);
				box->SetLayoutVars(layout);
				box->SetAdjustY(2);
			}

			math::v4 pos = GetWidgetPos<ui::Box>(m_page, IDParam(ID_GAME_BOX));
			pos.set_x(562.0f);
			SetWidgetPos(m_page, IDParam(ID_GAME_BOX), pos);

			ui::Box *gameBox = FindWidget<ui::Box>(m_page, IDParam(ID_GAME_BOX));
			if (gameBox != NULL) {
				ui::Box::LayoutVars layout = gameBox->GetLayoutVars();
				layout.top_margin = 0.0f;
				layout.bottom_margin = 0.0f;
				gameBox->SetLayoutVars(layout);
			}
			SetWidgetAdjustY(m_page, IDParam(ID_SUBJECT), 2);
			size.set_x(544.0f);
			break;
		}
		case 10:
		case 11:
		case 13: {
			ui::Box *box = FindWidget<ui::Box>(m_page, IDParam(ID_SUBJECT_BOX));
			if (box != NULL)
				box->SetLayoutType(ui::Box::LAYOUT_VERTICAL);
		}
			/* fall through */
		default:
			SetWidgetAdjustY(m_page, IDParam(ID_SUBJECT), 2);
			size.set_x(692.0f);
			break;
		}
		size.set_y(130.0f);
		SetWidgetSizeOf<ui::Text>(m_page, IDParam(ID_SUBJECT), size);
	}
}

int32_t MessageView::UpdatePage()
{
	intrusive_ptr<Address> sender = m_message->m_sender;
	intrusive_ptr<GroupInfo> group = GetCurrentGroup();

	LayoutSubject();
	SetMessageSenderText(m_page, IDParam(rco::mail_read_address), m_message);
	SetMessageBodyText(m_page, IDParam(rco::mail_read_main_text), m_message, 512);
	SetMessageSubjectText(m_page, IDParam(ID_SUBJECT), m_message, 512);
	SetMessageDateText(m_page, IDParam(rco::mail_read_date_time), m_message);
	m_message->ApplyAvatarBg(m_avatar);

	bool isSelectable = IsSenderSelectable(m_message, sender);
	EnableButtonEvent(m_page, IDParam(rco::plane_avatar_icon), isSelectable, 0x440);
	OpenAttachmentPanels();

	math::v2 focus = m_scrollView->GetViewFocus();
	if (focus.extract_y() != 0.0f) {
		focus.set_y(-204.0f);
		m_scrollView->SetViewFocus(focus, NULL, true, true);
	}
	m_scrollView->ResetBarShown();
	SetupMessageBalloon(m_page, m_message,
			    PsnMailPlugin::GetInstance()->GetAccount()->GetSelfAddress()->m_onlineId ==
				    sender->m_onlineId,
			    false, true);

	if (m_message->m_thumbnailKey.size() != 0) {
		ui::Plane *plane = FindWidget<ui::Plane>(m_page, IDParam(ID_ATTACHMENT_IMAGE));
		if (plane != NULL)
			m_message->LoadThumbnail(plane);
	}
	if (m_message->m_attachmentState != 0)
		ShowAttachmentErrorIcon(m_message->m_attachmentState);
	CheckMessageExists();
	return 0;
}

int32_t MessageView::OpenHeader(intrusive_ptr<MessageInfo> msg)
{
	intrusive_ptr<HeaderFooterView> view =
		static_pointer_cast<HeaderFooterView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(HeaderFooterView::VIEW_ID));
	intrusive_ptr<GroupInfo> group =
		PsnMailPlugin::GetInstance()->GetAccount()->FindGroup(msg->m_groupId);
	intrusive_ptr<GroupInfo> current = GetCurrentGroup();

	if (current.get() != group.get()) {
		m_header = view->GetHeader(GetViewId());
		if (m_header != NULL) {
			m_header->DestroyWidget();
			m_header = NULL;
		}
		ClearGroupAvatarCaches(current);
		m_header = CreateGroupHeader(group, GetViewId(), this);
		if (m_header == NULL)
			return MAIL_ERROR_GENERIC;

		intrusive_ptr<MessageListView> listView =
			static_pointer_cast<MessageListView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(MessageListView::VIEW_ID));
		listView->KeepList(true);
		SetCurrentGroup(group);
	} else {
		m_header = view->GetHeader(GetViewId());
		if (m_header == NULL)
			return MAIL_ERROR_GENERIC;
		UpdateGroupHeader(group, GetViewId(), m_header, this);
	}
	return 0;
}

int32_t MessageView::OnOpen(uint32_t, int64_t, intrusive_ptr<RefObj> data)
{
	intrusive_ptr<MessageInfo> msg = static_pointer_cast<MessageInfo>(data);
	if (msg.get() == NULL)
		return 0;
	m_message = msg;
	m_scrollPos = 0.0f;

	ui::Scene *base =
		PsnMailPlugin::GetInstance()->m_viewStack->GetBasePage(IDParam(rco::page_base));
	if (base == NULL)
		return 0;
	PsnMailPlugin::GetInstance()->GetAccount()->ClearGameDataDetail();

	if ((m_message->m_messageKind == 10 || m_message->m_messageKind == 11) &&
	    (m_message->m_stateFlags & 0x80) != 0 && !m_message->IsPartyInvitation()) {
		if (OpenTemplate(base, IDParam(ID_TEMPLATE_GAME_MESSAGE)) != 0)
			return 0;
	} else {
		if (OpenTemplate(base, IDParam(rco::root_mail_read_template)) != 0)
			return 0;
	}
	m_page = FindWidget<ui::Plane>(base, IDParam(rco::root_mail_read));
	if (m_page == NULL)
		return 0;

	intrusive_ptr<GroupInfo> group =
		PsnMailPlugin::GetInstance()->GetAccount()->FindGroup(m_message->m_groupId);
	if (group.get() == NULL) {
		CheckMessageExists();
		return 0;
	}

	if ((m_message->m_stateFlags & 0x80) == 0 || m_message->IsPartyInvitation() == true) {
		ui::Box *box;
		if (m_message->m_messageKind == 10 || m_message->m_messageKind == 13 ||
		    m_message->m_messageKind == 11)
			box = FindWidget<ui::Box>(m_page, IDParam(ID_TEXT_BOX_BELOW));
		else
			box = FindWidget<ui::Box>(m_page, IDParam(ID_TEXT_BOX_SIDE));
		if (box == NULL)
			return 0;
		if (OpenTemplate(box, IDParam(ID_TEMPLATE_TEXT)) != 0)
			return 0;
	}

	if (group->IsNormalOrGroup() && group->GetMemberCount() != group->GetMemberIdCount()) {
		vector<string> memberIds(group->GetMemberIds());
		int32_t memberNum = memberIds.size();

		for (int32_t i = 5; i < 100; ++i) {
			if (i >= memberNum)
				break;
			intrusive_ptr<Address> member = CreateAddressFromString(memberIds[i]);
			group->AddMember(member);
		}
	}
	if (OpenHeader(msg) != 0)
		return 0;

	ui::ScrollView *scrollView = FindWidget<ui::ScrollView>(m_page, IDParam(rco::scroll_view));
	if (scrollView == NULL)
		return 0;
	SetScrollBarMargin(scrollView, 9.0f, GetScrollBarBottomMargin(2), 12.0f);
	m_scrollView = scrollView;
	math::v4 padding = scrollView->m_padding;
	padding.set_x(20.0f);
	scrollView->SetViewPadding(padding);

	m_avatar = FindWidget<ui::Button>(m_page, IDParam(rco::plane_avatar_icon));
	if (m_avatar == NULL)
		return 0;
	m_bodyText = FindWidget<ui::Text>(m_page, IDParam(rco::mail_read_main_text));
	if (m_bodyText == NULL)
		return 0;
	if (UpdatePage() != 0)
		return 0;

	graph::TextStyle style;
	m_bodyText->GetStyle(0, style);
	style.SetStyleAttribute(graph::TextStyleAttribute_Color, math::v4(1.0f, 1.0f, 1.0f, 1.0f));
	style.SetStyleAttribute(graph::TextStyleAttribute_Underline, true);
	style.SetStyleAttribute(graph::TextStyleAttribute_Oblique, true);
	ScePafWidget_B2A7DF66(m_bodyText, 1, style);
	style.SetStyleAttribute(graph::TextStyleAttribute_Color, math::v4(0.0f, 0.0f, 1.0f, 1.0f));
	style.SetStyleAttribute(graph::TextStyleAttribute_BackColor, math::v4(0.0f, 0.0f, 1.0f, 0.2f));
	ScePafWidget_B2A7DF66(m_bodyText, 2, style);

	ui::Box *balloonBox = FindWidget<ui::Box>(m_page, IDParam(rco::box_balloon_panel));
	if (balloonBox != NULL)
		balloonBox->AddEventListener(EVENT_TEXT_LAYOUT, this, false);
	m_bodyText->AddEventListener(ui::Text::CB_TEXT_LINK, this, false);
	m_bodyText->AddEventListener(EVENT_TEXT_LAYOUT, this, false);
	AddButtonListener(m_page, this, ui::ButtonBase::CB_BTN_DECIDE);
	AddButtonListener(m_header, this, ui::ButtonBase::CB_BTN_DECIDE);

	intrusive_ptr<HeaderFooterView> view =
		static_pointer_cast<HeaderFooterView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(HeaderFooterView::VIEW_ID));
	view->OpenCornerButton(0, IDParam(rco::template_Email_Back), IDParam(rco::button_Email_Back),
			       this);
	view->OpenCornerButton(1, IDParam(rco::template_Email_Option),
			       IDParam(rco::button_Email_Option), this);

	bool isGlowing = m_message->m_titleId == "NPXS10063";
	{
		intrusive_ptr<HeaderFooterView> header =
			static_pointer_cast<HeaderFooterView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(HeaderFooterView::VIEW_ID));
		if (header.get() != NULL)
			header->SetCornerButtonGlow(1, isGlowing);
	}
	{
		intrusive_ptr<HeaderFooterView> header =
			static_pointer_cast<HeaderFooterView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(HeaderFooterView::VIEW_ID));
		if (header.get() != NULL)
			header->LinkUpdateButtonFocus(VIEW_ID);
	}

	if (GetCurrentGroup()->IsLocalSpecialGroup())
		PsnMailPlugin::GetInstance()->m_mailRequestMgr.SetMessageFlags(
			GetCurrentGroup(), string(m_message->m_messageId), 16);
	if (m_message->m_messageKind == 11 && (m_message->m_stateFlags & 0x80) != 0) {
		intrusive_ptr<SessionInviteDetail> detail =
			PsnMailPlugin::GetInstance()->GetAccount()->GetSessionDetail();
		if (detail.get() != NULL)
			UpdateSessionDetail();
	}
	return 1;
}

void MessageView::OnOpenDone()
{
	if (m_message->m_messageKind == 2 || m_message->m_messageKind == 14 ||
	    m_message->m_messageKind == 21 || m_message->m_messageKind == 19 ||
	    (m_message->m_stateFlags & 2) != 0)
		OpenOrFetchMessageDetail(m_message, m_bodyText, m_scrollView);
	RequestSessionDetail(string(""));
	RequestGameDataDetail();
}

int32_t MessageView::OnClose(uint32_t)
{
	PsnMailPlugin::GetInstance()->m_voiceMgr.Stop();
	sceAppMgrReleaseBgmPort();

	intrusive_ptr<HeaderFooterView> view =
		static_pointer_cast<HeaderFooterView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(HeaderFooterView::VIEW_ID));
	if (view.get() != NULL) {
		view->SetCornerButtonGlow(1, false);
		view = intrusive_ptr<HeaderFooterView>(NULL);
	}
	ResetActionFlags();
	EnableInputWithHeader();
	if (m_scrollView != NULL)
		m_scrollView->DeleteEventCallback(ui::ScrollViewBase::CB_SCROLL_VIEW_BASE_FOCUS_CHANGED, NULL, NULL);
	PsnMailPlugin::GetInstance()->m_receiveTaskMgr->CancelTasksByType(18);
	PsnMailPlugin::GetInstance()->m_receiveTaskMgr->CancelTasksByType(19);
	m_message = NULL;
	m_scrollView = NULL;
	m_scrollPos = 0.0f;
	return 1;
}

intrusive_ptr<ViewTransition> MessageView::CreateTransition(uint32_t fromId, uint32_t toId)
{
	if (toId == GetViewId()) {
		switch (fromId) {
		case 0:
			return intrusive_ptr<ViewTransition>(new FadeTransition(1.0f));
		case 3:
			return intrusive_ptr<ViewTransition>(new FlipInTransition(0, 1, false));
		case 4:
			return intrusive_ptr<ViewTransition>(new FadeTransition(1.0f));
		case 6:
			return intrusive_ptr<ViewTransition>(new FadeTransition(1.0f));
		case 10:
			return intrusive_ptr<ViewTransition>(new FadeTransition(1.0f));
		default:
			return intrusive_ptr<ViewTransition>(new FlipInTransition(0, 4, false));
		}
	}

	/* the list of the session's players needs it still */
	if (toId != 6) {
		PsnMailPlugin::GetInstance()->m_receiveTaskMgr->CancelTasksByType(17);
		PsnMailPlugin::GetInstance()->GetAccount()->SetSessionDetail(
			intrusive_ptr<SessionInviteDetail>(NULL));
	}
	switch (toId) {
	case 0:
		return intrusive_ptr<ViewTransition>(new FadeTransition(0.0f));
	case 3:
		return intrusive_ptr<ViewTransition>(new FlipOutTransition(0, 3, false));
	case 4:
		return intrusive_ptr<ViewTransition>(new FadeTransition(0.0f));
	case 6:
		return intrusive_ptr<ViewTransition>(new FadeTransition(0.0f));
	case 10:
		return intrusive_ptr<ViewTransition>(new FadeTransition(0.0f));
	default:
		return intrusive_ptr<ViewTransition>(new FlipOutTransition(0, 6, false));
	}
}

void MessageView::OnMenuItemSelect(ui::Widget *, int32_t, const PopupListItemData *data)
{
	if (data == NULL)
		return;

	switch (static_cast<uint32_t>(data->userValue)) {
	case ID_MSG_REPORT:
		StartReportMessage(m_message, m_bodyText, m_scrollView);
		break;
	case rco::msg_settings:
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			11, 10, 0, m_message);
		break;
	case rco::msg_delete:
		ProgressDialog::Show(SceCommonGuiDialog_92752DE2, rco::msg_delete_this_message_conf, 0,
				     31, 0, 0, false, 0, 100, 0);
		break;
	}
}

/* The whole length is shown again, a while after the message has been played */
void MessageView::OnVoiceTimeTimer(int32_t, ui::Handler *, ui::Event *, void *data)
{
	MessageView *view = static_cast<MessageView *>(data);

	if (view != NULL)
		view->SetVoiceTime(CalcVoiceDurationSeconds(view->m_voiceDuration));
}

/* A long message that could not be got is asked for again as its end is scrolled up to */
void MessageView::OnScroll(int32_t, ui::Handler *, ui::Event *, void *data)
{
	MessageView *view = static_cast<MessageView *>(data);

	if ((view->m_viewFlags & 1) != 0) {
		float bottom = view->m_scrollView->GetViewFocus().extract_y() +
			       view->m_scrollView->m_view_box_size.extract_y();

		if (view->m_scrollPos != 0.0f &&
		    view->m_scrollPos > view->m_scrollView->GetViewFocus().extract_y() &&
		    bottom > 0.0f && bottom <= 276.0f) {
			view->m_viewFlags |= 0x1000;
			view->OpenOrFetchMessageDetail(view->m_message, view->m_bodyText,
						       view->m_scrollView);
		}
		view->m_scrollPos = view->m_scrollView->GetViewFocus().extract_y();
	}
}

void MessageView::OnGameIconLoaded(int32_t, ui::Handler *handler, ui::Event *, void *busy)
{
	if (busy != NULL)
		static_cast<ui::Widget *>(busy)->Hide(transition::Type_Reset, NULL, NULL, 0.0f);

	ui::Widget *icon = static_cast<ui::Widget *>(handler);
	if (icon != NULL)
		icon->Show(transition::Type_Reset, NULL, NULL, 0.0f);
}

} /* namespace mail */
