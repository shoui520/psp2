/*
 * npp2_profile_ui.cpp: ProfileBackground (0x81011990..0x81012070),
 * ProfileModalDialog (0x81012070..0x81012bf0), ProfileErrorDialog
 * (0x81012bf0..0x81013314), ProfileActivityEnv (0x8101a404..0x8101a51c),
 * FriendLibSetTimeText (0x81058796), and ActivityNet privacy helpers for
 * SceNpProfile2DialogPlugin (vs0:sys/external/libcdlg_npprofile2.suprx).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include <common/transition.h>
#include <framework.h>
#include <graphics/surface/surface.h>
#include <plugin.h>
#include <widget/w_dialog.h>
#include <widget/w_scene.h>

#include "npp2_common.h"

namespace npp2 {

namespace {

enum {
	kPageBg                   = 0x9573096Eu,
	kWidgetBgPlane            = 0x80F87C88u,
	kWidgetBgPanel            = 0x7040CB72u,
	kDialogSoundClose         = 0xE0D9F918u,
	kTexWarningIcon           = 0xF2F30287u,
	kTexDefaultAvatar         = 0xAA3E58D1u,
	kStrListDialogTitle       = 0x667DD236u,
	kStrListDialogSub         = 0xBCB8906Bu,
	kStrListDialogItem        = 0x66055FAAu,
	kPageUserConfirm          = 0x3A918C2Cu,
	kRootUserConfirm          = 0x438C7285u,
	kFocusUserConfirm         = 0x588E6FD9u,
	kPartAvatarWidget         = 0x2A35777Au,
	kPartTextWidget           = 0xD0791765u,
	kPartBtnLeft              = 0x5049F5E4u,
	kPartBtnRight             = 0xBD559A97u,
	kBtnLabelCancel           = 0xADCD9ADFu,
	kBtnLabelOk               = 0x805BECA6u,
	kBtnLabelNo               = 0xA060AED9u,
	kBtnLabelYes              = 0x18A9DA04u,
	kBtnSoundCancel           = 0xC17D7980u,
	kBtnSoundOk               = 0x20413274u,
	kSysmoduleNpActivity      = 0x80000007u,
	kSysmoduleNpActivityNet   = 0x8000000Bu,
	kActivityDbOpenFlags      = 0x10000100u
};

/* Member-function CommonGuiDialogHandler adapter (20 bytes) */
template <typename Obj, typename Arg = void *>
class MemberGuiDialogHandler : public CommonGuiDialogHandler {
public:
	typedef void (Obj::*Method)(SceInt32, Arg);

	MemberGuiDialogHandler(Obj *obj, Method method, Arg arg = (Arg)0)
		: m_obj(obj), m_method(method), m_arg(arg)
	{
	}

	virtual ~MemberGuiDialogHandler() {}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		if (m_obj != NULL && m_method != NULL)
			(m_obj->*m_method)(button, m_arg);
	}

	Obj *m_obj;
	Method m_method;
	Arg m_arg;
};

static inline paf::math::v4 ColorFromRgbaU32(uint32_t rgba)
{
	const float inv255 = 1.0f / 255.0f;
	return paf::math::v4(
		static_cast<float>(rgba & 0xFFu) * inv255,
		static_cast<float>((rgba >> 8) & 0xFFu) * inv255,
		static_cast<float>((rgba >> 16) & 0xFFu) * inv255,
		static_cast<float>((rgba >> 24) & 0xFFu) * inv255);
}

/* ---------------- ProfileBackground (0x81011990..0x81012070) ---------------- */

class ProfileBackground {
public:
	/* 0x81011990 */
	__attribute__((noinline)) ProfileBackground()
	{
		m_page = OpenProfilePage(paf::IDParam(kPageBg), 1);
		m_plane = m_page->FindChild(paf::IDParam(kWidgetBgPlane), 0);
		m_panel = m_page->FindChild(paf::IDParam(kWidgetBgPanel), 0);
		m_defaultColor = GetProfileBgColor();
		paf::math::v4 col = ColorFromRgbaU32(m_defaultColor);
		m_plane->SetColor(col);
		m_panel->Hide(0.0f, 0.0f);
		ScePafWidget_42C5A4D4(m_page, 0, 0);
		m_page->Hide(0.0f, 0.0f);
	}

	/* 0x81011ef6 / 0x81011f82 */
	virtual ~ProfileBackground()
	{
		CloseProfilePage(paf::IDParam(kPageBg));
	}

