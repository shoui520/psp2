#include "second_screen.h"
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <vsh/app/common/include/companion_util/companion_util.h>
#include <kernel/sysmem.h>
#include <kernel/processmgr.h>
#include <kernel/appmgr.h>
#include <net/net.h>
#include <netcheck_dialog.h>
#include <std/string.h>
#include <std/stdio.h>
#include <std/math.h>
#include <framework.h>
#include <common/main_thread_call_list.h>
#include <widget/w_busyindicator.h>
#include <widget/w_button.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>
#include <widget/core/environment.h>
#include <widget/core/animlistener.h>
#include <graphics/drawobj/plane_obj.h>

extern "C" {
int sceNpManagerGetCachedParam(void *param);
int sceAppMgrSetInfobarState(int visibility, int color, int transparency);
int sceAppMgrSetNetworkDisconnectionWarningDialogState(int state, int reserved);

typedef struct CompanionUtilDialogParam {
	SceUInt32 sdkVersion;
	SceCommonDialogParam commonParam;
	void *dialogData;
	SceUInt8 reserved[36];
} CompanionUtilDialogParam;

typedef struct CompanionUtilDialogInitArg {
	SceUInt32 size;
	SceUInt16 mode;
	SceUInt8 reserved[34];
} CompanionUtilDialogInitArg;

typedef struct CompanionUtilDialogResult {
	SceUInt16 result;
	SceUInt16 pad;
	SceUInt8 address[4];
	SceUInt8 reserved[36];
} CompanionUtilDialogResult;

typedef struct NetCheckDialogInitArg {
	SceUInt16 enabled[2];
	SceUInt16 useAgeRestriction;
	SceUInt16 cleared[2];
	SceUInt8 reserved[122];
} NetCheckDialogInitArg;

typedef struct RemoteOskDialogParam {
	SceUInt32 sdkVersion;
	const void *config;
	const SceWChar16 *title;
	SceCommonDialogParam commonParam;
	SceUInt8 reserved[32];
} RemoteOskDialogParam;

typedef struct RemoteOskDialogResult {
	SceInt32 result;
	SceInt32 dialogData[2];
	SceUInt8 reserved[28];
} RemoteOskDialogResult;

int SceCommonDialog_243D6A36(SceNetCheckDialogParam *param, NetCheckDialogInitArg *arg);
int SceCommonDialog_62B60B87(const CompanionUtilDialogParam *param,
			     const CompanionUtilDialogInitArg *arg);
int sceCompanionUtilDialogAbort(void);
int sceCompanionUtilDialogGetStatus(void);
int sceCompanionUtilDialogGetResult(CompanionUtilDialogResult *result);
int sceCompanionUtilDialogTerm(void);
int sceRemoteOSKDialogInit(const RemoteOskDialogParam *param);
int sceRemoteOSKDialogAbort(void);
int sceRemoteOSKDialogGetStatus(void);
int sceRemoteOSKDialogGetResult(RemoteOskDialogResult *result);
int sceRemoteOSKDialogTerm(void);
}

using paf::IDParam;
using paf::Plugin;
using paf::Timer;
using paf::Url;
using paf::string;
using paf::intrusive_ptr;
using paf::common::MainThreadCallList;
using paf::graph::PlaneObj;
using paf::graph::Surface;
using paf::math::v2;
using paf::math::v4;
using paf::ui::BusyIndicator;
using paf::ui::Button;
using paf::ui::Environment;
using paf::ui::Event;
using paf::ui::AnimListener;
using paf::ui::EventCBListener;
using paf::ui::HandlerCB;
using paf::ui::Handler;
using paf::ui::Plane;
using paf::ui::Text;
using paf::ui::TouchInfo;
using paf::ui::WebView;
using paf::ui::Widget;

TopMenuPage *g_topMenuPage;
static CompanionUtilDialogResult g_companionDialogResult;
static RemoteOskDialogParam g_remoteOskParam;
static SceWChar16 g_remoteOskTitle[2];
static RemoteOskDialogResult g_remoteOskResult;

static const uint32_t kRemoteOskConfig[6] = {
	0, 0, 2, 0, 0x330, 0
};

static const uint32_t kGuideWidgetIds[6] = {
	0xC78B300Du, 0x8ABB9ED7u, 0x586C24EAu,
	0x1A85EFEDu, 0x55EEB15Du, 0xAE142778u
};

/* ---------- Utility helpers ---------- */

static TouchInfo *GetFrontTouchInfo(uint32_t touchId)
{
	Environment *env = paf::Framework::Instance()->GetEnvironmentInstance();
	if (touchId >= 8)
		return NULL;
	TouchInfo *info = &env->m_touch_state[0][touchId];
	info->m_port = 0;
	info->m_id = touchId;
	return info;
}

__attribute__((noinline)) static void SendRemoteControlEvent(unsigned int event, uint64_t durationMs)
{
	switch (event) {
	case 1:
	case 2:
	case 3:
	case 4:
		break;
	default:
		break;
	}
	uint32_t val = (durationMs > 0xFFFFFFFFULL) ? 0xFFFFFFFFu : (uint32_t)durationMs;
	SceCompanionUtil_CC52810C((int)event, (int)val);
}

static string BuildWebAppUrl(const void *addr, uint16_t port)
{
	string url("http://");
	char ipBuf[16];
	char portBuf[64];

	sceNetInetNtop(SCE_NET_AF_INET, addr, ipBuf, sizeof(ipBuf));
	url.append(ipBuf);
	url.append(":");
	sce_paf_snprintf(portBuf, sizeof(portBuf), "%lld", (long long)port);
	url.append(string(portBuf));
	url.append("/");
	return url;
}

static void SetGuideWidgetsVisible(Widget *root, bool show, float duration)
{
	for (uint32_t i = 0; i < 6; ++i) {
		Widget *w = root->FindChild(IDParam("", kGuideWidgetIds[i]), 0);
		if (show) {
			if (duration > 0.0f)
				w->Show(0xff, new Timer(duration), NULL, 0.0f);
			else
				w->Show(0xff, NULL, NULL, 0.0f);
		} else {
			if (duration > 0.0f)
				w->Hide(0xff, new Timer(duration), NULL, 0.0f);
			else
				w->Hide(0xff, NULL, NULL, 0.0f);
		}
	}
}

static void OnAppErrorTextUpdate(int32_t, Handler *self, Event *, void *userdata)
{
	Widget *root = static_cast<Widget *>(userdata);
	Text *text = static_cast<Text *>(self);
	uint32_t lineCount = 0;

	if (text->GetLineCount(lineCount) == 0 && lineCount > 1) {
		Widget *icon = root->FindChild(IDParam("", 0xEFEEE5B5u), 0);
		if (icon != NULL) {
			v4 pos = icon->GetPos(0, NULL, v4(0.0f, 0.0f, 0.0f, 0.0f));
			pos.set_y(pos.extract_y() + 20.0f);
			icon->SetPos(pos);
		}
		v4 textPos = text->GetPos(0, NULL, v4(0.0f, 0.0f, 0.0f, 0.0f));
		textPos.set_y(textPos.extract_y() + 20.0f);
		text->SetPos(textPos);

		Widget *btn = root->FindChild(IDParam("", 0xA1E2570Du), 0);
		if (btn != NULL) {
			v4 btnPos = btn->GetPos(0, NULL, v4(0.0f, 0.0f, 0.0f, 0.0f));
			btnPos.set_y(btnPos.extract_y() - 20.0f);
			btn->SetPos(btnPos);
		}
	}

	Widget *icon = root->FindChild(IDParam("", 0xEFEEE5B5u), 0);
	if (icon != NULL)
		icon->Show(0xff, new Timer(150.0f), NULL, 0.0f);
	text->Show(0xff, new Timer(150.0f), NULL, 0.0f);
	Widget *btn = root->FindChild(IDParam("", 0xA1E2570Du), 0);
	if (btn != NULL)
		btn->Show(0xff, new Timer(150.0f), NULL, 0.0f);
}

