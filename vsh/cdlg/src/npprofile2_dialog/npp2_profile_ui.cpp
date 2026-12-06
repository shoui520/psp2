/*
 * npp2_profile_ui.cpp: Profile pages UI, CommonGuiDialog wrappers,
 * SceNpActivityNet privacy helpers, and profile action popup menu
 * (0x81011990..0x81020506) for SceNpProfile2DialogPlugin
 * (vs0:sys/external/libcdlg_npprofile2.suprx).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <graphics/surface/surface.h>
#include <plugin.h>
#include <widget/w_button.h>
#include <widget/w_list_view.h>
#include <widget/w_plane_button.h>
#include <widget/w_scene.h>

#include "npp2_common.h"
#include "popup_list.h"
#include "../../../../sys/internal/usermode/src/friend_select/friend_select_internal.h"

namespace npp2 {

namespace {

/* RCO resource hashes used by profile UI pages & dialogs (0x81011990..0x81020506) */
enum {
	kUiPageBg                  = 0x9573096Eu,
	kUiPlaneBg                 = 0x80F87C88u,
	kUiBgTintTarget            = 0x7040CB72u,
	kUiPanelImage              = 0x7061C2A1u,
	kUiAvatarImage             = 0xEF8E97ACu,
	kUiOnlineIdText            = 0x0C2FED06u,
	kUiPlusIcon                = 0xDFC31E9Cu,
	kUiStatusIcon              = 0xB01C9CF6u,
	kUiPresenceGroup           = 0x1C7FA71Du,
	kUiPresenceText            = 0x52DA255Eu,
	kUiPlatformIcon            = 0xA80C310Cu,
	kUiTrophyIcon              = 0x421D32D1u,
	kUiTrophyLevelText         = 0xD1FEA5F5u,
	kUiAboutMeText             = 0x697BCB23u,
	kUiLanguagesText           = 0x9EA236FCu,
	kUiRequestMsgGroup         = 0x14FE29FDu,
	kUiRequestMsgText          = 0x6DB67246u,
	kUiListView                = 0x38B62BE4u,
	kUiEmptyText               = 0x19F34EE1u,
	kUiItemRoot                = 0x63678FEEu,
	kUiActionBtnPrimary        = 0x00B4A6DCu,
	kUiActionBtnSecondary      = 0xB94E7A1Cu,
	kUiActionBtnMessage        = 0x594FD161u,
	kUiActionBtnParty          = 0x68EF628Au,
	kUiActionBtnJoin           = 0x5B00CE38u,
	kUiActionBtnTrophy         = 0x92DD3BD1u,
	kUiActionBtnSettings       = 0x7B7FCC78u,
	kUiSessionGroup            = 0x5056EF8Au,
	kUiSessionTitleText        = 0xF1081880u,
	kUiSessionCountText        = 0xE0B1250Cu,
	kUiDialogListTitle         = 0x667DD236u,
	kUiDialogListSubTitle      = 0xBCB8906Bu,
	kUiDialogListItemA         = 0x66055FAAu,
	kUiDialogConfirmLayout     = 0xE0D9F918u,
	kUiDialogWarningIcon       = 0xF2F30287u,
	kUiStrHttpErr              = 0x5EB9A66Fu,
	kUiStrNpOfflineErr         = 0xDB2420F4u,
	kUiStrAgeRestricted        = 0x3A918C2Cu,
	kUiStrProfileNotFound      = 0x438C7285u,
	kUiStrProfileBlocked       = 0x588E6FD9u,
	kUiStrFriendFull           = 0x08EFE9C2u,
	kUiStrTargetFull           = 0xF8995BA5u,
	kUiStrRequestPending       = 0xF795DF25u,
	kUiStrNearUnavailable      = 0xD450D807u,
	kUiStrMenuSendRequest      = 0x9B7C1FECu,
	kUiStrMenuAcceptRequest    = 0x637A84EDu,
	kUiStrMenuCancelRequest    = 0xC8208FBCu,
	kUiStrMenuDeleteFriend     = 0x48A3661Du,
	kUiStrMenuBlock            = 0x5C2D7786u,
	kUiStrMenuUnblock          = 0x7BB5BAA2u,
	kUiStrMenuReport           = 0x58628F56u,
	kUiStrMenuEditProfile      = 0x535B071Au,
	kUiStrMenuChangePanel      = 0x80B51B46u,
	kUiTexStatusUnknown        = 0x5192B4C9u,
	kUiTexStatusOffline        = 0xE9C9F599u,
	kUiTexStatusStandby        = 0xE0BAFF88u,
	kUiTexStatusOnline         = 0x03E4E78Du,
	kUiTexPlatVita             = 0x8EECD0B0u,
	kUiTexPlatPs4              = 0xEA391626u,
	kUiTexPlatPs3              = 0x6EEEA1DCu,
	kProfileGriefPayloadSize   = 4408
};

