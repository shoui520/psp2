/*
 * content_manager_ui.cpp: Core UI helpers, page navigation, and widget utilities
 * for SceContentManager (vs0:app/NPXS10026/eboot.bin, 3.650.011-TOOL 0x8100d38c..0x8100f7d6).
 */
#include <std/string>

namespace paf {

template<>
basic_string<char, char_traits<char>, allocator<char> >::~basic_string()
{
	if (ptr != &empty_string)
		alloc.deallocate(ptr, count + 1);
#ifndef PAF_BUILD_2014
	ptr = (char *)-1;
	count = (size_type)-1;
#endif
}

}

#include "content_manager_ui.h"
#include "content_manager_shell_ui.h"
#include "content_manager_pages.h"

#include <appmgr.h>
#include <common/char_encoding.h>
#include <file/openurl.h>
#include <file/localfile.h>
#include <graphics/drawobj/text_obj.h>
#include <graphics/text/text_layout.h>
#include <graphics/text/text_style.h>
#include <job/job.h>
#include <system/system.h>
#include <timer/timer.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include <widget/w_scroll_view_base.h>
#include <widget/core/show_held.h>
#include <std/string.h>

#include "shell_svc/shell_util.h"

#include "appinfo_sclient_g.h"
#include "livespace_db_internal.h"

extern "C" int32_t sceAppMgrUmount(const char *mountPoint);

paf::Plugin *g_cmPlugin = NULL;
paf::ui::Scene *g_cmHeaderScene = NULL;
paf::ui::Scene *g_cmFooterScene = NULL;
paf::ui::Widget *g_cmBusyIndicator = NULL;
paf::ui::Scene *g_cmCurrentPage = NULL;
paf::ui::Scene *g_cmPrevPage = NULL;
paf::IDParam g_cmCurrentPageId;
paf::math::v4 g_cmScreenSize(960.0f, 544.0f, 0.0f, 0.0f);
paf::IDParam g_cmPrevPageId;
paf::wstring g_cmTitleText(L"");
int g_cmHostType = 0;
int g_cmTransferDir = 0;
char g_cmCurrentPath[0x40];
bool g_cmHasSavedScrollY = false;
float g_cmSavedScrollY = 0.0f;
int g_cmPageMode = 0;

struct CmHostResource {
	paf::IDParam widget;
	paf::IDParam resource[3];
};

/* 0x810CFAB4: 5 rows x 4 IDParams (stride 0x40) */
static const CmHostResource s_pageTitleTable[5] = {
	{ paf::IDParam(0x142DDFCEu), { paf::IDParam(0x0AD0C22Fu), paf::IDParam(0x4BD8435Au), paf::IDParam(0x7D7F3541u) } },
	{ paf::IDParam(0x67A0BF77u), { paf::IDParam(0xD1B68A06u), paf::IDParam(0x3AB23104u), paf::IDParam(0x99118D6Fu) } },
	{ paf::IDParam(0x0E23AD3Fu), { paf::IDParam(0x7366C5FAu), paf::IDParam(0x1DFBAE4Eu), paf::IDParam(0x5D025D13u) } },
	{ paf::IDParam(0x01CB3BBFu), { paf::IDParam(0x7366C5FAu), paf::IDParam(0x1DFBAE4Eu), paf::IDParam(0x5D025D13u) } },
	{ paf::IDParam(0x896E6853u), { paf::IDParam(0x7366C5FAu), paf::IDParam(0x1DFBAE4Eu), paf::IDParam(0x5D025D13u) } },
};

/* 0x810CFBF4: 3 rows x 4 IDParams (stride 0x40) */
static const CmHostResource s_pageIconTable[3] = {
	{ paf::IDParam(0x865A370Bu), { paf::IDParam(0x44A97800u), paf::IDParam(0x46C0B5EDu), paf::IDParam(0xA9076561u) } },
	{ paf::IDParam(0x4C8BCABBu), { paf::IDParam(0x44A97800u), paf::IDParam(0x46C0B5EDu), paf::IDParam(0xA9076561u) } },
	{ paf::IDParam(0x0FDA4581u), { paf::IDParam(0x44A97800u), paf::IDParam(0x46C0B5EDu), paf::IDParam(0xA9076561u) } },
};

paf::intrusive_ptr<paf::graph::Surface> g_cmSurfNPXS10009;
paf::intrusive_ptr<paf::graph::Surface> g_cmSurfNPXS10004;
paf::intrusive_ptr<paf::graph::Surface> g_cmSurfNPXS10010;

/* 0x810cb420 */
const paf::InitEventFunctionEntry g_cmPageInitEventHandlers[9] = {
	{ paf::IDParam(0x5BC245F4u), cmOnPageCreated },
	{ paf::IDParam(0xE8F15A1Cu), cmOnPageCreated },
	{ paf::IDParam(0x5E5BC488u), cmOnPageCreated },
	{ paf::IDParam(0xC50D20F8u), cmOnPageCreated },
	{ paf::IDParam(0xC9C8D9C4u), cmOnPageCreated },
	{ paf::IDParam(0x5E9535B3u), cmOnPageCreated },
	{ paf::IDParam(0x71902819u), cmOnPageCreated },
	{ paf::IDParam(0x6562D2C6u), cmOnPageCreated },
	{ paf::IDParam(0u), NULL },
};

struct CmAppIconEntry {
	const char *appId;
	uint32_t widgetHash;
	paf::intrusive_ptr<paf::graph::Surface> *surface;
};

/* 0x810beedc */
static const CmAppIconEntry s_appIconTable[3] = {
	{ "NPXS10010", 0x09E83086u, &g_cmSurfNPXS10010 },
	{ "NPXS10009", 0x9FAB9F91u, &g_cmSurfNPXS10009 },
	{ "NPXS10004", 0xE1A6FA13u, &g_cmSurfNPXS10004 },
};

/* 0x81012b08 */
static void cmReleaseShowHoldCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)e;
	(void)userData;
	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
	if (paf::ui::IsShowHeld(w) == 1)
		ScePafWidget_A96A0B4A(w, -1);
}