static void OnGuideTextUpdate(int32_t, Handler *, Event *, void *userdata)
{
	Widget *root = static_cast<Widget *>(userdata);
	Text *guideText = NULL;
	Widget *w = root->FindChild(IDParam("", 0xC78B300Du), 0);
	if (w != NULL && w->IsInherit(Text::TypeName()))
		guideText = static_cast<Text *>(root->FindChild(IDParam("", 0xC78B300Du), 0));

	v2 bounds(0.0f, 0.0f);
	guideText->GetBounds(bounds);
	float leftX = -(bounds.extract_x() * 0.5f) - 48.0f;
	float rightX = (bounds.extract_x() * 0.5f) + 48.0f;

	Widget *leftArrow = root->FindChild(IDParam("", 0x1A85EFEDu), 0);
	v4 leftPos = leftArrow->GetPos(0, NULL, v4(0.0f, 0.0f, 0.0f, 0.0f));
	leftPos.set_x(leftX);
	leftArrow->SetPos(leftPos);

	Widget *rightArrow = root->FindChild(IDParam("", 0x55EEB15Du), 0);
	v4 rightPos = rightArrow->GetPos(0, NULL, v4(0.0f, 0.0f, 0.0f, 0.0f));
	rightPos.set_x(rightX);
	rightArrow->SetPos(rightPos);

	SetGuideWidgetsVisible(root, true, 100.0f);
}

/* ---------- Touch event callbacks for TopMenuPage ---------- */

static void OnButtonBackTouchDown(int32_t, Handler *self, Event *ev, void *userdata)
{
	TopMenuPage *page = static_cast<TopMenuPage *>(userdata);
	uint32_t touchId = (uint8_t)ev->m_data[0];
	TouchInfo *info = GetFrontTouchInfo(touchId);
	Widget *w = static_cast<Widget *>(self);
	v4 pos = w->GetPos(0, NULL, v4(0.0f, 0.0f, 0.0f, 0.0f));
	const v4 *size = w->GetSize(0);
	int x = (int)info->m_pos.extract_x();
	int y = (int)info->m_pos.extract_y();
	if (page->m_touchBtn.OnTouchDown(0xF4ED499Fu, x, y,
					 (int)(pos.extract_x() - 32.0f), (int)pos.extract_y(),
					 (int)size->extract_x(), (int)size->extract_y())) {
		page->m_touchBtn.m_touchId = touchId;
		page->m_touchBtn.m_lastX = x;
		page->m_touchBtn.m_lastY = y;
	}
}

static void OnButtonPsTouchDown(int32_t, Handler *self, Event *ev, void *userdata)
{
	TopMenuPage *page = static_cast<TopMenuPage *>(userdata);
	uint32_t touchId = (uint8_t)ev->m_data[0];
	TouchInfo *info = GetFrontTouchInfo(touchId);
	Widget *w = static_cast<Widget *>(self);
	v4 pos = w->GetPos(0, NULL, v4(0.0f, 0.0f, 0.0f, 0.0f));
	const v4 *size = w->GetSize(0);
	int x = (int)info->m_pos.extract_x();
	int y = (int)info->m_pos.extract_y();
	if (page->m_touchBtn.OnTouchDown(0x128F1A25u, x, y,
					 (int)(pos.extract_x() - 32.0f), (int)pos.extract_y(),
					 (int)size->extract_x(), (int)size->extract_y())) {
		page->m_touchBtn.m_touchId = touchId;
		page->m_touchBtn.m_lastX = x;
		page->m_touchBtn.m_lastY = y;
	}
}

static void OnButtonOptionsTouchDown(int32_t, Handler *self, Event *ev, void *userdata)
{
	TopMenuPage *page = static_cast<TopMenuPage *>(userdata);
	uint32_t touchId = (uint8_t)ev->m_data[0];
	TouchInfo *info = GetFrontTouchInfo(touchId);
	Widget *w = static_cast<Widget *>(self);
	v4 pos = w->GetPos(0, NULL, v4(0.0f, 0.0f, 0.0f, 0.0f));
	const v4 *size = w->GetSize(0);
	int x = (int)info->m_pos.extract_x();
	int y = (int)info->m_pos.extract_y();
	if (page->m_touchBtn.OnTouchDown(0xDA6CCB68u, x, y,
					 (int)(pos.extract_x() - 32.0f), (int)pos.extract_y(),
					 (int)size->extract_x(), (int)size->extract_y())) {
		page->m_touchBtn.m_touchId = touchId;
		page->m_touchBtn.m_lastX = x;
		page->m_touchBtn.m_lastY = y;
	}
}

static void OnButtonTouchMove(int32_t, Handler *, Event *ev, void *userdata)
{
	TopMenuPage *page = static_cast<TopMenuPage *>(userdata);
	uint32_t touchId = (uint8_t)ev->m_data[0];
	TouchInfo *info = GetFrontTouchInfo(touchId);
	int x = (int)info->m_pos.extract_x();
	int y = (int)info->m_pos.extract_y();
	if (page->m_touchBtn.m_touchId == (int32_t)touchId)
		page->m_touchBtn.OnTouchMove(x, y);
	page->m_touchBtn.m_lastX = x;
	page->m_touchBtn.m_lastY = y;
}

static void OnButtonTouchCancel(int32_t, Handler *, Event *ev, void *userdata)
{
	TopMenuPage *page = static_cast<TopMenuPage *>(userdata);
	uint32_t touchId = (uint8_t)ev->m_data[0];
	TouchInfo *info = GetFrontTouchInfo(touchId);
	int x = (int)info->m_pos.extract_x();
	int y = (int)info->m_pos.extract_y();
	if (page->m_touchBtn.m_touchId != (int32_t)touchId)
		page->m_touchBtn.OnTouchUp();
	page->m_touchBtn.m_lastX = x;
	page->m_touchBtn.m_lastY = y;
}

static void OnButtonTouchUp(int32_t, Handler *, Event *ev, void *userdata)
{
	TopMenuPage *page = static_cast<TopMenuPage *>(userdata);
	uint32_t touchId = (uint8_t)ev->m_data[0];
	TouchInfo *info = GetFrontTouchInfo(touchId);
	(void)info;
	if (page->m_touchBtn.m_touchId == (int32_t)touchId)
		page->m_touchBtn.OnTouchUp();
	page->m_touchBtn.m_buttonHash = 0;
	page->m_touchBtn.m_hitW = 0;
	page->m_touchBtn.m_hitH = 0;
	page->m_touchBtn.m_sent = 0;
	page->m_touchBtn.m_outOfBounds = 0;
	page->m_touchBtn.m_touchId = -1;
	page->m_touchBtn.m_lastX = -10000;
	page->m_touchBtn.m_lastY = -10000;
}

static void OnButtonTouchIn(int32_t, Handler *, Event *, void *) {}
static void OnButtonTouchOut(int32_t, Handler *, Event *, void *) {}

static void OnPadTouchDown(int32_t, Handler *, Event *ev, void *userdata)
{
	TopMenuPage *page = static_cast<TopMenuPage *>(userdata);
	uint32_t touchId = (uint8_t)ev->m_data[0];
	TouchInfo *info = GetFrontTouchInfo(touchId);
	int x = (int)info->m_pos.extract_x();
	int y = (int)info->m_pos.extract_y();
	if (page->m_touchPad.OnTouchDown(x, y)) {
		page->m_touchPad.m_touchId = touchId;
		page->m_touchPad.m_lastX = x;
		page->m_touchPad.m_lastY = y;
	}
}

static void OnPadTouchMove(int32_t, Handler *, Event *ev, void *userdata)
{
	TopMenuPage *page = static_cast<TopMenuPage *>(userdata);
	uint32_t touchId = (uint8_t)ev->m_data[0];
	TouchInfo *info = GetFrontTouchInfo(touchId);
	int x = (int)info->m_pos.extract_x();
	int y = (int)info->m_pos.extract_y();
	if (page->m_touchPad.m_touchId == (int32_t)touchId)
		page->m_touchPad.OnTouchMove(x, y);
	page->m_touchPad.m_lastX = x;
	page->m_touchPad.m_lastY = y;
}