	/* 0x81011bf8 */
	__attribute__((noinline)) void SetVisible(int32_t mode)
	{
		if (mode == 0) {
			m_page->Show(0xff, NULL, NULL, 0.0f);
			ScePafCommon_6CF3A3C8(0.0f, m_page,
					      paf::common::transition::Type_SlideFromBottom1,
					      false, false);
		} else if (mode == 1) {
			float dur = ScePafCommon_B48C9BDC(
				0.0f, m_page,
				paf::common::transition::Type_SlideFromBottom1,
				false, false);
			m_page->Hide(0.0f, dur);
		}
	}

	/* 0x81011d9e */
	__attribute__((noinline)) void Apply(uint32_t color, const paf::string &panelUrl)
	{
		if (color == 0)
			color = m_defaultColor;
		paf::math::v4 col = ColorFromRgbaU32(color);
		m_plane->SetColor(col);

		paf::intrusive_ptr<paf::graph::Surface> empty;
		m_panel->SetTexture(empty);
		m_panel->Hide(0.0f, 0.0f);

		if (!panelUrl.empty()) {
			int32_t maxDims[2];
			maxDims[0] = static_cast<int32_t>(m_panel->GetSize(0)->extract_x());
			maxDims[1] = static_cast<int32_t>(m_panel->GetSize(0)->extract_y());
			FriendLibRequestCallbackImage(
				panelUrl.c_str(),
				new MemberImageReceiver<ProfileBackground>(
					this, &ProfileBackground::OnPanelLoaded),
				maxDims);
		}
	}

	/* 0x8101201a */
	void OnPanelLoaded(const char *url, int32_t result,
			   paf::intrusive_ptr<paf::graph::Surface> *surface, void *arg)
	{
		(void)url;
		(void)arg;
		if (result >= 0 && surface != NULL) {
			m_panel->SetTexture(*surface);
			m_panel->Show(0xff, NULL, NULL, 0.0f);
		}
	}

private:
	uint32_t m_defaultColor;
	paf::ui::Widget *m_page;
	paf::ui::Widget *m_plane;
	paf::ui::Widget *m_panel;
};

static ProfileBackground *s_profileBg = NULL;

/* ---------------- ProfileModalDialog (0x81012070..0x81012bf0) ---------------- */

class ProfileModalDialog {
public:
	ProfileModalDialog()
		: m_dialogId(-1), m_powerTick(), m_user(NULL)
	{
	}

	/* 0x81012b52 / 0x81012b72 */
	virtual ~ProfileModalDialog()
	{
	}

	/* 0x8101210c */
	__attribute__((noinline)) void OpenList()
	{
		CommonGuiListDialogParam param;
		paf::Plugin *plugin = GetFriendProfilePlugin();
		param.resourcePlugin = plugin;
		param.priority = plugin->m_draw_priority - 5;
		param.handler = new MemberGuiDialogHandler<ProfileModalDialog>(
			this, &ProfileModalDialog::OnButton);

		const wchar_t *heading = GetProfileString(kStrListDialogTitle);
		param.heading = paf::wstring(heading);

		const wchar_t *sub = GetProfileString(kStrListDialogSub);
		const wchar_t *item = GetProfileString(kStrListDialogItem);
		SceCommonGuiDialog_6A0E7F14(&param, 0, 1, paf::wstring(sub),
					    paf::wstring(item), 2);

		SceInt32 id = SceCommonGuiDialog_BACBA7F2(&param);
		if (id >= 0)
			m_dialogId = id;
	}

	/* 0x810123b6 */
	__attribute__((noinline)) void OpenLayout(const paf::wstring &text, const CommonGuiDialogLayout &layout)
	{
		CommonGuiLayoutDialogParam param;
		paf::Plugin *plugin = GetFriendProfilePlugin();
		param.resourcePlugin = plugin;
		param.priority = plugin->m_draw_priority - 5;
		param.text = text;
		param.layout = layout;
		param.soundId = kDialogSoundClose;
		param.handler = new MemberGuiDialogHandler<ProfileModalDialog>(
			this, &ProfileModalDialog::OnButton);

		SceInt32 id = SceCommonGuiDialog_CCFCD9A6(&param);
		if (id >= 0)
			m_dialogId = id;
	}