/* 0x81012b22 */
static void cmClosePageTimeoutCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	paf::Plugin::PageCloseParam param;
	paf::IDParam id(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(userData)));
	g_cmPlugin->PageClose(id, param);
}

/* 0x81010fc2 */
static void cmDeferredAutoFitCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)e;
	paf::ui::Text *text = static_cast<paf::ui::Text *>(self);
	float *outFontSize = static_cast<float *>(userData);
	if (text != NULL) {
		paf::math::v2 bounds;
		float fontSize = 0.0f;
		text->GetBounds(bounds);
		text->GetStyleAttribute(paf::graph::TextStyleAttribute_Point, 0, fontSize);
		if (bounds.extract_y() > text->GetSize(0)->extract_y()) {
			scePafWidgetSetFontSize(text, fontSize - 1.0f, paf::graph::TextStyleAttribute_Point, 0, 0);
			return;
		}
		if (outFontSize != NULL)
			*outFontSize = fontSize;
		text->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f), NULL, paf::ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
		if (text->m_show_alpha == 0.0f) {
			paf::Timer *t = new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL);
			text->Show(0xFF, t, NULL, 0.0f);
		}
	}
	text->DeleteEventCallback(0x100004, NULL, NULL);
}

/* 0x8100d38c */
int cmLoadSurfaceFromUrl(const paf::string &url, paf::intrusive_ptr<paf::graph::Surface> *outSurf)
{
	paf::OpenUrl openUrl;
	openUrl.RegisterOpenFunc(paf::LocalFile::OpenUrl);
	int32_t openErr = 0;
	paf::common::SharedPtr<paf::File> file = openUrl.Open(url.c_str(), 1, 0, &openErr);
	if (openErr < 0)
		return openErr;

	paf::graph::Surface::LoadOption opt;
	opt.decode_heap = g_cmPlugin->m_private_heap;
	opt.data_load_heap = g_cmPlugin->m_private_heap;
	opt.extra_flag = true;
	paf::intrusive_ptr<paf::graph::Surface> surf =
		paf::graph::Surface::Load(g_cmPlugin->m_surface_pool, file, &opt);
	*outSurf = surf;
	if (opt.error < 0)
		return opt.error;
	if (outSurf->get() == NULL)
		return -1;
	return 0;
}

class CmMediaIconLoadJob : public paf::job::JobItem {
public:
	typedef void (*DoneCallback)(int32_t result, const char *titleId, uint32_t widgetHash,
				     CmMediaIconLoadJob *job);

	CmMediaIconLoadJob(const char *titleId, uint32_t widgetHash, DoneCallback cb)
		: paf::job::JobItem("Job_CreateMediaIconSurface", NULL),
		  m_titleId(titleId),
		  m_widgetHash(widgetHash),
		  m_onDone(cb)
	{
	}

	/* 0x8109c710 / 0x8109c734 */
	virtual ~CmMediaIconLoadJob()
	{
	}

	/* 0x8109c75c */
	virtual int Run()
	{
		if (!IsCanceled())
			return cmLoadAppIconSurface(m_titleId, &m_surface);
		return 0;
	}

	/* 0x8109c77c */
	virtual void Finish(int result)
	{
		if (m_onDone != NULL)
			m_onDone(result, m_titleId, m_widgetHash, this);
	}

	const char *m_titleId;
	uint32_t m_widgetHash;
	DoneCallback m_onDone;
	paf::intrusive_ptr<paf::graph::Surface> m_surface;
};

static float s_savedFontSizeHost = 0.0f;
static float s_savedFontSizeImport = 0.0f;
static float s_savedFontSizeExport = 0.0f;
static float s_savedFontSizeStorage = 0.0f;
static float s_savedFontSizeStorageImp = 0.0f;

/* 0x8100d672 */
void cmOnAppIconLoaded(int32_t result, const char *titleId, uint32_t idHash, CmMediaIconLoadJob *job)
{
	(void)result;
	(void)titleId;
	if (job == NULL)
		return;
	for (int i = 0; i < 3; ++i) {
		if (idHash != s_appIconTable[i].widgetHash)
			continue;
		if (s_appIconTable[i].surface != NULL)
			*s_appIconTable[i].surface = job->m_surface;
		if (g_cmCurrentPage != NULL) {
			paf::ui::Widget *child = g_cmCurrentPage->FindChild(paf::IDParam(s_appIconTable[i].widgetHash), 0);
			if (child != NULL) {
				child->SetTexture(*s_appIconTable[i].surface);
				paf::Timer *t = new paf::Timer(400.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL);
				child->Show(0xFF, t, NULL, 0.0f);
			}
		}
		break;
	}
}

/* 0x8100d808 */
paf::ui::Widget *cmShowBackButton(float delay)
{
	paf::ui::Widget *btn = g_cmHeaderScene->FindChild(paf::IDParam(0xA97AFCDAu), 0);
	if (btn != NULL)
		ScePafWidget_44B22ACA(btn, (paf::common::transition::Type)13, delay, NULL, NULL);
	return btn;
}

/* 0x8100d8ba */
paf::ui::Widget *cmHideBackButton(float delay)
{
	paf::ui::Widget *btn = g_cmHeaderScene->FindChild(paf::IDParam(0xA97AFCDAu), 0);
	if (btn != NULL)
		ScePafWidget_F1176ACC(btn, (paf::common::transition::Type)13, delay, NULL, NULL);
	return btn;
}

/* 0x8100d96c */
paf::ui::Widget *cmGetFooterButton(int buttonId)
{
	paf::ui::Widget *result = NULL;
	if (g_cmFooterScene == NULL)
		return NULL;
	if (buttonId == CM_FOOTER_BUTTON_OK)
		result = g_cmFooterScene->FindChild(paf::IDParam(0xAF579D06u), 0);
	if (buttonId == CM_FOOTER_BUTTON_CANCEL)
		result = g_cmFooterScene->FindChild(paf::IDParam(0x52204697u), 0);
	if (buttonId == CM_FOOTER_BUTTON_THIRD)
		result = g_cmFooterScene->FindChild(paf::IDParam(0x2FFB9B42u), 0);
	return result;
}

