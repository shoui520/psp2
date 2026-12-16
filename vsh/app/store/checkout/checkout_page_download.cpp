/*
 * SceStoreCheckoutPlugin: Preparing Download Page (0x101) and
 * Download List Page (0x102) (0x8101D990..0x81023064).
 */
#define PAF_STRING_NOINLINE_FIND
#include "checkout_page_download.h"

#include <std/new>
#include <std/string.h>
#include <kernel/processmgr.h>
#include <kernel/regmgr.h>
#include <framework.h>
#include <system/system.h>
#include <timer/timer.h>
#include <widget/core/environment.h>
#include <widget/w_box.h>
#include <widget/w_button.h>
#include <widget/w_check_box.h>
#include <widget/w_dialog.h>
#include <widget/w_list_item.h>
#include <widget/w_radio_button.h>
#include <widget/w_text.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <vsh/cdlg/src/msg_dialog/msg_dialog_util.h>
#include "checkout_data.h"
#include "checkout_manager.h"
#include "checkout_store_xml.h"
#include "checkout_util.h"

extern void shellRegMgrLogError(int errorCode, int showErrorDialog);

/* -------------------------------------------------------------------------- */
/* Static tables for CheckoutPage102 (0x810A38A0, 0x810AC098, 0x810AC140)     */
/* -------------------------------------------------------------------------- */

static const CommonGuiDialogPage s_autoRenewDialogPage = {
	{ 0x3A918C2Cu, 0x438C7285u, 0x2BA57EC4u }
};

static const CommonGuiDialogButton s_autoRenewDialogButtons[] = {
	{ 12, 0xADCD9ADFu, 3, 0xC17D7980u },
	{ 13, 0x38C3968Cu, 6, 0x20413274u },
	{ 0, 0, 0, 0 }
};

static paf::ui::Dialog::PartsList s_autoRenewDialogParts[6] = {
	{ 1,  paf::IDParam(0x7108875Fu) },
	{ 2,  paf::IDParam(0x7822816Fu) },
	{ 15, paf::IDParam(0x8F6754C3u) },
	{ 12, paf::IDParam(0x5049F5E4u) },
	{ 13, paf::IDParam(0xBD559A97u) },
	{ 0,  paf::IDParam() }
};

static const CommonGuiDialogLayout s_autoRenewDialogLayout = {
	&s_autoRenewDialogPage,
	s_autoRenewDialogParts,
	s_autoRenewDialogButtons
};

struct CheckoutFilterTabDesc {
	int32_t filterId;
	paf::IDParam templateId;
	paf::IDParam normalTexId;
	paf::IDParam selectedTexId;
	float iconOffsetY;
};

static CheckoutFilterTabDesc s_filterTabDescs[3] = {
	{ 2, paf::IDParam(0xAE5B2B64u), paf::IDParam(0xB079E286u), paf::IDParam(0xBBE8B31Bu), 0.0f },
	{ 3, paf::IDParam(0x4E659C48u), paf::IDParam(0x56AED982u), paf::IDParam(0xB28E42C9u), 2.0f },
	{ 4, paf::IDParam(0xF04A5389u), paf::IDParam(0xA951472Au), paf::IDParam(0xE8FEFBFDu), 2.0f }
};

static paf::IDParam s_measureLabelIds[2] = {
	paf::IDParam(0xA3C8EA77u),
	paf::IDParam(0x28B9E30Eu)
};

/* -------------------------------------------------------------------------- */
/* Helper handlers for CheckoutPage101 (0x810A8268, 0x810A827C)               */
/* -------------------------------------------------------------------------- */

class CheckoutPage101OkHandler : public CommonGuiDialogHandler {
public:
	virtual ~CheckoutPage101OkHandler() {}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(dialogId);
	}
};

class CheckoutPage101WaitHandler : public CommonGuiDialogHandler {
public:
	explicit CheckoutPage101WaitHandler(CheckoutPage101 *page) : m_page(page) {}
	virtual ~CheckoutPage101WaitHandler() {}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		(void)dialogId;
		if (button == 3) {
			SceCommonGuiDialog_BC311DC0(CheckoutPageBase::s_dialogId);
			CheckoutPageBase::s_dialogId = -1;
			CheckoutPageBase::CancelCurrentJob();
		}
	}

private:
	CheckoutPage101 *m_page;
};

/* -------------------------------------------------------------------------- */
/* CheckoutPage101 (0x8101D990..0x8101F22C)                                   */
/* -------------------------------------------------------------------------- */

static __attribute__((noinline)) void OpenDownloadConfirmedDialog()
{
	CommonGuiLayoutDialogParam param;
	param.layout = SceCommonGuiDialog_AF75CA6D;
	*(paf::math::v4 *)param.bgColor = CheckoutPageBase::s_manager->m_bgColor;
	*(paf::math::v4 *)param.dimmerColor = CheckoutPageBase::s_manager->m_dimmerColor;
	param.resourcePlugin = CheckoutPageBase::s_plugin;

	if (paf::system::Model::GetType() == 1)
		param.text = CheckoutPageBase::GetString(0xA58EFE2Cu);
	else
		param.text = CheckoutPageBase::GetString(0xF6F43670u);

	param.handler = new CheckoutPage101OkHandler();
	param.priority = CheckoutPageBase::s_plugin->m_draw_priority - 3;

	int32_t dlgId = SceCommonGuiDialog_CCFCD9A6(&param);
	if (dlgId >= 0) {
		paf::ui::Widget *boxWidget = SceCommonGuiDialog_8947FC23(dlgId, 10);
		if (boxWidget != NULL && boxWidget->IsInherit(paf::ui::Box::TypeName())) {
			paf::ui::Box *box = static_cast<paf::ui::Box *>(boxWidget);
			paf::Plugin::TemplateOpenParam openParam;
			CheckoutPageBase::s_plugin->TemplateOpen(box, paf::IDParam(0x3F802602u),
								 openParam);
			paf::ui::Box::LayoutVars vars = box->m_layout_vars;
			vars.space = 24.0f;
			box->SetLayoutVars(vars);
		}
	}
}