	/* 0x8101254c */
	__attribute__((noinline)) void OpenWarning(const paf::wstring &text, const ProfileTargetInfo *user)
	{
		OpenLayout(text, SceCommonGuiDialog_DEDA75E4);
		if (m_dialogId >= 0) {
			paf::intrusive_ptr<paf::graph::Surface> tex =
				GetProfileTexture(kTexWarningIcon);
			SceCommonGuiDialog_52AB228A(m_dialogId, 2, tex);
			paf::wstring wMsg;
			paf::common::Utf8ToUtf16(user->m_requestMessage, &wMsg);
			SceCommonGuiDialog_22475C30(m_dialogId, 2, wMsg);
		}
	}

	/* 0x81012634 */
	__attribute__((noinline)) void OpenUserConfirm(uint32_t kind, const paf::wstring &text,
			     const ProfileTargetInfo *user)
	{
		if (user == NULL) {
			if (kind == 2u)
				OpenLayout(text, SceCommonGuiDialog_6CD802FC);
			else
				OpenLayout(text, SceCommonGuiDialog_92752DE2);
			return;
		}

		CommonGuiDialogPage page;
		page.id[0] = kPageUserConfirm;
		page.id[1] = kRootUserConfirm;
		page.id[2] = kFocusUserConfirm;

		paf::ui::Dialog::PartsList parts[5];
		parts[0].index = 5;
		parts[0].id = paf::IDParam(kPartAvatarWidget);
		parts[1].index = 1;
		parts[1].id = paf::IDParam(kPartTextWidget);
		parts[2].index = 12;
		parts[2].id = paf::IDParam(kPartBtnLeft);
		parts[3].index = 13;
		parts[3].id = paf::IDParam(kPartBtnRight);
		parts[4].index = 0;
		parts[4].id = paf::IDParam(static_cast<const char *>(NULL));

		CommonGuiDialogButton okCancelBtns[3];
		sce_paf_memset(okCancelBtns, 0, sizeof(okCancelBtns));
		okCancelBtns[0].index = 12;
		okCancelBtns[0].labelId = kBtnLabelCancel;
		okCancelBtns[0].button = 3;
		okCancelBtns[0].styleId = kBtnSoundCancel;
		okCancelBtns[1].index = 13;
		okCancelBtns[1].labelId = kBtnLabelOk;
		okCancelBtns[1].button = 2;
		okCancelBtns[1].styleId = kBtnSoundOk;

		CommonGuiDialogButton yesNoBtns[3];
		sce_paf_memset(yesNoBtns, 0, sizeof(yesNoBtns));
		yesNoBtns[0].index = 12;
		yesNoBtns[0].labelId = kBtnLabelNo;
		yesNoBtns[0].button = 5;
		yesNoBtns[0].styleId = kBtnSoundCancel;
		yesNoBtns[1].index = 13;
		yesNoBtns[1].labelId = kBtnLabelYes;
		yesNoBtns[1].button = 4;
		yesNoBtns[1].styleId = kBtnSoundOk;

		CommonGuiDialogLayout layout;
		layout.page = &page;
		layout.parts = parts;
		layout.buttons = (kind == 3u) ? okCancelBtns : yesNoBtns;

		OpenLayout(text, layout);
		if (m_dialogId >= 0) {
			m_user = user;
			paf::ui::Widget *idWidget = SceCommonGuiDialog_8947FC23(m_dialogId, 6);
			if (idWidget != NULL) {
				paf::wstring wId;
				paf::common::Utf8ToUtf16(m_user->m_npId.handle.data, &wId);
				idWidget->SetString(paf::wstring(wId.c_str()));
			}
			paf::ui::Widget *avatarWidget = SceCommonGuiDialog_8947FC23(m_dialogId, 5);
			if (avatarWidget != NULL) {
				paf::intrusive_ptr<paf::graph::Surface> defTex =
					GetProfileTexture(kTexDefaultAvatar);
				avatarWidget->SetTexture(defTex);
				if (!m_user->m_avatarUrl.empty()) {
					FriendLibRequestWidgetImage(
						m_user->m_avatarUrl.c_str(), avatarWidget);
				}
			}
		}
	}

	/* 0x810129c4 */
	__attribute__((noinline)) void Open(uint32_t kind, const paf::wstring &text, const ProfileTargetInfo *user)
	{
		switch (kind) {
		case 0u:
			OpenLayout(text, SceCommonGuiDialog_2A68B4A4);
			break;
		case 1u:
			OpenLayout(text, SceCommonGuiDialog_F8B2D7E1);
			break;
		case 2u:
		case 3u:
			OpenUserConfirm(kind, text, user);
			break;
		case 4u:
			OpenWarning(text, user);
			break;
		case 5u:
			OpenList();
			break;
		default:
			break;
		}
		if (kind <= 1u)
			m_powerTick.Start();
	}