static void OnPadTouchCancel(int32_t, Handler *, Event *ev, void *userdata)
{
	TopMenuPage *page = static_cast<TopMenuPage *>(userdata);
	uint32_t touchId = (uint8_t)ev->m_data[0];
	TouchInfo *info = GetFrontTouchInfo(touchId);
	int x = (int)info->m_pos.extract_x();
	int y = (int)info->m_pos.extract_y();
	if (page->m_touchPad.m_touchId != (int32_t)touchId)
		page->m_touchPad.OnTouchUp(page->m_touchPad.m_lastX, page->m_touchPad.m_lastY);
	page->m_touchPad.m_lastX = x;
	page->m_touchPad.m_lastY = y;
}

static void OnPadTouchUp(int32_t, Handler *, Event *ev, void *userdata)
{
	TopMenuPage *page = static_cast<TopMenuPage *>(userdata);
	uint32_t touchId = (uint8_t)ev->m_data[0];
	TouchInfo *info = GetFrontTouchInfo(touchId);
	if (page->m_touchPad.m_touchId == (int32_t)touchId)
		page->m_touchPad.OnTouchUp((int)info->m_pos.extract_x(), (int)info->m_pos.extract_y());
	page->m_touchPad.m_lastX = -10000;
	page->m_touchPad.m_touchId = -1;
	page->m_touchPad.m_lastY = -10000;
}

static void OnPadTouchIn(int32_t, Handler *, Event *, void *) {}
static void OnPadTouchOut(int32_t, Handler *, Event *, void *) {}

static void SetupControllerButton(Widget *parent, uint32_t buttonHash, TopMenuPage *page)
{
	Plane *plane = NULL;
	Widget *w = parent->FindChild(IDParam("", buttonHash), 0);
	if (w != NULL && w->IsInherit(Plane::TypeName()))
		plane = static_cast<Plane *>(parent->FindChild(IDParam("", buttonHash), 0));

	if ((plane->m_state & 0x400) == 0)
		plane->EnableFocusEvent(true);
	plane->m_state |= 0xFFF0;
	plane->SetGestureMask(plane->m_touch_gesture_mask | 0x10, true);

	HandlerCB downCb;
	if (buttonHash == 0xF4ED499Fu)
		downCb = OnButtonBackTouchDown;
	else if (buttonHash == 0xDA6CCB68u)
		downCb = OnButtonOptionsTouchDown;
	else
		downCb = OnButtonPsTouchDown;

	plane->AddEventListener(131085, new EventCBListener(downCb, page), false);
	plane->AddEventListener(131086, new EventCBListener(OnButtonTouchMove, page), false);
	plane->AddEventListener(131087, new EventCBListener(OnButtonTouchUp, page), false);
	plane->AddEventListener(131088, new EventCBListener(OnButtonTouchCancel, page), false);
	plane->AddEventListener(131089, new EventCBListener(OnButtonTouchIn, page), false);
	plane->AddEventListener(131090, new EventCBListener(OnButtonTouchOut, page), false);
	plane->EnableFocusEvent(false);
}

/* ---------- TouchPadController ---------- */

__attribute__((noinline)) Widget *TouchPadController::FindDirGlow(int dir)
{
	uint32_t hash = 0;
	if (dir == 1)
		hash = 0xE77C81DFu;
	else if (dir == 2)
		hash = 0x6C7C2CBEu;
	else if (dir == 3)
		hash = 0x12670459u;
	else if (dir == 4)
		hash = 0xC29F73CEu;
	return m_root->FindChild(IDParam("", hash), 0);
}

void TouchPadController::Init(Widget *root)
{
	m_activeDir = 0;
	m_padX = 0;
	m_padY = 0;
	m_padW = 0;
	m_padH = 0;
	m_touchId = -1;
	m_lastX = -10000;
	m_lastY = -10000;
	m_gestureState = 0;
	m_swipeDir = 0;
	m_startTimeMs = 0;
	m_elapsedMs = 0;
	m_anchorX = 0;
	m_anchorY = 0;
	m_root = root;

	for (int d = 1; d <= 4; ++d)
		FindDirGlow(d)->Hide(0xff, NULL, NULL, 0.0f);

	Widget *ring = m_root->FindChild(IDParam("", 0x655FFB51u), 0);
	ring->Hide(0xff, NULL, NULL, 0.0f);

	for (int i = 0; i < 4; ++i) {
		m_dirAnimDone[i][0] = 0;
		m_dirAnimDone[i][1] = 0;
	}
	m_longPressActive = 0;
	m_longPressAnimDone = 0;
	m_longPressReleasePending = 0;

	MainThreadCallList::Register(TouchPadController::OnMainThreadUpdate, this);
	SetGuideWidgetsVisible(root, false, 0.0f);

	Text *guideText = NULL;
	Widget *w = root->FindChild(IDParam("", 0xC78B300Du), 0);
	if (w != NULL && w->IsInherit(Text::TypeName()))
		guideText = static_cast<Text *>(root->FindChild(IDParam("", 0xC78B300Du), 0));
	guideText->AddEventListener(0x00100004u, new EventCBListener(OnGuideTextUpdate, root), true);
}

__attribute__((noinline)) void TouchPadController::Term()
{
	MainThreadCallList::Unregister(TouchPadController::OnMainThreadUpdate, this);
	m_root = NULL;
}

bool TouchPadController::OnTouchDown(int x, int y)
{
	m_gestureState = 1;
	m_swipeDir = 0;
	m_startTimeMs = sceKernelGetProcessTimeWide() / 1000;
	m_elapsedMs = 0;
	m_anchorX = x;
	m_anchorY = y;

	int dx = x - m_padX;
	int dy = y - m_padY;
	if (dx < -(m_padW / 2) || dx > m_padW / 2 || dy < -(m_padH / 2) || dy >= m_padH / 2) {
		m_lastX = -10000;
		m_touchId = -1;
		m_lastY = -10000;
		return false;
	}
	SendRemoteControlEvent(16, 0);
	return true;
}

void TouchPadController::SetDirection(int dir)
{
	if (m_activeDir == dir)
		return;
	if (m_activeDir != 0) {
		int idx = m_activeDir - 1;
		if (idx >= 0 && idx < 4)
			m_dirAnimDone[idx][1] = 1;
	}
	if (dir != 0) {
		Widget *w = FindDirGlow(dir);
		w->m_user_data[0] = this;
		w->m_user_data[1] = (void *)(intptr_t)(dir - 1);
		w->Show(0xff, new Timer(130.0f), TouchPadController::OnDirAnimFinish, 0.0f);
	}
	m_activeDir = dir;
}

void TouchPadController::ShowLongPressRing(int x, int y)
{
	Widget *ring = m_root->FindChild(IDParam("", 0x655FFB51u), 0);
	ring->Hide(0xff, NULL, NULL, 0.0f);
	v4 pos((float)x + 32.0f, (float)y - 31.0f, 0.0f, 0.0f);
	ring->SetPos(pos);
	ring->m_user_data[0] = this;
	ring->Show(0xff, new Timer(130.0f), TouchPadController::OnLongPressRingFinish, 0.0f);
	m_longPressActive = 1;
}

static int AngleToDirection(float angle)
{
	if (angle > -2.356194f) {
		if (angle > -0.785398f) {
			if (angle > 0.785398f)
				return (angle <= 2.356194f) ? 1 : 3;
			return 4;
		}
		return 2;
	}
	return 3;
}

static unsigned int DirectionToEvent(int dir)
{
	if (dir == 1)
		return 1;
	if (dir == 2)
		return 2;
	if (dir == 3)
		return 8;
	if (dir == 4)
		return 4;
	return 1;
}