static paf::Plugin *s_uiPlugin = NULL;
static SceInt32 s_activeGuiDialogId = -1;
static int s_activityNetHandle = -1;

/* Event listener for action buttons on the main profile page */
class ProfileActionButtonListener : public paf::ui::EventListener {
public:
	explicit ProfileActionButtonListener(SceInt32 actionId)
		: m_actionId(actionId)
	{
	}

	virtual ~ProfileActionButtonListener()
	{
	}

	virtual int32_t Do(SceInt32 type, paf::ui::Handler *self, paf::ui::Event *e)
	{
		(void)type;
		(void)self;
		(void)e;
		ProfileData *prof = GetActiveProfileData();
		if (prof == NULL)
			return 0;

		switch (m_actionId) {
		case 0: /* Primary relation action (Send / Accept Friend Request) */
			if (prof->relation == kRelationRequestReceived)
				RequestFlowTransition(kFlowStateFriendOp, kFriendOpAcceptRequest);
			else if (prof->relation == kRelationNone)
				RequestFlowTransition(kFlowStateFriendOp, kFriendOpSendRequest);
			break;
		case 1: /* Secondary action (Cancel Request / Unblock) */
			if (prof->relation == kRelationRequestSent)
				RequestFlowTransition(kFlowStateFriendOp, kFriendOpCancelRequest);
			else if (prof->relation == kRelationBlocked)
				RequestFlowTransition(kFlowStateFriendOp, kFriendOpUnblockUser);
			break;
		case 2: /* Send Message */
			RequestFlowTransition(kFlowStateAppLaunch, kAppLaunchMessage);
			break;
		case 3: /* Join Party */
			RequestFlowTransition(kFlowStateAppLaunch, kAppLaunchParty);
			break;
		case 4: /* Join Game / Session */
			if (!prof->sessionId.empty())
				RequestFlowTransition(kFlowStateAppLaunch,
						      kAppLaunchSessionInvitation);
			else
				RequestFlowTransition(kFlowStateAppLaunch,
						      kAppLaunchJoinablePresence);
			break;
		case 5: /* Compare Trophies */
			RequestFlowTransition(kFlowStateAppLaunch, kAppLaunchTrophyCompare);
			break;
		case 6: /* Edit Profile / Panel Settings */
			RequestFlowTransition(kFlowStateAppLaunch, kAppLaunchSettingsProfile);
			break;
		default:
			break;
		}
		return 0;
	}

private:
	SceInt32 m_actionId;
};

/* Popup list menu item callback (Report / Block / Delete Friend / Settings) */
class ProfilePopupMenuCallback : public ShellPopupListSelectCallback {
public:
	explicit ProfilePopupMenuCallback(const ProfileData *profile)
		: m_profile(profile)
	{
	}

	virtual ~ProfilePopupMenuCallback()
	{
	}

	virtual void OnSelect(int index, const ShellPopupListItem *item)
	{
		(void)item;
		if (m_profile == NULL)
			return;
		if (m_profile->relation == kRelationSelf) {
			if (index == 0)
				RequestFlowTransition(kFlowStateAppLaunch,
						      kAppLaunchSettingsProfile);
			else if (index == 1)
				RequestFlowTransition(kFlowStateAppLaunch,
						      kAppLaunchSettingsPanel);
			return;
		}

		if (index == 0) {
			if (m_profile->relation == kRelationFriend) {
				const wchar_t *msg = GetProfileString(kUiStrMenuDeleteFriend);
				ShowProfileConfirmDialog(GetFriendProfilePlugin(),
							 paf::wstring(msg != NULL ? msg : L""),
							 NULL, true);
				RequestFlowTransition(kFlowStateFriendOp, kFriendOpDeleteFriend);
			} else if (m_profile->relation == kRelationBlocked) {
				RequestFlowTransition(kFlowStateFriendOp, kFriendOpUnblockUser);
			} else {
				ShowProfileListDialog(GetFriendProfilePlugin(), NULL);
				RequestFlowTransition(kFlowStateFriendOp, kFriendOpBlockUser);
			}
		} else if (index == 1) {
			SceUInt8 *reportBuf =
				static_cast<SceUInt8 *>(sce_paf_malloc(kProfileGriefPayloadSize));
			if (reportBuf != NULL) {
				sce_paf_memset(reportBuf, 0, kProfileGriefPayloadSize);
				sce_paf_strncpy(reinterpret_cast<char *>(reportBuf),
						m_profile->onlineId, 64);
				filelist::activityGriefReportProfile(reportBuf);
				sce_paf_free(reportBuf);
			}
		}
	}

private:
	const ProfileData *m_profile;
};