	/* 0x81012b94 */
	void OnButton(SceInt32 button, void *arg)
	{
		(void)arg;
		int32_t result = -3;
		if (button == 2 || button == 4)
			result = 0;
		else if (button == 3 || button == 5)
			result = -1;

		if (m_user != NULL && !m_user->m_avatarUrl.empty()) {
			paf::ui::Widget *w = SceCommonGuiDialog_8947FC23(m_dialogId, 5);
			if (w != NULL)
				FriendLibCancelWidgetImage(m_user->m_avatarUrl.c_str(), w);
		}
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = -1;
		ProfileModalClose(result);
	}

	SceInt32 m_dialogId;
	FriendLibPowerTickGuard m_powerTick;
	const ProfileTargetInfo *m_user;
};

static ProfileModalDialog *s_modalDialog = NULL;
static Callback1<int32_t> *s_modalCallback = NULL;

/* ---------------- ProfileErrorDialog (0x81012bf0..0x81013314) ---------------- */

class ProfileErrorDialog {
public:
	ProfileErrorDialog() : m_dialogId(-1) {}

	/* 0x81013284 */
	virtual ~ProfileErrorDialog() {}

	/* 0x81012cc6 */
	__attribute__((noinline)) static void ResolveErrorMessage(SceInt32 *errorCode, paf::wstring *outText,
					SceInt32 *outShowCode, SceInt32 *outAddHistory)
	{
		*outShowCode = 0;
		*outAddHistory = 0;
		paf::IDParam msgId(static_cast<const char *>(NULL));
		bool found = true;

		switch (*errorCode) {
		case (SceInt32)0x80552907:
			msgId.SetIDHash(0xDB2420F4u);
			break;
		case (SceInt32)0x80AF5054:
			msgId.SetIDHash(0x5EB9A66Fu);
			break;
		case (SceInt32)0x81000001:
			msgId.SetIDHash(0x5B08C8FBu);
			break;
		case (SceInt32)0x81000002:
		case (SceInt32)0x81000004:
			msgId.SetIDHash(0x09D0B5B8u);
			break;
		case (SceInt32)0x81000003:
			msgId.SetIDHash(0xC13237B6u);
			break;
		case (SceInt32)0x81000005:
			msgId.SetIDHash(0xA92391CFu);
			break;
		case (SceInt32)0x81000006:
			msgId.SetIDHash(0x4E07444Bu);
			break;
		case (SceInt32)0x81000007:
			msgId.SetIDHash(0xE5278FA5u);
			break;
		case (SceInt32)0x8220200C:
			msgId.SetIDHash(0xA1752B6Eu);
			break;
		case (SceInt32)0x8220220C:
			msgId.SetIDHash(0x97D915CFu);
			break;
		case (SceInt32)0x82202900:
			msgId.SetIDHash(0xF30D6AE0u);
			break;
		case (SceInt32)0x82202901:
			msgId.SetIDHash(0x245E8B84u);
			break;
		case (SceInt32)0x82202902:
			msgId.SetIDHash(0x09481E25u);
			break;
		case (SceInt32)0x82202903:
			msgId.SetIDHash(0xC90600C8u);
			break;
		case (SceInt32)0x82202904:
			msgId.SetIDHash(0x42E7DEF4u);
			break;
		case (SceInt32)0x82202905:
			msgId.SetIDHash(0xCBF5BE2Bu);
			break;
		case (SceInt32)0x82202907:
			msgId.SetIDHash(0x1624167Bu);
			break;
		case (SceInt32)0x82202B00:
			msgId.SetIDHash(0x78A2D8E3u);
			break;
		case (SceInt32)0x8220400D:
			msgId.SetIDHash(0x469A788Cu);
			break;
		default:
			found = false;
			break;
		}

		if (found) {
			const wchar_t *str = GetProfileString(msgId.GetIDHash());
			*outText = paf::wstring(str);
		} else {
			*outShowCode = 2;
			*outAddHistory = 1;
		}
	}

