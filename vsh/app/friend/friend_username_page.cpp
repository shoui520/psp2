/*
 * SceFriend (vs0:app/NPXS10006/eboot.bin): username edit page
 * (page_user_name, 0x2CA636C0, 0x810026f4..0x81003353) and registry
 * username save job (SceFriendReg, 0x8100ae4a..0x8100af3b).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/regmgr.h>
#include <np.h>
#include <std/new>
#include <std/string>
#include <std/string.h>
#include <widget/core/event.h>
#include <widget/core/widget.h>
#include <widget/w_box.h>
#include <widget/w_button_base.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>
#include "friend_internal.h"

extern "C" SceInt32 SceNpManager_B24FC028(SceInt32 *outVal);

using namespace paf;

namespace {

enum {
	kRcoPageUserName          = 0x2CA636C0u,
	kRcoScrollView            = 0xC8E58A1Fu,
	kRcoScrollBase            = 0x514BC8E5u,
	kRcoBtnOk                 = 0xCB4F8CA9u,
	kRcoBtnCancel             = 0x28BE1C5Cu,
	kRcoInputUserName         = 0x065D4D8Fu,
	kRcoTextDesc              = 0xDEB80331u,
	kRcoStrUserName           = 0x4A10CC39u,
	kRcoStrOnlineIdNoticeLen  = 0xE38ABDC6u,
	kRcoStrOnlineIdNoticeChar = 0xF95C5E43u,
	kRcoStrOnlineIdNoticeHead = 0x780F5C22u,
	kErrInvalidUsername       = (int32_t)0x81000002,
	kTimerBeginEditId         = 0x01000001
};

class FriendRegSetUsernameJob : public FriendRegBaseTask {
public:
	FriendRegSetUsernameJob(const char *username, Callback1<int32_t> *callback)
		: FriendRegBaseTask(callback),
		  m_username(username) {}
	virtual ~FriendRegSetUsernameJob() {}

	virtual int32_t Run()
	{
		return sceRegMgrSetKeyStr("/CONFIG/SYSTEM", "username", m_username, 17);
	}

	const char *m_username;
};

static void AppendNotice(wstring &out, const wchar_t *prefix, uint32_t id)
{
	out.append(prefix, sce_paf_wcslen(prefix));
	const wchar_t *s = FriendGetString(IDParam("", id));
	if (s != NULL)
		out.append(s, sce_paf_wcslen(s));
}

FriendUserNamePage::FriendUserNamePage()
	: FriendPageBase(IDParam("", kRcoPageUserName)),
	  m_menuListener(),
	  m_inputField(),
	  m_scrollView(NULL),
	  m_scrollBase(NULL),
	  m_okButton(NULL),
	  m_imeBox()
{
	m_watchSignOut = false;
}

void FriendUserNamePage::OnEditBegin(int32_t eventId, ui::Handler *handler,
				     ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userdata;
	math::v4 size(960.0f, 202.0f, 0.0f, 0.0f);
	m_scrollView->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL, NULL);
	ui::Box::LayoutVars vars = m_scrollBase->m_layout_vars;
	vars.min_size = math::v4(0.0f, 202.0f, 0.0f, 0.0f);
	vars.max_size = math::v4(0.0f, 202.0f, 0.0f, 0.0f);
	m_scrollBase->SetLayoutVars(vars);
}

void FriendUserNamePage::OnEditEnd(int32_t eventId, ui::Handler *handler,
				   ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userdata;
	math::v4 size(960.0f, 384.0f, 0.0f, 0.0f);
	m_scrollView->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL, NULL);
	ui::Box::LayoutVars vars = m_scrollBase->m_layout_vars;
	vars.min_size = math::v4(0.0f, 384.0f, 0.0f, 0.0f);
	vars.max_size = math::v4(0.0f, 384.0f, 0.0f, 0.0f);
	m_scrollBase->SetLayoutVars(vars);
}

void FriendUserNamePage::OnBeginEditTimer(int32_t eventId, ui::Handler *handler,
					  ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userdata;
	m_imeBox.BeginEdit();
}

void FriendUserNamePage::OnTextCommitted(const wchar_t *text, void *)
{
	m_inputField.SetWide(text);
	if (m_inputField.m_len != 0)
		m_okButton->Enable(false);
	else
		m_okButton->Disable(false);
}

void FriendUserNamePage::OnSaveDone(int32_t result, void *)
{
	if (result >= 0)
		ClosePage(kFriendEventNone);
	else
		FriendShowErrorDialog(result, NULL);
}

void FriendUserNamePage::OnOkDecide(int32_t eventId, ui::Handler *handler,
				    ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userdata;
	if (!m_inputField.Validate()) {
		FriendShowErrorDialog(kErrInvalidUsername, NULL);
		return;
	}
	string utf8;
	m_inputField.GetUtf8(utf8);
	if (sce_paf_strcmp(utf8.c_str(), g_pendingOnlineId) == 0) {
		ClosePage(kFriendEventNone);
		return;
	}
	sce_paf_strncpy(g_pendingOnlineId, utf8.c_str(), 16);
	Callback1<int32_t> *cb = new FriendTaskCallback1<FriendUserNamePage, int32_t>(
		this, &FriendUserNamePage::OnSaveDone);
	FriendLibStartTask(new FriendRegSetUsernameJob(g_pendingOnlineId, cb));
}

void FriendUserNamePage::OnCancelDecide(int32_t eventId, ui::Handler *handler,
					ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userdata;
	ClosePage(kFriendEventError);
}

void FriendUserNamePage::OnCancelDone()
{
	FriendCloseImeIfActive();
	SceInt32 flag;
	if (SceNpManager_B24FC028(&flag) >= 0 && flag != 0)
		ClosePage(kFriendEventUserName);
}

void FriendUserNamePage::OnClosing()
{
	if (m_result == 0)
		g_friendCloseReason = 1;
	else if (m_result == 2)
		g_friendCloseReason = 2;
	else
		FriendPageBase::OnClosing();
}

void FriendUserNamePage::ClosePage(int32_t result)
{
	m_scene->KillTimer(kTimerBeginEditId);
	ui::Widget *userName = m_scene->FindChild(IDParam("", kRcoInputUserName), 0);
	userName->DeleteEventListener(0x10000007, NULL);
	userName->DeleteEventListener(0x10000008, NULL);
	m_imeBox.Term();
	FriendPageBase::ClosePage(result);
}

void FriendUserNamePage::OnSetup()
{
	FriendMenuState state;
	state.showMenu = false;
	state.showOption = false;
	state.callback = new MemberCallback1<FriendUserNamePage, int32_t>(
		this, reinterpret_cast<void (FriendUserNamePage::*)(int32_t, void *)>(&FriendPageBase::OnMenuPressed));
	FriendMenuApplyState(&m_menuListener, &state);

	m_inputField.SetUtf8(g_pendingOnlineId);

	m_scrollView = m_scene->FindChild(IDParam("", kRcoScrollView), 0);
	m_scrollBase = static_cast<ui::Box *>(
		m_scrollView->FindChild(IDParam("", kRcoScrollBase), 0));
	m_okButton = static_cast<ui::ButtonBase *>(
		m_scene->FindChild(IDParam("", kRcoBtnOk), 0));
	ui::Widget *userName = m_scene->FindChild(IDParam("", kRcoInputUserName), 0);

	Callback1<const wchar_t *> *commitCb =
		new MemberCallback1<FriendUserNamePage, const wchar_t *>(
			this, &FriendUserNamePage::OnTextCommitted);
	m_imeBox.Init(userName, &m_inputField, commitCb, 0);

	const wchar_t *promptText = FriendGetString(IDParam("", kRcoStrUserName));
	wstring promptWide;
	if (promptText != NULL)
		promptWide.assign(promptText);
	ScePafWidget_3CA096AE(static_cast<ui::Text *>(userName), promptWide);
	ScePafWidget_DA5F91F8(
		static_cast<ui::TextBox *>(userName),
		static_cast<ui::ScrollView *>(m_scrollView));

	wstring notice;
	notice.assign(L"* ");
	AppendNotice(notice, L"", kRcoStrOnlineIdNoticeLen);
	AppendNotice(notice, L"\n* ", kRcoStrOnlineIdNoticeChar);
	AppendNotice(notice, L"\n* ", kRcoStrOnlineIdNoticeHead);

	ui::Widget *desc = m_scene->FindChild(IDParam("", kRcoTextDesc), 0);
	desc->SetString(notice);

	if (m_inputField.m_len != 0)
		m_okButton->Enable(true);
	else
		m_okButton->Disable(true);
	userName->AddEventListener(
		0x10000007,
		new MemberEventListener<FriendUserNamePage>(this, &FriendUserNamePage::OnEditBegin, NULL),
		false);
	userName->AddEventListener(
		0x10000008,
		new MemberEventListener<FriendUserNamePage>(this, &FriendUserNamePage::OnEditEnd, NULL),
		false);

	ui::Widget *cancelBtn = m_scene->FindChild(IDParam("", kRcoBtnCancel), 0);
	cancelBtn->AddEventListener(
		0x10000008,
		new MemberEventListener<FriendUserNamePage>(this, &FriendUserNamePage::OnCancelDecide, NULL),
		false);
	m_okButton->AddEventListener(
		0x10000008,
		new MemberEventListener<FriendUserNamePage>(this, &FriendUserNamePage::OnOkDecide, NULL),
		false);

	m_scene->SetTimerListener(
		kTimerBeginEditId, 500.0f,
		new MemberEventListener<FriendUserNamePage>(this, &FriendUserNamePage::OnBeginEditTimer, NULL));
}

} // namespace
