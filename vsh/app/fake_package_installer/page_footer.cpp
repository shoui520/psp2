/*
 * fake_package_installer (vs0:app/NPXS10031/eboot.bin): page_footer module
 * (0x8100EE18..0x8100FB68).
 */
#include <scetypes.h>
#include <common/transition.h>
#include <framework.h>
#include <libkernel/libkernel.h>
#include <plugin.h>
#include <timer/timer.h>
#include <std/string>
#include <std/vector>
#include <widget/core/widget.h>
#include <widget/core/handler.h>
#include <widget/w_button_base.h>
#include <widget/w_text.h>
#include <graphics/text/text_layout.h>
#include "fpkg_common.h"

#define RCO_PAGE_FOOTER			0x4C88C718U
#define RCO_BTN_FOOTER_OK		0xAF579D06U
#define RCO_BTN_FOOTER_CANCEL		0x52204697U
#define RCO_BTN_FOOTER_SELECT_ALL	0x2FFB9B42U
#define RCO_MSG_CLEAR_ALL		0x47611287U
#define RCO_MSG_SELECT_ALL		0x969EBB29U

#define FPKG_EVENT_DECIDE		0x10000008
#define FPKG_FOOTER_MAX_TEXT_WIDTH	724.0f

static const paf::math::v4 s_screenSize(960.0f, 544.0f, 0.0f, 0.0f);
static paf::ui::Widget *s_footerPage = NULL;
static bool s_selectMode = false;
static bool s_allSelected = false;
static paf::vector<FpkgListEntry> *s_activeEntries = NULL;

static void OnDefaultFooterCancel(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data)
{
	(void)type;
	(void)self;
	(void)ev;
	(void)data;
	FpkgFooterClose(0.0f);
}

static paf::ui::Widget *GetFooterRoot(void)
{
	if (g_fpkgPageMain == NULL)
		return NULL;
	return g_fpkgPageMain->FindChild(paf::IDParam(RCO_PAGE_FOOTER), 0);
}

paf::ui::Widget *FpkgFooterGetButton(int index)
{
	paf::ui::Widget *w = NULL;
	if (s_footerPage != NULL) {
		if (index == 1)
			w = s_footerPage->FindChild(paf::IDParam(RCO_BTN_FOOTER_OK), 0);
		if (index == 2)
			w = s_footerPage->FindChild(paf::IDParam(RCO_BTN_FOOTER_CANCEL), 0);
		if (index == 3)
			w = s_footerPage->FindChild(paf::IDParam(RCO_BTN_FOOTER_SELECT_ALL), 0);
	}
	return w;
}

void FpkgFooterClose(float animTime)
{
	if (s_footerPage != NULL) {
		float t = ScePafCommon_B48C9BDC(animTime, s_footerPage,
						static_cast<paf::common::transition::Type>(8),
						false, false);
		ScePafWidget_5A9793B0(s_footerPage, t);
		paf::Plugin::PageCloseParam param;
		g_fpkgPlugin->PageClose(paf::IDParam(RCO_PAGE_FOOTER), param);
		s_footerPage = NULL;
	}
	if (g_fpkgBackButton != NULL)
		ScePafWidget_44B22ACA(g_fpkgBackButton,
				      static_cast<paf::common::transition::Type>(13),
				      0.0f, 0, NULL);
	if (g_fpkgOptionButton != NULL)
		ScePafWidget_44B22ACA(g_fpkgOptionButton,
				      static_cast<paf::common::transition::Type>(13),
				      0.0f, 0, NULL);
}

void FpkgFooterEnableButton(int index)
{
	paf::ui::Widget *w = FpkgFooterGetButton(index);
	if (w != NULL) {
		w->Show(0xff, NULL, static_cast<paf::ui::AnimCB>(NULL), 0.0f);
		static_cast<paf::ui::ButtonBase *>(w)->Enable(false);
	}
}

void FpkgFooterDisableButton(int index)
{
	paf::ui::Widget *w = FpkgFooterGetButton(index);
	if (w != NULL) {
		w->Show(0xff, NULL, static_cast<paf::ui::AnimCB>(NULL), 0.0f);
		static_cast<paf::ui::ButtonBase *>(w)->Disable(false);
	}
}

static void LayoutSelectAllButton(void)
{
	paf::ui::Widget *btnAll = FpkgFooterGetButton(3);
	if (btnAll == NULL)
		return;
	paf::ui::Widget *btnOk = FpkgFooterGetButton(1);
	if (btnOk == NULL)
		return;

	paf::wstring label;
	btnOk->GetString(label);

	paf::graph::TextLayout *layout = new paf::graph::TextLayout(NULL, NULL);
	if (layout != NULL) {
		layout->SetString(label);
		layout->SetStyleAttribute(paf::graph::TextStyleAttribute_Point, 0, 0, 28.0f);
		layout->Update(NULL, NULL, NULL);
		paf::math::v2 bounds;
		layout->GetBounds(bounds);
		float width = bounds.extract_x() + 24.0f;
		if (width < 146.0f)
			width = 146.0f;
		paf::math::v4 pos(-(width + 18.0f), 0.0f, 0.0f, 0.0f);
		btnAll->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
		btnAll->Show(0xff, NULL, static_cast<paf::ui::AnimCB>(NULL), 0.0f);
		delete layout;
	}
}