	/* 0x81012f44 */
	__attribute__((noinline)) void Open(SceInt32 errorCode)
	{
		CommonGuiMessageDialogParam param;
		paf::Plugin *plugin = GetFriendProfilePlugin();
		param.resourcePlugin = plugin;
		param.priority = plugin->m_draw_priority - 6;
		param.option.flags = 7;
		param.handler = new MemberGuiDialogHandler<ProfileErrorDialog>(
			this, &ProfileErrorDialog::OnButton);
		param.type = errorCode;

		ResolveErrorMessage(&param.type, &param.title.format,
				    &param.defaultButton, &param.buttonCount);

		if (!param.title.format.empty() ||
		    (((static_cast<uint32_t>(param.type) >> 16) & 0xFFFu) != 0xDu)) {
			SceInt32 id = SceCommonGuiDialog_20B141F1(&param);
			if (id >= 0)
				m_dialogId = id;
		} else {
			int type = (sceRegMgrIsBlueScreen() == 1) ? 4 : 5;
			SceShellUtil_BB54D049(type, param.type, 0);
		}
	}

	/* 0x810132a8 */
	void OnButton(SceInt32 button, void *arg);

	SceInt32 m_dialogId;
};

static ProfileErrorDialog *s_errorDialog = NULL;
static Callback0 *s_errorCallback = NULL;

void ProfileErrorDialog::OnButton(SceInt32 button, void *arg)
{
	(void)button;
	(void)arg;
	m_dialogId = -1;
	if (s_errorDialog != NULL) {
		if (s_errorDialog->m_dialogId >= 0)
			SceCommonGuiDialog_BC311DC0(s_errorDialog->m_dialogId);
		delete s_errorDialog;
		s_errorDialog = NULL;
		if (s_errorCallback != NULL) {
			Callback0 *cb = s_errorCallback;
			s_errorCallback = NULL;
			cb->Invoke();
			delete cb;
		}
	}
}

/* SceNpActivityNet session context (0x8108f088) */
static int s_activityNetCtx = 0;

} /* namespace */

/* ---------------- ProfileBackground Public API ---------------- */

/* 0x81011bb2 */
void ProfileBgCreate()
{
	s_profileBg = new ProfileBackground();
}

/* 0x81011bd2 */
void ProfileBgDestroy()
{
	if (s_profileBg != NULL) {
		delete s_profileBg;
		s_profileBg = NULL;
	}
}

/* 0x81011d72 */
void ProfileBgShow()
{
	if (s_profileBg != NULL)
		s_profileBg->SetVisible(0);
}

/* 0x81011d88 */
void ProfileBgHide()
{
	if (s_profileBg != NULL)
		s_profileBg->SetVisible(1);
}

/* 0x81011ede */
void ProfileBgApply(uint32_t color, const paf::string &panelUrl)
{
	if (s_profileBg != NULL)
		s_profileBg->Apply(color, panelUrl);
}

/* ---------------- ProfileModalDialog Public API ---------------- */

/* 0x81012070 */
void ProfileModalInit()
{
	s_modalDialog = NULL;
	s_modalCallback = NULL;
}

/* 0x81012088 */
void ProfileModalCloseNoCallback()
{
	if (s_modalDialog != NULL) {
		if (s_modalDialog->m_dialogId >= 0) {
			const ProfileTargetInfo *user = s_modalDialog->m_user;
			if (user != NULL && !user->m_avatarUrl.empty()) {
				paf::ui::Widget *w =
					SceCommonGuiDialog_8947FC23(s_modalDialog->m_dialogId, 5);
				if (w != NULL)
					FriendLibCancelWidgetImage(user->m_avatarUrl.c_str(), w);
			}
			SceCommonGuiDialog_BC311DC0(s_modalDialog->m_dialogId);
		}
		delete s_modalDialog;
		s_modalDialog = NULL;
		if (s_modalCallback != NULL) {
			delete s_modalCallback;
			s_modalCallback = NULL;
		}
	}
}

/* 0x81012104 */
void ProfileModalTerm()
{
	ProfileModalCloseNoCallback();
}