void TouchPadController::OnTouchMove(int x, int y)
{
	if (m_touchId == -1)
		return;

	uint64_t now = sceKernelGetProcessTimeWide() / 1000;
	uint64_t elapsed = now - m_startTimeMs;
	m_elapsedMs = elapsed;

	if (m_gestureState == 1) {
		int dx = x - m_padX;
		int dy = y - m_padY;
		if (dx < -(m_padW / 2) || dx > m_padW / 2 || dy < -(m_padH / 2) || dy >= m_padH / 2) {
			SendRemoteControlEvent(512, m_elapsedMs);
			m_gestureState = 0;
			return;
		}
		int adx = x - m_anchorX;
		int ady = y - m_anchorY;
		int distSq = ady * ady + adx * adx;
		if (distSq <= 7502) {
			if (distSq <= 816) {
				if (elapsed >= 1000) {
					SendRemoteControlEvent(16, elapsed);
					m_gestureState = 0;
					ShowLongPressRing(x, y);
				}
			} else {
				SendRemoteControlEvent(512, elapsed);
				m_gestureState = 2;
			}
		} else {
			float angle = sce_paf_atan2f((float)ady, (float)adx);
			int dir = AngleToDirection(angle);
			m_startTimeMs = now;
			m_elapsedMs = 0;
			m_anchorX = x;
			m_anchorY = y;
			m_swipeDir = dir;
			SendRemoteControlEvent(DirectionToEvent(dir), 0);
			SetDirection(dir);
			m_gestureState = 2;
		}
	} else if (m_gestureState == 2) {
		int dx = x - m_padX;
		int dy = y - m_padY;
		if (dx < -(m_padW / 2) || dx > m_padW / 2 || dy < -(m_padH / 2) || dy >= m_padH / 2) {
			SendRemoteControlEvent(512, m_elapsedMs);
			m_gestureState = 0;
			return;
		}
		int adx = x - m_anchorX;
		int ady = y - m_anchorY;
		if (ady * ady + adx * adx > 7502) {
			float angle = sce_paf_atan2f((float)ady, (float)adx);
			int dir = AngleToDirection(angle);
			if (m_swipeDir != dir) {
				m_startTimeMs = now;
				m_elapsedMs = 0;
				m_swipeDir = dir;
			}
			m_anchorX = x;
			m_anchorY = y;
			SendRemoteControlEvent(DirectionToEvent(dir), 0);
			SetDirection(dir);
		} else if (elapsed >= 1000 && m_swipeDir != 0) {
			SendRemoteControlEvent(DirectionToEvent(m_swipeDir), elapsed);
			SetDirection(m_swipeDir);
			m_startTimeMs = now;
			m_elapsedMs = 0;
		}
	}
}

void TouchPadController::ShowTapRing(int x, int y)
{
	Widget *ring = m_root->FindChild(IDParam("", 0x655FFB51u), 0);
	ring->Hide(0xff, NULL, NULL, 0.0f);
	v4 pos((float)x + 32.0f, (float)y - 31.0f, 0.0f, 0.0f);
	ring->SetPos(pos);
	ring->Show(0xff, new Timer(130.0f), TouchPadController::OnTapRingFinish, 0.0f);
}

__attribute__((noinline)) void TouchPadController::OnTouchUp(int x, int y)
{
	if (m_touchId == -1)
		return;
	OnTouchMove(x, y);
	SendRemoteControlEvent(256, m_elapsedMs);
	SetDirection(0);
	if (m_gestureState == 1)
		ShowTapRing(x, y);
	if (m_longPressActive != 0) {
		m_longPressReleasePending = 1;
		m_longPressActive = 0;
	}
}

void TouchPadController::OnMainThreadUpdate(void *userdata)
{
	TouchPadController *self = static_cast<TouchPadController *>(userdata);
	for (int i = 0; i < 4; ++i) {
		if (self->m_dirAnimDone[i][0] != 0 && self->m_dirAnimDone[i][1] != 0) {
			self->m_dirAnimDone[i][0] = 0;
			self->m_dirAnimDone[i][1] = 0;
			Widget *w = self->FindDirGlow(i + 1);
			w->Hide(0xff, new Timer(450.0f), NULL, 0.0f);
		}
	}
	if (self->m_longPressAnimDone != 0 && self->m_longPressReleasePending != 0) {
		self->m_longPressAnimDone = 0;
		self->m_longPressReleasePending = 0;
		Widget *ring = self->m_root->FindChild(IDParam("", 0x655FFB51u), 0);
		ring->Hide(0xff, new Timer(750.0f), NULL, 0.0f);
	}
}

void TouchPadController::OnDirAnimFinish(Timer *, AnimListener *listener, void *, void *, void *)
{
	Widget *w = listener->m_widget;
	TouchPadController *self = static_cast<TouchPadController *>(w->m_user_data[0]);
	int idx = (int)(intptr_t)w->m_user_data[1];
	if (idx < 0 || idx >= 4)
		idx = 0;
	self->m_dirAnimDone[idx][0] = 1;
}

void TouchPadController::OnTapRingFinish(Timer *, AnimListener *listener, void *, void *, void *)
{
	Widget *w = listener->m_widget;
	w->Hide(0xff, new Timer(750.0f), NULL, 0.0f);
}

void TouchPadController::OnLongPressRingFinish(Timer *, AnimListener *listener, void *, void *, void *)
{
	Widget *w = listener->m_widget;
	TouchPadController *self = static_cast<TouchPadController *>(w->m_user_data[0]);
	self->m_longPressAnimDone = 1;
}

/* ---------- TouchButtonController ---------- */

__attribute__((noinline)) Widget *TouchButtonController::FindButtonGlow(uint32_t hash)
{
	if (hash == 0)
		hash = m_buttonHash;
	uint32_t glowHash = 0;
	if (hash == 0xF4ED499Fu)
		glowHash = 0xBA9EA389u;
	else if (hash == 0xDA6CCB68u)
		glowHash = 0xE454CA1Au;
	else if (hash == 0x128F1A25u)
		glowHash = 0x2A3A268Du;
	return m_root->FindChild(IDParam("", glowHash), 0);
}

void TouchButtonController::Init(Widget *root)
{
	m_outOfBounds = 0;
	m_sent = 0;
	m_buttonHash = 0;
	m_hitW = 0;
	m_hitH = 0;
	m_touchId = -1;
	m_lastX = -10000;
	m_lastY = -10000;
	m_startTimeMs = 0;
	m_elapsedMs = 0;
	m_root = root;

	FindButtonGlow(0xF4ED499Fu)->Hide(0xff, NULL, NULL, 0.0f);
	FindButtonGlow(0x128F1A25u)->Hide(0xff, NULL, NULL, 0.0f);
	FindButtonGlow(0xDA6CCB68u)->Hide(0xff, NULL, NULL, 0.0f);
}

__attribute__((noinline)) void TouchButtonController::SendButton()
{
	if (m_sent != 0)
		return;
	unsigned int ev;
	if (m_buttonHash == 0xF4ED499Fu)
		ev = 128;
	else if (m_buttonHash == 0xDA6CCB68u)
		ev = 64;
	else
		ev = 32;
	SendRemoteControlEvent(ev, m_elapsedMs);
	m_sent = 1;
}

bool TouchButtonController::OnTouchDown(uint32_t hash, int x, int y, int cx, int cy, int w, int h)
{
	m_startTimeMs = sceKernelGetProcessTimeWide() / 1000;
	m_centerX = cx;
	m_elapsedMs = 0;
	m_centerY = cy;

	int dx = x - cx;
	int dy = y - cy;
	int hw = (w + 20) / 2;
	int hh = (h + 20) / 2;
	if (dx < -hw || dx > hw || dy < -hh || dy >= hh) {
		m_buttonHash = 0;
		m_hitW = 0;
		m_hitH = 0;
		m_sent = 0;
		m_outOfBounds = 0;
		m_touchId = -1;
		m_lastX = -10000;
		m_lastY = -10000;
		return false;
	}

	m_hitW = w + 20;
	m_hitH = h + 20;
	m_buttonHash = hash;
	m_outOfBounds = 0;
	m_sent = 0;
	SendButton();
	m_sent = 0;
	FindButtonGlow(0)->Show(0xff, new Timer(50.0f), NULL, 0.0f);
	return true;
}