paf::ui::Widget *FpkgFooterOpen(float animTime)
{
	if (g_fpkgBackButton != NULL)
		ScePafWidget_F1176ACC(g_fpkgBackButton,
				      static_cast<paf::common::transition::Type>(13),
				      0.0f, 0, NULL);
	if (g_fpkgOptionButton != NULL)
		ScePafWidget_F1176ACC(g_fpkgOptionButton,
				      static_cast<paf::common::transition::Type>(13),
				      0.0f, 0, NULL);
	if (s_footerPage == NULL) {
		paf::Plugin::PageOpenParam param;
		s_footerPage = reinterpret_cast<paf::ui::Widget *>(
			g_fpkgPlugin->PageOpen(paf::IDParam(RCO_PAGE_FOOTER), param));
		paf::ui::Widget *btnOk = FpkgFooterGetButton(1);
		if (btnOk != NULL)
			static_cast<paf::ui::ButtonBase *>(btnOk)->Disable(false);
		paf::ui::Widget *btnCancel = FpkgFooterGetButton(2);
		if (btnCancel != NULL) {
			static_cast<paf::ui::ButtonBase *>(btnCancel)->Disable(false);
			btnCancel->AddEventListener(
				FPKG_EVENT_DECIDE,
				new paf::ui::EventCBListener(OnDefaultFooterCancel, NULL), true);
		}
		paf::ui::Widget *btnAll = FpkgFooterGetButton(3);
		if (btnAll != NULL)
			btnAll->Hide(0xff, NULL, static_cast<paf::ui::AnimCB>(NULL), 0.0f);
	}
	ScePafCommon_6CF3A3C8(animTime, s_footerPage,
			      static_cast<paf::common::transition::Type>(8), true, false);
	return s_footerPage;
}

void FpkgFooterUpdateSelectAllLabel(void)
{
	int selectedCount = 0;
	if (s_selectMode) {
		for (int i = 0; i < static_cast<int>(s_activeEntries->size()); i++) {
			if (!(*s_activeEntries)[i].isDir && (*s_activeEntries)[i].selected != 0)
				selectedCount++;
		}
		if (selectedCount > 0)
			FpkgFooterEnableButton(1);
		else
			FpkgFooterDisableButton(1);
	} else {
		FpkgFooterDisableButton(1);
	}

	int fileCount = 0;
	if (s_selectMode) {
		for (int i = 0; i < static_cast<int>(s_activeEntries->size()); i++) {
			if (!(*s_activeEntries)[i].isDir)
				fileCount++;
		}
	}

	if (selectedCount == fileCount) {
		paf::ui::Widget *btnAll = FpkgFooterGetButton(3);
		if (btnAll != NULL) {
			const wchar_t *str = g_fpkgPlugin->GetString(
				paf::IDParam(RCO_MSG_CLEAR_ALL));
			paf::wstring label(str != NULL ? str : L"");
			btnAll->SetString(label);
			LayoutSelectAllButton();
			s_allSelected = false;
		}
	} else {
		paf::ui::Widget *btnAll = FpkgFooterGetButton(3);
		if (btnAll != NULL) {
			const wchar_t *str = g_fpkgPlugin->GetString(
				paf::IDParam(RCO_MSG_SELECT_ALL));
			paf::wstring label(str != NULL ? str : L"");
			btnAll->SetString(label);
			LayoutSelectAllButton();
			s_allSelected = true;
		}
	}
}

void FpkgFooterSetAllSelected(bool selectAll)
{
	if (!s_selectMode)
		return;
	for (int i = 0; i < static_cast<int>(s_activeEntries->size()); i++) {
		if (!(*s_activeEntries)[i].isDir)
			(*s_activeEntries)[i].selected = selectAll;
	}
	s_allSelected = !selectAll;
	FpkgFooterUpdateSelectAllLabel();
}