/* 0x81012a26 */
void ProfileModalClose(int32_t result)
{
	if (s_modalDialog != NULL) {
		if (s_modalDialog->m_dialogId >= 0) {
			const ProfileTargetInfo *user = s_modalDialog->m_user;
			if (user != NULL && !user->m_avatarUrl.empty()) {
				paf::ui::Widget *w =
					SceCommonGuiDialog_8947FC23(s_modalDialog->m_dialogId, 5);
				if (w != NULL)
					FriendLibCancelWidgetImage(user->m_avatarUrl.c_str(), w);
			}
			SceCommonGuiDialog_BC311DC0(s_modalDialog->m_dialogId);
		}
		delete s_modalDialog;
		s_modalDialog = NULL;
		if (s_modalCallback != NULL) {
			Callback1<int32_t> *cb = s_modalCallback;
			s_modalCallback = NULL;
			if (result != -2)
				cb->Invoke(result);
			delete cb;
		}
	}
}

/* 0x81012ab4 */
SceInt32 ProfileModalShow(uint32_t kind, const paf::wstring &text,
			  const ProfileTargetInfo *user, Callback1<int32_t> *callback)
{
	if (s_modalDialog != NULL)
		ProfileModalClose(-2);
	FriendLibPopupClose();
	s_modalDialog = new ProfileModalDialog();
	if (s_modalDialog != NULL) {
		s_modalDialog->Open(kind, text, user);
		s_modalCallback = callback;
		return 0;
	}
	if (callback != NULL)
		delete callback;
	return kErrLibNoMem;
}

/* ---------------- ProfileErrorDialog Public API ---------------- */

/* 0x81012bf0 */
void ProfileErrorInit()
{
	s_errorDialog = NULL;
	s_errorCallback = NULL;
}

/* 0x81012c0a */
void ProfileErrorCloseNoCallback()
{
	if (s_errorDialog != NULL) {
		if (s_errorDialog->m_dialogId >= 0)
			SceCommonGuiDialog_BC311DC0(s_errorDialog->m_dialogId);
		delete s_errorDialog;
		s_errorDialog = NULL;
		if (s_errorCallback != NULL) {
			delete s_errorCallback;
			s_errorCallback = NULL;
		}
	}
}

/* 0x81012c68 */
void ProfileErrorTerm()
{
	if (s_errorDialog != NULL) {
		if (s_errorDialog->m_dialogId >= 0)
			SceCommonGuiDialog_BC311DC0(s_errorDialog->m_dialogId);
		delete s_errorDialog;
		s_errorDialog = NULL;
		if (s_errorCallback != NULL) {
			delete s_errorCallback;
			s_errorCallback = NULL;
		}
	}
}

/* 0x810131ba */
SceInt32 ProfileErrorShow(SceInt32 errorCode, Callback0 *callback)
{
	if (s_errorDialog != NULL) {
		if (s_errorDialog->m_dialogId >= 0)
			SceCommonGuiDialog_BC311DC0(s_errorDialog->m_dialogId);
		delete s_errorDialog;
		s_errorDialog = NULL;
		if (s_errorCallback != NULL) {
			Callback0 *oldCb = s_errorCallback;
			s_errorCallback = NULL;
			delete oldCb;
		}
	}
	FriendLibPopupClose();
	ProfileModalClose(-2);
	s_errorDialog = new ProfileErrorDialog();
	if (s_errorDialog != NULL) {
		s_errorDialog->Open(errorCode);
		s_errorCallback = callback;
		return 0;
	}
	if (callback != NULL)
		delete callback;
	return kErrLibNoMem;
}

/* ---------------- Activity Env & ActivityNet (0x8101a404..0x8101a51c) ---------------- */

/* 0x8101a50c */
void *ActivityAlloc(SceSize size)
{
	return sce_paf_malloc(size);
}

/* 0x8101a514 */
void ActivityFree(void *ptr)
{
	sce_paf_free(ptr);
}

/* 0x8101a404 */
void ProfileActivityEnvInit()
{
	paf::string dbPath;
	MountFriendsDbPath(dbPath);
	if (IsProfileAppMode() || !IsProfileNormalMode()) {
		ProfileLoadSysmodule(kSysmoduleNpActivity);
		ProfileLoadSysmodule(kSysmoduleNpActivityNet);
		NpUtilInit(ActivityAlloc, ActivityFree);
		SceNpActivityNet_348268A0(ActivityAlloc, ActivityFree);
	}
	SceNpActivityNet_F8049E41(&s_activityNetCtx);
	SceActivityDb_7B0C84A3("", kActivityDbOpenFlags);
	activityUiInit();
}