void TouchButtonController::OnTouchMove(int x, int y)
{
	if (m_touchId == -1)
		return;
	uint64_t elapsed = sceKernelGetProcessTimeWide() / 1000 - m_startTimeMs;
	m_elapsedMs = elapsed;
	int dx = x - m_centerX;
	int dy = y - m_centerY;
	if (dx < -(m_hitW / 2) || dx > m_hitW / 2 || dy < -(m_hitH / 2) || dy >= m_hitH / 2) {
		if (m_outOfBounds == 0) {
			SendRemoteControlEvent(512, elapsed);
			m_outOfBounds = 1;
		}
	} else if (elapsed >= 1000) {
		SendButton();
	}
}

void TouchButtonController::OnTouchUp()
{
	if (m_touchId == -1)
		return;
	m_elapsedMs = sceKernelGetProcessTimeWide() / 1000 - m_startTimeMs;
	SendRemoteControlEvent(256, m_elapsedMs);
	FindButtonGlow(0)->Hide(0xff, new Timer(50.0f), NULL, 0.0f);
}

/* ---------- SecondScreenPageBase & TopMenuPage ---------- */

void SecondScreenPageBase::OnInit(Widget *root)
{
	m_root = root;
}

WebView *TopMenuPage::FindWebView()
{
	Widget *w = m_root->FindChild(IDParam("", 0x00DC8323u), 0);
	if (w == NULL)
		return NULL;
	Widget *container = w->FindChild(IDParam("", 0xD9F75266u), 0);
	if (container == NULL)
		return NULL;
	Widget *child = container->FindChild(IDParam(string("TheWebView")), 0);
	if (child == NULL)
		return NULL;
	Widget *check = container->FindChild(IDParam(string("TheWebView")), 0);
	if (!check->IsInherit(WebView::TypeName()))
		return NULL;
	return static_cast<WebView *>(
		container->FindChild(IDParam(string("TheWebView")), 0));
}

WebView *TopMenuPage::GetWebView()
{
	if (g_topMenuPage != NULL)
		return g_topMenuPage->FindWebView();
	return NULL;
}

__attribute__((noinline)) void TopMenuPage::OnRetryButton(int32_t, Handler *, Event *, void *userdata)
{
	TopMenuPage *page = static_cast<TopMenuPage *>(userdata);
	page->m_webView.ClearLoaded();
	Widget *err = page->m_root->FindChild(IDParam("", 0xE862E676u), 0);
	err->DestroyWidget();
	Widget *bg = page->m_root->FindChild(IDParam("", 0x4461119Eu), 0);
	bg->Show(0xff, new Timer(150.0f), NULL, 500.0f);
}

void TopMenuPage::OnAppDialogClosed()
{
	if (g_topMenuPage != NULL)
		OnRetryButton(0, NULL, NULL, g_topMenuPage);
}

bool TopMenuPage::IsBusy()
{
	if (g_topMenuPage == NULL)
		return false;
	if (!IsDialogIdle())
		return true;
	if (g_topMenuPage->m_dialogState == 1)
		return true;
	return g_topMenuPage->m_subState == 12;
}

TopMenuPage::TopMenuPage(Plugin *plugin, const IDParam &pageId)
	: SecondScreenPageBase(plugin, pageId),
	  m_companionMemBlock(-1), m_subState(0), m_templateId(0),
	  m_connected(0), m_sysEvent(0), m_disconnected(0), m_companionState(0),
	  m_hasSecondScreen(0), m_hasWebApp(0),
	  m_webAppPort(0), m_webViewVisible(0), m_dialogState(0),
	  m_closing(false)
{
	g_topMenuPage = this;
}

TopMenuPage::~TopMenuPage()
{
	g_topMenuPage = NULL;
}

__attribute__((noinline)) void TopMenuPage::CloseCurrentTemplate()
{
	if (m_templateId != 0) {
		Widget *w = m_root->FindChild(IDParam("", m_templateId), 0);
		if (w != NULL)
			w->DestroyWidget();
		m_templateId = 0;
	}
}

void TopMenuPage::ShowBusyTemplate()
{
	CloseCurrentTemplate();
	Widget *base = m_root->FindChild(IDParam("", 0x00DC8323u), 0);
	Plugin::TemplateOpenParam param;
	m_plugin->TemplateOpen(base, IDParam("", 0xFD703349u), param);

	BusyIndicator *busy = NULL;
	Widget *w = base->FindChild(IDParam("", 0x1332D6FCu), 0);
	if (w != NULL && w->IsInherit(BusyIndicator::TypeName()))
		busy = static_cast<BusyIndicator *>(base->FindChild(IDParam("", 0x1332D6FCu), 0));
	busy->Start();
	m_templateId = 0x54670AB2u;
}

void TopMenuPage::StartCompanion()
{
	void *base = NULL;
	m_companionMemBlock = sceKernelAllocMemBlock("SceCompanionUtilTestHeap",
						     SCE_KERNEL_MEMBLOCK_TYPE_USER_RW,
						     0x80000, NULL);
	sceKernelGetMemBlockBase(m_companionMemBlock, &base);

	CompanionUtilInitParam initParam;
	sce_paf_memset(&initParam, 0, sizeof(initParam));
	initParam.workMemory = base;
	initParam.workMemorySize = 0x80000;
	initParam.threadPriority = 0x10000100;
	initParam.threadStackSize = 0x4000;
	initParam.threadCpuAffinityMask = 0;
	initParam.systemCallback = TopMenuPage::OnCompanionSystemCallback;

	if (sceCompanionUtilInit(&initParam) == 0)
		sceCompanionUtilSetCallbackHandlerInternal(TopMenuPage::OnCompanionCallback, 0);

	uint8_t npParam[0xA4];
	sce_paf_memset(npParam, 0, sizeof(npParam));
	if (sceNpManagerGetCachedParam(npParam) != 0 || npParam[0] == 0) {
		SceNetCheckDialogParam netParam;
		sceNetCheckDialogParamInit(&netParam);
		NetCheckDialogInitArg netArg;
		sceClibMemset(&netArg, 0, sizeof(netArg));
		netArg.enabled[0] = 1;
		netArg.enabled[1] = 1;
		netParam.mode = SCE_NETCHECK_DIALOG_MODE_PSN;
		if (SceCommonDialog_243D6A36(&netParam, &netArg) == 0) {
			m_subState = 1;
			return;
		}
	}

	if (g_secondScreen->m_peer.port != 0) {
		CompanionUtilTarget target;
		sce_paf_memset(&target, 0, sizeof(target));
		sce_paf_memcpy(&target.address, g_secondScreen->m_peer.address, 4);
		target.port = g_secondScreen->m_peer.port;
		SceCompanionUtil_C93BB8F0(&target);
		ShowBusyTemplate();
		m_subState = 3;
	} else {
		CompanionUtilDialogParam dlgParam;
		sceClibMemset(&dlgParam, 0, sizeof(dlgParam));
		dlgParam.commonParam.magic = SCE_COMMON_DIALOG_MAGIC_NUMBER;
		dlgParam.sdkVersion = 0xFFFFFFFFu;
		uint32_t data[11];
		data[0] = 1;
		data[1] = 0;
		data[2] = 0;
		dlgParam.dialogData = data;
		CompanionUtilDialogInitArg dlgArg;
		sceClibMemset(&dlgArg, 0, sizeof(dlgArg));
		dlgArg.size = sizeof(dlgParam);
		dlgArg.mode = 1;
		SceCommonDialog_62B60B87(&dlgParam, &dlgArg);
		m_subState = 2;
	}
}