void CheckoutPage101::StepAnimation()
{
	switch (m_animStep) {
	case 2: {
		SceCommonGuiDialog_BC311DC0(CheckoutPageBase::s_dialogId);
		CheckoutPageBase::s_dialogId = -1;
		m_rootWidget->SetTimerListener(
			0x01000000, 600.0f,
			new paf::ui::EventCBListener(OnAnimationTimer, this));
		break;
	}
	case 3: {
		paf::ui::Widget *icon = m_rootWidget->FindChild(paf::IDParam(0xD3D65994u), 0);
		paf::math::v4 zeroPos(0.0f, 0.0f, 0.0f, 0.0f);
		icon->SetPos(zeroPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
		paf::math::v4 startSize(200.0f, 200.0f, 0.0f, 0.0f);
		icon->SetSize(startSize, NULL, 0x10004, 0, 0.0f, NULL, NULL);
		icon->Hide(0xFF, NULL, NULL, 0.0f);

		float funcParam[2] = { 0.2f, -0.2f };
		paf::Timer2D *posTimer = new paf::Timer2D(600.0f, paf::Timer::FUNC_LINEAR, 59,
							  paf::Timer::REPEAT_NONE, -1, NULL,
							  funcParam);
		paf::math::v4 endPos(380.0f, 128.0f, 0.0f, 0.0f);
		icon->SetPos(endPos, posTimer, 0x10000, 2, 450.0f, NULL, NULL);

		paf::Timer *sizeTimer = new paf::Timer(600.0f, paf::Timer::FUNC_LINEAR,
						       paf::Timer::REPEAT_NONE, -1, NULL);
		paf::math::v4 endSize(70.0f, 70.0f, 0.0f, 0.0f);
		icon->SetSize(endSize, sizeTimer, 0x10004, 2, 450.0f, NULL, NULL);

		paf::Timer *showTimer = new paf::Timer(200.0f, paf::Timer::FUNC_LINEAR,
						       paf::Timer::REPEAT_NONE, -1, NULL);
		icon->Show(0xFF, showTimer, NULL, 0.0f);

		paf::Timer *alphaTimer = new paf::Timer(180.0f, paf::Timer::FUNC_QUAD_IN,
							paf::Timer::REPEAT_NONE, -1, NULL);
		icon->SetMetaAlpha(0.0f, alphaTimer, 0x10003, 2, 870.0f, NULL, NULL);

		paf::ui::Widget *badge = m_rootWidget->FindChild(paf::IDParam(0x4A2D3107u), 0);
		paf::math::v4 badgePos(-22.0f, -27.0f, 0.0f, 0.0f);
		badge->SetPos(badgePos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
		paf::math::v4 badgeStartScale(0.95f, 0.95f, 0.0f, 0.0f);
		badge->SetScale(badgeStartScale, NULL, 0x10005, 0, 0.0f, NULL, NULL);
		badge->Hide(0xFF, NULL, NULL, 0.0f);

		paf::Timer *badgeShowTimer = new paf::Timer(200.0f, paf::Timer::FUNC_LINEAR,
							    paf::Timer::REPEAT_NONE, -1, NULL);
		badge->Show(0xFF, badgeShowTimer, NULL, 0.0f);

		float scaleParam[4] = { 6.0f, 0.0f, 0.0f, 0.0f };
		paf::Timer *badgeScaleTimer1 = new paf::Timer(800.0f, (paf::Timer::Func)68,
							      paf::Timer::REPEAT_NONE, 0,
							      scaleParam);
		paf::math::v4 badgeMidScale(1.1f, 1.1f, 0.0f, 0.0f);
		badge->SetScale(badgeMidScale, badgeScaleTimer1, 0x10005, 2, 0.0f, NULL, NULL);

		paf::Timer *badgeScaleTimer2 = new paf::Timer(350.0f, (paf::Timer::Func)32,
							      paf::Timer::REPEAT_NONE, -1, NULL);
		paf::math::v4 badgeEndScale(1.4f, 1.4f, 0.0f, 0.0f);
		badge->SetScale(badgeEndScale, badgeScaleTimer2, 0x10005, 0, 0.0f, NULL, NULL);

		m_rootWidget->SetTimerListener(
			0x01000000, 1050.0f,
			new paf::ui::EventCBListener(OnAnimationTimer, this));
		break;
	}
	case 4: {
		paf::ui::Widget *bg = m_rootWidget->FindChild(paf::IDParam(0x99393C85u), 0);
		paf::Timer *bgHideTimer = new paf::Timer(800.0f, paf::Timer::FUNC_LINEAR,
							 paf::Timer::REPEAT_NONE, -1, NULL);
		bg->Hide(0xFF, bgHideTimer, NULL, 700.0f);

		paf::ui::Widget *icon = m_rootWidget->FindChild(paf::IDParam(0xD3D65994u), 0);
		paf::ui::Widget *badge = m_rootWidget->FindChild(paf::IDParam(0x4A2D3107u), 0);
		icon->SetParent(badge, NULL, 0);

		paf::math::v4 iconPos(2.0f, 2.0f, 0.0f, 0.0f);
		icon->SetPos(iconPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
		paf::math::v4 iconSmallSize(20.0f, 20.0f, 0.0f, 0.0f);
		icon->SetSize(iconSmallSize, NULL, 0x10004, 0, 0.0f, NULL, NULL);
		icon->SetMetaAlpha(0.2f, NULL, 0x10003, 0, 0.0f, NULL, NULL);

		paf::Timer *iconAlphaTimer = new paf::Timer(200.0f, (paf::Timer::Func)21,
							    paf::Timer::REPEAT_NONE, -1, NULL);
		icon->SetMetaAlpha(0.8f, iconAlphaTimer, 0x10004, 2, 0.0f, NULL, NULL);

		paf::Timer *iconSizeTimer = new paf::Timer(200.0f, (paf::Timer::Func)32,
							   paf::Timer::REPEAT_NONE, -1, NULL);
		paf::math::v4 iconFinalSize(57.0f, 57.0f, 0.0f, 0.0f);
		icon->SetSize(iconFinalSize, iconSizeTimer, 0x10004, 2, 0.0f, NULL, NULL);

		paf::Timer *badgeScaleTimer = new paf::Timer(200.0f, paf::Timer::FUNC_QUAD_IN,
							     paf::Timer::REPEAT_NONE, -1, NULL);
		paf::math::v4 badgeFinalScale(0.6f, 0.6f, 0.0f, 0.0f);
		badge->SetScale(badgeFinalScale, badgeScaleTimer, 0x10005, 0, 500.0f, NULL, NULL);

		paf::Timer *badgeHideTimer = new paf::Timer(140.0f, paf::Timer::FUNC_LINEAR,
							    paf::Timer::REPEAT_NONE, -1, NULL);
		badge->Hide(0xFF, badgeHideTimer, NULL, 800.0f);

		m_rootWidget->SetTimerListener(
			0x01000000, 1500.0f,
			new paf::ui::EventCBListener(OnAnimationTimer, this));
		break;
	}
	case 5: {
		if (g_checkoutMode != 0x100) {
			int32_t confirmed = 0;
			int32_t ret = sceRegMgrGetKeyInt("/CONFIG/NP", "download_confirmed",
							 &confirmed);
			if (ret != 0) {
				shellRegMgrLogError(ret, 1);
			} else if (confirmed == 0) {
				OpenDownloadConfirmedDialog();
				confirmed = 1;
				ret = sceRegMgrSetKeyInt("/CONFIG/NP", "download_confirmed", 1);
				if (ret != 0)
					shellRegMgrLogError(ret, 1);
			}
		}
		CheckoutPageBase::NavigateToPage(0, 0);
		break;
	}
	default:
		break;
	}
}

void CheckoutPage101::OnUpdate()
{
	switch ((int32_t)m_downloadData->m_state) {
	case 3:
		SceCommonGuiDialog_BC311DC0(CheckoutPageBase::s_dialogId);
		CheckoutPageBase::s_dialogId = -1;
		m_animStep = 0;
		CheckoutPageBase::NavigateToPage(0, 0);
		break;
	case 2:
		m_animStep = 2;
		StepAnimation();
		break;
	case 1:
		CheckoutPageBase::s_manager->StartJob(18);
		m_animStep = 1;
		StepAnimation();
		break;
	case -1:
		SceCommonGuiDialog_BC311DC0(CheckoutPageBase::s_dialogId);
		CheckoutPageBase::s_dialogId = -1;
		m_animStep = 0;
		StepAnimation();
		break;
	default:
		break;
	}
}

CheckoutPage101::CheckoutPage101()
	: CheckoutPageBase(0xBA3F6D1Fu, -1),
	  m_downloadData(CheckoutGetDownloadData()),
	  m_animStep(0)
{
	ScePafWidget_42C5A4D4(m_rootWidget, 0, 0);

	paf::wstring waitMsg = CheckoutPageBase::GetString(0xF0C10BDEu) + paf::wstring(L"\n\n");
	if (m_downloadData->m_flagB) {
		uint64_t limit = m_downloadData->m_freeSpaceLimit;
		if (limit != 0x7FFFFFFFFFFFFFFFULL) {
			int32_t startIdx = 0;
			int32_t endIdx = (int32_t)m_downloadData->m_items.size() - 1;
			if (m_downloadData->m_errorCode >= 0) {
				startIdx = m_downloadData->m_errorCode -
					   (int32_t)m_downloadData->m_totalCount;
				endIdx = startIdx;
			}
			for (int32_t i = startIdx; i <= endIdx; ++i) {
				CheckoutDownloadItem *item = m_downloadData->m_items[i];
				if (item != NULL && item->contentSize >= limit) {
					paf::wstring fmtStr =
						CheckoutPageBase::GetString(0xDBF9FEB4u);
					paf::wstring sizeStr =
						CheckoutFormatSize(m_downloadData->m_freeSpaceLimit);
					fmtStr = MsgDialogFormat(fmtStr.c_str(), sizeStr.c_str(),
								 L"", L"", L"", L"", L"", L"",
								 L"", L"", L"", L"");
					waitMsg.append(fmtStr);
					break;
				}
			}
		}
	}

	CheckoutPageBase::OpenWaitDialog(waitMsg, true, new CheckoutPage101WaitHandler(this), true);

	paf::ui::Widget *bg = m_rootWidget->FindChild(paf::IDParam(0x99393C85u), 0);
	if (bg != NULL) {
		bg->SetColor(CheckoutPageBase::s_manager->m_dimmerColor, NULL, 0x10001, 0, 0.0f,
			     NULL, NULL);
		bg->Hide(0xFF, NULL, NULL, 0.0f);
		paf::Timer *bgShowTimer = new paf::Timer(240.0f, paf::Timer::FUNC_QUAD_IN,
							 paf::Timer::REPEAT_NONE, -1, NULL);
		bg->Show(0xFF, bgShowTimer, NULL, 560.0f);
	}

	paf::ui::Widget *icon = m_rootWidget->FindChild(paf::IDParam(0xD3D65994u), 0);
	icon->Hide(0xFF, NULL, NULL, 0.0f);

	paf::intrusive_ptr<paf::graph::Surface> badgeTex =
		CheckoutPageBase::GetTexture(0xCD43B04Fu);
	paf::ui::Widget *badge = m_rootWidget->FindChild(paf::IDParam(0x4A2D3107u), 0);
	if (badge != NULL && badgeTex.get() != NULL) {
		uint32_t w = (uint32_t)(badgeTex->GetWidth() - badgeTex->GetMarginLeft() -
					badgeTex->GetMarginRight());
		uint32_t h = (uint32_t)(badgeTex->GetHeight() - badgeTex->GetMarginTop() -
					badgeTex->GetMarginBottom());
		badge->Hide(0xFF, NULL, NULL, 0.0f);
		paf::math::v4 pos(15.0f, 15.0f, 0.0f, 0.0f);
		badge->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
		paf::math::v4 size((float)w, (float)h, 0.0f, 0.0f);
		badge->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL, NULL);
		badge->SetTexture(badgeTex, 0, 0);
		badge->SetAlign(2, 2, 0, NULL);
		badge->SetAnchor(2, 2, 0, NULL);
	}

	m_rootWidget->SetTimerListener(
		0x02000064, 1000.0f,
		new paf::ui::EventCBListener(OnPowerTickTimer, this));
	OnUpdate();
}

void CheckoutPage101::PageActivate()
{
	if ((int32_t)m_downloadData->m_state == -1)
		CheckoutPageBase::NavigateToPage(0, 0);
	else
		CheckoutPageBase::PageActivate();
}

void CheckoutPage101::OnAnimationTimer(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				       void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	CheckoutPage101 *page = static_cast<CheckoutPage101 *>(userData);
	if (page->m_animStep == 2) {
		paf::ui::Widget *icon =
			page->m_rootWidget->FindChild(paf::IDParam(0xD3D65994u), 0);
		if (page->m_downloadData->m_contentId.length() != 0) {
			int32_t status = 0;
			paf::math::v4 *sz = icon->GetSize(0);
			paf::intrusive_ptr<paf::graph::Surface> surf =
				CheckoutPageBase::RequestImage(
					page->m_downloadData->m_contentId.c_str(),
					(int32_t)sz->extract_x(), (int32_t)sz->extract_y(),
					0.0f, &status);
			if (status != 3) {
				page->m_rootWidget->SetTimerListener(
					0x01000000, 16.6f,
					new paf::ui::EventCBListener(OnAnimationTimer, page));
				return;
			}
		}
		paf::string iconUrl(page->m_downloadData->m_contentId.c_str());
		CheckoutPageBase::LoadWidgetImageWithFallback(icon, iconUrl, false);
	}
	++page->m_animStep;
	page->StepAnimation();
}

void CheckoutPage101::OnPowerTickTimer(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				       void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	if (CheckoutPageBase::s_manager->m_flagD)
		sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
}

/* -------------------------------------------------------------------------- */
/* Helper classes for CheckoutPage102 (0x810A82DC, 0x810A82FC, 0x810A8314)    */
/* -------------------------------------------------------------------------- */

class CheckoutPage102ItemFactory : public paf::ui::listview::ItemFactory {
public:
	explicit CheckoutPage102ItemFactory(CheckoutPage102 *page) : m_page(page) {}
	virtual ~CheckoutPage102ItemFactory() {}

	virtual paf::ui::ListItem *Create(CreateParam &param)
	{
		if (m_page == NULL)
			return new paf::ui::ListItem(param.m_parent, NULL);
		if (param.m_list_view->m_destroy_protected)
			return new paf::ui::ListItem(param.m_parent, NULL);
		paf::ui::ListItem *item = m_page->CreateListItem(param);
		if (item == NULL)
			return new paf::ui::ListItem(param.m_parent, NULL);
		return item;
	}

	virtual void Start(StartParam &param) { (void)param; }
	virtual void Stop(StopParam &param) { (void)param; }

	virtual void Dispose(DisposeParam &param)
	{
		paf::ui::listview::ItemFactory::Dispose(param);
	}

	CheckoutPage102 *m_page;
};

class CheckoutPage102TabListener : public paf::ui::EventCBListener {
public:
	CheckoutPage102TabListener(CheckoutPage102 *page, int32_t filterId)
		: paf::ui::EventCBListener(NULL, NULL), m_page(page), m_filterId(filterId)
	{
	}
	virtual ~CheckoutPage102TabListener() {}

	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
	{
		(void)type;
		(void)e;
		if (m_killed)
			return -1;
		if (self == NULL)
			return -2;
		if (m_page != NULL) {
			paf::ui::RadioButton *radio =
				static_cast<paf::ui::RadioButton *>(self);
			if (radio->IsChecked()) {
				m_page->m_selectedFilter = m_filterId;
				m_page->m_listView->Clear();
				m_page->m_itemCount = -1;
				m_page->m_downloadData->m_flagA = false;
				g_checkoutDownloadFilter = (uint32_t)m_filterId;
				CheckoutPageBase::CancelCurrentJob();
				CheckoutPageBase::StartJob(11);
			}
			m_page->UpdateTabIcon(m_filterId);
		}
		return 0;
	}

private:
	CheckoutPage102 *m_page;
	int32_t m_filterId;
};

class CheckoutPage102AutoRenewHandler : public CommonGuiDialogHandler {
public:
	CheckoutPage102AutoRenewHandler(CheckoutPage102 *page, int32_t itemOffset)
		: m_page(page), m_itemOffset(itemOffset)
	{
	}
	virtual ~CheckoutPage102AutoRenewHandler() {}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		if (button == 6) {
			paf::ui::Widget *cb = SceCommonGuiDialog_8947FC23(dialogId, 15);
			m_page->ApplyAutoRenewToggle(cb, m_itemOffset);
		}
		SceCommonGuiDialog_BC311DC0(dialogId);
	}

private:
	CheckoutPage102 *m_page;
	int32_t m_itemOffset;
};

/* -------------------------------------------------------------------------- */
/* CheckoutPage102 (0x8101F22C..0x81023064)                                   */
/* -------------------------------------------------------------------------- */

static inline __attribute__((always_inline)) paf::ui::Button *FindChildButton(
	paf::ui::Widget *parent, uint32_t hash)
{
	paf::ui::Widget *w = parent->FindChild(paf::IDParam(hash), 2);
	if (w != NULL && parent->FindChild(paf::IDParam(hash), 2)->IsInherit(
				 paf::ui::Button::TypeName()))
		return static_cast<paf::ui::Button *>(
			parent->FindChild(paf::IDParam(hash), 2));
	return NULL;
}

static inline __attribute__((always_inline)) paf::ui::Text *FindChildText(
	paf::ui::Widget *parent, uint32_t hash, int32_t depth)
{
	paf::ui::Widget *w = parent->FindChild(paf::IDParam(hash), depth);
	if (w != NULL && parent->FindChild(paf::IDParam(hash), depth)->IsInherit(
				 paf::ui::Text::TypeName()))
		return static_cast<paf::ui::Text *>(
			parent->FindChild(paf::IDParam(hash), depth));
	return NULL;
}

static inline __attribute__((always_inline)) paf::ui::ListItem *FindChildListItem(
	paf::ui::Widget *parent, uint32_t hash)
{
	paf::ui::Widget *w = parent->FindChild(paf::IDParam(hash), 2);
	if (w != NULL && parent->FindChild(paf::IDParam(hash), 2)->IsInherit(
				 paf::ui::ListItem::TypeName()))
		return static_cast<paf::ui::ListItem *>(
			parent->FindChild(paf::IDParam(hash), 2));
	return NULL;
}

void CheckoutPage102::PopulateItem(paf::ui::ListItem *item, int32_t cellIndex)
{
	if (CheckoutPageBase::s_manager->IsRunningJob11() || item == NULL)
		return;
	if (cellIndex >= (int32_t)m_downloadData->m_currentIndex)
		return;

	int32_t windowStart = (int32_t)m_downloadData->m_totalCount;
	if (cellIndex < windowStart ||
	    cellIndex > windowStart + (int32_t)m_downloadData->m_items.size() - 1) {
		if (cellIndex < m_itemCount) {
			paf::ui::ListItem *firstVisible = m_listView->ScePafWidget_E744731A(0);
			if (firstVisible != NULL) {
				int32_t visibleCount = m_listView->ScePafWidget_9D5DB5D6();
				int32_t firstIdx = firstVisible->GetCellIndex();
				int32_t pageSize = (int32_t)m_downloadData->m_maxItems;
				int32_t target =
					firstIdx - ((uint32_t)(pageSize - visibleCount) >> 1);
				if (target < 0)
					target = 0;
				else if (target > (int32_t)m_downloadData->m_currentIndex - pageSize)
					target = (int32_t)m_downloadData->m_currentIndex - pageSize;
				m_downloadData->m_selectedCount = (uint32_t)target;
				CheckoutPageBase::StartJob(11);
			}
		}
		return;
	}

	CheckoutDownloadItem *entry = m_downloadData->m_items[cellIndex - windowStart];

	paf::ui::Button *btn = FindChildButton(item, 0xA1A9FFF1u);
	if (btn == NULL) {
		paf::Plugin::TemplateOpenParam openParam;
		if (entry->platformType == 1) {
			if (m_selectedFilter == 4) {
				CheckoutPageBase::s_plugin->TemplateOpen(
					item, paf::IDParam(0xAFE578FCu), openParam);
			} else {
				CheckoutPageBase::s_plugin->TemplateOpen(
					item, paf::IDParam(0xE9B05051u), openParam);
			}
		} else {
			CheckoutPageBase::s_plugin->TemplateOpen(
				item, paf::IDParam(0x7227539Au), openParam);
		}
		item->SetTextAutoScrollTarget(paf::IDParam(0x374B7EB9u));
		btn = FindChildButton(item, 0xA1A9FFF1u);
		if (btn != NULL) {
			if ((entry->contentFlags & 0x08000000u) != 0 && entry->downloadFlags == 0) {
				paf::wstring label = CheckoutPageBase::GetString(0x28B9E30Eu);
				CheckoutPageBase::SetWidgetText(btn, label, 0);
			}
			paf::math::v4 sz = *btn->GetSize(0);
			sz.set_x(m_buttonWidth);
			btn->SetSize(sz, NULL, 0x10004, 0, 0.0f, NULL, NULL);
			btn->AddEventListener(
				0x10000008,
				new paf::ui::EventCBListener(OnItemButtonDecide, this), false);
		}
	}
	if (btn != NULL)
		btn->Hide(0xFF, NULL, NULL, 0.0f);

	paf::ui::Widget *statusW = item->FindChild(paf::IDParam(0xF1A4BAD9u), 2);
	if (statusW != NULL)
		statusW->Hide(0xFF, NULL, NULL, 0.0f);

	paf::ui::Widget *dateW = item->FindChild(paf::IDParam(0xE9F712CBu), 2);
	if (dateW != NULL) {
		SceRtcTick tick;
		tick.tick = entry->purchaseDate;
		CheckoutPageBase::SetWidgetTextTick(dateW, tick, 0);
		if ((entry->contentFlags & 0x08000000u) == 0 || entry->downloadFlags != 0)
			dateW->Show(0xFF, NULL, NULL, 0.0f);
		else
			dateW->Hide(0xFF, NULL, NULL, 0.0f);
	}

	paf::ui::Widget *subTitleW = item->FindChild(paf::IDParam(0x15E7848Du), 2);
	if (subTitleW != NULL) {
		paf::wstring text(entry->platformName.c_str());
		CheckoutPageBase::SetWidgetText(subTitleW, text, 0);
	}

	paf::ui::Widget *titleW = item->FindChild(paf::IDParam(0x374B7EB9u), 2);
	if (titleW != NULL) {
		paf::wstring text(entry->titleName.c_str());
		CheckoutPageBase::SetWidgetText(titleW, text, 0);
	}

	paf::ui::Widget *descW = item->FindChild(paf::IDParam(0x31668761u), 2);
	if (descW != NULL) {
		paf::wstring text(entry->contentName.c_str());
		CheckoutPageBase::SetWidgetText(descW, text, 0);
	}

	paf::ui::Widget *metaW = item->FindChild(paf::IDParam(0x04EAC8CEu), 2);
	if (metaW != NULL) {
		paf::wstring meta(L"");
		if (entry->platformType == 2) {
			bool hasPrefix = true;
			switch (entry->contentType) {
			case 6:
			case 12:
				meta.append(CheckoutPageBase::GetString(0x9C8E360Au));
				break;
			case 7:
			case 11:
				meta.append(CheckoutPageBase::GetString(0x25078A44u));
				break;
			default:
				hasPrefix = false;
				break;
			}
			if (entry->remainingCount == 1) {
				if (hasPrefix)
					meta.append(paf::wstring(L" \uF8BB "));
				meta.append(CheckoutPageBase::GetString(0x67D5F57Du));
			} else if (entry->remainingCount == 2) {
				if (hasPrefix)
					meta.append(paf::wstring(L" \uF8BB "));
				meta.append(CheckoutPageBase::GetString(0x9243398Bu));
			}
		}
		CheckoutPageBase::SetWidgetText(metaW, meta, 0);
	}

	paf::ui::Widget *sizeW = item->FindChild(paf::IDParam(0x405CA2A6u), 2);
	if (sizeW != NULL) {
		paf::wstring sizeStr = CheckoutFormatSize(entry->contentSize);
		CheckoutPageBase::SetWidgetText(sizeW, sizeStr, 0);
		if ((entry->contentFlags & 0x08000000u) == 0 || entry->downloadFlags != 0)
			sizeW->Show(0xFF, NULL, NULL, 0.0f);
		else
			sizeW->Hide(0xFF, NULL, NULL, 0.0f);
	}

	paf::ui::Widget *iconW = item->FindChild(paf::IDParam(0x2B98396Du), 2);
	if (iconW != NULL) {
		if (entry->platformType != 4 && entry->skuId.length() != 0) {
			paf::string url(entry->skuId.c_str());
			CheckoutPageBase::LoadWidgetImageWithFallback(iconW, url, true);
		} else {
			iconW->Hide(0xFF, NULL, NULL, 0.0f);
		}
	}

	paf::ui::Widget *dlBtn = item->FindChild(paf::IDParam(0xA1A9FFF1u), 2);
	if (dlBtn != NULL) {
		if (entry->platformType == 4) {
			paf::ui::Text *statusText = FindChildText(item, 0xF1A4BAD9u, 2);
			if (statusText != NULL) {
				paf::wstring msg = CheckoutPageBase::GetString(0xB7548437u);
				CheckoutPageBase::SetWidgetText(statusText, msg, 0);
				statusText->AddEventListener(
					0x20100004,
					new paf::ui::EventCBListener(OnStatusTextLayout, this),
					true);
				statusText->Show(0xFF, NULL, NULL, 0.0f);
			}
			dlBtn->Hide(0xFF, NULL, NULL, 0.0f);
			paf::ui::Widget *szW = item->FindChild(paf::IDParam(0x405CA2A6u), 2);
			if (szW != NULL)
				szW->Hide(0xFF, NULL, NULL, 0.0f);
		} else if ((entry->contentFlags & 0x08000000u) != 0) {
			dlBtn->Show(0xFF, NULL, NULL, 0.0f);
		} else {
			paf::ui::Text *statusText = FindChildText(item, 0xF1A4BAD9u, 2);
			if (statusText != NULL) {
				uint32_t msgHash = ((entry->contentFlags & 0xF0000000u) != 0)
							   ? 0xB7548437u
							   : 0x64B14CFFu;
				paf::wstring msg = CheckoutPageBase::GetString(msgHash);
				CheckoutPageBase::SetWidgetText(statusText, msg, 0);
				statusText->AddEventListener(
					0x20100004,
					new paf::ui::EventCBListener(OnStatusTextLayout, this),
					true);
				statusText->Show(0xFF, NULL, NULL, 0.0f);
			}
			dlBtn->Hide(0xFF, NULL, NULL, 0.0f);
			paf::ui::Widget *szW = item->FindChild(paf::IDParam(0x405CA2A6u), 2);
			if (szW != NULL)
				szW->Hide(0xFF, NULL, NULL, 0.0f);
		}
	}
}

void CheckoutPage102::BuildFooterItems()
{
	m_footerTypes.clear();
	if (CheckoutPageBase::GetDialogType() == 5 && m_itemCount == 0)
		m_footerTypes.push_back(FOOTER_EMPTY);
	m_footerTypes.push_back(FOOTER_MORE);
}

void CheckoutPage102::OnUpdate()
{
	if (CheckoutPageBase::s_manager->IsRunningJob11() || m_listView == NULL)
		return;
	if (!m_downloadData->m_flagA || m_buttonWidth == 0.0f)
		return;

	if (m_itemCount == (int32_t)m_downloadData->m_currentIndex) {
		for (int32_t i = 0;; ++i) {
			paf::ui::listview::ListPos pos = m_listView->GetGeneratedPos(i);
			paf::ui::ListItem *item =
				m_listView->GetListItem(pos.m_segment, pos.m_cell);
			if (item == NULL)
				break;
			PopulateItem(item, item->GetCellIndex());
		}
	} else {
		m_itemCount = (int32_t)m_downloadData->m_currentIndex;
		BuildFooterItems();
		m_listView->Clear();
		m_listView->InsertSegment(0, 1);
		paf::math::v4 cellSize(0.0f, 90.0f, 0.0f, 0.0f);
		m_listView->SetCellSizeDefault(0, cellSize);
		m_listView->InsertCell(0, 0, (uint32_t)(m_itemCount + (int32_t)m_footerTypes.size()));
	}
}

void CheckoutPage102::AddFilterTab(int32_t filterId)
{
	paf::ui::Widget *tabContainer =
		m_rootWidget->FindChild(paf::IDParam(0xBB97D608u), 0);
	if (tabContainer == NULL)
		return;

	paf::Plugin::TemplateOpenParam openParam;
	CheckoutPageBase::s_plugin->TemplateOpen(tabContainer, paf::IDParam(0xCD8B095Fu),
						 openParam);

	paf::ui::Widget *tabW = tabContainer->FindChild(paf::IDParam(0x1280B599u), 0);
	if (tabW == NULL || !tabW->IsInherit(paf::ui::RadioButton::TypeName()))
		return;

	paf::ui::RadioButton *radio = static_cast<paf::ui::RadioButton *>(tabW);
	radio->m_focus_in_group = false;

	uint32_t descIdx = 0;
	for (; descIdx < 3; ++descIdx) {
		if (s_filterTabDescs[descIdx].filterId == filterId)
			break;
	}
	if (descIdx >= 3)
		return;

	radio->m_name = paf::IDParam();

	paf::ui::FocusShape shape;
	uint32_t texHash;
	if (m_tabMap.size() == 0) {
		texHash = 0xB7684A8Fu;
		shape.m_shape = 6;
	} else if ((int32_t)m_tabMap.size() < m_tabCount - 1) {
		texHash = 0x9B52A03Fu;
		shape.m_shape = 2;
	} else {
		texHash = 0xAEF9FE63u;
		shape.m_shape = 6;
		shape.m_rot = paf::math::v3(0.0f, 0.0f, 3.1415927f);
	}
	ScePafWidget_13B246E0(radio, &shape);

	paf::intrusive_ptr<paf::graph::Surface> bgTex = CheckoutPageBase::GetTexture(texHash);
	radio->SetTexture(bgTex, 0, 0);

	if (filterId == m_selectedFilter)
		radio->SetCheck(true, -0.1f, false);

	radio->AddEventListener(0x1000000B, new CheckoutPage102TabListener(this, filterId), true);

	paf::ui::Widget *inner = radio->FindChild(paf::IDParam(0xBA1DF837u), 0);
	if (inner == NULL)
		return;
	paf::ui::Widget *iconW = inner->FindChild(paf::IDParam(0x4710C2BEu), 0);
	if (iconW == NULL)
		return;
	paf::ui::Widget *labelParent = radio->FindChild(paf::IDParam(0x67B18BB8u), 0);
	if (labelParent == NULL)
		return;

	CheckoutPageBase::s_plugin->TemplateOpen(labelParent, s_filterTabDescs[descIdx].templateId,
						 openParam);
	if (filterId == 4) {
		paf::ui::Text *tabText = FindChildText(labelParent, 0xB6A0ED5Bu, 0);
		if (tabText != NULL) {
			scePafWidgetSetFontSize(tabText, 20.0f,
						(paf::graph::TextStyleAttribute)1, 0, 0);
			paf::wstring txt;
			tabText->GetString(txt);
			size_t regPos = txt.find(L"\x00AE", 0, 1);
			if (regPos != paf::wstring::npos) {
				scePafWidgetSetFontSize(tabText, 14.0f,
							(paf::graph::TextStyleAttribute)1,
							(int32_t)regPos, 1);
			}
		}
	}

	const paf::IDParam &iconTexId = (filterId == m_selectedFilter)
						? s_filterTabDescs[descIdx].selectedTexId
						: s_filterTabDescs[descIdx].normalTexId;
	paf::intrusive_ptr<paf::graph::Surface> iconTex =
		CheckoutPageBase::s_plugin->GetTexture(iconTexId);
	iconW->SetTexture(iconTex, 0, 0);
	paf::math::v4 iconSize((float)iconTex->GetWidth(), (float)iconTex->GetHeight(), 0.0f, 0.0f);
	iconW->SetSize(iconSize, NULL, 0x10004, 0, 0.0f, NULL, NULL);

	paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
	paf::math::v4 iconPos = iconW->GetPos(0, 0, zero);
	iconPos.set_y(s_filterTabDescs[descIdx].iconOffsetY);
	iconW->SetPos(iconPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);

	m_tabMap[filterId] = radio;
}

CheckoutPage102::CheckoutPage102()
	: CheckoutPageBase(0xC6A761E7u, -1),
	  m_downloadData(CheckoutGetDownloadData()),
	  m_itemCount(-1),
	  m_footerTypes(),
	  m_listView(NULL),
	  m_itemFactory(NULL),
	  m_tabMap(),
	  m_tabCount(0),
	  m_selectedFilter((int32_t)g_checkoutDownloadFilter),
	  m_autoRenewDialogId(-1),
	  m_measuredCount(0),
	  m_buttonWidth(0.0f),
	  m_measureButtons()
{
	m_itemFactory = new CheckoutPage102ItemFactory(this);

	paf::ui::Widget *lvW = m_rootWidget->FindChild(paf::IDParam(0xFA550B0Du), 0);
	if (lvW != NULL && lvW->IsInherit(paf::ui::ListView::TypeName()))
		m_listView = static_cast<paf::ui::ListView *>(lvW);

	m_listView->Clear();
	m_listView->SetScrollType((paf::ui::ListView::ScrollType)0);
	paf::math::v2 margin(480.0f, 480.0f);
	m_listView->SetGenerateMargin(margin);
	m_listView->SetItemFactory(m_itemFactory);
	m_listView->SetSegmentLayoutType(0, (paf::ui::ListView::LayoutType)0);

	bool hasPsmTab =
		(CheckoutPageBase::s_manager->m_storeXmlParser->m_availabilityFlags & 0x80u) != 0;

	paf::ui::Widget *headerSlot = m_rootWidget->FindChild(paf::IDParam(0x36B84D5Bu), 0);
	if (headerSlot != NULL) {
		if ((g_checkoutSessionAccountFlags & 1) != 0)
			++m_tabCount;
		if ((g_checkoutSessionAccountFlags & 2) != 0)
			++m_tabCount;
		if (hasPsmTab)
			++m_tabCount;

		paf::Plugin::TemplateOpenParam openParam;
		if (g_checkoutMode == 0x100 ||
		    (g_checkoutFlags & 0x01000000u) != 0 ||
		    g_checkoutSkuIdCount != 0 ||
		    g_checkoutProductIdCount != 0 ||
		    m_tabCount <= 1 ||
		    m_selectedFilter == 1) {
			m_selectedFilter = 1;
			CheckoutPageBase::s_plugin->TemplateOpen(
				headerSlot, paf::IDParam(0xC503F06Eu), openParam);
			paf::ui::Widget *titleW =
				m_rootWidget->FindChild(paf::IDParam(0xBF8C699Du), 0);
			uint32_t titleHash;
			if (CheckoutPageBase::GetDialogType() == 7 ||
			    (int32_t)g_checkoutFlags < 0 ||
			    (g_checkoutDialogType == 3 &&
			     (g_checkoutFlags & 0x40000000u) != 0)) {
				titleHash = 0x6202DEDFu;
			} else {
				titleHash = 0x3BB5C294u;
			}
			paf::wstring titleStr = CheckoutPageBase::GetString(titleHash);
			CheckoutPageBase::SetWidgetText(titleW, titleStr, 0);
		} else {
			CheckoutPageBase::s_plugin->TemplateOpen(
				headerSlot, paf::IDParam(0x543F7F8Au), openParam);
			paf::ui::Widget *tabBox =
				m_rootWidget->FindChild(paf::IDParam(0xBB97D608u), 0);
			if (tabBox != NULL) {
				if ((g_checkoutSessionAccountFlags & 1) != 0) {
					if (m_selectedFilter == 0)
						m_selectedFilter = 2;
					AddFilterTab(2);
				}
				if ((g_checkoutSessionAccountFlags & 2) != 0) {
					if (m_selectedFilter == 0)
						m_selectedFilter = 3;
					AddFilterTab(3);
				}
				if (hasPsmTab) {
					if (m_selectedFilter == 0)
						m_selectedFilter = 4;
					AddFilterTab(4);
				}
				paf::ui::Widget *focusBox =
					m_rootWidget->FindChild(paf::IDParam(0xA83DA872u), 0);
				if (focusBox != NULL) {
					paf::ui::Environment *env =
						paf::Framework::Instance()->GetEnvironmentInstance();
					if (focusBox->FindChild(env->m_focus_widget, 0) == NULL)
						focusBox->SetFocus(0);
				}
			}
		}
	}

	g_checkoutDownloadFilter = (uint32_t)m_selectedFilter;

	paf::ui::Widget *backBtn = m_rootWidget->FindChild(paf::IDParam(0xE037897Du), 0);
	if (backBtn != NULL) {
		backBtn->AddEventListener(
			0x10000008,
			new paf::ui::EventCBListener(OnBackButtonDecide, this), false);
	}

	for (uint32_t i = 0; i < 2; ++i) {
		paf::Plugin::TemplateOpenParam openParam;
		CheckoutPageBase::s_plugin->TemplateOpen(
			m_rootWidget, paf::IDParam(0x594EF823u), openParam);
		paf::ui::Widget *measureBtn =
			m_rootWidget->FindChild(paf::IDParam(0xF7427439u), 0);
		if (measureBtn != NULL) {
			measureBtn->m_name = paf::IDParam();
			measureBtn->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
			paf::wstring label =
				CheckoutPageBase::s_plugin->GetString(s_measureLabelIds[i]);
			CheckoutPageBase::SetWidgetText(measureBtn, label, 0);
			measureBtn->AddEventListener(
				0x20100004,
				new paf::ui::EventCBListener(OnMeasureLayoutEvent, this), true);
			m_measureButtons.push_back(measureBtn);
		}
	}

	BuildFooterItems();
	OnUpdate();
}

void CheckoutPage102::Close(float delay)
{
	if (m_autoRenewDialogId != -1) {
		int32_t dlgId = m_autoRenewDialogId;
		m_autoRenewDialogId = -1;
		SceCommonGuiDialog_BC311DC0(dlgId);
	}
	m_itemFactory->m_page = NULL;
	m_itemFactory = NULL;
	CheckoutPageBase::CancelCurrentJob();
	CheckoutPageBase::CancelImageRequests();
	m_tabMap.clear();
	CheckoutPageBase::Close(delay);
}

paf::ui::ListItem *CheckoutPage102::CreateListItem(
	paf::ui::listview::ItemFactory::CreateParam &param)
{
	if (m_itemCount < 0)
		return NULL;

	paf::Plugin::TemplateOpenParam openParam;
	paf::ui::ListItem *item = NULL;

	if (param.m_cell < m_itemCount) {
		CheckoutPageBase::s_plugin->TemplateOpen(
			param.m_parent, paf::IDParam(0x849E7255u), openParam);
		item = FindChildListItem(param.m_parent, 0xC01F990Fu);
		if (item != NULL) {
			item->m_name = paf::IDParam("");
			paf::math::v4 cellSz =
				param.m_list_view->GetCellSize(param.m_segment, param.m_cell);
			item->SetSize(cellSz, NULL, 0x10004, 0, 0.0f, NULL, NULL);
			item->SetAdjust(1, item->m_adjust_y, item->m_adjust_z);
		}
		m_listView->EnableFocusEvent(true);
		PopulateItem(item, param.m_cell);
		return item;
	}

	int32_t footerIdx = param.m_cell - m_itemCount;
	if (footerIdx < 0 || (uint32_t)footerIdx >= m_footerTypes.size())
		return NULL;

	switch (m_footerTypes[footerIdx]) {
	case 0:
		CheckoutPageBase::s_plugin->TemplateOpen(
			param.m_parent, paf::IDParam(0xD56D088Fu), openParam);
		m_listView->EnableFocusEvent(false);
		break;
	case 1:
		CheckoutPageBase::s_plugin->TemplateOpen(
			param.m_parent, paf::IDParam(0xA7D551F6u), openParam);
		break;
	case 2: {
		CheckoutPageBase::s_plugin->TemplateOpen(
			param.m_parent, paf::IDParam(0x11965B5Au), openParam);
		paf::ui::ListItem *li = FindChildListItem(param.m_parent, 0xC01F990Fu);
		if (li != NULL) {
			paf::ui::Button *btn = FindChildButton(li, 0xA1A9FFF1u);
			if (btn != NULL) {
				btn->AddEventListener(
					0x10000008,
					new paf::ui::EventCBListener(OnItemButtonDecide, this),
					false);
			}
		}
		break;
	}
	case 3: {
		CheckoutPageBase::s_plugin->TemplateOpen(
			param.m_parent, paf::IDParam(0x2D8432F0u), openParam);
		paf::ui::Text *linkText = FindChildText(m_rootWidget, 0xB630753Fu, 0);
		if (linkText != NULL) {
			paf::wstring raw = CheckoutPageBase::GetString(0xB5E543A9u);
			paf::wstring bidi = CheckoutFormatBidiDate(raw);
			CheckoutPageBase::SetWidgetText(linkText, bidi, 0);
			SetupTextLinkStyle(linkText);
			linkText->AddEventListener(
				0x10000003,
				new paf::ui::EventCBListener(OnFooterLinkDecide, this), true);
		}
		break;
	}
	default:
		return NULL;
	}

	item = FindChildListItem(param.m_parent, 0xC01F990Fu);
	if (item != NULL)
		item->m_name = paf::IDParam("");
	PopulateItem(item, param.m_cell);
	return item;
}

void CheckoutPage102::UpdateTabIcon(int32_t filterId)
{
	paf::ui::Widget *tabW = m_tabMap[filterId];
	if (tabW == NULL)
		return;

	uint32_t descIdx = 0;
	for (; descIdx < 3; ++descIdx) {
		if (s_filterTabDescs[descIdx].filterId == filterId)
			break;
	}
	if (descIdx >= 3)
		return;

	paf::ui::Widget *iconW = tabW->FindChild(paf::IDParam(0x4710C2BEu), 0);
	if (iconW != NULL) {
		const paf::IDParam &texId = (filterId == m_selectedFilter)
						    ? s_filterTabDescs[descIdx].selectedTexId
						    : s_filterTabDescs[descIdx].normalTexId;
		paf::intrusive_ptr<paf::graph::Surface> tex =
			CheckoutPageBase::s_plugin->GetTexture(texId);
		iconW->SetTexture(tex, 0, 0);
	}
}

void CheckoutPage102::OnBack()
{
	g_checkoutDownloadFilter = 0;
	CheckoutPageBase::NavigateToPage(0, 0);
}

void CheckoutPage102::OpenAutoRenewDialog(int32_t itemOffset)
{
	CheckoutDownloadItem *entry = m_downloadData->m_items[itemOffset];
	SceRtcTick startTick;
	startTick.tick = entry->purchaseDate;
	SceRtcTick endTick;
	endTick.tick = entry->currentDate;
	paf::wstring startDate = CheckoutFormatTickDate(&startTick);
	paf::wstring endDate = CheckoutFormatTickDate(&endTick);

	CommonGuiLayoutDialogParam param;
	param.layout = s_autoRenewDialogLayout;
	*(paf::math::v4 *)param.bgColor = CheckoutPageBase::s_manager->m_bgColor;
	*(paf::math::v4 *)param.dimmerColor = CheckoutPageBase::s_manager->m_dimmerColor;
	param.resourcePlugin = CheckoutPageBase::s_plugin;
	param.handler = new CheckoutPage102AutoRenewHandler(this, itemOffset);
	param.priority = CheckoutPageBase::s_plugin->m_draw_priority - 3;

	m_autoRenewDialogId = SceCommonGuiDialog_CCFCD9A6(&param);
	if (m_autoRenewDialogId >= 0) {
		paf::ui::Widget *startDateWidget =
			SceCommonGuiDialog_8947FC23(m_autoRenewDialogId, 1);
		if (startDateWidget != NULL)
			CheckoutPageBase::SetWidgetText(startDateWidget, startDate, 0);
		paf::ui::Widget *endDateWidget =
			SceCommonGuiDialog_8947FC23(m_autoRenewDialogId, 2);
		if (endDateWidget != NULL)
			CheckoutPageBase::SetWidgetText(endDateWidget, endDate, 0);
		paf::ui::Widget *cbW = SceCommonGuiDialog_8947FC23(m_autoRenewDialogId, 15);
		if (cbW != NULL && cbW->IsInherit(paf::ui::CheckBox::TypeName())) {
			paf::ui::CheckBox *cb = static_cast<paf::ui::CheckBox *>(cbW);
			cb->SetCheck(entry->isDownloadable, -0.1f, false);
			paf::ui::Widget *cancelBtn =
				SceCommonGuiDialog_8947FC23(m_autoRenewDialogId, 12);
			if (cancelBtn != NULL)
				cancelBtn->SetFocusDirectionWidget(0, cb);
			paf::ui::Widget *okBtn =
				SceCommonGuiDialog_8947FC23(m_autoRenewDialogId, 13);
			if (okBtn != NULL)
				okBtn->SetFocusDirectionWidget(0, cb);
		}
	}
}

void CheckoutPage102::OnItemAction(paf::ui::ListItem *item)
{
	if (CheckoutPageBase::s_manager->m_activeJob != NULL)
		return;

	int32_t cellIdx = item->GetCellIndex();
	if (cellIdx >= (int32_t)m_downloadData->m_currentIndex) {
		if (m_footerTypes[cellIdx - (int32_t)m_downloadData->m_currentIndex] == 2)
			CheckoutPageBase::NavigateToPage(0, 0);
		return;
	}

	int32_t itemOffset = cellIdx - (int32_t)m_downloadData->m_totalCount;
	if (itemOffset >= 0 && (uint32_t)itemOffset < m_downloadData->m_items.size()) {
		CheckoutDownloadItem *entry = m_downloadData->m_items[itemOffset];
		if ((entry->contentFlags & 0x08000000u) != 0 && entry->downloadFlags == 0) {
			OpenAutoRenewDialog(itemOffset);
			return;
		}
	}

	m_downloadData->m_errorCode = cellIdx;
	m_downloadData->m_state = 1;
	if (m_downloadData->m_flagB && m_downloadData->m_flagC)
		CheckoutPageBase::RequestPageAction(0x208);
	else
		CheckoutPageBase::RequestPageAction(0x101);
}

void CheckoutPage102::OnFooterLinkClicked()
{
	CheckoutPageBase::NotifyPageReady();
}

void CheckoutPage102::OnItemButtonDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					 void *userData)
{
	(void)type;
	(void)e;
	paf::ui::Widget *parent = static_cast<paf::ui::Widget *>(self)->m_parent;
	while (parent != NULL) {
		if (parent->IsInherit(paf::ui::ListItem::TypeName())) {
			paf::ui::ListItem *li =
				parent->IsInherit(paf::ui::ListItem::TypeName())
					? static_cast<paf::ui::ListItem *>(parent)
					: NULL;
			static_cast<CheckoutPage102 *>(userData)->OnItemAction(li);
			return;
		}
		parent = parent->m_parent;
	}
}