/* Map libcdlg_npprofile2 error codes to localized RCO string hashes (0x81012634 / 0x81012cc6 / 0x8101d50c / 0x8101dfa4) */
static SceUInt32 MapErrorToMessageHash(SceInt32 errorCode)
{
	switch (errorCode) {
	case kErrNpSignInRequired:
	case kErrNpOffline:
		return kUiStrNpOfflineErr;
	case kErrStoreAgeRestricted:
		return kUiStrAgeRestricted;
	case kErrProfileNotFound:
		return kUiStrProfileNotFound;
	case kErrProfileBlocked:
		return kUiStrProfileBlocked;
	case kErrProfileFriendFull:
		return kUiStrFriendFull;
	case kErrProfileTargetFull:
		return kUiStrTargetFull;
	case kErrNearUnavailable:
		return kUiStrNearUnavailable;
	case kErrProfileRequestPending:
		return kUiStrRequestPending;
	case kErrWebApiHttpStatus:
	default:
		return kUiStrHttpErr;
	}
}

static void BindActionButton(paf::ui::Widget *root, SceUInt32 widgetHash, SceInt32 actionId)
{
	if (root == NULL)
		return;
	paf::ui::Widget *btn = root->FindChild(paf::IDParam(widgetHash), 0);
	if (btn != NULL) {
		btn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE,
				      new ProfileActionButtonListener(actionId), NULL);
	}
}

static void SetWidgetVisible(paf::ui::Widget *widget, bool visible)
{
	if (widget != NULL) {
		widget->SetShowAlpha(visible ? 1.0f : 0.0f, NULL,
				     paf::ui::Widget::ANIM_SHOW_ALPHA, 0, 0.0f, NULL);
	}
}

} /* namespace */

void InitProfileUiState(paf::Plugin *plugin)
{
	s_uiPlugin = plugin;
	s_activeGuiDialogId = -1;
	s_activityNetHandle = -1;
	NpUtilInit(sce_paf_malloc, sce_paf_free);
	if (SceNpActivityNet_348268A0(sce_paf_malloc, sce_paf_free) >= 0) {
		int conn = -1;
		if (SceNpActivityNet_F8049E41(&conn) >= 0)
			s_activityNetHandle = conn;
	}
}

void TermProfileUiState()
{
	CloseActiveProfileDialog();
	if (s_activityNetHandle >= 0) {
		SceNpActivityNet_35B49CA4(s_activityNetHandle);
		SceNpActivityNet_72346DA7(s_activityNetHandle);
		SceNpActivityNet_2351D75A();
		s_activityNetHandle = -1;
	}
	NpUtilTerm();
	s_uiPlugin = NULL;
}

/* 0x81058796: SceFriendLib time formatter L"%d:%02d:%02d" */
void FriendLibSetTimeText(paf::ui::Widget *widget, const SceDateTime *dt)
{
	if (widget == NULL || dt == NULL)
		return;
	wchar_t *buf = new wchar_t[16];
	if (buf == NULL)
		return;
	sce_paf_swprintf(buf, 16, L"%d:%02d:%02d",
			 static_cast<int>(dt->hour),
			 static_cast<int>(dt->minute),
			 static_cast<int>(dt->second));
	paf::wstring text(buf);
	widget->SetString(text);
	delete[] buf;
}