void TopMenuPage::OnInit(Widget *root)
{
	SecondScreenPageBase::OnInit(root);
	Widget *bg = root->FindChild(IDParam("", 0x38869A05u), 0);
	bg->SetMetaAlpha(1.0f, new Timer(200.0f), 0x10003, 0.0f, NULL);
	g_pageManager->RegisterPage(m_pageId.GetIDHash(), this);
	StartCompanion();
}

void TopMenuPage::RestoreInfobarAndFadeOut()
{
	sceAppMgrSetNetworkDisconnectionWarningDialogState(0, 0);
	sceAppMgrSetInfobarState(SCE_APPMGR_INFOBAR_VISIBILITY_VISIBLE,
				 SCE_APPMGR_INFOBAR_COLOR_BLACK,
				 SCE_APPMGR_INFOBAR_TRANSPARENCY_OPAQUE);
	Widget *bg = m_root->FindChild(IDParam("", 0x38869A05u), 0);
	bg->SetMetaAlpha(0.0f, new Timer(200.0f), 0x10003, 0.0f, NULL);
}

void TopMenuPage::CloseControllerOverlay(bool keepSending)
{
	m_touchBtn.m_root = NULL;
	m_touchPad.Term();

	Widget *base = m_root->FindChild(IDParam("", 0xF5163BB4u), 0);
	Widget *overlay = base->FindChild(IDParam("", 0xF177C74Eu), 0);
	if (overlay != NULL)
		overlay->DestroyWidget();

	Button *btn = NULL;
	Widget *w = m_root->FindChild(IDParam("", 0x9821D278u), 0);
	if (w != NULL && w->IsInherit(Button::TypeName()))
		btn = static_cast<Button *>(m_root->FindChild(IDParam("", 0x9821D278u), 0));

	intrusive_ptr<Surface> tex = m_plugin->GetTexture(IDParam("", 0x460C6F4Du));
	btn->SetTexture(tex);

	if (!keepSending)
		SendRemoteControlEvent(0x800u, 0);

	WebView *view = FindWebView();
	if (view != NULL)
		view->EnableFocusEvent(true);

	m_dialogState = 0;
}

void TopMenuPage::HideWebView()
{
	WebView *view = FindWebView();
	if (view != NULL) {
		view->m_listener = NULL;
		m_webView.StopLoading();
		view->Hide(0xff, new Timer(150.0f), NULL, 0.0f);
	}
}

void TopMenuPage::ShowWebView()
{
	WebView *view = FindWebView();
	if (view == NULL)
		return;

	string urlStr = BuildWebAppUrl(g_secondScreen->m_peer.address, (uint16_t)m_webAppPort);
	Url url(urlStr);
	m_webView.SetBaseUrl(url);
	view->m_listener = &m_webView;

	if (m_webView.IsOtherAppRunning()) {
		m_webView.SetLoaded();
	} else {
		view->Show(0xff, new Timer(150.0f), NULL, 0.0f);
		view->LoadUrl(url);
		m_webView.StartLoadPoll();
	}
}

void TopMenuPage::ShowAppErrorTemplate()
{
	Widget *bg = m_root->FindChild(IDParam("", 0x4461119Eu), 0);
	bg->Hide(0xff, NULL, NULL, 0.0f);

	Widget *container = m_root->FindChild(IDParam("", 0x854B10BDu), 0);
	Plugin::TemplateOpenParam param;
	m_plugin->TemplateOpen(container, IDParam("", 0x40DDCDEDu), param);

	Widget *text = m_root->FindChild(IDParam("", 0x775B36AEu), 0);
	Widget *icon = m_root->FindChild(IDParam("", 0xEFEEE5B5u), 0);
	if (icon != NULL)
		icon->Hide(0xff, NULL, NULL, 0.0f);
	text->Hide(0xff, NULL, NULL, 0.0f);

	Widget *btnWidget = m_root->FindChild(IDParam("", 0xA1E2570Du), 0);
	if (btnWidget != NULL)
		btnWidget->Hide(0xff, NULL, NULL, 0.0f);

	Button *btn = NULL;
	Widget *w = m_root->FindChild(IDParam("", 0xA1E2570Du), 0);
	if (w != NULL && w->IsInherit(Button::TypeName()))
		btn = static_cast<Button *>(m_root->FindChild(IDParam("", 0xA1E2570Du), 0));
	btn->AddEventListener(0x10000008u, new EventCBListener(TopMenuPage::OnRetryButton, this), true);

	if (m_webView.IsOtherAppRunning() &&
	    !m_webView.ShowAppLaunchDialog(-3, 0x526227F6u)) {
		m_webView.QuitOtherApp();
		m_webView.ShowWaitDialog();
	}

	if (IsDialogIdle())
		text->AddEventListener(0x00100004u, new EventCBListener(OnAppErrorTextUpdate, m_root), true);
}

void TopMenuPage::UpdateWebViewState()
{
	if (m_webView.IsLoaded()) {
		if (m_webViewVisible != 0) {
			m_webViewVisible = 0;
			HideWebView();
			ShowAppErrorTemplate();
		} else {
			if (m_root->FindChild(IDParam("", 0xE862E676u), 0) == NULL)
				m_webView.ClearLoaded();
		}
	} else if (m_hasWebApp != 0 && m_webViewVisible == 0) {
		ShowWebView();
		m_webViewVisible = 1;
	} else if (m_hasWebApp == 0 && m_webViewVisible != 0) {
		m_webViewVisible = 0;
		HideWebView();
	}
}

void TopMenuPage::OpenControllerOverlay()
{
	m_dialogState = 1;
	WebView *view = FindWebView();
	if (view != NULL)
		view->EnableFocusEvent(false);

	SendRemoteControlEvent(0x400u, 0);

	Button *btn = NULL;
	Widget *w = m_root->FindChild(IDParam("", 0x9821D278u), 0);
	if (w != NULL && w->IsInherit(Button::TypeName()))
		btn = static_cast<Button *>(m_root->FindChild(IDParam("", 0x9821D278u), 0));

	intrusive_ptr<Surface> tex = m_plugin->GetTexture(IDParam("", 0xDEEE1E9Bu));
	btn->SetTexture(tex);
	btn->Enable(false);

	Widget *base = m_root->FindChild(IDParam("", 0xF5163BB4u), 0);
	Plugin::TemplateOpenParam param;
	m_plugin->TemplateOpen(base, IDParam("", 0x2AFF3A93u), param);

	m_touchPad.Init(base);
	m_touchBtn.Init(base);

	Plane *bgPlane = NULL;
	Widget *bw = base->FindChild(IDParam("", 0xF177C74Eu), 0);
	if (bw != NULL && bw->IsInherit(Plane::TypeName()))
		bgPlane = static_cast<Plane *>(base->FindChild(IDParam("", 0xF177C74Eu), 0));

	const v4 *bgSize = bgPlane->GetSize(0);
	intrusive_ptr<Surface> bgTex;
	bgPlane->GetTexture(bgTex, 0, 0);
	float texW = (float)bgTex->GetWidth();
	float texH = (float)bgTex->GetHeight();

	PlaneObj *planeObj = NULL;
	if (bgPlane->GetDrawObj(0) != NULL && bgPlane->GetDrawObj(0)->IsInherit(PlaneObj::DrawObjType()))
		planeObj = static_cast<PlaneObj *>(bgPlane->GetDrawObj(0));

	v4 region(0.0f, 0.0f, bgSize->extract_x() / texW, bgSize->extract_y() / texH);
	planeObj->SetTexRegion(region);
	planeObj->SetWrapS((paf::graph::TextureWrap)1, 0);
	planeObj->SetWrapT((paf::graph::TextureWrap)1, 0);

	SetupControllerButton(base, 0xF4ED499Fu, this);
	SetupControllerButton(base, 0x128F1A25u, this);
	SetupControllerButton(base, 0xDA6CCB68u, this);

	Plane *padPlane = NULL;
	Widget *pw = base->FindChild(IDParam("", 0x9B17E2CCu), 0);
	if (pw != NULL && pw->IsInherit(Plane::TypeName()))
		padPlane = static_cast<Plane *>(base->FindChild(IDParam("", 0x9B17E2CCu), 0));

	v4 padPos = padPlane->GetPos(0, NULL, v4(0.0f, 0.0f, 0.0f, 0.0f));
	m_touchPad.m_padX = (int)(padPos.extract_x() - 32.0f);
	padPos = padPlane->GetPos(0, NULL, v4(0.0f, 0.0f, 0.0f, 0.0f));
	m_touchPad.m_padY = (int)padPos.extract_y();
	m_touchPad.m_padW = (int)padPlane->GetSize(0)->extract_x();
	m_touchPad.m_padH = (int)padPlane->GetSize(0)->extract_y();

	if ((padPlane->m_state & 0x400) == 0)
		padPlane->EnableFocusEvent(true);
	padPlane->m_state |= 0xFFF0;
	padPlane->SetGestureMask(padPlane->m_touch_gesture_mask | 0x10, true);

	padPlane->AddEventListener(131085, new EventCBListener(OnPadTouchDown, this), false);
	padPlane->AddEventListener(131086, new EventCBListener(OnPadTouchMove, this), false);
	padPlane->AddEventListener(131087, new EventCBListener(OnPadTouchUp, this), false);
	padPlane->AddEventListener(131088, new EventCBListener(OnPadTouchCancel, this), false);
	padPlane->AddEventListener(131089, new EventCBListener(OnPadTouchIn, this), false);
	padPlane->AddEventListener(131090, new EventCBListener(OnPadTouchOut, this), false);
	padPlane->EnableFocusEvent(false);
}

