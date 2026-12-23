/*
 * SceSettings console_info_plugin Legal Information Viewer
 * (0x81029600..0x8102b928 CEX):
 * Async LegalNoticeBuilder job queue, dark background transition with busy indicator,
 * RichText image/item sizing & positioning callbacks, and auto-scroll timers.
 */
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/string>
#include <common/char_encoding.h>
#include <common/encoded_string.h>
#include <common/shared_ptr.h>
#include <job/job.h>
#include <plugin.h>
#include <timer/timer.h>
#include <widget/core/animlistener.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include <widget/w_plane.h>
#include <widget/w_list_view.h>
#include <widget/w_corner_button.h>
#include <widget/w_busyindicator.h>
#include <widget/w_rich_text.h>
#include <ui_manager/ui_manager.h>
#include "console_info_plugin.h"

using namespace paf;

extern "C" {
int *SceSystemSettingsCore_5666E5C5(void);
}

void lockInput(int *lockPtr);
void unlockInput(int *lockPtr);

namespace {

template <typename T>
static inline T *findChildAs(ui::Widget *parent, SceUInt32 idHash, int flags = 0)
{
	return (parent->FindChild(IDParam("", idHash), flags) != NULL &&
		parent->FindChild(IDParam("", idHash), flags)->IsInherit(T::TypeName()))
		? (T *)parent->FindChild(IDParam("", idHash), flags)
		: NULL;
}

static inline bool hasHandlerTimer(ui::Handler *handler, SceInt32 timerId)
{
	return handler->m_map_t_listener.find(timerId) != handler->m_map_t_listener.end();
}

/* 0x8127fac4 */
class LegalInfoInitJob : public job::JobItem {
public:
	explicit LegalInfoInitJob(LegalNoticeBuilder *builder)
		: job::JobItem("SceSettingsLegalInformationInitJob", NULL),
		  m_builder(builder)
	{
	}

	virtual ~LegalInfoInitJob() {}

	/* 0x811a05f4 */
	virtual SceInt32 Run()
	{
		if (!IsCanceled())
			m_builder->renderHtml();
		return 0;
	}

	virtual void Finish(SceInt32 result)
	{
		(void)result;
	}