void FpkgFooterSetupSelectMode(paf::vector<FpkgListEntry> *entries,
			       void (*onOk)(int, paf::ui::Handler *, paf::ui::Event *, void *),
			       void (*onCancel)(int, paf::ui::Handler *, paf::ui::Event *, void *),
			       void (*onSelectAll)(int, paf::ui::Handler *, paf::ui::Event *, void *),
			       void *userData)
{
	s_selectMode = true;
	s_allSelected = true;
	s_activeEntries = entries;

	FpkgFooterOpen(0.0f);

	paf::ui::Widget *btnCancel = FpkgFooterGetButton(2);
	if (btnCancel != NULL) {
		if (onCancel != NULL) {
			btnCancel->AddEventListener(
				FPKG_EVENT_DECIDE,
				new paf::ui::EventCBListener(onCancel, userData), true);
			FpkgFooterEnableButton(2);
		} else {
			btnCancel->Hide(0xff, NULL, static_cast<paf::ui::AnimCB>(NULL), 0.0f);
		}
	}

	paf::ui::Widget *btnOk = FpkgFooterGetButton(1);
	if (btnOk != NULL) {
		if (onOk != NULL) {
			btnOk->AddEventListener(
				FPKG_EVENT_DECIDE,
				new paf::ui::EventCBListener(onOk, userData), true);
			FpkgFooterDisableButton(1);
		} else {
			btnOk->Hide(0xff, NULL, static_cast<paf::ui::AnimCB>(NULL), 0.0f);
		}
	}

	paf::ui::Widget *btnAll = FpkgFooterGetButton(3);
	if (btnAll != NULL) {
		if (onSelectAll != NULL) {
			btnAll->AddEventListener(
				FPKG_EVENT_DECIDE,
				new paf::ui::EventCBListener(onSelectAll, userData), true);
			FpkgFooterEnableButton(3);
		} else {
			btnAll->Hide(0xff, NULL, static_cast<paf::ui::AnimCB>(NULL), 0.0f);
		}
	}

	LayoutSelectAllButton();
}

void FpkgFooterExitSelectMode(void)
{
	if (!s_selectMode)
		return;
	s_selectMode = false;
	FpkgFooterClose(0.0f);
}

bool FpkgFooterIsSelectMode(void)
{
	return s_selectMode;
}

bool FpkgFooterIsAllSelected(void)
{
	return s_allSelected;
}

bool FpkgFooterIsEntrySelected(int index)
{
	if (!s_selectMode)
		return false;
	if (!(*s_activeEntries)[index].isDir && (*s_activeEntries)[index].selected != 0)
		return true;
	return false;
}

void FpkgFooterSetEntrySelected(int index, bool selected)
{
	if (!s_selectMode)
		return;
	if (!(*s_activeEntries)[index].isDir)
		(*s_activeEntries)[index].selected = selected;
}

void FpkgFooterClearAllSelected(void)
{
	for (int i = 0; i < static_cast<int>(s_activeEntries->size()); i++)
		(*s_activeEntries)[i].selected = 0;
}

void FpkgFooterSetFocusLink(void)
{
	paf::ui::Widget *btn2 = FpkgFooterGetButton(2);
	paf::ui::Widget *btn3 = FpkgFooterGetButton(3);
	paf::ui::Widget *btn1 = FpkgFooterGetButton(1);
	if (btn2 == NULL || btn3 == NULL || btn1 == NULL)
		return;
	if (btn3->m_show_a_sum >= 0.02f) {
		btn2->SetFocusDirectionWidget(3, btn3);
		btn3->SetFocusDirectionWidget(2, btn2);
		btn3->SetFocusDirectionWidget(3, btn1);
		btn1->SetFocusDirectionWidget(2, btn3);
	} else {
		btn2->SetFocusDirectionWidget(3, btn1);
		btn1->SetFocusDirectionWidget(2, btn2);
	}
}

void FpkgMeasureTextLayout(const paf::wstring *text, float *outW, float *outH, bool *outWrap)
{
	paf::graph::TextLayout layout(NULL, NULL);
	layout.SetString(*text);
	layout.SetStyleAttribute(paf::graph::TextStyleAttribute_Point, 0, 0, 28.0f);
	layout.SetStyleAttribute(paf::graph::TextStyleAttribute_Bold, 0, 0, true);
	layout.SetLayoutAttribute(paf::graph::TextLayoutAttribute_Ellipsis, false);
	layout.SetLayoutAttribute(paf::graph::TextLayoutAttribute_WordWrap, false);
	layout.Update(NULL, NULL, NULL);
	paf::math::v2 bounds(0.0f, 0.0f);
	layout.GetBounds(bounds);
	float w = bounds.extract_x();
	float h = bounds.extract_y();
	if (outW != NULL)
		*outW = (w < FPKG_FOOTER_MAX_TEXT_WIDTH) ? w : FPKG_FOOTER_MAX_TEXT_WIDTH;
	if (outH != NULL)
		*outH = h;
	if (outWrap != NULL)
		*outWrap = (w > FPKG_FOOTER_MAX_TEXT_WIDTH);
}

void FpkgPlayCommonSE(bool positive)
{
	paf::Framework *fw = paf::Framework::Instance();
	if (fw != NULL)
		fw->PlayCommonSE(positive ? 1 : 2, 1.0f, false);
}