/* 0x8101a4b4 */
void ProfileActivityEnvTerm()
{
	activityUiTerm();
	SceActivityDb_36B8046C();
	if (s_activityNetCtx != 0) {
		SceNpActivityNet_72346DA7(s_activityNetCtx);
		s_activityNetCtx = 0;
	}
	if (IsProfileAppMode() || !IsProfileNormalMode()) {
		SceNpActivityNet_2351D75A();
		NpUtilTerm();
		ProfileUnloadSysmodule(kSysmoduleNpActivityNet);
		ProfileUnloadSysmodule(kSysmoduleNpActivity);
	}
	UnmountFriendsDb();
}

/* ---------------- ActivityNetPrivacyFetcher (0x8101a51c..0x8101a804) ---------------- */

/* 0x8101a51c */
ActivityNetPrivacyFetcher::ActivityNetPrivacyFetcher(ProfileTargetInfo *target)
	: m_target(target),
	  m_connOpen(false),
	  m_canceled(false)
{
}

/* 0x8101a534 / 0x8101a542 */
ActivityNetPrivacyFetcher::~ActivityNetPrivacyFetcher()
{
}

/* 0x8101a556 */
SceInt32 ActivityNetPrivacyFetcher::FetchOther()
{
	if (m_connOpen) {
		if (SceNpActivityNet_F3586055(s_activityNetCtx) >= 0)
			m_connOpen = false;
	}
	SceInt32 ret = SceNpActivityNet_BE4CC2D1(s_activityNetCtx, 0);
	if (ret >= 0) {
		m_connOpen = true;
		ret = SCE_OK;
	}

	NpActivityOwner *owner = NULL;
	NpActivityStatusList *list = NULL;
	if (ret >= 0) {
		if (m_canceled) {
			ret = -1;
		} else {
			int maxCount = 1;
			owner = new NpActivityOwner[1];
			if (owner != NULL) {
				owner[0].type = NP_ACTIVITY_OWNER_USER;
				sce_paf_memcpy(&owner[0].npId, &m_target->m_npId, sizeof(SceNpId));
				list = new NpActivityStatusList[1];
				if (list != NULL) {
					sce_paf_memset(list, 0, sizeof(NpActivityStatusList));
					list[0].statuses = new NpActivityStatus[1];
					if (list[0].statuses != NULL) {
						list[0].max = 1;
						ret = SceNpActivityNet_2000C248(
							s_activityNetCtx, &g_selfNpId,
							owner, 1, &maxCount, list);
						if (ret == kErrActivityNetClosed) {
							m_target->m_activityPrivacy = 0;
							ret = SCE_OK;
						} else if (ret >= 0) {
							ret = list[0].result;
							if (ret == kErrActivityNetAuth ||
							    ret == kErrActivityNetRestricted) {
								m_target->m_activityPrivacy = 0;
								ret = SCE_OK;
							} else if (ret == kErrActivityNetPrivate) {
								m_target->m_activityPrivacy = 1;
								ret = SCE_OK;
							} else if (ret >= 0) {
								m_target->m_activityPrivacy = 2;
								m_target->m_lastActivityTimestamp =
									list[0].statuses[0].updateTime;
							}
						}
					} else {
						ret = kErrLibNoMem;
					}
				} else {
					ret = kErrLibNoMem;
				}
			} else {
				ret = kErrLibNoMem;
			}
		}
	}

	if (m_connOpen && SceNpActivityNet_F3586055(s_activityNetCtx) >= 0)
		m_connOpen = false;

	if (list != NULL) {
		if (list[0].statuses != NULL)
			delete[] list[0].statuses;
		delete[] list;
	}
	if (owner != NULL)
		delete[] owner;
	return ret;
}

/* 0x8101a6f8 */
SceInt32 ActivityNetPrivacyFetcher::FetchSelf()
{
	if (m_connOpen) {
		if (SceNpActivityNet_F3586055(s_activityNetCtx) >= 0)
			m_connOpen = false;
	}
	SceInt32 ret = SceNpActivityNet_BE4CC2D1(s_activityNetCtx, 1);
	if (ret >= 0) {
		m_connOpen = true;
		ret = SCE_OK;
	}

	if (ret >= 0) {
		struct ActivitySelfStatus {
			int32_t value;
			int32_t reserved;
		};
		ActivitySelfStatus *status = new ActivitySelfStatus();
		if (status != NULL) {
			if (m_canceled) {
				ret = -1;
			} else {
				ret = SceNpActivityNet_48B5F8B3(
					s_activityNetCtx, &m_target->m_npId, &status->value);
				if (ret == kErrActivityNetAuth) {
					ret = SCE_OK;
					m_target->m_activityPrivacy = 0;
				} else if (ret >= 0) {
					m_target->m_activityPrivacy = 2;
				}
			}
			delete status;
		} else {
			ret = kErrLibNoMem;
		}
	}

	if (m_connOpen && SceNpActivityNet_F3586055(s_activityNetCtx) >= 0)
		m_connOpen = false;
	return ret;
}

