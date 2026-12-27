/*
 * SceFriend (vs0:app/NPXS10006/eboot.bin): left-hand menu page (0x8E7551EC)
 * and top-level plugin/page helpers.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/new>
#include <std/string>
#include <framework.h>
#include <widget/core/environment.h>
#include <plugin.h>
#include <timer/timer.h>
#include <widget/core/widget.h>
#include <widget/w_button_base.h>
#include <widget/core/event.h>
#include <graphics/surface/surface.h>
#include "friend_internal.h"

using namespace paf;

namespace {

enum {
	kRcoPageMenu                = 0x8E7551ECu,
	kRcoGroupMenu               = 0x252A2566u /* menu */,
	kRcoBtnSearch               = 0xCCCE2527u /* search_button */,
	kRcoBtnFriend               = 0x523FECC9u /* friend_button */,
	kRcoBtnFriendReq            = 0x3A1DFA69u,
	kRcoBtnBlock                = 0x49872CEFu /* block_button */,
	kRcoBtnOption               = 0x14EB14ECu /* option */,
	kRcoTexMenuSearch           = 0x76EC6950u,
	kRcoTexMenuFriend           = 0xF1EFA232u,
	kRcoTexMenuFriendReq        = 0xA8912474u,
	kRcoTexMenuBlock            = 0x138F9E07u,
	kRcoTexMenuSearchSelected   = 0xB0B4D0F5u,
	kRcoTexMenuFriendSelected   = 0xC43DCF28u,
	kRcoTexMenuFriendReqSel     = 0x4030A6F0u,
	kRcoTexMenuBlockSelected    = 0x007C5678u,
	kRcoTexMenuNormal           = 0xC37F4D46u,
	kRcoTexMenuSelected         = 0x63F0000Du
};

static FriendMenuListener *s_activeListener = NULL;
static ui::Scene *s_menuScene = NULL;
static ui::Widget *s_menuGroup = NULL;
static ui::Widget *s_btnSearch = NULL;
static ui::Widget *s_btnFriend = NULL;
static ui::Widget *s_btnFriendReq = NULL;
static ui::Widget *s_btnBlock = NULL;
static ui::Widget *s_btnOption = NULL;
static int32_t s_selectedMenu = -1;
static bool s_optionShown = false;

static void OnMenuButtonEvent(int32_t eventId, ui::Handler *handler,
			      ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	int32_t index = reinterpret_cast<int32_t>(userdata);
	if (s_activeListener != NULL && s_activeListener->m_callback != NULL)
		s_activeListener->m_callback->Invoke(index);
}

static void ApplyMenuButtonStyle(int32_t item, const IDParam &bgTex,
				 const IDParam &iconTex, const math::v4 &textColor)
{
	ui::Widget *btn = FriendMenuGetButton(item);
	if (btn == NULL)
		return;
	intrusive_ptr<graph::Surface> bg = FriendGetTexture(bgTex);
	btn->SetTexture(bg);
	ui::Widget *icon = btn->GetChild(0);
	intrusive_ptr<graph::Surface> ic = FriendGetTexture(iconTex);
	icon->SetTexture(ic);
	ui::Widget *label = btn->GetChild(1);
	label->SetColor(textColor, NULL, 0x10001, 0, 0.0f, NULL);
}

static inline void RegisterMenuButton(int32_t item, uint32_t widgetId, ui::Widget **outBtn)
{
	IDParam id("", widgetId);
	ui::Widget *btn = s_menuGroup->FindChild(id, 0);
	*outBtn = btn;
	btn->AddEventListener(0x10000008,
			      new ui::EventCBListener(OnMenuButtonEvent,
						      reinterpret_cast<void *>(item)),
			      false);
}

} // namespace