/* 0x81011990: Open background page and apply dialog bg_color */
void UpdateProfileBackground(SceUInt32 bgColor)
{
	paf::ui::Widget *bgPage = OpenProfilePage(paf::IDParam(kUiPageBg), 1);
	if (bgPage == NULL)
		return;

	paf::ui::Widget *plane = bgPage->FindChild(paf::IDParam(kUiPlaneBg), 0);
	if (plane != NULL) {
		paf::math::v4 rgba(
			static_cast<float>(bgColor & 0xFFu) / 255.0f,
			static_cast<float>((bgColor >> 8) & 0xFFu) / 255.0f,
			static_cast<float>((bgColor >> 16) & 0xFFu) / 255.0f,
			static_cast<float>((bgColor >> 24) & 0xFFu) / 255.0f);
		plane->SetColor(rgba);
	}
	paf::ui::Widget *tint = bgPage->FindChild(paf::IDParam(kUiBgTintTarget), 0);
	(void)tint;
}

/* 0x8101210c: CommonGuiListDialog wrapper */
int ShowProfileListDialog(paf::Plugin *plugin, CommonGuiDialogHandler *handler)
{
	if (plugin == NULL)
		return kErrLibNoMem;

	CommonGuiListDialogParam param;
	param.resourcePlugin = plugin;
	param.handler = handler;

	const wchar_t *title = GetProfileString(kUiDialogListTitle);
	if (title != NULL)
		param.heading = title;
	const wchar_t *sub = GetProfileString(kUiDialogListSubTitle);
	const wchar_t *itemA = GetProfileString(kUiDialogListItemA);
	if (sub != NULL) {
		SceCommonGuiDialog_6A0E7F14(&param, 0, 0, paf::wstring(sub),
					    paf::wstring(itemA != NULL ? itemA : L""), 1);
	}

	s_activeGuiDialogId = SceCommonGuiDialog_BACBA7F2(&param);
	return s_activeGuiDialogId;
}

/* 0x810123b6 / 0x8101254c: CommonGuiLayoutDialog with optional warning icon */
int ShowProfileConfirmDialog(paf::Plugin *plugin, const paf::wstring &message,
			     CommonGuiDialogHandler *handler, bool withWarningIcon)
{
	if (plugin == NULL)
		return kErrLibNoMem;

	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = plugin;
	param.layout = withWarningIcon ? SceCommonGuiDialog_92752DE2 : SceCommonGuiDialog_6CD802FC;
	param.text = message;
	param.handler = handler;
	param.soundId = kUiDialogConfirmLayout;

	s_activeGuiDialogId = SceCommonGuiDialog_CCFCD9A6(&param);
	if (withWarningIcon && s_activeGuiDialogId >= 0) {
		paf::intrusive_ptr<paf::graph::Surface> icon =
			GetProfileTexture(kUiDialogWarningIcon);
		SceCommonGuiDialog_52AB228A(s_activeGuiDialogId, 2, icon);
		SceCommonGuiDialog_22475C30(s_activeGuiDialogId, 2, message);
		SceCommonGuiDialog_8947FC23(s_activeGuiDialogId, 2);
	}
	return s_activeGuiDialogId;
}

/* 0x81012634 / 0x81012cc6 / 0x81012f44: CommonGuiMessageDialog / BlueScreen-aware error display */
int ShowProfileErrorDialog(paf::Plugin *plugin, SceInt32 errorCode,
			   CommonGuiDialogHandler *handler)
{
	if (plugin == NULL)
		return kErrLibNoMem;

	SceUInt32 msgHash = MapErrorToMessageHash(errorCode);
	const wchar_t *msgStr = GetProfileString(msgHash);

	if (sceRegMgrIsBlueScreen() != 0)
		SceShellUtil_BB54D049(1, 0, 0);

	if (errorCode == kErrStoreAgeRestricted || errorCode == kErrWebApiHttpStatus ||
	    errorCode == kErrNpSignInRequired || errorCode == kErrNpOffline) {
		CommonGuiMessageDialogParam errParam(errorCode);
		errParam.resourcePlugin = plugin;
		errParam.handler = handler;
		s_activeGuiDialogId = SceCommonGuiDialog_20B141F1(&errParam);
		return s_activeGuiDialogId;
	}

	CommonGuiLayoutDialogParam layoutParam;
	layoutParam.resourcePlugin = plugin;
	layoutParam.layout = (errorCode == kErrNearUnavailable)
		? SceCommonGuiDialog_DEDA75E4
		: (errorCode == kErrProfileNotFound ? SceCommonGuiDialog_F8B2D7E1
						    : SceCommonGuiDialog_2A68B4A4);
	layoutParam.text = paf::wstring(msgStr != NULL ? msgStr : L"");
	layoutParam.handler = handler;
	s_activeGuiDialogId = SceCommonGuiDialog_CCFCD9A6(&layoutParam);
	return s_activeGuiDialogId;
}