/* 0x8100dafc */
void cmHideFooterButton(paf::ui::Widget *button)
{
	if (button == NULL)
		return;
	static_cast<paf::ui::ButtonBase *>(button)->Disable(false);
	paf::Timer *t = new paf::Timer(200.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL);
	button->Hide(0xFF, t, NULL, 0.0f);
}

/* 0x8100dbbc */
void cmHideFooterButtonImmediate(paf::ui::Widget *button)
{
	if (button == NULL)
		return;
	static_cast<paf::ui::ButtonBase *>(button)->Disable(false);
	button->Show(0xFF, NULL, NULL, 0.0f);
}

/* 0x8100dc08 */
void cmShowFooterButtonImmediate(paf::ui::Widget *button)
{
	if (button == NULL)
		return;
	static_cast<paf::ui::ButtonBase *>(button)->Enable(false);
	button->Show(0xFF, NULL, NULL, 0.0f);
}

/* 0x8100dc54 */
void cmShowFooterButton(paf::ui::Widget *button)
{
	if (button == NULL)
		return;
	static_cast<paf::ui::ButtonBase *>(button)->Enable(false);
	paf::Timer *t = new paf::Timer(200.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL);
	button->Show(0xFF, t, NULL, 0.0f);
}

/* 0x8100dcfe */
void cmReleaseFooterFocus(void)
{
	paf::ui::Widget *btn;
	btn = cmGetFooterButton(CM_FOOTER_BUTTON_CANCEL);
	if (btn != NULL)
		btn->ReleaseFocus();
	btn = cmGetFooterButton(CM_FOOTER_BUTTON_THIRD);
	if (btn != NULL)
		btn->ReleaseFocus();
	btn = cmGetFooterButton(CM_FOOTER_BUTTON_OK);
	if (btn != NULL)
		btn->ReleaseFocus();
}

/* 0x8100dd2c */
void cmFitTextFontSize(paf::ui::Text *text, float *outFontSize)
{
	if (text == NULL)
		return;
	paf::wstring str;
	text->GetString(str);
	paf::graph::TextStyle style;
	text->GetStyle(0, style);
	float maxWidth = text->GetSize(0)->extract_x();
	float fontSize = 0.0f;
	text->GetStyleAttribute(paf::graph::TextStyleAttribute_Point, 0, fontSize);

	paf::graph::TextLayout *layout = new paf::graph::TextLayout(NULL, NULL);
	if (layout != NULL) {
		layout->SetString(str);
		layout->SetStyle(0, 0, style);
		layout->SetLayoutAttribute(paf::graph::TextLayoutAttribute_WordWrap, false);
		layout->SetLayoutAttribute(paf::graph::TextLayoutAttribute_Ellipsis, false);
		layout->Update(NULL, NULL, NULL);
		for (;;) {
			paf::math::v2 bounds(0.0f, 0.0f);
			layout->GetBounds(bounds);
			if (bounds.extract_x() <= maxWidth)
				break;
			fontSize -= 1.0f;
			layout->SetStyleAttribute(paf::graph::TextStyleAttribute_Point, 0, 0, fontSize);
			layout->Update(NULL, NULL, NULL);
			if (bounds.extract_x() <= 0.0f || fontSize <= 0.0f)
				break;
		}
		delete layout;
	}

	if (fontSize > 0.0f) {
		scePafWidgetSetFontSize(text, fontSize, paf::graph::TextStyleAttribute_Point, 0, 0);
		if (outFontSize != NULL)
			*outFontSize = fontSize;
	}
}

/* 0x8100deb0 */
void cmUpdateTextAutoFit(paf::ui::Text *text, float *outFontSize)
{
	if (text == NULL)
		return;
	if (outFontSize != NULL && *outFontSize > 0.0f) {
		scePafWidgetSetFontSize(text, *outFontSize, paf::graph::TextStyleAttribute_Point, 0, 0);
		return;
	}
	text->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, paf::ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
	cmFitTextFontSize(text, outFontSize);
	text->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f), NULL, paf::ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
	if (text->m_show_alpha == 0.0f) {
		paf::Timer *t = new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL);
		text->Show(0xFF, t, NULL, 0.0f);
	}
}

/* 0x8100e00e */
void cmSetTextAndAutoFit(paf::ui::Text *text, const paf::wstring &str, float *outFontSize)
{
	if (text == NULL)
		return;
	text->SetString(str);
	if (outFontSize != NULL && *outFontSize > 0.0f) {
		scePafWidgetSetFontSize(text, *outFontSize, paf::graph::TextStyleAttribute_Point, 0, 0);
		return;
	}
	text->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, paf::ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
	cmFitTextFontSize(text, outFontSize);
	text->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f), NULL, paf::ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
	if (text->m_show_alpha == 0.0f) {
		paf::Timer *t = new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL);
		text->Show(0xFF, t, NULL, 0.0f);
	}
}

/* 0x8100e17e */
void cmSetTextAutoFitDeferred(paf::ui::Text *text, float *outFontSize)
{
	if (text == NULL)
		return;
	if (outFontSize != NULL && *outFontSize > 0.0f) {
		scePafWidgetSetFontSize(text, *outFontSize, paf::graph::TextStyleAttribute_Point, 0, 0);
		return;
	}
	text->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, paf::ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
	text->AddEventListener(0x100004, new paf::ui::EventCBListener(cmDeferredAutoFitCB, outFontSize), true);
}

/* 0x8100e23e */
void cmUpdateTitleForWidget(const paf::IDParam &id)
{
	for (int i = 0; i < 5; ++i) {
		if (id.m_idhash == s_pageTitleTable[i].widget.m_idhash) {
			if (g_cmHostType <= 0) {
				g_cmTitleText.assign(L"NONE");
			} else {
				const wchar_t *str = g_cmPlugin->GetString(s_pageTitleTable[i].resource[g_cmHostType - 1]);
				g_cmTitleText.assign(str, str != NULL ? sce_paf_wcslen(str) : 0);
			}
		}
	}
	paf::ui::Widget *title = g_cmHeaderScene->FindChild(paf::IDParam(0x0E23AD3Fu), 0);
	if (title != NULL)
		title->SetString(g_cmTitleText);
}