void FriendMenuCreate(void)
{
	IDParam pageId("", kRcoPageMenu);
	s_menuScene = FriendPageOpen(pageId, 3);
	s_menuGroup = s_menuScene->FindChild(IDParam("", kRcoGroupMenu), 0);
	RegisterMenuButton(kFriendMenuSearch, kRcoBtnSearch, &s_btnSearch);
	RegisterMenuButton(kFriendMenuFriends, kRcoBtnFriend, &s_btnFriend);
	RegisterMenuButton(kFriendMenuFriendReq, kRcoBtnFriendReq, &s_btnFriendReq);
	RegisterMenuButton(kFriendMenuBlock, kRcoBtnBlock, &s_btnBlock);

	s_btnOption = s_menuScene->FindChild(IDParam("", kRcoBtnOption), 0);
	s_btnOption->AddEventListener(
		0x10000008,
		new ui::EventCBListener(OnMenuButtonEvent,
					reinterpret_cast<void *>(kFriendMenuOption)),
		false);

	s_menuGroup->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
	s_btnOption->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
	s_selectedMenu = -1;
	s_optionShown = false;
}

void FriendMenuDestroy(void)
{
	FriendPageClose(IDParam("", kRcoPageMenu));
	s_activeListener = NULL;
	s_menuScene = NULL;
	s_menuGroup = NULL;
	s_btnSearch = NULL;
	s_btnFriend = NULL;
	s_btnFriendReq = NULL;
	s_btnBlock = NULL;
	s_btnOption = NULL;
}

ui::Widget *FriendMenuGetButton(int32_t item)
{
	switch (item) {
	case kFriendMenuSearch:    return s_btnSearch;
	case kFriendMenuFriends:   return s_btnFriend;
	case kFriendMenuFriendReq: return s_btnFriendReq;
	case kFriendMenuBlock:     return s_btnBlock;
	case kFriendMenuOption:    return s_btnOption;
	default:                   return NULL;
	}
}

void FriendMenuSelect(int32_t item)
{
	if (s_selectedMenu == item)
		return;
	if (s_selectedMenu >= 0) {
		uint32_t iconId = 0;
		switch (s_selectedMenu) {
		case kFriendMenuSearch:    iconId = kRcoTexMenuSearch; break;
		case kFriendMenuFriends:   iconId = kRcoTexMenuFriend; break;
		case kFriendMenuFriendReq: iconId = kRcoTexMenuFriendReq; break;
		case kFriendMenuBlock:     iconId = kRcoTexMenuBlock; break;
		default: break;
		}
		math::v4 color(1.0f, 1.0f, 1.0f, 0.82f);
		ApplyMenuButtonStyle(s_selectedMenu,
				     IDParam("", kRcoTexMenuNormal),
				     IDParam("", iconId),
				     color);
	}
	uint32_t selIconId = 0;
	switch (item) {
	case kFriendMenuSearch:    selIconId = kRcoTexMenuSearchSelected; break;
	case kFriendMenuFriends:   selIconId = kRcoTexMenuFriendSelected; break;
	case kFriendMenuFriendReq: selIconId = kRcoTexMenuFriendReqSel; break;
	case kFriendMenuBlock:     selIconId = kRcoTexMenuBlockSelected; break;
	default: break;
	}
	math::v4 selColor(0.0f, 0.38431f, 0.45490f, 1.0f);
	ApplyMenuButtonStyle(item,
			     IDParam("", kRcoTexMenuSelected),
			     IDParam("", selIconId),
			     selColor);
	s_selectedMenu = item;
}

FriendMenuListener::FriendMenuListener()
	: m_callback(NULL)
{
	s_activeListener = this;
}

FriendMenuListener::~FriendMenuListener()
{
	if (m_callback != NULL) {
		delete m_callback;
		m_callback = NULL;
	}
	if (s_activeListener == this)
		s_activeListener = NULL;
}

void FriendMenuListener::SetOptionVisible(bool visible)
{
	if (visible) {
		if (!s_optionShown) {
			s_optionShown = true;
			ScePafWidget_44B22ACA(s_btnOption,
					      static_cast<common::transition::Type>(0xFF),
					      0.0f, NULL, NULL);
		}
	} else if (s_optionShown) {
		FriendLibPopupDismiss(-1);
		s_optionShown = false;
		ScePafWidget_F1176ACC(s_btnOption,
				      static_cast<common::transition::Type>(0xFF),
				      0.0f, NULL, NULL);
	}
}

