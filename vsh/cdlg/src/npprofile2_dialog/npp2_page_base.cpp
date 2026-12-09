/*
 * npp2_page_base.cpp: ProfileTaskBase & ProfilePageBase (0x8100dc9a..0x8100e348).
 * Kept in its own TU (matching Sony) so derived Profile*Page / ProfileContacts*Task
 * destructors call ProfilePageBase::~ProfilePageBase (D2 = 0x8100dde4) and
 * ProfileTaskBase::~ProfileTaskBase (D2 = 0x8100dcd6) out-of-line, while
 * ProfilePageBase::D0 (0x8100ddac) inlines D1 in the same TU.
 */
#include "npp2_common.h"

#include <common/transition.h>
#include <inputdevice/inputdevice.h>
#include <widget/core/event.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>

using namespace paf;

namespace npp2 {

namespace {

enum {
	kInputDeviceMaskAll = 127,
	kRcoPageGroupTop    = 0x594FD161u,
	kRcoPageGroupBody   = 0x02083F45u,
	kRcoPageGroupBottom = 0xD7EB6B34u
};

static int32_t s_transitionMode = 1;

} /* anonymous namespace */

/* 0x8100dc9a */
ProfileTaskBase::ProfileTaskBase()
	: m_finishCb(NULL),
	  m_result(0x7FFFFFFF),
	  m_closing(false)
{
}

/* 0x8100dcb4 / 0x8100dcc4 / 0x8100dcd6 */
ProfileTaskBase::~ProfileTaskBase()
{
}

/* 0x8100dce4 */
void ProfileTaskBase::Start(Callback1<int32_t> *finishCb)
{
	m_finishCb = finishCb;
}

/* 0x8100dce8 */
__attribute__((noinline)) void ProfileTaskBase::Finish()
{
	if (FriendLibIsTaskRunning()) {
		FriendLibCancelActiveTask();
		return;
	}
	CloseAllProfileOverlays();
	if (m_finishCb != NULL) {
		Callback1<int32_t> *cb = m_finishCb;
		int32_t res = m_result;
		m_finishCb = NULL;
		cb->Invoke(res);
		delete cb;
	}
}

/* 0x8100dd1a */
void ProfileTaskBase::Abort()
{
	m_result = -2;
	Finish();
}

/* 0x8100dd2c */
__attribute__((noinline)) void SetPageTransitionMode(int32_t mode)
{
	s_transitionMode = mode;
}

/* 0x8100dd38 */
ProfilePageBase::ProfilePageBase(const IDParam &pageId)
	: ProfileTaskBase(),
	  m_pageId(pageId),
	  m_page(NULL),
	  m_topGroup(NULL),
	  m_bodyGroup(NULL),
	  m_bottomGroup(NULL)
{
}

/* 0x8100dd78 / 0x8100ddac / 0x8100dde4 */
ProfilePageBase::~ProfilePageBase()
{
}

/* 0x8100de18 */
void ProfilePageBase::Start(Callback1<int32_t> *finishCb)
{
	ProfileTaskBase::Start(finishCb);
	EnterPage();
}

/* 0x8100de2a */
void ProfilePageBase::Finish()
{
	if (FriendLibHasPendingImages()) {
		FriendLibCancelAllImages(
			new MemberCallback0<ProfilePageBase>(
				this, &ProfilePageBase::OnCancelImagesDone));
	} else if (AppLaunchIsBusy()) {
		AppLaunchWaitOrInvoke(
			new AppLaunchMemberCallback<ProfilePageBase>(
				this, &ProfilePageBase::OnAppLaunchDone));
	} else {
		ProfileTaskBase::Finish();
	}
}

/* 0x8100deb6 */
void ProfilePageBase::Abort()
{
	if (m_result == 0x7FFFFFFF)
		ExitPage(-2);
	else
		m_result = -2;
}

/* 0x8100df94 */
void ProfilePageBase::EnterPage()
{
	m_page = OpenProfilePage(m_pageId, 2);
	m_topGroup = m_page->FindChild(IDParam(kRcoPageGroupTop), 0);
	m_bodyGroup = m_page->FindChild(IDParam(kRcoPageGroupBody), 0);
	m_bottomGroup = m_page->FindChild(IDParam(kRcoPageGroupBottom), 0);
	OnOpen();
	FriendLibClockRegister(
		new MemberClockListener<ProfilePageBase>(
			this, &ProfilePageBase::OnClockChanged));
	PlayEnterTransition();
}

/* 0x8100e272 */
void ProfilePageBase::ExitPage(int32_t result)
{
	m_result = result;
	m_closing = true;
	FriendLibCancelAllImages(NULL);
	FriendLibClockUnregister(this);
	inputdevice::Lock(kInputDeviceMaskAll);
	UpdateTransitionModeOnExit();
	PlayExitTransition();
}

/* 0x8100e29e */
__attribute__((noinline)) void ProfilePageBase::OnExitFinished()
{
	m_page->KillTimer(ui::Handler::CB_TIMEOUT);
	CloseProfilePage(m_pageId);
	m_page = NULL;
	m_topGroup = NULL;
	m_bodyGroup = NULL;
	m_bottomGroup = NULL;
	inputdevice::Unlock(kInputDeviceMaskAll);
	m_closing = false;
	Finish();
}

/* 0x8100e2d0 */
void ProfilePageBase::UpdateTransitionModeOnExit()
{
	int32_t mode = 0;
	if (m_result != -2) {
		mode = 2;
		if (m_result >= 0) {
			mode = 3;
			if (m_result == 2)
				mode = 4;
		}
	}
	s_transitionMode = mode;
}

/* 0x8100e300 */
void ProfilePageBase::OnHeaderButton(int32_t buttonId, void *userArg)
{
	(void)userArg;
	if (m_result != 0x7FFFFFFF)
		return;
	if (buttonId > 0) {
		if (buttonId <= 1)
			ExitPage(2);
	} else if (buttonId >= 0) {
		ExitPage(-1);
	}
}

/* 0x8100e332 */
void ProfilePageBase::OnClockChanged()
{
}

/* 0x8100ded6 */
__attribute__((noinline)) void ProfilePageBase::PlayEnterTransition()
{
	if (s_transitionMode <= 2) {
		if (s_transitionMode == 1) {
			ProfileBgShow();
			ProfileHeaderBarShow(1);
			ScePafCommon_6CF3A3C8(0.0f, m_page,
					      common::transition::Type_SlideFromBottom1,
					      false, false);
		}
		return;
	}
	if (s_transitionMode <= 3) {
		if (m_topGroup != NULL) {
			ScePafCommon_6CF3A3C8(0.0f, m_topGroup,
					      common::transition::Type_SlideFromTop1,
					      false, false);
		}
		if (m_bodyGroup != NULL) {
			ScePafCommon_6CF3A3C8(0.0f, m_bodyGroup,
					      common::transition::Type_3D_SlideFromFront,
					      false, false);
		}
		if (m_bottomGroup != NULL) {
			ScePafCommon_6CF3A3C8(0.0f, m_bottomGroup,
					      common::transition::Type_SlideFromBottom2,
					      false, false);
		}
	} else if (s_transitionMode <= 4) {
		if (m_topGroup != NULL) {
			ScePafCommon_6CF3A3C8(0.0f, m_topGroup,
					      common::transition::Type_SlideFromTop1,
					      false, false);
		}
		if (m_bodyGroup != NULL) {
			ScePafCommon_B48C9BDC(0.0f, m_bodyGroup,
					      common::transition::Type_3D_SlideToBack2,
					      false, false);
		}
		if (m_bottomGroup != NULL) {
			ScePafCommon_6CF3A3C8(0.0f, m_bottomGroup,
					      common::transition::Type_SlideFromBottom2,
					      false, false);
		}
	}
}

/* 0x8100e130 */
__attribute__((noinline)) void ProfilePageBase::PlayExitTransition()
{
	float waitTime = 0.0f;
	if (s_transitionMode <= 2) {
		if (s_transitionMode > 1) {
			ProfileBgHide();
			ProfileHeaderBarHide(2);
			waitTime = ScePafCommon_B48C9BDC(
				0.0f, m_page,
				common::transition::Type_SlideFromBottom1,
				false, false);
		}
	} else if (s_transitionMode <= 3) {
		if (m_topGroup != NULL) {
			ScePafCommon_B48C9BDC(0.0f, m_topGroup,
					      common::transition::Type_SlideFromTop1,
					      false, false);
		}
		if (m_bodyGroup != NULL) {
			waitTime = ScePafCommon_6CF3A3C8(
				0.0f, m_bodyGroup,
				common::transition::Type_3D_SlideToBack2,
				false, false);
		}
		if (m_bottomGroup != NULL) {
			ScePafCommon_B48C9BDC(0.0f, m_bottomGroup,
					      common::transition::Type_SlideFromBottom2,
					      false, false);
		}
	} else if (s_transitionMode <= 4) {
		if (m_topGroup != NULL) {
			ScePafCommon_B48C9BDC(0.0f, m_topGroup,
					      common::transition::Type_SlideFromTop1,
					      false, false);
		}
		if (m_bodyGroup != NULL) {
			waitTime = ScePafCommon_B48C9BDC(
				0.0f, m_bodyGroup,
				common::transition::Type_3D_SlideFromFront,
				false, false);
		}
		if (m_bottomGroup != NULL) {
			ScePafCommon_B48C9BDC(0.0f, m_bottomGroup,
					      common::transition::Type_SlideFromBottom2,
					      false, false);
		}
	}

	if (waitTime > 0.0f) {
		m_page->SetTimerListener(
			ui::Handler::CB_TIMEOUT, waitTime,
			new MemberEventListener<ProfilePageBase>(
				this, &ProfilePageBase::OnExitTimer, NULL));
	} else {
		OnExitFinished();
	}
}

/* 0x8100e2f6 */
void ProfilePageBase::OnExitTimer(int32_t type, ui::Handler *self, ui::Event *e, void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	OnExitFinished();
}

/* 0x8100e334 */
void ProfilePageBase::OnCancelImagesDone(void *arg)
{
	(void)arg;
	Finish();
}

/* 0x8100e33e */
void ProfilePageBase::OnAppLaunchDone(void *arg)
{
	(void)arg;
	Finish();
}

/* 0x81001b5e / 0x81001b9e: Out-of-line cross-TU dtor so Profile*Page::{D1,D0} stay 36B/40B */
ProfileHeader::~ProfileHeader()
{
	if (m_callback != NULL) {
		delete m_callback;
		m_callback = NULL;
	}
	if (g_activeHeader == this)
		g_activeHeader = NULL;
}

/* 0x8100a87a / 0x8100a896: Out-of-line cross-TU dtor so ProfileContacts*Task::{D1,D0} stay 44B/48B */
SubPluginHost::~SubPluginHost()
{
}

/* 0x8100d1d0 / 0x8100d208 */
ProfileSessionBase::ProfileSessionBase()
	: m_sessionId(),
	  m_sessionName(),
	  m_createTimestamp(0),
	  m_availablePlatforms(),
	  m_maxUser(0),
	  m_members()
{
}

/* 0x8100d240 / 0x8100d2f0 / 0x8100d300 */
ProfileSessionBase::~ProfileSessionBase()
{
}

/* 0x81011462 / 0x81011484 / 0x810114aa */
ProfileWebApiJob::~ProfileWebApiJob()
{
}

} /* namespace npp2 */

/* 0x81055312 / 0x81055378: Out-of-line in non-Xautoinlinesize=0 TU so D0 inlines D1 (102B) and D2 is 98B */
FriendUserProfile::~FriendUserProfile()
{
}

/* 0x81056b74 / 0x81056b9a: Out-of-line in non-Xautoinlinesize=0 TU so D0 inlines D1 (42B) and D2 is 38B */
FriendLibAsyncTask::~FriendLibAsyncTask()
{
	if (m_callback != NULL) {
		delete m_callback;
		m_callback = NULL;
	}
}