/* 0x8100e3a2 */
void cmSetTitleTextId(const paf::IDParam &id)
{
	const wchar_t *str = g_cmPlugin->GetString(id);
	g_cmTitleText.assign(str, str != NULL ? sce_paf_wcslen(str) : 0);
}

/* 0x8100e3d6 */
void cmApplyHostTypeUi(int hostType)
{
	g_cmHostType = hostType;
	if (g_cmCurrentPage == NULL)
		return;
	for (int i = 0; i < 5; ++i) {
		paf::ui::Widget *child = g_cmCurrentPage->FindChild(s_pageTitleTable[i].widget, 0);
		if (child != NULL && hostType > 0) {
			const wchar_t *str = g_cmPlugin->GetString(s_pageTitleTable[i].resource[hostType - 1]);
			paf::wstring ws;
			ws.assign(str, str != NULL ? sce_paf_wcslen(str) : 0);
			child->SetString(ws);
		}
	}
	for (int i = 0; i < 3; ++i) {
		paf::ui::Widget *child = g_cmCurrentPage->FindChild(s_pageIconTable[i].widget, 0);
		if (child != NULL) {
			if (hostType > 0) {
				paf::intrusive_ptr<paf::graph::Surface> tex =
					g_cmPlugin->GetTexture(s_pageIconTable[i].resource[hostType - 1]);
				child->SetTexture(tex);
			} else {
				paf::intrusive_ptr<paf::graph::Surface> empty;
				child->SetTexture(empty);
			}
		}
	}
	if (g_cmCurrentPageId.m_idhash == paf::IDParam(0x5BC245F4u).m_idhash) {
		const wchar_t *str = g_cmPlugin->GetString(paf::IDParam(0x7DC5822Fu));
		g_cmTitleText.assign(str, str != NULL ? sce_paf_wcslen(str) : 0);
	}
	if (g_cmCurrentPageId.m_idhash == paf::IDParam(0x5E5BC488u).m_idhash) {
		paf::IDParam titleId(0x0E23AD3Fu);
		for (int i = 0; i < 5; ++i) {
			if (titleId.m_idhash == s_pageTitleTable[i].widget.m_idhash) {
				if (g_cmHostType <= 0) {
					g_cmTitleText.assign(L"NONE");
				} else {
					const wchar_t *str = g_cmPlugin->GetString(s_pageTitleTable[i].resource[g_cmHostType - 1]);
					g_cmTitleText.assign(str, str != NULL ? sce_paf_wcslen(str) : 0);
				}
			}
		}
	}
	paf::ui::Widget *title = g_cmHeaderScene->FindChild(paf::IDParam(0x0E23AD3Fu), 0);
	if (title != NULL)
		title->SetString(g_cmTitleText);
}

/* 0x8100e7ea */
void cmSetTransferState(int hostType, int transferDir, const char *path)
{
	g_cmHostType = hostType;
	g_cmTransferDir = transferDir;
	sce_paf_memset(g_cmCurrentPath, 0, sizeof(g_cmCurrentPath));
	sce_paf_strncpy(g_cmCurrentPath, path, sizeof(g_cmCurrentPath) - 1);
}

/* 0x8100e820 */
void cmShowWidgetHeld(paf::ui::Widget *widget)
{
	if (paf::ui::IsShowHeld(widget) == 0)
		ScePafWidget_A96A0B4A(widget, 1);
}

/* 0x8100e836 */
void cmHideWidgetHeld(paf::ui::Widget *widget)
{
	if (paf::ui::IsShowHeld(widget) == 1)
		ScePafWidget_A96A0B4A(widget, -1);
}

/* 0x8100e84e */
void cmShrinkTextToFitOnce(paf::ui::Text *text)
{
	if (text == NULL || !text->IsInherit(paf::ui::Text::TypeName()))
		return;
	paf::graph::TextStyle style;
	paf::graph::TextObj *textObj = NULL;
	if (text->GetDrawObj(0) != NULL && text->GetDrawObj(0)->IsInherit(paf::graph::TextObj::DrawObjType())) {
		textObj = static_cast<paf::graph::TextObj *>(text->GetDrawObj(0));
		if (textObj != NULL)
			textObj->GetStyle(0, style);
	}
	float maxWidth = text->GetSize(0)->extract_x();
	float targetSize = 28.0f;
	float layoutWidth = 0.0f;
	paf::wstring str;
	text->GetString(str);
	paf::graph::TextLayout *layout = new paf::graph::TextLayout(NULL, NULL);
	if (layout != NULL) {
		layout->SetStyle(0, 0, style);
		layout->SetStyleAttribute(paf::graph::TextStyleAttribute_Point, 0, 0, 28.0f);
		layout->SetString(str);
		layout->Update(NULL, NULL, NULL);
		paf::math::v2 bounds;
		layout->GetBounds(bounds);
		layoutWidth = bounds.extract_x();
		delete layout;
	}
	if (maxWidth < layoutWidth)
		targetSize = 24.0f;
	if (textObj != NULL)
		textObj->SetStyleAttribute(paf::graph::TextStyleAttribute_Point, 0, 0, targetSize);
}

/* 0x8100e9c2 */
void cmRefreshBackupBannerIcon(paf::ui::Widget *root)
{
	if (root == NULL)
		return;
	paf::ui::Widget *icon = root->FindChild(paf::IDParam(0x9DE823CCu), 0);
	if (icon == NULL)
		return;
	icon->Hide(0xFF, NULL, NULL, 0.0f);
	paf::intrusive_ptr<paf::graph::Surface> tex =
		g_cmPlugin->GetTexture(paf::IDParam(0x2EC3466Au));
	icon->SetTexture(tex);
	icon->Show(0xFF, NULL, NULL, 0.0f);
}