void CheckoutPage102::OnBackButtonDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					 void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	if (userData != NULL)
		static_cast<CheckoutPage102 *>(userData)->OnBack();
}

void CheckoutPage102::OnFooterLinkDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					 void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	if (userData != NULL)
		static_cast<CheckoutPage102 *>(userData)->OnFooterLinkClicked();
}

void CheckoutPage102::OnMeasureButtonLayout()
{
	++m_measuredCount;
	if (m_measuredCount == 2) {
		for (uint32_t i = 0; i < 2; ++i) {
			paf::math::v4 *sz = m_measureButtons[i]->GetSize(0);
			if (sz->extract_x() > m_buttonWidth)
				m_buttonWidth = sz->extract_x();
		}
		OnUpdate();
	}
}

void CheckoutPage102::OnMeasureLayoutEvent(int32_t type, paf::ui::Handler *self,
					   paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	if (userData != NULL)
		static_cast<CheckoutPage102 *>(userData)->OnMeasureButtonLayout();
}

void CheckoutPage102::OnStatusTextLayout(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					 void *userData)
{
	(void)type;
	(void)e;
	(void)userData;
	if (self != NULL) {
		paf::ui::Text *text = static_cast<paf::ui::Text *>(self);
		uint32_t lineCount = 0;
		text->GetLineCount(lineCount);
		if (lineCount == 1) {
			text->SetLayoutAttribute((paf::graph::TextLayoutAttribute)2, 2);
			text->SetLayoutAttribute((paf::graph::TextLayoutAttribute)0, 2);
		} else {
			text->SetLayoutAttribute((paf::graph::TextLayoutAttribute)2, 0);
			text->SetLayoutAttribute((paf::graph::TextLayoutAttribute)0, 0);
		}
	}
}

void CheckoutPage102::ApplyAutoRenewToggle(paf::ui::Widget *checkBox, int32_t itemOffset)
{
	if (checkBox != NULL && checkBox->IsInherit(paf::ui::CheckBox::TypeName())) {
		bool checked = static_cast<paf::ui::CheckBox *>(checkBox)->IsChecked();
		CheckoutDownloadItem *entry = m_downloadData->m_items[itemOffset];
		if (entry->isDownloadable != checked) {
			paf::wstring msg = CheckoutPageBase::GetString(0x632B6733u);
			CheckoutPageBase::OpenWaitDialog(msg, false, NULL, true);
			entry->isDownloadable = checked;
			m_downloadData->m_errorCode = itemOffset;
			CheckoutPageBase::StartJob(21);
		}
	}
}