int ShowProfileInfoDialog(paf::Plugin *plugin, const paf::wstring &message,
			  CommonGuiDialogHandler *handler)
{
	return ShowProfileConfirmDialog(plugin, message, handler, false);
}

/* 0x810131ba */
void CloseActiveProfileDialog()
{
	if (s_activeGuiDialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(s_activeGuiDialogId);
		s_activeGuiDialogId = -1;
	}
}

/* 0x8101a404 / 0x8101a556 / 0x8101a6f8: SceNpActivityNet privacy query & update */
int CheckActivityNetPrivacy(const char *onlineId, int *outLevel)
{
	if (outLevel == NULL)
		return kErrLibNoMem;
	*outLevel = 0;

	if (s_activityNetHandle < 0)
		return kErrActivityNetClosed;

	SceInt32 ret = SceNpActivityNet_BE4CC2D1(s_activityNetHandle, 0);
	if (ret < 0)
		return ret;

	SceNpId queryId;
	sce_paf_memset(&queryId, 0, sizeof(queryId));
	if (onlineId != NULL && onlineId[0] != '\0')
		sce_paf_strncpy(queryId.handle.data, onlineId, sizeof(queryId.handle.data) - 1);

	int level = 0;
	ret = SceNpActivityNet_48B5F8B3(s_activityNetHandle, &queryId, &level);
	if (ret == kErrActivityNetClosed || ret == kErrActivityNetPrivate ||
	    ret == kErrActivityNetRestricted || ret == kErrActivityNetAuth) {
		SceNpActivityNet_F3586055(s_activityNetHandle);
		return ret;
	}

	if (ret >= 0 && onlineId != NULL && onlineId[0] != '\0') {
		NpActivityOwner owner;
		sce_paf_memset(&owner, 0, sizeof(owner));
		owner.npId = queryId;
		NpActivityStatusList statusList;
		sce_paf_memset(&statusList, 0, sizeof(statusList));
		int maxCount = 1;
		SceNpActivityNet_2000C248(s_activityNetHandle, &queryId, &owner, 1,
					  &maxCount, &statusList);
	}
	SceNpActivityNet_F3586055(s_activityNetHandle);
	*outLevel = level;
	return ret;
}

int SetActivityNetPrivacy(int level)
{
	if (s_activityNetHandle < 0)
		return kErrLibNoMem;
	SceInt32 ret = SceNpActivityNet_BE4CC2D1(s_activityNetHandle, 0);
	if (ret < 0)
		return ret;
	SceNpId selfId;
	sce_paf_memset(&selfId, 0, sizeof(selfId));
	int setting = level;
	ret = SceNpActivityNet_48B5F8B3(s_activityNetHandle, &selfId, &setting);
	SceNpActivityNet_F3586055(s_activityNetHandle);
	if (ret == kErrActivityNetAuth)
		return ret;
	return ret;
}