void TopMenuPage::SetupMainScreen()
{
	sceAppMgrSetInfobarState(SCE_APPMGR_INFOBAR_VISIBILITY_INVISIBLE,
				 SCE_APPMGR_INFOBAR_COLOR_BLACK,
				 SCE_APPMGR_INFOBAR_TRANSPARENCY_OPAQUE);
	sceAppMgrSetNetworkDisconnectionWarningDialogState(1, 0);
	CloseCurrentTemplate();

	Widget *base = m_root->FindChild(IDParam("", 0x00DC8323u), 0);
	Plugin::TemplateOpenParam param;
	m_plugin->TemplateOpen(base, IDParam("", 0x7E35C203u), param);

	Widget *webContainer = base->FindChild(IDParam("", 0xD9F75266u), 0);
	WebView *view = new WebView(webContainer, NULL);
	view->Hide(0xff, NULL, NULL, 0.0f);
	view->SetName(string("TheWebView"));
	view->SetSize(v4(896.0f, 544.0f, 0.0f, 0.0f), 0, 0x10004, 0.0f, NULL);
	view->SetPos(v4(-32.0f, 0.0f, 0.0f, 0.0f), 0, 0x10000, 0.0f, NULL);
	view->m_surfacePool = g_secondScreen->GetSurfacePool();

	Widget *oskBtn = base->FindChild(IDParam("", 0xDD9ABF21u), 0);
	oskBtn->AddEventListener(0x10000008u, new EventCBListener(TopMenuPage::OnToolbarButton, this), false);

	Button *ctrlBtn = NULL;
	Widget *cw = base->FindChild(IDParam("", 0x9821D278u), 0);
	if (cw != NULL && cw->IsInherit(Button::TypeName()))
		ctrlBtn = static_cast<Button *>(base->FindChild(IDParam("", 0x9821D278u), 0));
	ctrlBtn->AddEventListener(0x10000008u, new EventCBListener(TopMenuPage::OnToolbarButton, this), false);

	Button *closeBtn = NULL;
	Widget *xw = base->FindChild(IDParam("", 0xEABE2138u), 0);
	if (xw != NULL && xw->IsInherit(Button::TypeName()))
		closeBtn = static_cast<Button *>(base->FindChild(IDParam("", 0xEABE2138u), 0));
	closeBtn->AddEventListener(0x10000008u, new EventCBListener(TopMenuPage::OnToolbarButton, this), false);

	m_templateId = 0xB36ED507u;
	m_subState = 5;
	m_dialogState = 0;

	Widget *panel = m_root->FindChild(IDParam("", 0x26E62595u), 0);
	panel->Hide(0xff, NULL, NULL, 0.0f);
	panel->Show(0xff, new Timer(150.0f), NULL, 150.0f);

	if (m_hasWebApp != 0 || m_hasSecondScreen != 0)
		UpdateWebViewState();
	else
		OpenControllerOverlay();
}

__attribute__((noinline)) void TopMenuPage::UpdateCompanionDialog()
{
	if (g_secondScreen->IsAbortRequested())
		sceCompanionUtilDialogAbort();

	int status = sceCompanionUtilDialogGetStatus();
	if (status == 2) {
		sceCompanionUtilDialogGetResult(&g_companionDialogResult);
		g_secondScreen->SetAddress(g_companionDialogResult.address, 0);
		sceCompanionUtilDialogTerm();
	} else if (status == 0) {
		if (g_companionDialogResult.result > 0x8000u &&
		    g_companionDialogResult.result <= 0x8007u) {
			m_subState = 7;
		} else if (g_companionDialogResult.result == 2) {
			m_subState = 3;
		}
	}
}

void TopMenuPage::UpdateNetCheckDialog()
{
	if (g_secondScreen->IsAbortRequested())
		sceNetCheckDialogAbort();

	SceCommonDialogStatus status = sceNetCheckDialogGetStatus();
	if (status == SCE_COMMON_DIALOG_STATUS_FINISHED) {
		SceNetCheckDialogResult result;
		SceInt32 ret = sceNetCheckDialogGetResult(&result);
		sceNetCheckDialogTerm();
		if (ret != 0 || result.result != 0) {
			m_subState = 7;
		} else if (g_secondScreen->m_peer.port != 0) {
			CompanionUtilTarget target;
			sce_paf_memset(&target, 0, sizeof(target));
			sce_paf_memcpy(&target.address, g_secondScreen->m_peer.address, 4);
			target.port = g_secondScreen->m_peer.port;
			SceCompanionUtil_C93BB8F0(&target);
			ShowBusyTemplate();
			m_subState = 3;
		} else {
			CompanionUtilDialogParam dlgParam;
			sceClibMemset(&dlgParam, 0, sizeof(dlgParam));
			dlgParam.commonParam.magic = SCE_COMMON_DIALOG_MAGIC_NUMBER;
			dlgParam.sdkVersion = 0xFFFFFFFFu;
			uint32_t data[11];
			data[0] = 1;
			data[1] = 0;
			data[2] = 0;
			dlgParam.dialogData = data;
			CompanionUtilDialogInitArg dlgArg;
			sceClibMemset(&dlgArg, 0, sizeof(dlgArg));
			dlgArg.size = sizeof(dlgParam);
			dlgArg.mode = 1;
			SceCommonDialog_62B60B87(&dlgParam, &dlgArg);
			m_subState = 2;
		}
	} else if (status == SCE_COMMON_DIALOG_STATUS_NONE) {
		sceNetCheckDialogAbort();
	}
}

