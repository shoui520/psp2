/*
 * SceFriend (vs0:app/NPXS10006/eboot.bin): sign-in prompt page (0xD5933CFC)
 * and PSN signup page (page_signup, 0xBAFA34DF).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <np.h>
#include <appmgr.h>
#include <std/new>
#include <std/string>
#include <common/char_encoding.h>
#include <common/transition.h>
#include <widget/core/event.h>
#include <widget/core/widget.h>
#include "friend_internal.h"

extern "C" SceInt32 SceNpManager_B24FC028(SceInt32 *outVal);

using namespace paf;

namespace {

class FriendAppLaunchBaseTask : public FriendLibQueuedTask {
public:
	explicit FriendAppLaunchBaseTask(Callback1<int32_t> *callback)
		: FriendLibQueuedTask(NULL, callback, "SceFriendAppLaunch") {}
	virtual ~FriendAppLaunchBaseTask() {}
};

class FriendLaunchPsnRegJob : public FriendAppLaunchBaseTask {
public:
	explicit FriendLaunchPsnRegJob(Callback1<int32_t> *callback)
		: FriendAppLaunchBaseTask(callback) {}
	virtual ~FriendLaunchPsnRegJob() {}

	virtual int32_t Run()
	{
		return sceAppMgrLaunchAppByUri(0x60000, "psnreg:");
	}
};

enum {
	kRcoPageSignIn          = 0xD5933CFCu,
	kRcoBtnSignIn           = 0xC10E31E3u,
	kRcoPageSignup          = 0xBAFA34DFu,
	kRcoTextUserName        = 0x065D4D8Fu,
	kRcoBtnSignup           = 0x673C2B78u,
	kRcoTextMsg             = 0x19F34EE1u,
	kRcoStrChangeUsername   = 0xBE813654u
};

FriendSignInPage::FriendSignInPage()
	: FriendPageBase(IDParam("", kRcoPageSignIn)),
	  m_menuListener()
{
	m_watchSignOut = false;
}

void FriendSignInPage::OnCancelDone()
{
	SceNpServiceState state;
	if (sceNpGetServiceState(&state) >= 0 && state == SCE_NP_SERVICE_STATE_ONLINE)
		ClosePage(kFriendEventNone);
}

void FriendSignInPage::Finish(int32_t result)
{
	if (result == 0)
		ClosePage(kFriendEventNone);
}

void FriendSignInPage::OnSignInDecide(int32_t eventId, ui::Handler *handler,
				      ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userdata;
	FriendOpenNetCheckDialog(
		new FriendTaskCallback1<FriendSignInPage, int32_t>(this, reinterpret_cast<void (FriendSignInPage::*)(int32_t, void *)>(&FriendSignInPage::Finish)));
}

void FriendSignInPage::OnSetup()
{
	FriendMenuState state;
	state.showMenu = false;
	state.showOption = false;
	state.callback = new MemberCallback1<FriendSignInPage, int32_t>(
		this, reinterpret_cast<void (FriendSignInPage::*)(int32_t, void *)>(&FriendPageBase::OnMenuPressed));
	FriendMenuApplyState(&m_menuListener, &state);

	ui::Widget *btn = m_scene->FindChild(IDParam("", kRcoBtnSignIn), 0);
	btn->AddEventListener(
		0x10000008,
		new MemberEventListener<FriendSignInPage>(this, &FriendSignInPage::OnSignInDecide, NULL),
		false);
}

FriendSignupPage::FriendSignupPage()
	: FriendPageBase(IDParam("", kRcoPageSignup)),
	  m_menuListener()
{
	m_watchSignOut = false;
}

void FriendSignupPage::OnCancelDone()
{
	SceInt32 flag;
	if (SceNpManager_B24FC028(&flag) >= 0 && flag != 0)
		ClosePage(kFriendEventNone);
}

void FriendSignupPage::OnClosing()
{
	if (m_result == kFriendEventUserName)
		g_friendCloseReason = 1;
	else
		FriendPageBase::OnClosing();
}

void FriendSignupPage::OnMenuPressed(int32_t item)
{
	if (m_result != 0x7FFFFFFF)
		return;
	if (item == kFriendMenuOption) {
		PopupListOpenArg arg;
		arg.plugin = FriendGetPlugin();
		arg.anchorWidget = FriendMenuGetButton(kFriendMenuOption);
		arg.items.resize(1);
		arg.items[0].text = FriendGetString(IDParam("", kRcoStrChangeUsername));
		arg.callback = new MemberCallback1<FriendSignupPage, int32_t>(this, &FriendSignupPage::OnPopupSelect);
		FriendLibPopupOpen(arg);
	} else {
		FriendPageBase::OnMenuPressed(item);
	}
}

void FriendSignupPage::OnPopupSelect(int32_t index, void *)
{
	if (index >= 0)
		ClosePage(kFriendEventUserName);
}

void FriendSignupPage::OnSignupDone(int32_t result, void *)
{
	if (result < 0)
		FriendShowErrorDialog(result, NULL);
}

void FriendSignupPage::OnSignupDecide(int32_t eventId, ui::Handler *handler,
				      ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userdata;
	FriendLibStartTask(new FriendLaunchPsnRegJob(
		new FriendTaskCallback1<FriendSignupPage, int32_t>(this, &FriendSignupPage::OnSignupDone)));
}

void FriendSignupPage::OnMsgLayout(int32_t eventId, ui::Handler *handler,
				   ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)event;
	ui::Widget *signupBtn = static_cast<ui::Widget *>(userdata);
	handler->DeleteEventListener(0x00100004, NULL);
	signupBtn->Show(common::transition::Type_Reset, NULL, NULL, 0.0f);
}

void FriendSignupPage::OnSetup()
{
	FriendMenuState state;
	state.showMenu = false;
	state.showOption = true;
	state.callback = new FriendSelectHeaderCallback<FriendSignupPage>(
		this, reinterpret_cast<void (FriendSignupPage::*)(int32_t, void *)>(
			&FriendPageBase::OnMenuPressed));
	FriendMenuApplyState(&m_menuListener, &state);

	ui::Widget *userName = m_scene->FindChild(IDParam("", kRcoTextUserName), 0);
	wstring wideName;
	common::Utf8ToUtf16(g_pendingOnlineId, &wideName);
	userName->SetString(wideName);

	ui::Widget *signupBtn = m_scene->FindChild(IDParam("", kRcoBtnSignup), 0);
	signupBtn->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);

	ui::Widget *msg = m_scene->FindChild(IDParam("", kRcoTextMsg), 0);
	msg->AddEventListener(
		0x00100004,
		new MemberEventListener<FriendSignupPage>(this, &FriendSignupPage::OnMsgLayout, signupBtn),
		false);
	signupBtn->AddEventListener(
		0x10000008,
		new MemberEventListener<FriendSignupPage>(this, &FriendSignupPage::OnSignupDecide, NULL),
		false);
}

} // namespace