/* 0x8100eb60 */
void cmOpenPageCore(const paf::IDParam &pageId, int transitionMode)
{
	if (g_cmCurrentPageId.m_idhash == pageId.m_idhash)
		return;
	paf::Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = g_cmPageMode + 2;
	g_cmCurrentPageId = pageId;
	paf::ui::Scene *scene = g_cmPlugin->PageOpen(pageId, openParam);
	g_cmCurrentPage = scene;
	if (scene != NULL) {
		cmShowWidgetHeld(scene);
		paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		if (transitionMode == 0) {
			g_cmCurrentPage->SetPos(zero, NULL, paf::ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
			float t = ScePafCommon_6CF3A3C8(0.0f, g_cmCurrentPage, (paf::common::transition::Type)22, false, false);
			g_cmCurrentPage->SetTimerListener(0x1000000, t,
				new paf::ui::EventCBListener(cmReleaseShowHoldCB,
					reinterpret_cast<void *>(static_cast<uintptr_t>(g_cmCurrentPageId.m_idhash))));
		} else if (transitionMode == 1) {
			g_cmCurrentPage->SetPos(zero, NULL, paf::ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
			float t = ScePafCommon_B48C9BDC(0.0f, g_cmCurrentPage, (paf::common::transition::Type)23, false, false);
			g_cmCurrentPage->SetTimerListener(0x1000000, t,
				new paf::ui::EventCBListener(cmReleaseShowHoldCB,
					reinterpret_cast<void *>(static_cast<uintptr_t>(g_cmCurrentPageId.m_idhash))));
		} else if (transitionMode == 3) {
			float t = ScePafCommon_6CF3A3C8(0.0f, g_cmCurrentPage, (paf::common::transition::Type)0, false, false);
			g_cmCurrentPage->SetTimerListener(0x1000000, t,
				new paf::ui::EventCBListener(cmReleaseShowHoldCB,
					reinterpret_cast<void *>(static_cast<uintptr_t>(g_cmCurrentPageId.m_idhash))));
		}
		g_cmCurrentPage->Show(0xFF, NULL, NULL, 0.0f);
	}
}

/* 0x8100ee1a */
void cmCloseCurrentPageCore(int transitionMode)
{
	if (g_cmCurrentPage == NULL)
		return;
	cmShowWidgetHeld(g_cmCurrentPage);
	if (g_cmCurrentPageId.m_idhash == paf::IDParam(0x5E5BC488u).m_idhash ||
	    g_cmCurrentPageId.m_idhash == paf::IDParam(0x5BC245F4u).m_idhash) {
		paf::ui::Widget *scroll = g_cmCurrentPage->FindChild(paf::IDParam(0xE559DA5Du), 0);
		if (scroll != NULL) {
			paf::math::v2 focus = static_cast<paf::ui::ScrollViewBase *>(scroll)->GetViewFocus();
			g_cmHasSavedScrollY = true;
			g_cmSavedScrollY = focus.extract_y();
		}
	}
	g_cmPrevPage = g_cmCurrentPage;
	g_cmPrevPageId = g_cmCurrentPageId;
	if (transitionMode == 0) {
		float t = ScePafCommon_6CF3A3C8(0.0f, g_cmPrevPage, (paf::common::transition::Type)25, false, false);
		g_cmPrevPage->SetTimerListener(0x1000000, t,
			new paf::ui::EventCBListener(cmClosePageTimeoutCB,
				reinterpret_cast<void *>(static_cast<uintptr_t>(g_cmPrevPageId.m_idhash))));
	} else if (transitionMode == 1) {
		float t = ScePafCommon_B48C9BDC(0.0f, g_cmPrevPage, (paf::common::transition::Type)22, false, false);
		g_cmPrevPage->SetTimerListener(0x1000000, t,
			new paf::ui::EventCBListener(cmClosePageTimeoutCB,
				reinterpret_cast<void *>(static_cast<uintptr_t>(g_cmPrevPageId.m_idhash))));
	} else if (transitionMode == 3) {
		float t = ScePafCommon_B48C9BDC(0.0f, g_cmPrevPage, (paf::common::transition::Type)0, false, false);
		g_cmPrevPage->SetTimerListener(0x1000000, t,
			new paf::ui::EventCBListener(cmClosePageTimeoutCB,
				reinterpret_cast<void *>(static_cast<uintptr_t>(g_cmPrevPageId.m_idhash))));
	}
	g_cmCurrentPage = NULL;
	g_cmCurrentPageId.m_idhash = 0;
}

/* 0x8100f1a0 */
void cmSwitchPage(const paf::IDParam &pageId, int transitionMode)
{
	if (g_cmCurrentPageId.m_idhash == pageId.m_idhash)
		return;
	if (g_cmCurrentPage != NULL) {
		g_cmPrevPage = g_cmCurrentPage;
		g_cmPrevPageId = g_cmCurrentPageId;
		if (g_cmPrevPage != NULL)
			cmCloseCurrentPageCore(transitionMode);
	}
	cmOpenPageCore(pageId, transitionMode);
	cmApplyHostTypeUi(g_cmHostType);
}

/* 0x8100f262 */
void cmSwitchBackToPrevPage(int transitionMode)
{
	paf::IDParam prevId = g_cmPrevPageId;
	if (g_cmCurrentPageId.m_idhash == prevId.m_idhash)
		return;
	if (g_cmCurrentPage != NULL) {
		g_cmPrevPage = g_cmCurrentPage;
		g_cmPrevPageId = g_cmCurrentPageId;
		if (g_cmPrevPage != NULL)
			cmCloseCurrentPageCore(transitionMode);
	}
	cmOpenPageCore(prevId, transitionMode);
	cmApplyHostTypeUi(g_cmHostType);
}

/* 0x8100f354 */
void cmResetAndOpenRootPage(int transitionMode)
{
	paf::Plugin::PageCloseParam closeParam;
	if (g_cmCurrentPageId.m_idhash != 0 &&
	    g_cmCurrentPageId.m_idhash != paf::IDParam(0xC9C8D9C4u).m_idhash) {
		if (g_cmPrevPageId.m_idhash == paf::IDParam(0xC9C8D9C4u).m_idhash)
			g_cmPlugin->PageClose(g_cmPrevPageId, closeParam);
		g_cmPlugin->PageClose(g_cmCurrentPageId, closeParam);
		g_cmCurrentPageId.m_idhash = 0;
		g_cmCurrentPage = NULL;
	}
	paf::IDParam rootId(0xC9C8D9C4u);
	if (g_cmCurrentPageId.m_idhash != rootId.m_idhash) {
		if (g_cmCurrentPage != NULL) {
			g_cmPrevPage = g_cmCurrentPage;
			g_cmPrevPageId = g_cmCurrentPageId;
			if (g_cmPrevPage != NULL)
				cmCloseCurrentPageCore(transitionMode);
		}
		cmOpenPageCore(rootId, transitionMode);
		cmApplyHostTypeUi(g_cmHostType);
	}
}

/* 0x8100f5a8 */
void cmShowBusyIndicator(float time, float delay)
{
	if (g_cmBusyIndicator == NULL)
		return;
	g_cmBusyIndicator->SetMetaAlpha(delay, NULL, paf::ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	if (time > 0.0f) {
		paf::Timer *t = new paf::Timer(time, paf::Timer::FUNC_LINEAR, 0, -1, NULL);
		g_cmBusyIndicator->Show(0xFF, t, NULL, 0.0f);
	} else {
		g_cmBusyIndicator->Show(0xFF, NULL, NULL, 0.0f);
	}
}

/* 0x8100f6cc */
void cmHideBusyIndicator(float time)
{
	if (g_cmBusyIndicator == NULL)
		return;
	if (time > 0.0f) {
		paf::Timer *t = new paf::Timer(time, paf::Timer::FUNC_LINEAR, 0, -1, NULL);
		g_cmBusyIndicator->Hide(0xFF, t, NULL, 0.0f);
	} else {
		g_cmBusyIndicator->Hide(0xFF, NULL, NULL, 0.0f);
	}
}

/* 0x81011124 */
void cmLookupPageTitleForId(const paf::IDParam &id, paf::wstring *outTitle)
{
	for (int i = 0; i < 5; ++i) {
		if (id.m_idhash == s_pageTitleTable[i].widget.m_idhash) {
			if (g_cmHostType <= 0) {
				outTitle->assign(L"NONE");
			} else {
				const wchar_t *str = g_cmPlugin->GetString(s_pageTitleTable[i].resource[g_cmHostType - 1]);
				outTitle->assign(str, str != NULL ? sce_paf_wcslen(str) : 0);
			}
		}
	}
}

/* 0x810111b0 */
static void cmRestoreScrollPosCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)e;
	(void)userData;
	paf::ui::ScrollViewBase *sv = static_cast<paf::ui::ScrollViewBase *>(self);
	if (sv == NULL)
		return;
	if (g_cmHasSavedScrollY) {
		sv->SetViewFocus(paf::math::v2(0.0f, g_cmSavedScrollY), NULL, true, false);
	} else {
		float viewH = sv->m_view_size.extract_y();
		float contentH = sv->GetSize(0)->extract_y();
		float diff = viewH - contentH;
		if (diff > 0.0f)
			sv->SetViewFocus(paf::math::v2(0.0f, diff * 0.5f), NULL, true, false);
	}
	sv->Show(0xFF, NULL, NULL, 0.0f);
}

/* 0x810112a2 */
static void cmScheduleRestoreScrollFocusCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)e;
	(void)userData;
	self->SetTimerListener(0x1000000, 0.0f, new paf::ui::EventCBListener(cmRestoreScrollPosCB, NULL));
	self->DeleteEventCallback(0x100008, NULL, NULL);
}

