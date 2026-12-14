/*
 * tel_reg_gui_page_transition.cpp: TelRegGuiPageTransition (3.650.011-CEX: 0x81003154..0x8100448F).
 */
#include <stddef.h>
#include <plugin.h>
#include <graphics/drawobj/effect_path.h>
#include <graphics/drawobj/panel_obj.h>
#include <graphics/drawobj/custom_trail.h>
#include <graphics/surface/surface.h>
#include <file/localfile.h>
#include <kernel/iofilemgr.h>
#include <thread/thread.h>
#include <timer/timer.h>
#include <widget/w_plane.h>
#include <widget/w_scene.h>
#include "tel_common.h"
#include "tel_reg_gui_page_transition.h"

namespace telephony {
namespace reg {
namespace gui {

paf::Plugin *TelRegGuiPageTransition::s_plugin = NULL;

namespace {

/* where the operators' icons are */
const char kOperatorIconDir[] = "vs0:app/NPXS10021//opco_icon/";

/* the background's page, and its panel */
const uint32_t kBackgroundPage = 0x76E3A296;
const uint32_t kBackgroundPanel = 0xD04059F9;

/* how long the pages slide and fade, and the background spins in (ms) */
const float kSlideTime = 750.0f;
const float kFadeTime = 200.0f;
const float kTrailTime = 1500.0f;
const float kTurnInTime = 200.0f;
const float kTurnTime = 1300.0f;
const float kSettleTime = 1000.0f;
const float kBackgroundFadeTime = 700.0f;
const float kBackgroundFadeDelay = 1000.0f;
/* the background spinning in starts all but clear */
const float kBackgroundStartAlpha = 0.05f;
/* a page fading in waits for the background to come first */
const float kPageFadeDelay = 1000.0f;

/* where a page rests, and where it slides from (or to) */
const float kPageY = 27.0f;
const float kOffScreenX = 960.0f;

/* the background panel's size, edge and the pair its outline takes */
const float kPanelWidth = 760.0f;
const float kPanelHeight = 430.0f;
const float kPanelDepth = 6.0f;
const float kPanelEdge = 12.0f;
const float kPanelPairX = 0.54f;
const float kPanelPairY = 0.63f;

/* the turns the background panel goes through as it spins in: a quarter turn in, around
   once and a little more, then still */
const float kQuarterTurn = 0.78539819f;
const float kTurnAround = 6.6322513f;

/* the panel's draw style */
paf::graph::DrawStyle s_panelStyle;

} /* namespace */

/* 0x81003154 */
TelRegGuiPageTransition::TelRegGuiPageTransition()
	: m_background(NULL), m_direction(0), m_execMode(0), m_firstLoad(0), m_wentBack(false)
{
}

/* 0x81003164 */
TelRegGuiPageTransition::~TelRegGuiPageTransition()
{
}

/* 0x81003168 */
TelephonyResult TelRegGuiPageTransition::Prepare(paf::Plugin *plugin)
{
	bool exist = false;
	int32_t value;

	s_plugin = plugin;
	value = s_plugin->GetArg("exec_mode", &exist);
	if (!exist)
		value = 0;
	m_execMode = value;
	value = s_plugin->GetArg("first_load", &exist);
	if (!exist)
		value = 0;
	m_firstLoad = value;
	return TelephonyResult();
}

/* 0x81003236 */
TelephonyResult TelRegGuiPageTransition::Initialize()
{
	return TelephonyResult();
}

/* 0x8100323E */
TelephonyResult TelRegGuiPageTransition::Terminate()
{
	return TelephonyResult();
}

/* 0x81003246 */
void TelRegGuiPageTransition::SlideIn(int32_t way, paf::ui::Widget *page,
				      paf::ui::AnimCB finish, void *data)
{
	paf::thread::RMutex::main_thread_mutex.Lock();
	if (way == WAY_BACK)
		page->SetPos(paf::math::v4(kOffScreenX, kPageY, 0.0f, 0.0f));
	else
		page->SetPos(paf::math::v4(-kOffScreenX, kPageY, 0.0f, 0.0f));
	page->SetMetaAlpha(0.0f);
	page->SetPos(paf::math::v4(0.0f, kPageY, 0.0f, 0.0f),
		     new paf::Timer(kSlideTime, paf::Timer::FUNC_EXPO_INOUT));
	page->SetMetaAlpha(1.0f, new paf::Timer(kSlideTime), paf::ui::Widget::ANIM_META_ALPHA, 0,
			   0.0f, finish, data);
	paf::thread::RMutex::main_thread_mutex.Unlock();
}

/* 0x8100343C */
void TelRegGuiPageTransition::SpinInBackground()
{
	m_direction = 2;

	paf::math::v4 pos(0.0f, kPageY, 0.0f, 0.0f);

	ScePafGraphics_6226C883(paf::graph::CustomTrailMove(pos,
		paf::math::v4(kPanelWidth, kPanelHeight, kPanelDepth, 0.0f),
		paf::math::v2(kPanelEdge, kPanelEdge), paf::math::v2(kPanelPairX, kPanelPairY),
		new paf::Timer(kTrailTime, paf::Timer::FUNC_QUAD_OUT)));
	ScePafGraphics_0C968320(static_cast<paf::graph::PanelObj *>(m_background->GetDrawObj(0)),
				paf::math::v4(0.0f, 0.0f, 1.0f, 1.0f));
	m_background->SetObjAnim(0, 0x20700, paf::math::v4(kQuarterTurn, 2.0f, 1.0f, 10.0f),
				 new paf::Timer(kTurnInTime, paf::Timer::FUNC_QUAD_IN), 2);
	m_background->SetObjAnim(0, 0x20700, paf::math::v4(kTurnAround, 2.0f, 1.0f, 25.0f),
				 new paf::Timer(kTurnTime, paf::Timer::FUNC_EXPONENT), 0);
	m_background->SetObjAnim(0, 0x20700, paf::math::v4(kTurnAround, 0.0f, 1.0f, 1.0f),
				 new paf::Timer(kSettleTime), 0);
	m_background->SetMetaAlpha(kBackgroundStartAlpha);
	m_background->SetPos(pos);
	m_background->SetMetaAlpha(1.0f, new paf::Timer(kBackgroundFadeTime),
				   paf::ui::Widget::ANIM_META_ALPHA, 0, kBackgroundFadeDelay);
}

/* 0x81003856 */
void TelRegGuiPageTransition::OpenBackground()
{
	paf::Plugin::PageOpenParam openParam;
	paf::ui::Scene *scene;

	openParam.overwrite_draw_priority = 120;
	paf::thread::RMutex::main_thread_mutex.Lock();
	scene = s_plugin->PageOpen(paf::IDParam(paf::s_empty_name, kBackgroundPage), openParam);
	if (scene != NULL) {
		paf::ui::Plane *panel =
			(scene->FindChild(paf::IDParam(paf::s_empty_name, kBackgroundPanel), 0) != NULL &&
			 scene->FindChild(paf::IDParam(paf::s_empty_name, kBackgroundPanel), 0)->IsInherit(
				 paf::ui::Plane::TypeName())) ?
				static_cast<paf::ui::Plane *>(scene->FindChild(
					paf::IDParam(paf::s_empty_name, kBackgroundPanel), 0)) :
				NULL;

		m_background = panel;
		if (panel != NULL) {
			paf::graph::PanelObj *obj =
				new (telGetAllocator()) paf::graph::PanelObj(s_panelStyle);

			if (obj != NULL) {
				panel->SwapDrawObj(paf::common::SharedPtr<paf::graph::DrawObj>(obj), 0);
				panel->SetSize(
					paf::math::v4(kPanelWidth, kPanelHeight, kPanelDepth, 0.0f));
				obj->SetSize(paf::math::v3(kPanelWidth, kPanelHeight, kPanelDepth));
				ScePafGraphics_AEBC68E5(obj, paf::math::v2(kPanelEdge, kPanelEdge));
				ScePafGraphics_70ED91E6(obj, paf::math::v2(kPanelPairX, kPanelPairY));
			}
			panel->SetPos(paf::math::v4(0.0f, kPageY, 0.0f, 0.0f));
			panel->SetMetaAlpha(0.0f);
			if (m_firstLoad != 0) {
				SpinInBackground();
			} else if (m_execMode == 1) {
				m_direction = 2;
				SlideIn(WAY_BACK, m_background, NULL, NULL);
			} else if (m_execMode == 2) {
				m_direction = 2;
				SlideIn(WAY_FORWARD, m_background, NULL, NULL);
			}
		}
	}
	paf::thread::RMutex::main_thread_mutex.Unlock();
}

/* 0x81003C9C */
void TelRegGuiPageTransition::ShowBackground()
{
	if (m_execMode == 0)
		return;
	switch (m_direction) {
	case 0:
		OpenBackground();
		break;
	case 1:
		if (m_firstLoad != 0 && !m_wentBack) {
			SpinInBackground();
		} else {
			m_direction = 2;
			SlideIn(WAY_BACK, m_background, NULL, NULL);
		}
		break;
	case 2:
		break;
	case 3:
		m_direction = 2;
		SlideIn(WAY_FORWARD, m_background, NULL, NULL);
		break;
	}
}

/* 0x81003CF6 */
void TelRegGuiPageTransition::SlideOut(int32_t way, paf::ui::Widget *page,
				       paf::ui::AnimCB finish, void *data)
{
	paf::thread::RMutex::main_thread_mutex.Lock();
	if (way == WAY_FORWARD) {
		s_plugin->Notify(0);
		page->SetPos(paf::math::v4(-kOffScreenX, kPageY, 0.0f, 0.0f),
			     new paf::Timer(kSlideTime, paf::Timer::FUNC_EXPO_INOUT));
	} else {
		s_plugin->Notify(1);
		page->SetPos(paf::math::v4(kOffScreenX, kPageY, 0.0f, 0.0f),
			     new paf::Timer(kSlideTime, paf::Timer::FUNC_EXPO_INOUT));
	}
	page->SetMetaAlpha(0.0f, new paf::Timer(kSlideTime), paf::ui::Widget::ANIM_META_ALPHA, 0,
			   0.0f, finish, data);
	paf::thread::RMutex::main_thread_mutex.Unlock();
}

/* 0x81003EDE */
void TelRegGuiPageTransition::BackgroundOut(int32_t way)
{
	m_direction = way == WAY_FORWARD ? 1 : 3;
	if (way == WAY_BACK)
		m_wentBack = true;
	SlideOut(way, m_background, NULL, NULL);
}

/* 0x81003F04 */
void TelRegGuiPageTransition::FadeIn(paf::ui::Widget *page, float delay, paf::ui::AnimCB finish,
				     void *data)
{
	paf::thread::RMutex::main_thread_mutex.Lock();
	page->SetPos(paf::math::v4(0.0f, kPageY, 0.0f, 0.0f));
	page->SetMetaAlpha(0.0f);
	page->SetMetaAlpha(1.0f, new paf::Timer(kFadeTime), paf::ui::Widget::ANIM_META_ALPHA, 0,
			   delay, finish, data);
	paf::thread::RMutex::main_thread_mutex.Unlock();
}

/* 0x8100401C */
void TelRegGuiPageTransition::PageIn(paf::ui::Widget *page, int32_t way,
				     paf::ui::AnimCB finish, void *data)
{
	switch (way) {
	case 0:
		if (m_firstLoad != 0)
			FadeIn(page, kPageFadeDelay, finish, data);
		else
			SlideIn(m_execMode == 1 ? WAY_BACK : WAY_FORWARD, page, finish, data);
		break;
	case 1:
		if (m_firstLoad == 0 || m_wentBack)
			SlideIn(WAY_BACK, page, finish, data);
		else
			FadeIn(page, kPageFadeDelay, finish, data);
		break;
	case 2:
		FadeIn(page, 0.0f, finish, data);
		break;
	case 3:
		SlideIn(WAY_FORWARD, page, finish, data);
		break;
	}
}

/* 0x810040C4 */
int32_t TelRegGuiPageTransition::GetExecMode() const
{
	return m_execMode;
}

/* 0x810040C8 */
paf::intrusive_ptr<paf::graph::Surface> TelRegGuiPageTransition::LoadOperatorIcon(
	paf::Plugin *plugin, paf::string &iconPath)
{
	int32_t error = SCE_OK;

	iconPath.insert(0, kOperatorIconDir);

	paf::common::SharedPtr<paf::File> file =
		paf::LocalFile::Open(iconPath.c_str(), SCE_O_RDONLY, 0, &error);

	if (file.get() == NULL || error != SCE_OK)
		return paf::intrusive_ptr<paf::graph::Surface>();

	paf::graph::Surface::LoadOption option;
	paf::intrusive_ptr<paf::graph::Surface> icon =
		paf::graph::Surface::Load(plugin->m_surface_pool, file, &option);

	return icon;
}

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