/* 0x8101a7b6 */
SceInt32 ActivityNetPrivacyFetcher::Run()
{
	m_canceled = false;
	if (m_target->m_relation != FRIEND_RELATION_SELF)
		return FetchOther();
	SceInt32 ret = FetchSelf();
	if (ret < 0)
		return ret;
	if (m_target->m_activityPrivacy == 0)
		return SCE_OK;
	if (m_canceled)
		return -1;
	return FetchOther();
}

/* 0x8101a7ee */
void ActivityNetPrivacyFetcher::Cancel()
{
	m_canceled = true;
	SceNpActivityNet_35B49CA4(s_activityNetCtx);
}

/* 0x81056126: SceFriendLib elapsed network tick to paf::rtc::DateTime */
SceInt32 FriendLibCalcElapsedDateTime(paf::rtc::DateTime *outDt, const uint64_t *startTick)
{
	SceRtcTick now;
	SceInt32 ret = sceRtcGetCurrentRetainedNetworkTick(&now);
	if (ret < 0)
		sceRtcGetCurrentTick(&now);
	paf::rtc::Tick elapsed = 0;
	uint64_t start = *startTick;
	if (now.tick > start)
		elapsed = now.tick - start;
	paf::rtc::ConvertTickToDateTime(&elapsed, outDt, NULL);
	return ret;
}

/* 0x81058796: SceFriendLib time formatter L"%d:%02d:%02d" */
void FriendLibSetTimeText(paf::ui::Widget *widget, const paf::rtc::DateTime *dt)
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

/* 0x81058830: SceFriendLib fraction formatter L"%d / %d" */
void FriendLibSetFractionText(paf::ui::Widget *widget, int32_t maxVal, int32_t curVal,
			      int32_t maxDigits)
{
	if (widget == NULL)
		return;
	int32_t bufLen = maxDigits * 2 + 4;
	wchar_t *buf = new wchar_t[bufLen];
	if (buf == NULL)
		return;
	sce_paf_swprintf(buf, bufLen, L"%d / %d", curVal, maxVal);
	paf::wstring text(buf);
	widget->SetString(text);
	delete[] buf;
}

#ifdef FRIEND_LIB_PANEL_GUIDE_HOOKS
static const PanelGuideHooks *s_panelGuideHooks = NULL;

/* 0x810562b4: query optional host panel-guide hook (returns true when unset) */
bool FriendLibHasShownPanelGuide()
{
	if (s_panelGuideHooks != NULL)
		return s_panelGuideHooks->hasShown() != 0;
	return true;
}

/* 0x810562cc: notify optional host panel-guide hook */
void FriendLibSetShownPanelGuide(bool shown)
{
	if (s_panelGuideHooks != NULL)
		s_panelGuideHooks->setShown(shown ? 1 : 0);
}

void FriendLibSetPanelGuideHooks(const PanelGuideHooks *hooks)
{
	s_panelGuideHooks = hooks;
}
#else
struct PanelGuideHooks {
	bool (*hasShown)(void);
	void (*setShown)(bool);
};

static PanelGuideHooks *s_panelGuideHooks = NULL;

/* 0x810562b4: query optional host panel-guide hook (returns true when unset) */
bool FriendLibHasShownPanelGuide()
{
	if (s_panelGuideHooks != NULL)
		return s_panelGuideHooks->hasShown();
	return true;
}

/* 0x810562cc: notify optional host panel-guide hook */
void FriendLibSetShownPanelGuide(bool shown)
{
	if (s_panelGuideHooks != NULL)
		s_panelGuideHooks->setShown(shown);
}
#endif

static const int32_t s_profileSeTable[5] = { 1, 2, 3, 12, 13 };

/* 0x810566e4: play common SE with caller-specified volume */
void FriendLibPlayCommonSEWithVolume(int32_t index, float volume)
{
	if (index >= 0 && index < 5)
		paf::Framework::Instance()->PlayCommonSE(s_profileSeTable[index], volume, false);
}

} /* namespace npp2 */
