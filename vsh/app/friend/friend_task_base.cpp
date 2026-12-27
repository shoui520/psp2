/*
 * SceFriend (vs0:app/NPXS10006/eboot.bin): FriendTaskBase (NP service state
 * watcher + dialog teardown) and FriendPageBase (page open/close/transition
 * animations and menu switching).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <np.h>
#include <std/new>
#include <std/string>
#include <common/main_thread_call_list.h>
#include <widget/core/event.h>
#include <widget/core/widget.h>
#include <common/transition.h>
#include "friend_internal.h"

extern "C" {
void _ZN3paf11inputdevice4LockEj(uint32_t mask);
void _ZN3paf11inputdevice6UnlockEj(uint32_t mask);
}

using namespace paf;

int32_t g_friendCloseReason = 3;

namespace {

enum {
	kRcoHeader = 0x594FD161u /* header */,
	kRcoBody   = 0x02083F45u /* body */,
	kRcoFooter = 0xD7EB6B34u /* footer */,
	kTimerCloseId = 0x1000000
};

} // namespace

void FriendTaskBase::OnServiceStatePoll(void *userdata)
{
	FriendTaskBase *task = static_cast<FriendTaskBase *>(userdata);
	SceNpServiceState state;
	if (sceNpGetServiceState(&state) < 0)
		state = SCE_NP_SERVICE_STATE_SIGNED_OUT;
	if (state == SCE_NP_SERVICE_STATE_SIGNED_OUT) {
		common::MainThreadCallList::Unregister(OnServiceStatePoll, task);
		task->m_watchSignOut = false;
		task->OnSignedOut();
	}
}

/* ---------------- FriendTaskBase ---------------- */

FriendTaskBase::FriendTaskBase()
	: m_callback(NULL),
	  m_result(0x7FFFFFFF),
	  m_active(false),
	  m_watchSignOut(true)
{
}

FriendTaskBase::~FriendTaskBase()
{
}

void FriendTaskBase::Start(Callback1<int32_t> *callback)
{
	m_callback = callback;
	if (!m_watchSignOut)
		return;
	common::MainThreadCallList::Register(OnServiceStatePoll, this);
	SceNpServiceState state;
	if (sceNpGetServiceState(&state) < 0)
		state = SCE_NP_SERVICE_STATE_SIGNED_OUT;
	if (state == SCE_NP_SERVICE_STATE_SIGNED_OUT) {
		common::MainThreadCallList::Unregister(OnServiceStatePoll, this);
		m_watchSignOut = false;
		OnSignedOut();
	}
}

void FriendTaskBase::Cancel()
{
	if (m_watchSignOut) {
		common::MainThreadCallList::Unregister(OnServiceStatePoll, this);
		m_watchSignOut = false;
	}
	if (FriendLibIsTaskRunning()) {
		FriendLibCancelActiveTask();
		return;
	}
	if (FriendHasActiveNetCheck()) {
		FriendNetCheckAbort();
		return;
	}
	FriendDialogCloseActive();
	if (m_callback != NULL) {
		Callback1<int32_t> *cb = m_callback;
		m_callback = NULL;
		cb->Invoke(m_result);
		delete cb;
	}
}

void FriendTaskBase::OnIdle()
{
	m_result = -2;
	Cancel();
}

void FriendTaskBase::OnSignedOut()
{
	if (m_result == 0x7FFFFFFF)
		FriendOpenNetCheckDialog(new FriendTaskCallback1<FriendTaskBase, int32_t>(this, reinterpret_cast<void (FriendTaskBase::*)(int32_t, void *)>(&FriendTaskBase::Finish)));
}

void FriendTaskBase::OnCancelDone()
{
	if (m_result == 0x7FFFFFFF) {
		SceNpServiceState state;
		if (sceNpGetServiceState(&state) >= 0 && state == SCE_NP_SERVICE_STATE_SIGNED_IN) {
			if (m_watchSignOut) {
				common::MainThreadCallList::Unregister(OnServiceStatePoll, this);
				m_watchSignOut = false;
			}
			FriendOpenNetCheckDialog(new FriendTaskCallback1<FriendTaskBase, int32_t>(this, reinterpret_cast<void (FriendTaskBase::*)(int32_t, void *)>(&FriendTaskBase::Finish)));
		}
	}
}

void FriendTaskBase::Finish(int32_t result)
{
	if (result < 0) {
		m_result = 3;
		Cancel();
	}
}

/* ---------------- FriendPageBase ---------------- */

FriendPageBase::FriendPageBase(const IDParam &pageId)
	: FriendTaskBase(),
	  m_pageId(pageId),
	  m_scene(NULL),
	  m_header(NULL),
	  m_body(NULL),
	  m_footer(NULL)
{
}

FriendPageBase::~FriendPageBase()
{
}

void FriendPageBase::OnImagesCanceled(void *)
{
	FriendTaskBase::Cancel();
}

void FriendPageBase::OnCloseTimer(int32_t eventId, ui::Handler *handler,
				  ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userdata;
	ClosePageImmediate();
}