#pragma control %push autoinlinesize=0
/* 0x810114a8 */
void cmOnPageCreated(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userData)
{
	paf::ui::Scene *scene = static_cast<paf::ui::Scene *>(self);
	paf::IDParam pageId(scene->m_name);
	if (pageId.m_idhash == 0)
		return;

	const CmPageEventEntry *table = static_cast<const CmPageEventEntry *>(g_cmPageEventTable);
	for (int i = 0; table[i].callback != NULL; ++i) {
		paf::ui::Widget *w = scene->FindChild(paf::IDParam(table[i].widgetHash), 0);
		if (w != NULL)
			w->SetEventCallback(0x10000008, table[i].callback, NULL);
	}

	/* 0x810bef24 */
	static const uint32_t kHitBoxButtons[13] = {
		0xDA071F41u, 0xA6A662A8u, 0x90EB64ADu, 0x6C933F1Du,
		0x30FABC60u, 0x86F363C5u, 0x7ECF65A5u, 0x502C3EB9u,
		0xCFBE99C0u, 0xCF1E1298u, 0xF23E3708u, 0x20D590EBu,
		0xFDD22D87u,
	};
	for (int i = 0; i < 13; ++i) {
		paf::ui::Widget *w = scene->FindChild(paf::IDParam(kHitBoxButtons[i]), 0);
		if (w != NULL && w->IsInherit(paf::ui::Button::TypeName())) {
			paf::math::v4 hitSize = w->GetHitBoxSize(0);
			hitSize.set_x(960.0f);
			w->SetHitBox(3, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), hitSize);
		}
	}

	if (pageId.m_idhash == paf::IDParam(0x5BC245F4u).m_idhash ||
	    pageId.m_idhash == paf::IDParam(0x5E5BC488u).m_idhash ||
	    pageId.m_idhash == paf::IDParam(0xE8F15A1Cu).m_idhash) {
		paf::ui::Widget *backBtn = cmShowBackButton(350.0f);
		paf::ui::Widget *btnBox = g_cmCurrentPage->FindChild(paf::IDParam(0xAA64FEBFu), 0);
		if (backBtn != NULL && btnBox != NULL) {
			ScePafWidget_00AA6519(btnBox);
			btnBox->SetFocusDirectionWidget(2, backBtn);
			backBtn->DeleteEventCallback(0x40001,
				reinterpret_cast<paf::ui::HandlerCB>(cmLinkBackButtonToButtonBox), NULL);
			backBtn->AddEventListener(0x40001, new paf::ui::EventCBListener(
				reinterpret_cast<paf::ui::HandlerCB>(cmLinkBackButtonToButtonBox), NULL), true);
			backBtn->ReleaseFocus();
		}
	} else if (pageId.m_idhash == paf::IDParam(0xC9C8D9C4u).m_idhash) {
		paf::ui::Widget *backBtn = cmShowBackButton(350.0f);
		if (backBtn != NULL) {
			backBtn->DeleteEventCallback(0x40001,
				reinterpret_cast<paf::ui::HandlerCB>(cmLinkBackButtonToButtonBox), NULL);
			backBtn->ReleaseFocus();
		}
	} else {
		paf::ui::Widget *backBtn = cmHideBackButton(0.0f);
		if (backBtn != NULL) {
			backBtn->DeleteEventCallback(0x40001,
				reinterpret_cast<paf::ui::HandlerCB>(cmLinkBackButtonToButtonBox), NULL);
			backBtn->ReleaseFocus();
		}
	}

	paf::ui::Widget *hostname = scene->FindChild(paf::IDParam(0x709381E9u), 0);
	if (hostname != NULL) {
		paf::string hostStr(g_cmCurrentPath);
		paf::wstring wideHost;
		paf::common::Utf8ToUtf16(hostStr, &wideHost, 0);
		if (wideHost.empty())
			cmLookupPageTitleForId(paf::IDParam(0x0E23AD3Fu), &wideHost);
		hostname->SetString(wideHost);
	}

	paf::ui::Widget *textWidget;
	textWidget = scene->FindChild(paf::IDParam(0x1B3B9AD8u), 0);
	if (textWidget != NULL) {
		cmUpdateTextAutoFit(static_cast<paf::ui::Text *>(textWidget), &s_savedFontSizeHost);
		paf::ui::Widget *hostCaption = scene->FindChild(paf::IDParam(0xF9BE0F8Au), 0);
		if (hostCaption != NULL)
			cmUpdateTextAutoFit(static_cast<paf::ui::Text *>(hostCaption),
					    s_savedFontSizeHost == 0.0f ? NULL : &s_savedFontSizeHost);
	}
	textWidget = scene->FindChild(paf::IDParam(0x896E6853u), 0);
	if (textWidget != NULL) {
		float *pSize = (g_cmHostType == 1) ? &s_savedFontSizeExport : &s_savedFontSizeImport;
		cmUpdateTextAutoFit(static_cast<paf::ui::Text *>(textWidget), pSize);
		paf::ui::Widget *dirCaption = scene->FindChild(paf::IDParam(0x01CB3BBFu), 0);
		if (dirCaption != NULL)
			cmUpdateTextAutoFit(static_cast<paf::ui::Text *>(dirCaption),
					    *pSize == 0.0f ? NULL : pSize);
	}
	textWidget = scene->FindChild(paf::IDParam(0xE8F16E8Bu), 0);
	if (textWidget != NULL)
		cmUpdateTextAutoFit(static_cast<paf::ui::Text *>(textWidget), &s_savedFontSizeStorage);
	textWidget = scene->FindChild(paf::IDParam(0xA9570A09u), 0);
	if (textWidget != NULL) {
		cmUpdateTextAutoFit(static_cast<paf::ui::Text *>(textWidget), &s_savedFontSizeStorageImp);
		paf::ui::Widget *storageExpText = scene->FindChild(paf::IDParam(0x5534401Eu), 0);
		if (storageExpText != NULL)
			cmUpdateTextAutoFit(static_cast<paf::ui::Text *>(storageExpText),
					    s_savedFontSizeStorageImp == 0.0f ? NULL : &s_savedFontSizeStorageImp);
	}

	paf::ui::Widget *w = NULL;
	if (pageId.m_idhash == paf::IDParam(0x5BC245F4u).m_idhash) {
		w = scene->FindChild(paf::IDParam(0xE559DA5Du), 0);
		if (w != NULL) {
			w->Hide(0xFF, NULL, NULL, 0.0f);
			w->AddEventListener(0x100008, new paf::ui::EventCBListener(cmScheduleRestoreScrollFocusCB, NULL), true);
		}
		w = scene->FindChild(paf::IDParam(0x469A2110u), 0);
		if (w != NULL) {
			w->Hide(0xFF, NULL, NULL, 0.0f);
			w->AddEventListener(0x100004, new paf::ui::EventCBListener(cmAdjustSingleLineTextFontSizeCB, NULL), true);
		}
	}

	if (pageId.m_idhash == paf::IDParam(0x5E5BC488u).m_idhash) {
		w = scene->FindChild(paf::IDParam(0xE559DA5Du), 0);
		if (w != NULL) {
			w->Hide(0xFF, NULL, NULL, 0.0f);
			w->AddEventListener(0x100008, new paf::ui::EventCBListener(cmScheduleRestoreScrollFocusCB, NULL), true);
		}
		w = scene->FindChild(paf::IDParam(0xC4A5BC7Fu), 0);
		if (w != NULL) {
			if (g_cmHostType == 3 || paf::system::Model::GetType() == 1) {
				paf::intrusive_ptr<paf::graph::Surface> empty;
				w->SetTexture(empty);
			} else if (g_cmTransferDir == 0) {
				paf::intrusive_ptr<paf::graph::Surface> tex =
					g_cmPlugin->GetTexture(paf::IDParam(0x96839F13u));
				w->SetTexture(tex);
			} else if (g_cmTransferDir == 1) {
				paf::intrusive_ptr<paf::graph::Surface> tex =
					g_cmPlugin->GetTexture(paf::IDParam(0x878C076Au));
				w->SetTexture(tex);
			}
		}
	}

	if (pageId.m_idhash == paf::IDParam(0xE8F15A1Cu).m_idhash) {
		for (int i = 0; i < 3; ++i) {
			if (s_appIconTable[i].surface->get() != NULL) {
				paf::ui::Widget *icon = scene->FindChild(paf::IDParam(s_appIconTable[i].widgetHash), 0);
				if (icon != NULL) {
					icon->SetTexture(*s_appIconTable[i].surface);
					icon->Show(0xFF, NULL, NULL, 0.0f);
				}
			} else {
				paf::ui::Widget *icon = scene->FindChild(paf::IDParam(s_appIconTable[i].widgetHash), 0);
				if (icon != NULL)
					icon->Hide(0xFF, NULL, NULL, 0.0f);
				if (paf::job::JobQueue::default_queue != NULL) {
					paf::common::SharedPtr<paf::job::JobItem> job(
						new CmMediaIconLoadJob(s_appIconTable[i].appId,
								       s_appIconTable[i].widgetHash,
								       cmOnAppIconLoaded));
					paf::job::JobQueue::default_queue->Enqueue(job);
				}
			}
		}
		w = scene->FindChild(paf::IDParam(0x86F363C5u), 0);
		if (w != NULL)
			w->SetFocus(0);
	}

	if (pageId.m_idhash == paf::IDParam(0x71902819u).m_idhash) {
		/* 0x810bef58 */
		static const uint32_t kBackupHideIds[16] = {
			0xDAEA8DC8u, 0xB6DBD94Du, 0x48FB2AA8u, 0xA66F00CEu,
			0xB2910D55u, 0xCF37EE1Eu, 0xFCA38109u, 0xBBE4F7DFu,
			0x9A529538u, 0x8B8B3C37u, 0x33F883FFu, 0x984A424Fu,
			0x851D404Du, 0xB45AF9C9u, 0x026B1BB7u, 0xC930C8F2u,
		};
		for (int i = 0; i < 16; ++i) {
			w = scene->FindChild(paf::IDParam(kBackupHideIds[i]), 0);
			if (w != NULL)
				w->Hide(0xFF, NULL, NULL, 0.0f);
		}
	}

	if (pageId.m_idhash == paf::IDParam(0xC50D20F8u).m_idhash) {
		g_cmHeaderScene->Hide(0xFF, NULL, NULL, 0.0f);
		w = scene->FindChild(paf::IDParam(0xBFA2F13Cu), 0);
		if (w != NULL)
			cmUpdateTextAutoFit(static_cast<paf::ui::Text *>(w), NULL);
		w = scene->FindChild(paf::IDParam(0x224831F8u), 0);
		if (w != NULL)
			cmSetTextAutoFitDeferred(static_cast<paf::ui::Text *>(w), NULL);
		w = scene->FindChild(paf::IDParam(0xCC44ACFEu), 0);
		if (w != NULL)
			cmUpdateTextAutoFit(static_cast<paf::ui::Text *>(w), NULL);
		w = scene->FindChild(paf::IDParam(0x13871170u), 0);
		if (w != NULL)
			cmSetTextAutoFitDeferred(static_cast<paf::ui::Text *>(w), NULL);
		if (g_cmIsKorea)
			cmRefreshBackupBannerIcon(scene);
	} else {
		g_cmHeaderScene->Show(0xFF, NULL, NULL, 0.0f);
	}

	if (pageId.m_idhash == paf::IDParam(0xC9C8D9C4u).m_idhash) {
		g_cmHasSavedScrollY = false;
		g_cmSavedScrollY = 0.0f;
		const wchar_t *str = g_cmPlugin->GetString(paf::IDParam(0xF9149E84u));
		if (str != NULL)
			g_cmTitleText.assign(str, sce_paf_wcslen(str));
		w = g_cmHeaderScene->FindChild(paf::IDParam(0x0E23AD3Fu), 0);
		if (w != NULL)
			w->SetString(g_cmTitleText);
	}

	if (g_cmOnPageCreatedCB != NULL)
		g_cmOnPageCreatedCB(type, self, e, userData);

	if (pageId.m_idhash == paf::IDParam(0x6562D2C6u).m_idhash) {
		w = scene->FindChild(paf::IDParam(0x4374B752u), 0);
		if (w != NULL)
			w->Hide(0xFF, NULL, NULL, 0.0f);
		w = scene->FindChild(paf::IDParam(0x809B8743u), 0);
		if (w != NULL)
			w->Hide(0xFF, NULL, NULL, 0.0f);
	}

	if (pageId.m_idhash == paf::IDParam(0x5E5BC488u).m_idhash ||
	    pageId.m_idhash == paf::IDParam(0x5BC245F4u).m_idhash) {
		/* 0x810bef98 */
		static const uint32_t kShrinkTextIds[5] = {
			0x222310DCu, 0x2D71AFD5u, 0x89121DC9u, 0xE08E8491u, 0x9485989Fu,
		};
		for (int i = 0; i < 5; ++i) {
			w = scene->FindChild(paf::IDParam(kShrinkTextIds[i]), 0);
			if (w != NULL)
				cmShrinkTextToFitOnce(static_cast<paf::ui::Text *>(w));
		}
	}
}
#pragma control %pop autoinlinesize