/* 0x8101359c..0x8101c9f2: Populate main profile page widgets */
void BuildProfileMainPage(paf::Plugin *plugin, paf::ui::Widget *page, const ProfileData *profile)
{
	if (plugin == NULL || page == NULL || profile == NULL)
		return;

	paf::ui::Widget *idText = page->FindChild(paf::IDParam(kUiOnlineIdText), 0);
	if (idText != NULL) {
		paf::wstring wId;
		paf::common::Utf8ToUtf16(paf::string(profile->onlineId), &wId);
		idText->SetString(wId);
	}

	paf::ui::Widget *avatarWidget = page->FindChild(paf::IDParam(kUiAvatarImage), 0);
	if (avatarWidget != NULL && !profile->avatarUrl.empty())
		FriendLibRequestWidgetImage(profile->avatarUrl.c_str(), avatarWidget);

	paf::ui::Widget *panelWidget = page->FindChild(paf::IDParam(kUiPanelImage), 0);
	if (panelWidget != NULL) {
		paf::math::v4 panelCol(
			static_cast<float>(profile->panelBgColor & 0xFFu) / 255.0f,
			static_cast<float>((profile->panelBgColor >> 8) & 0xFFu) / 255.0f,
			static_cast<float>((profile->panelBgColor >> 16) & 0xFFu) / 255.0f,
			1.0f);
		panelWidget->SetColor(panelCol);
		if (!profile->panelUrl.empty())
			FriendLibRequestWidgetImage(profile->panelUrl.c_str(), panelWidget);
	}

	paf::ui::Widget *plusIcon = page->FindChild(paf::IDParam(kUiPlusIcon), 0);
	SetWidgetVisible(plusIcon, profile->isPlus);

	paf::ui::Widget *statusIcon = page->FindChild(paf::IDParam(kUiStatusIcon), 0);
	if (statusIcon != NULL) {
		SceUInt32 statusTex = kUiTexStatusUnknown;
		if (profile->isOnline)
			statusTex = kUiTexStatusOnline;
		else if (profile->isStandby)
			statusTex = kUiTexStatusStandby;
		else
			statusTex = kUiTexStatusOffline;
		paf::intrusive_ptr<paf::graph::Surface> surf = GetProfileTexture(statusTex);
		if (surf.get() != NULL)
			statusIcon->SetTexture(surf);
	}

	paf::ui::Widget *platIcon = page->FindChild(paf::IDParam(kUiPlatformIcon), 0);
	if (platIcon != NULL) {
		SceUInt32 platTex = kUiTexPlatVita;
		if (profile->presencePlatform == "ps4")
			platTex = kUiTexPlatPs4;
		else if (profile->presencePlatform == "ps3")
			platTex = kUiTexPlatPs3;
		paf::intrusive_ptr<paf::graph::Surface> surf = GetProfileTexture(platTex);
		if (surf.get() != NULL)
			platIcon->SetTexture(surf);
	}

	paf::ui::Widget *aboutWidget = page->FindChild(paf::IDParam(kUiAboutMeText), 0);
	if (aboutWidget != NULL) {
		paf::wstring wAbout;
		paf::common::Utf8ToUtf16(profile->aboutMe, &wAbout);
		aboutWidget->SetString(wAbout);
	}

	paf::ui::Widget *langWidget = page->FindChild(paf::IDParam(kUiLanguagesText), 0);
	if (langWidget != NULL) {
		paf::wstring wLang;
		paf::common::Utf8ToUtf16(profile->languagesUsed, &wLang);
		langWidget->SetString(wLang);
	}

	paf::ui::Widget *trophyWidget = page->FindChild(paf::IDParam(kUiTrophyLevelText), 0);
	if (trophyWidget != NULL)
		FriendLibSetNumberText(trophyWidget, profile->trophyLevel, 5);

	paf::ui::Widget *reqGroup = page->FindChild(paf::IDParam(kUiRequestMsgGroup), 0);
	if (reqGroup != NULL) {
		SetWidgetVisible(reqGroup,
				 profile->hasRequestMessage && !profile->requestMessage.empty());
		paf::ui::Widget *reqText = page->FindChild(paf::IDParam(kUiRequestMsgText), 0);
		if (reqText != NULL && !profile->requestMessage.empty()) {
			paf::wstring wReq;
			paf::common::Utf8ToUtf16(profile->requestMessage, &wReq);
			reqText->SetString(wReq);
		}
	}

	paf::ui::Widget *sessGroup = page->FindChild(paf::IDParam(kUiSessionGroup), 0);
	if (sessGroup != NULL) {
		bool hasSession = !profile->sessionId.empty();
		SetWidgetVisible(sessGroup, hasSession);
		if (hasSession) {
			paf::ui::Widget *sessTitle =
				page->FindChild(paf::IDParam(kUiSessionTitleText), 0);
			if (sessTitle != NULL) {
				paf::wstring wName;
				paf::common::Utf8ToUtf16(profile->sessionName, &wName);
				sessTitle->SetString(wName);
			}
			paf::ui::Widget *sessCount =
				page->FindChild(paf::IDParam(kUiSessionCountText), 0);
			if (sessCount != NULL) {
				wchar_t cntBuf[32];
				sce_paf_swprintf(cntBuf, 32, L"%d / %d",
						 profile->sessionMemberCount,
						 profile->sessionMaxUser);
				sessCount->SetString(paf::wstring(cntBuf));
			}
		}
	}

	BindActionButton(page, kUiActionBtnPrimary, 0);
	BindActionButton(page, kUiActionBtnSecondary, 1);
	BindActionButton(page, kUiActionBtnMessage, 2);
	BindActionButton(page, kUiActionBtnParty, 3);
	BindActionButton(page, kUiActionBtnJoin, 4);
	BindActionButton(page, kUiActionBtnTrophy, 5);
	BindActionButton(page, kUiActionBtnSettings, 6);
}