	LegalNoticeBuilder *m_builder;
};

/* 0x8102b90e */
static void onAutoScrollEndTimer(SceInt32 eventId, ui::Handler *handler,
				 ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	handler->KillTimer(0x02000002);
	UIManager::backToPage(NULL, false);
}

/* 0x8102b832 */
static void onAutoScrollTick(SceInt32 eventId, ui::Handler *handler,
			     ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	if (handler == NULL)
		return;

	ui::ScrollViewBase *sv = (ui::ScrollViewBase *)handler;
	math::v2 focus = sv->GetViewFocus();
	math::v2 nextFocus(0.0f, focus.extract_y() - 1.0f);
	if (focus.extract_y() >= 224.0f - sv->m_view_box_size.extract_y()) {
		sv->SetViewFocus(nextFocus, NULL, 0, 0);
	} else {
		handler->KillTimer(0x02000001);
		handler->SetTimerListener(0x02000002, 5000.0f,
					  new ui::EventCBListener(onAutoScrollEndTimer, NULL));
	}
}

/* 0x8102b78a */
static void onAutoScrollDelayTimer(SceInt32 eventId, ui::Handler *handler,
				   ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	if (handler == NULL)
		return;

	handler->KillTimer(0x02000000);
	if (!hasHandlerTimer(handler, 0x02000001)) {
		handler->SetTimerListener(0x02000001, 16.666666f,
					  new ui::EventCBListener(onAutoScrollTick, NULL));
	}
}

/* 0x8102b6f8 */
static void onRichTextTouchUp(SceInt32 eventId, ui::Handler *handler,
			      ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	if (handler == NULL)
		return;

	if (!hasHandlerTimer(handler, 0x02000000)) {
		handler->SetTimerListener(0x02000000, 2000.0f,
					  new ui::EventCBListener(onAutoScrollDelayTimer, NULL));
	}
}

/* 0x8102b4d4 */
static void onRichTextTouchDown(SceInt32 eventId, ui::Handler *handler,
				ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	if (handler == NULL)
		return;

	ui::Widget *w = (ui::Widget *)handler;
	ui::Widget *backBtn = w->m_parent->FindChild(IDParam("", 0x4810335Bu), 0);
	if (backBtn != NULL && backBtn->m_cursor_on)
		return;

	if (hasHandlerTimer(handler, 0x02000001))
		handler->KillTimer(0x02000001);
	if (hasHandlerTimer(handler, 0x02000000))
		handler->KillTimer(0x02000000);
	if (hasHandlerTimer(handler, 0x02000002))
		handler->KillTimer(0x02000002);

	if (!hasHandlerTimer(handler, 0x02000000)) {
		handler->KillTimer(0x02000001);
		handler->SetTimerListener(0x02000000, 2000.0f,
					  new ui::EventCBListener(onAutoScrollDelayTimer, NULL));
	}
}

/* 0x8102b1a4 */
static void onBgAnimComplete(Timer *timer, ui::AnimListener *listener,
			     void *tickContext, void *userContext, void *extra)
{
	(void)timer;
	(void)listener;
	(void)tickContext;
	(void)extra;
	LegalInformationController *ctrl = (LegalInformationController *)userContext;
	Plugin *mainPlugin = Plugin::Find("system_settings_main");
	if (mainPlugin != NULL) {
		ui::Scene *bgRoot = mainPlugin->PageRoot(IDParam("settings_bg"));
		if (bgRoot != NULL) {
			Plugin::TemplateOpenParam tplParam;
			if (mainPlugin->TemplateOpen(bgRoot, IDParam("", 0x07DF6605u), tplParam) == 0 &&
			    ctrl != NULL) {
				ui::BusyIndicator *busy =
					findChildAs<ui::BusyIndicator>(bgRoot, 0x1332D6FCu);
				ctrl->m_busyIndicator = busy;
				if (busy != NULL) {
					math::v4 sz(72.0f, 72.0f, 0.0f, 0.0f);
					busy->SetSize(sz, NULL, 0x10004, 0, 0.0f, NULL, NULL);
					busy->SetBallSize(16.0f);
					math::v4 pos(0.0f, -36.0f, 0.0f, 0.0f);
					busy->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
					busy->Start();
				}
			}
		}
	}
	unlockInput(SceSystemSettingsCore_5666E5C5());
}

/* 0x8102abc4 */
static void onRichTextImageSize(SceInt32 eventId, ui::Handler *handler,
				ui::Event *event, void *userData)
{
	(void)eventId;
	if (handler == NULL || userData == NULL)
		return;

	LegalInformationController *ctrl = (LegalInformationController *)userData;
	ui::RichText *rt = (ui::RichText *)handler;
	SceInt32 itemIdx = event->m_data[0];

	string url;
	rt->GetImageUrl(itemIdx, url);
	intrusive_ptr<graph::Surface> tex = ctrl->m_plugin->GetTexture(IDParam(url));
	if (tex.get() != NULL) {
		SceInt16 w = tex->GetWidth();
		SceInt16 h = tex->GetHeight();
		if (sce_paf_strcmp("tex_notice_line", url.c_str()) == 0)
			w = 900;
		math::v4 sz((float)w, (float)h, 0.0f, 0.0f);
		if ((float)w > 0.0f && (float)h > 0.0f)
			rt->SetImageSize(itemIdx, sz);
	}
}

/* 0x8102ad14 */
static void onRichTextItemCreate(SceInt32 eventId, ui::Handler *handler,
				 ui::Event *event, void *userData)
{
	(void)eventId;
	if (handler == NULL || userData == NULL)
		return;

	LegalInformationController *ctrl = (LegalInformationController *)userData;
	ui::RichText *rt = (ui::RichText *)handler;
	SceInt32 itemIdx = event->m_data[0];
	if (rt->GetItemType(itemIdx) != 2)
		return;

	string url;
	rt->GetItemUrl(itemIdx, url);
	intrusive_ptr<graph::Surface> tex = ctrl->m_plugin->GetTexture(IDParam(url));
	if (tex.get() == NULL)
		return;

	rt->SetTexture(tex, itemIdx, 0);
	ui::Widget *itemWidget = rt->GetItemWidget(itemIdx);
	if (itemWidget == NULL || !itemWidget->IsInherit(ui::Plane::TypeName()))
		return;

	math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
	math::v4 pos = itemWidget->GetPos(0, NULL, zero);
	if (sce_paf_strncmp(url.c_str(), "tex_PSF_tm", 11) == 0) {
		math::v4 newPos(pos.extract_x(), pos.extract_y() - 7.0f, 0.0f, 0.0f);
		itemWidget->SetPos(newPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
	}
	if (sce_paf_strncmp(url.c_str(), "tex_higlyph", 12) == 0) {
		itemWidget->SetAlign(0, itemWidget->m_align_y, itemWidget->m_align_z, NULL);
		math::v4 newPos(450.0f, pos.extract_y() + 17.0f, 0.0f, 0.0f);
		itemWidget->SetPos(newPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
	}
	if (sce_paf_strncmp(url.c_str(), "tex_access_netfront_r", 22) == 0 ||
	    sce_paf_strncmp(url.c_str(), "tex_access_netfront_tm", 23) == 0 ||
	    sce_paf_strncmp(url.c_str(), "tex_Asiasoft", 13) == 0 ||
	    sce_paf_strncmp(url.c_str(), "tex_Fontworks", 14) == 0 ||
	    sce_paf_strncmp(url.c_str(), "tex_HDMI", 9) == 0 ||
	    sce_paf_strncmp(url.c_str(), "tex_ibis", 9) == 0 ||
	    sce_paf_strncmp(url.c_str(), "tex_iWnn", 9) == 0 ||
	    sce_paf_strncmp(url.c_str(), "tex_qualcomm", 13) == 0 ||
	    sce_paf_strncmp(url.c_str(), "tex_RSA", 8) == 0) {
		itemWidget->SetAlign(0, itemWidget->m_align_y, itemWidget->m_align_z, NULL);
		math::v4 newPos(450.0f, pos.extract_y() + 40.0f, 0.0f, 0.0f);
		itemWidget->SetPos(newPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
	}
}

/* 0x8102b08e */
static void onRichTextLoadComplete(SceInt32 eventId, ui::Handler *handler,
				   ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	if (handler == NULL)
		return;

	LegalInformationController *ctrl = (LegalInformationController *)userData;
	if (ctrl != NULL && ctrl->m_busyIndicator != NULL)
		((ui::BusyIndicator *)ctrl->m_busyIndicator)->Stop();

	handler->DeleteEventCallback(0x10000008, onRichTextLoadComplete, NULL);
	handler->SetTimerListener(0x02000000, 2000.0f,
				  new ui::EventCBListener(onAutoScrollDelayTimer, NULL));

	Timer *timer = new Timer(300.0f, 0, 0, -1, NULL);
	ui::Widget *w = (ui::Widget *)handler;
	w->Show(0xff, timer, NULL, 500.0f);
}

} /* anonymous namespace */

/* 0x81029600 */
LegalInformationController::LegalInformationController()
	: m_plugin(NULL),
	  m_builder(NULL),
	  m_jobQueue(NULL),
	  m_busyIndicator(NULL)
{
}

/* 0x8102960c */
void LegalInformationController::init(Plugin *plugin)
{
	m_plugin = plugin;
	if (m_builder == NULL) {
		m_builder = new LegalNoticeBuilder(plugin);
		m_builder->buildAll();
	}
}

void LegalInformationController::onPluginStart(Plugin *plugin)
{
	(void)plugin;
}

void LegalInformationController::onPluginStop(Plugin *plugin)
{
	(void)plugin;
}

/* 0x81029636 */
void LegalInformationController::term()
{
	m_plugin = NULL;
	if (m_jobQueue != NULL) {
		m_jobQueue->CancelAllItems();
		m_jobQueue->WaitEmpty();
		delete m_jobQueue;
		m_jobQueue = NULL;
	}
	if (m_builder != NULL) {
		m_builder->clear();
		delete m_builder;
		m_builder = NULL;
	}
	if (m_busyIndicator != NULL) {
		((ui::BusyIndicator *)m_busyIndicator)->Stop();
		delete m_busyIndicator;
		m_busyIndicator = NULL;
	}
}

/* 0x8102968c */
void LegalInformationController::setBackgroundColor(bool dark, ui::Scene *page)
{
	Plugin *mainPlugin = Plugin::Find("system_settings_main");
	if (mainPlugin == NULL)
		return;

	ui::Scene *bgRoot = mainPlugin->PageRoot(IDParam("settings_bg"));
	if (bgRoot == NULL)
		return;

	ui::Plane *bgPlane = findChildAs<ui::Plane>(bgRoot, 0xCB7CA879u);
	if (bgPlane == NULL)
		return;

	Timer *timer = new Timer(1000.0f, 0, 0, -1, NULL);
	if (dark) {
		lockInput(SceSystemSettingsCore_5666E5C5());
		ui::ListView *lv = findChildAs<ui::ListView>(page, 0x90531F74u);
		if (lv != NULL) {
			lv->EnableOverScroll(true);
			math::v4 darkColor(0.0f, 0.0f, 0.0f, 1.0f);
			bgPlane->SetColor(darkColor, timer, 0x10001, 0, 0.0f,
					  onBgAnimComplete, this);
		}
		ui::CornerButton *backBtn = findChildAs<ui::CornerButton>(page, 0x4810335Bu);
		if (backBtn != NULL) {
			graph::DrawObj *obj = backBtn->GetDrawObj(0);
			if (obj != NULL) {
				math::v4 srcColor = obj->GetColor();
				math::v4 targetColor(0.15686275f, 0.15294118f, 0.21568628f, 0.8f);
				ui::AnimListenerObj *anim = new ui::AnimListenerObj(
					new Timer(1000.0f, 0, 0, -1, NULL), backBtn, obj,
					srcColor, targetColor,
					&ui::AnimListenerObj::s_prop_obj_color, NULL, NULL);
				if (anim != NULL)
					backBtn->SetAnimListener(0x20300, anim, 0);
			}
		}
		ui::Scene *sysRoot = m_plugin->PageRoot(IDParam("id_system"));
		if (sysRoot != NULL) {
			ui::CornerButton *sysBack =
				findChildAs<ui::CornerButton>(sysRoot, 0x4810335Bu);
			if (sysBack != NULL) {
				graph::DrawObj *obj = sysBack->GetDrawObj(0);
				if (obj != NULL) {
					math::v4 srcColor = obj->GetColor();
					math::v4 targetColor(0.15686275f, 0.15294118f, 0.21568628f, 0.8f);
					ui::AnimListenerObj *anim = new ui::AnimListenerObj(
						new Timer(1000.0f, 0, 0, -1, NULL), sysBack, obj,
						srcColor, targetColor,
						&ui::AnimListenerObj::s_prop_obj_color, NULL, NULL);
					if (anim != NULL)
						sysBack->SetAnimListener(0x20300, anim, 0);
				}
			}
		}
	} else {
		math::v4 whiteColor(1.0f, 1.0f, 1.0f, 1.0f);
		bgPlane->SetColor(whiteColor, timer, 0x10001, 0, 0.0f, NULL, NULL);
		ui::Scene *sysRoot = m_plugin->PageRoot(IDParam("id_system"));
		if (sysRoot != NULL) {
			ui::CornerButton *sysBack =
				findChildAs<ui::CornerButton>(sysRoot, 0x4810335Bu);
			if (sysBack != NULL) {
				graph::DrawObj *obj = sysBack->GetDrawObj(0);
				if (obj != NULL) {
					math::v4 srcColor = obj->GetColor();
					math::v4 normalColor(0.0f, 0.82352942f, 0.039215688f, 0.95f);
					ui::AnimListenerObj *anim = new ui::AnimListenerObj(
						new Timer(1000.0f, 0, 0, -1, NULL), sysBack, obj,
						srcColor, normalColor,
						&ui::AnimListenerObj::s_prop_obj_color, NULL, NULL);
					if (anim != NULL)
						sysBack->SetAnimListener(0x20300, anim, 0);
				}
			}
		}
	}
}

/* 0x8102a268 */
void LegalInformationController::onPageActivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	(void)type;
	if (sce_paf_strcmp(pageId, "id_system") == 0) {
		if (m_jobQueue == NULL) {
			job::JobQueue::Option opt;
			m_jobQueue = new job::JobQueue("SceSettingsLegalInfomation", &opt);
		}
		common::SharedPtr<job::JobItem> job(new LegalInfoInitJob(m_builder));
		if (job.get() != NULL)
			m_jobQueue->Enqueue(job);
	} else if (sce_paf_strcmp(pageId, "id_legal_information") == 0) {
		ui::Plane *titlePlane = findChildAs<ui::Plane>(page, 0xBEBF0207u);
		if (titlePlane != NULL) {
			intrusive_ptr<graph::Surface> tex =
				m_plugin->GetTexture(IDParam("", 0x3F4B5BD9u));
			if (tex.get() != NULL)
				titlePlane->SetTexture(tex);
		}
		setBackgroundColor(true, page);
	}
}

/* 0x8102a588 */
void LegalInformationController::onPageDeactivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	(void)pageId;
	(void)type;
	if (hasHandlerTimer(page, 0x02000001))
		page->KillTimer(0x02000001);
	if (hasHandlerTimer(page, 0x02000000))
		page->KillTimer(0x02000000);
	if (hasHandlerTimer(page, 0x02000002))
		page->KillTimer(0x02000002);

	if (m_busyIndicator != NULL) {
		((ui::BusyIndicator *)m_busyIndicator)->Stop();
		delete m_busyIndicator;
		m_busyIndicator = NULL;
	}
	setBackgroundColor(false, NULL);
}

/* 0x8102a6a0 */
SceInt32 LegalInformationController::onCreateRichText(const char *elementId, ui::Widget *parent)
{
	(void)elementId;
	Plugin::TemplateOpenParam tplParam;
	if (m_plugin->TemplateOpen(parent, IDParam("", 0xE572EED0u), tplParam) == 0) {
		ui::RichText *rt = findChildAs<ui::RichText>(parent, 0x1C527E36u, 2);
		rt->Hide(0xff, NULL, NULL, 0.0f);

		math::v4 margin = rt->m_vertical_bar_margin;
		math::v4 newMargin(margin.extract_x(), margin.extract_y(), -10.0f, 0.0f);
		rt->SetVerticalBarMargin(newMargin);

		rt->AddEventListener(0x10000007, new ui::EventCBListener(onRichTextImageSize, this), false);
		rt->AddEventListener(0x10000009, new ui::EventCBListener(onRichTextItemCreate, this), false);
		rt->AddEventListener(0x10000008, new ui::EventCBListener(onRichTextLoadComplete, this), false);

		rt->m_scroll_mode = 5;

		wstring html = m_builder->m_html;
		common::EncodedString enc;
		ScePafMisc_7709D1B2(&enc, html, 2);
		const char *utf8 = ScePafMisc_A7C6AF5C(&enc);
		rt->SetCText(utf8, sce_paf_strlen(utf8));
		ScePafMisc_B45A7521(&enc);

		rt->AddEventListener(0x1000B, new ui::EventCBListener(onRichTextTouchDown, NULL), false);
		rt->AddEventListener(0x1000C, new ui::EventCBListener(onRichTextTouchUp, NULL), false);
		rt->AddEventListener(0x1000D, new ui::EventCBListener(onRichTextTouchDown, NULL), false);
		rt->AddEventListener(0x10010, new ui::EventCBListener(onRichTextTouchUp, NULL), false);
		rt->AddEventListener(0x10001, new ui::EventCBListener(onRichTextTouchDown, NULL), false);
		rt->AddEventListener(0x10002, new ui::EventCBListener(onRichTextTouchUp, NULL), false);
		rt->AddEventListener(0x10003, new ui::EventCBListener(onRichTextTouchDown, NULL), false);
	}
	return 0;
}