/* 0x81010b1a */
int cmLoadAppIconSurface(const char *titleId, paf::intrusive_ptr<paf::graph::Surface> *outSurf)
{
	AppInfoSClientG client;
	if (client.Initialize() != 0)
		return 0;
	paf::string tid;
	if (titleId != NULL)
		tid.assign(titleId);
	LsdbIconPtr icon(new LsdbIcon());
	if (icon.get() == NULL)
		return -1;
	int ret = 0;
	if (client.FindTitleIcon(&tid, &icon, false) == 0) {
		if (sce_paf_strncmp(icon->iconPath.c_str(), "vs0:", 4) == 0) {
			char mountPoint[16];
			sce_paf_memset(mountPoint, 0, sizeof(mountPoint));
			size_t prefixLen = sce_paf_strlen("vs0:app/");
			size_t slashPos = icon->iconPath.find("/", prefixLen);
			paf::string appPath = icon->iconPath.substr(0, slashPos);
			int mntRet = sceAppMgrGameDataMount(appPath.c_str(), NULL, NULL, mountPoint);
			if (mntRet != 0)
				return mntRet;
			ret = cmLoadSurfaceFromUrl(icon->iconPath, outSurf);
			int umntRet = sceAppMgrUmount(mountPoint);
			if (ret < 0)
				return ret;
			if (umntRet != 0)
				return umntRet;
		} else {
			ret = cmLoadSurfaceFromUrl(icon->iconPath, outSurf);
			if (ret < 0)
				return ret;
		}
	}
	return 0;
}