void TopMenuPage::OnUpdate()
{
	switch (m_subState) {
	case 1:
		UpdateNetCheckDialog();
		break;
	case 2:
		UpdateCompanionDialog();
		break;
	case 3:
		if (m_companionState == 7) {
			m_subState = 4;
		} else if (m_companionState == 8) {
			OpenCommonDialogById(m_plugin, 0xB52CBCF5u, &SceCommonGuiDialog_AF75CA6D);
			m_subState = 7;
		}
		break;
	case 4:
		SetupMainScreen();
		break;
	case 5:
		if (m_dialogState == 0) {
			if (g_secondScreen->IsAbortRequested()) {
				m_disconnected = 1;
				m_subState = 6;
			} else if (m_disconnected != 0) {
				m_subState = 6;
			} else {
				UpdateWebViewState();
			}
		} else if (m_dialogState == 1) {
			if (g_secondScreen->IsAbortRequested()) {
				m_disconnected = 1;
				m_subState = 6;
			} else if (m_disconnected != 0) {
				m_subState = 6;
			}
		} else {
			m_disconnected = 1;
			m_subState = 7;
		}
		break;
	case 6:
		if (m_webViewVisible != 0) {
			m_webViewVisible = 0;
			HideWebView();
		}
		if (!m_webView.IsBusy()) {
			OpenCommonDialogById(m_plugin, 0xDC11191Du, &SceCommonGuiDialog_AF75CA6D);
			m_subState = 7;
		}
		break;
	case 7: {
		Widget *panel = m_root->FindChild(IDParam("", 0x26E62595u), 0);
		if (panel != NULL && panel->m_show_alpha >= 0.02f)
			panel->Hide(0xff, NULL, NULL, 0.0f);
		if (m_webViewVisible != 0) {
			m_webViewVisible = 0;
			HideWebView();
		}
		WebView *view = FindWebView();
		if (view != NULL && view->m_show_alpha >= 0.02f)
			break;
		if (m_dialogState == 1)
			CloseControllerOverlay(sceRemoteOSKDialogGetStatus() != 0);
		int oskStatus = sceRemoteOSKDialogGetStatus();
		if (oskStatus != 0) {
			if (oskStatus != 1) {
				sce_paf_memset(&g_remoteOskResult, 0, sizeof(g_remoteOskResult));
				sceRemoteOSKDialogGetResult(&g_remoteOskResult);
				sceRemoteOSKDialogTerm();
				OpenCommonDialogById(m_plugin, 0xDC11191Du, &SceCommonGuiDialog_AF75CA6D);
			}
		} else {
			if (!IsDialogIdle()) {
				if (!IsDialogOpen())
					break;
				ClearDialogState();
			}
			EnqueueKillWebCoreJob(TopMenuPage::OnKillWebCoreFinished, this);
			sceCompanionUtilStop();
			ShowBusyTemplate();
			m_subState = 9;
		}
		break;
	}
	case 8:
		if (IsDialogIdle()) {
			m_subState = 7;
		} else if (IsDialogOpen()) {
			int st = GetDialogStatus();
			ClearDialogState();
			if (st == 3)
				m_subState = 5;
			else
				m_subState = 7;
		} else {
			if (g_secondScreen->IsAbortRequested()) {
				m_disconnected = 1;
				CloseCommonDialog();
				m_subState = 6;
			} else if (m_disconnected != 0) {
				CloseCommonDialog();
				m_subState = 6;
			}
		}
		break;
	case 9: {
		SceUInt16 status = 0;
		if (m_closing && (SceCompanionUtil_7AB433EC(&status) < 0 || status == 2)) {
			CloseCurrentTemplate();
			sceCompanionUtilSetCallbackHandlerInternal(NULL, 0);
			sceCompanionUtilTerm();
			sceKernelFreeMemBlock(m_companionMemBlock);
			m_companionMemBlock = -1;
			RestoreInfobarAndFadeOut();
			m_subState = 10;
		}
		break;
	}
	case 10: {
		Widget *bg = m_root->FindChild(IDParam("", 0x38869A05u), 0);
		if (bg->m_meta_alpha <= 0.01f && !m_webView.IsBusy()) {
			g_secondScreen->m_state = SecondScreen::Closing;
			m_subState = 11;
		}
		break;
	}
	case 12:
		if (g_secondScreen->IsAbortRequested() || m_disconnected != 0) {
			m_disconnected = 1;
			sceRemoteOSKDialogAbort();
			m_subState = 7;
		} else if (sceRemoteOSKDialogGetStatus() != 1) {
			sce_paf_memset(&g_remoteOskResult, 0, sizeof(g_remoteOskResult));
			sceRemoteOSKDialogGetResult(&g_remoteOskResult);
			sceRemoteOSKDialogTerm();
			if (m_dialogState == 1)
				SendRemoteControlEvent(0x400u, 0);
			m_subState = 5;
		}
		break;
	case 13:
		if (IsDialogIdle()) {
			m_subState = 5;
		} else if (IsDialogOpen()) {
			ClearDialogState();
			m_subState = 5;
		}
		break;
	default:
		break;
	}
}

__attribute__((noinline)) void TopMenuPage::OpenRemoteOsk()
{
	if (m_subState != 5)
		return;
	WebView *view = FindWebView();
	if (view != NULL && view->HideLoading() != 0)
		return;

	sceClibMemset(&g_remoteOskParam, 0, sizeof(g_remoteOskParam));
	g_remoteOskParam.commonParam.magic = SCE_COMMON_DIALOG_MAGIC_NUMBER;
	g_remoteOskParam.title = g_remoteOskTitle;
	g_remoteOskTitle[0] = 0;
	g_remoteOskParam.sdkVersion = 0x03650011u;
	g_remoteOskParam.config = kRemoteOskConfig;

	if (sceRemoteOSKDialogInit(&g_remoteOskParam) == 0) {
		if (m_dialogState == 1)
			SendRemoteControlEvent(0x800u, 0);
		m_subState = 12;
	}
}

void TopMenuPage::OnToolbarButton(int32_t, Handler *self, Event *, void *userdata)
{
	TopMenuPage *page = static_cast<TopMenuPage *>(userdata);
	Widget *w = static_cast<Widget *>(self);
	uint32_t hash = w->m_name.GetIDHash();

	if (hash == 0xEABE2138u) {
		if (page->m_subState == 5) {
			WebView *view = page->FindWebView();
			if (view == NULL || view->HideLoading() == 0) {
				OpenCommonDialogById(page->m_plugin, 0x2FB5E079u, &SceCommonGuiDialog_6CD802FC);
				page->m_subState = 8;
			}
		}
	} else if (hash == 0xDD9ABF21u) {
		page->OpenRemoteOsk();
	} else if (hash == 0x9821D278u) {
		if (page->m_subState == 5) {
			WebView *view = page->FindWebView();
			if (view == NULL || view->HideLoading() == 0) {
				if (page->m_dialogState == 0) {
					page->OpenControllerOverlay();
				} else if (page->m_dialogState == 1) {
					page->CloseControllerOverlay(false);
					page->UpdateWebViewState();
				}
			}
		}
	}
}

void TopMenuPage::OnCompanionSystemCallback(int event)
{
	if (g_topMenuPage != NULL) {
		g_topMenuPage->m_sysEvent = (uint16_t)event;
		if ((uint16_t)event == 6)
			g_topMenuPage->m_disconnected = 1;
	}
}

void TopMenuPage::OnCompanionEvent(uint16_t event, void *data)
{
	if (event == 19)
		return;
	switch (event) {
	case 18: {
		uint32_t *info = static_cast<uint32_t *>(data);
		uint32_t mode = info[0];
		if (mode == 3) {
			WebViewController::SetAppDialogCallback((void *)info[2]);
			m_webAppPort = (int32_t)info[1];
			m_hasWebApp = 1;
		} else if (mode <= 2) {
			m_webAppPort = 0;
			m_hasWebApp = 0;
		}
		m_hasSecondScreen = (info[0] == 1) ? 1 : 0;
		break;
	}
	case 8:
		m_companionState = 8;
		break;
	case 7:
		m_companionState = 7;
		break;
	default:
		break;
	}
}

void TopMenuPage::OnCompanionCallback(uint16_t event, void *data)
{
	if (g_topMenuPage != NULL)
		g_topMenuPage->OnCompanionEvent(event, data);
}

void TopMenuPage::OnKillWebCoreFinished(WebBridgeJobItem *, void *userdata, int)
{
	TopMenuPage *page = static_cast<TopMenuPage *>(userdata);
	page->m_closing = true;
}