/* 0x81016aca..0x81018084: Populate Played Games / My History page */
void BuildProfileHistoryPage(paf::Plugin *plugin, paf::ui::Widget *page,
			     const paf::vector<PlayedGameEntry> &games, bool isSelf)
{
	(void)plugin;
	(void)isSelf;
	if (page == NULL)
		return;
	paf::ui::Widget *emptyText = page->FindChild(paf::IDParam(kUiEmptyText), 0);
	SetWidgetVisible(emptyText, games.empty());
	paf::ui::Widget *listWidget = page->FindChild(paf::IDParam(kUiListView), 0);
	SetWidgetVisible(listWidget, !games.empty());
}

/* 0x8101c9f2..0x81020506: Populate Session Detail & Members page */
void BuildProfileSessionPage(paf::Plugin *plugin, paf::ui::Widget *page,
			     const ProfileData *profile,
			     const paf::vector<SessionMemberEntry> &members)
{
	(void)plugin;
	if (page == NULL || profile == NULL)
		return;
	paf::ui::Widget *countText = page->FindChild(paf::IDParam(kUiSessionCountText), 0);
	if (countText != NULL) {
		if (profile->sessionCreateTimestamp != 0) {
			SceDateTime dt;
			sceClibMemset(&dt, 0, sizeof(dt));
			SceUInt32 daySec = static_cast<SceUInt32>(profile->sessionCreateTimestamp) % 86400u;
			dt.hour = static_cast<unsigned short>(daySec / 3600u);
			dt.minute = static_cast<unsigned short>((daySec % 3600u) / 60u);
			dt.second = static_cast<unsigned short>(daySec % 60u);
			FriendLibSetTimeText(countText, &dt);
		} else {
			FriendLibSetNumberText(countText, static_cast<int32_t>(members.size()), 4);
		}
	}
	paf::ui::Widget *emptyText = page->FindChild(paf::IDParam(kUiEmptyText), 0);
	SetWidgetVisible(emptyText, members.empty());
}

/* 0x81018bc4..0x81019c0c: Open profile options popup menu */
void BuildProfileActionMenu(paf::Plugin *plugin, paf::ui::Widget *anchor,
			    const ProfileData *profile)
{
	if (plugin == NULL || anchor == NULL || profile == NULL)
		return;

	ShellPopupListParam param(0, plugin);
	param.anchor = anchor;
	param.selectCallback = new ProfilePopupMenuCallback(profile);
	if (profile->relation == kRelationSelf) {
		const wchar_t *editStr = GetProfileString(kUiStrMenuEditProfile);
		const wchar_t *panelStr = GetProfileString(kUiStrMenuChangePanel);
		param.texts.push_back(paf::wstring(editStr != NULL ? editStr : L""));
		param.texts.push_back(paf::wstring(panelStr != NULL ? panelStr : L""));
	} else {
		SceUInt32 firstHash = kUiStrMenuBlock;
		if (profile->relation == kRelationFriend)
			firstHash = kUiStrMenuDeleteFriend;
		else if (profile->relation == kRelationBlocked)
			firstHash = kUiStrMenuUnblock;
		const wchar_t *firstStr = GetProfileString(firstHash);
		const wchar_t *reportStr = GetProfileString(kUiStrMenuReport);
		param.texts.push_back(paf::wstring(firstStr != NULL ? firstStr : L""));
		param.texts.push_back(paf::wstring(reportStr != NULL ? reportStr : L""));
	}

	shellPopupListOpen(&param, 0, 0);
}

} /* namespace npp2 */

namespace paf {
/* 0x8106b558: Out-of-line specialization required by widget.h for PopupListInstance */
template<>
int vector<ui::FocusShape>::push_back(const ui::FocusShape &val)
{
	int res = 1;

	if (count + 1 > limit)
		res = reserve(limit + 10);
	if (res != 0) {
		new (&ptr[count]) ui::FocusShape(val);
		res = ++count;
	}
	return res;
}
} /* namespace paf */