void FriendMenuApplyState(FriendMenuListener *listener, const FriendMenuState *state)
{
	if (listener->m_callback != NULL)
		delete listener->m_callback;
	listener->m_callback = state->callback;
	if (s_activeListener != listener)
		return;

	if (state->showMenu)
		s_menuGroup->Show(common::transition::Type_Reset, new Timer(200.0f, 0, 0, -1, NULL), NULL, 0.0f);
	else
		s_menuGroup->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);

	listener->SetOptionVisible(state->showOption);
}

void FriendMenuSetGlow(FriendMenuListener *listener, int32_t item, bool on)
{
	(void)listener;
	ui::Widget *btn = NULL;
	switch (item) {
	case kFriendMenuSearch:    btn = s_btnSearch; break;
	case kFriendMenuFriends:   btn = s_btnFriend; break;
	case kFriendMenuFriendReq: btn = s_btnFriendReq; break;
	case kFriendMenuBlock:     btn = s_btnBlock; break;
	case kFriendMenuOption:    btn = s_btnOption; break;
	default:                   return;
	}
	if (btn != NULL)
		static_cast<ui::ButtonBase *>(btn)->SetGlowAnim(on ? 7 : 0, true);
}

void FriendAppCtrlInit(void)
{
	FriendBgPageCreate();
	FriendMenuCreate();
	FriendErrorDialogEnvInit();
	FriendConfirmDialogEnvInit();
	FriendImeEnvInit();
	FriendNetCheckEnvInit();
	int32_t prio = FriendGetPlugin()->m_draw_priority;
	ui::Environment *env = Framework::Instance()->GetEnvironmentInstance();
	ui::EntryRange range;
	range.m_first = static_cast<uint32_t>(prio - 3);
	range.m_last = static_cast<uint32_t>(prio);
	ScePafWidget_094DF388(env, &range);
}

void FriendAppCtrlTerm(void)
{
	ui::Environment *env = Framework::Instance()->GetEnvironmentInstance();
	int32_t prio = FriendGetPlugin()->m_draw_priority;
	const ui::EntryRange *found = NULL;
	if (ScePafWidget_F5842A6B(env, static_cast<uint32_t>(prio - 3), &found) >= 0) {
		vector<ui::EntryRange>::iterator it = const_cast<ui::EntryRange *>(found);
		env->m_entry_ranges.erase(it, it + 1);
	}
	FriendNetCheckEnvTerm();
	FriendImeEnvTerm();
	FriendConfirmDialogEnvTerm();
	FriendErrorDialogEnvTerm();
	FriendMenuDestroy();
	FriendBgPageDestroy();
}

const wchar_t *FriendGetString(const IDParam &id)
{
	return FriendGetPlugin()->GetString(id);
}

intrusive_ptr<graph::Surface> FriendGetTexture(const IDParam &id)
{
	return FriendGetPlugin()->GetTexture(id);
}

ui::Scene *FriendPageOpen(const IDParam &id, int32_t layerFromTop)
{
	Plugin *plugin = FriendGetPlugin();
	Plugin::PageOpenParam openParam;
	openParam.draw_layer = layerFromTop;
	Plugin::PageCloseParam closeParam;
	plugin->PageClose(id, closeParam);
	if (openParam.draw_layer >= 0)
		openParam.draw_layer = plugin->m_draw_priority - openParam.draw_layer;
	return plugin->PageOpen(id, openParam);
}

void FriendPageClose(const IDParam &id)
{
	Plugin *plugin = FriendGetPlugin();
	Plugin::PageCloseParam closeParam;
	plugin->PageClose(id, closeParam);
}

void FriendPageCloseAll(void)
{
	FriendGetPlugin()->PageCloseAll();
}

int32_t FriendTemplateOpen(ui::Widget *parent, const IDParam &id,
			   const Plugin::TemplateOpenParam &param)
{
	return FriendGetPlugin()->TemplateOpen(parent, id, param);
}