void FriendPageBase::PlayOpenAnim()
{
	if (g_friendCloseReason == 1) {
		if (m_header != NULL)
			ScePafCommon_6CF3A3C8(0.0f, m_header, static_cast<common::transition::Type>(6), false, false);
		if (m_body != NULL)
			ScePafCommon_6CF3A3C8(0.0f, m_body, static_cast<common::transition::Type>(22), false, false);
		if (m_footer != NULL)
			ScePafCommon_6CF3A3C8(0.0f, m_footer, static_cast<common::transition::Type>(8), false, false);
	} else if (g_friendCloseReason == 2) {
		if (m_header != NULL)
			ScePafCommon_6CF3A3C8(0.0f, m_header, static_cast<common::transition::Type>(6), false, false);
		if (m_body != NULL)
			ScePafCommon_B48C9BDC(0.0f, m_body, static_cast<common::transition::Type>(25), false, false);
		if (m_footer != NULL)
			ScePafCommon_6CF3A3C8(0.0f, m_footer, static_cast<common::transition::Type>(8), false, false);
	} else if (g_friendCloseReason == 3) {
		ScePafCommon_6CF3A3C8(0.0f, m_scene, static_cast<common::transition::Type>(0), false, false);
	}
}

void FriendPageBase::OpenPage()
{
	m_scene = FriendPageOpen(m_pageId, 2);
	m_header = m_scene->FindChild(IDParam("", kRcoHeader), 0);
	m_body = m_scene->FindChild(IDParam("", kRcoBody), 0);
	m_footer = m_scene->FindChild(IDParam("", kRcoFooter), 0);
	OnSetup();
	FriendLibClockRegister(new MemberClockListener<FriendPageBase>(
		this, reinterpret_cast<void (FriendPageBase::*)()>(&FriendTaskBase::OnCancelDone)));
	PlayOpenAnim();
}

void FriendPageBase::PlayCloseAnim()
{
	float delay = 0.0f;
	if (g_friendCloseReason == 1) {
		if (m_header != NULL)
			ScePafCommon_B48C9BDC(0.0f, m_header, static_cast<common::transition::Type>(6), false, false);
		if (m_body != NULL)
			delay = ScePafCommon_6CF3A3C8(0.0f, m_body, static_cast<common::transition::Type>(25), false, false);
		if (m_footer != NULL)
			ScePafCommon_B48C9BDC(0.0f, m_footer, static_cast<common::transition::Type>(8), false, false);
	} else if (g_friendCloseReason == 2) {
		if (m_header != NULL)
			ScePafCommon_B48C9BDC(0.0f, m_header, static_cast<common::transition::Type>(6), false, false);
		if (m_body != NULL)
			delay = ScePafCommon_B48C9BDC(0.0f, m_body, static_cast<common::transition::Type>(22), false, false);
		if (m_footer != NULL)
			ScePafCommon_B48C9BDC(0.0f, m_footer, static_cast<common::transition::Type>(8), false, false);
	}

	if (delay > 0.0f) {
		m_scene->SetTimerListener(
			kTimerCloseId, delay,
			new MemberEventListener<FriendPageBase>(this, &FriendPageBase::OnCloseTimer, NULL));
	} else {
		ClosePageImmediate();
	}
}

void FriendPageBase::ClosePage(int32_t result)
{
	m_result = result;
	m_active = true;
	FriendLibCancelAllImages(NULL);
	FriendLibClockUnregister(this);
	_ZN3paf11inputdevice4LockEj(0x7Fu);
	OnClosing();
	PlayCloseAnim();
}

void FriendPageBase::ClosePageImmediate()
{
	m_scene->KillTimer(kTimerCloseId);
	FriendPageClose(m_pageId);
	m_scene = NULL;
	m_header = NULL;
	m_body = NULL;
	m_footer = NULL;
	_ZN3paf11inputdevice6UnlockEj(0x7Fu);
	m_active = false;
	Cancel();
}

void FriendPageBase::OnOpenDone()
{
}

void FriendPageBase::OnClosing()
{
	g_friendCloseReason = (m_result < 0) ? 0 : 3;
}

void FriendPageBase::Start(Callback1<int32_t> *callback)
{
	FriendTaskBase::Start(callback);
	OpenPage();
}

void FriendPageBase::Cancel()
{
	if (FriendLibHasPendingImages()) {
		FriendLibCancelAllImages(new MemberCallback0<FriendPageBase>(this, &FriendPageBase::OnImagesCanceled));
		return;
	}
	FriendTaskBase::Cancel();
}

void FriendPageBase::OnIdle()
{
	if (m_result == 0x7FFFFFFF)
		ClosePage(-2);
	else
		m_result = -2;
}

void FriendPageBase::Finish(int32_t result)
{
	if (result < 0) {
		ClosePage(3);
		return;
	}
	m_watchSignOut = true;
	common::MainThreadCallList::Register(OnServiceStatePoll, this);
	OnOpenDone();
}

void FriendPageBase::OnMenuPressed(int32_t item)
{
	if (m_result != 0x7FFFFFFF)
		return;
	switch (item) {
	case kFriendMenuSearch:
		FriendMenuSelect(kFriendMenuSearch);
		ClosePage(kFriendEventSearch);
		break;
	case kFriendMenuFriends:
		FriendMenuSelect(kFriendMenuFriends);
		ClosePage(kFriendEventFriends);
		break;
	case kFriendMenuFriendReq:
		FriendMenuSelect(kFriendMenuFriendReq);
		ClosePage(kFriendEventFriendReq);
		break;
	case kFriendMenuBlock:
		FriendMenuSelect(kFriendMenuBlock);
		ClosePage(kFriendEventBlock);
		break;
	default:
		break;
	}
}
