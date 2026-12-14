/*
 * surveillance_view.cpp: PS TV (Dolce) controller/USB surveillance view,
 * update method select sub-view, and shared RichText scroll/focus helpers.
 */
#include "safemode_app.h"
#include <libkernel/libkernel.h>
#include <kernel/iofilemgr_driver.h>
#include <thread/thread.h>
#include <common/main_thread_call_list.h>
#include <common/encoded_string.h>
#include <msg_dialog_util.h>
#include <std/string.h>

namespace safemode {

class DolceSurveillanceProxyJob : public paf::job::JobItem {
public:
	__attribute__((noinline)) explicit DolceSurveillanceProxyJob(int mode)
		: paf::job::JobItem("SceSafemodeServeillanceProxyJob", NULL),
		  m_stopRequested(false),
		  m_finished(false),
		  m_result(0),
		  m_ctrlConnected(false),
		  m_usbConnected(false),
		  m_mode(mode)
	{
	}

	virtual ~DolceSurveillanceProxyJob() {}

	__attribute__((noinline)) bool isFinished() const { return m_finished; }

	__attribute__((noinline)) int requestStop()
	{
		if (m_finished || m_stopRequested)
			return (int)0x8019000A;
		m_stopRequested = true;
		return 0;
	}

	__attribute__((noinline)) int getCtrlConnected(bool *out) const
	{
		*out = m_ctrlConnected;
		return 0;
	}

	__attribute__((noinline)) int getUsbConnected(bool *out) const
	{
		*out = m_usbConnected;
		return 0;
	}

	virtual int32_t Run()
	{
		for (;;) {
			paf::thread::Sleep(1000);
			if (m_stopRequested)
				return 0;
			if (m_mode == 1) {
				m_ctrlConnected = (vshCtrlGetActiveControllerPort() != 0);
			} else if (m_mode == 2) {
				SceUID fd = sceIoOpen("sdstor0:uma-lp-act-entire", SCE_O_RDONLY, 0);
				bool connected = false;
				if (fd >= 0) {
					sceIoClose(fd);
					connected = true;
				}
				m_usbConnected = connected;
			} else {
				return (int)0x80190009;
			}
		}
	}

	virtual void Finish(int32_t result)
	{
		m_result = result;
		m_finished = true;
	}

private:
	bool m_stopRequested;
	bool m_finished;
	int32_t m_result;
	bool m_ctrlConnected;
	bool m_usbConnected;
	int m_mode;
};

namespace {

DolceSurveillanceView *s_dolceViewInstance = NULL;
UpdateMethodSelectView *s_updateSelectInstance = NULL;

void onDolceButtonFocusIn(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	uint32_t id = (uint32_t)(uintptr_t)userdata;
	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
	if (id == 12 || id == 13) {
		if (w != NULL)
			static_cast<paf::ui::ButtonBase *>(w)->SetGlowAnim(7, true);
	} else if (w != NULL) {
		paf::graph::DrawObj *bg = w->GetDrawObj(0);
		if (bg != NULL)
			bg->SetColor(colorFocusBlue());
		paf::graph::DrawObj *label = w->GetDrawObj(1);
		if (label != NULL)
			label->SetColor(colorBlack());
	}
}

void onDolceButtonFocusOut(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	uint32_t id = (uint32_t)(uintptr_t)userdata;
	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
	if (id == 12 || id == 13) {
		if (w != NULL)
			static_cast<paf::ui::ButtonBase *>(w)->SetGlowAnim(0, true);
	} else if (w != NULL) {
		if (id == 0xE7785AF6u || id == 0xA7B2770Cu || id == 0x2FBB361Bu) {
			paf::graph::DrawObj *bg = w->GetDrawObj(0);
			if (bg != NULL)
				bg->SetColor(colorBlack());
		} else {
			paf::graph::DrawObj *bg = w->GetDrawObj(0);
			if (bg != NULL)
				bg->SetColor(colorUnfocusDark());
		}
		paf::graph::DrawObj *label = w->GetDrawObj(1);
		if (label != NULL)
			label->SetColor(colorWhite());
	}
}

void onDolceButtonFocusUp(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	int idx = (int)(intptr_t)userdata - 1;
	for (; idx >= 0; --idx) {
		int slot = idx >= 3 ? 0 : idx;
		if (!s_dolceViewInstance->isButtonDisabled(slot)) {
			paf::ui::Scene *page = s_dolceViewInstance->getPage();
			if (page != NULL) {
				paf::ui::Widget *w = page->FindChild(
					paf::IDParam(s_dolceViewInstance->getButtonId(slot)), 0);
				if (w != NULL)
					w->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
			}
			break;
		}
	}
}

void onDolceButtonFocusDown(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			    void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	int idx = (int)(intptr_t)userdata + 1;
	for (; idx < 3; ++idx) {
		int slot = idx < 0 ? 0 : idx;
		if (!s_dolceViewInstance->isButtonDisabled(slot)) {
			paf::ui::Scene *page = s_dolceViewInstance->getPage();
			if (page != NULL) {
				paf::ui::Widget *w = page->FindChild(
					paf::IDParam(s_dolceViewInstance->getButtonId(slot)), 0);
				if (w != NULL)
					w->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
			}
			break;
		}
	}
}

void onDolceUsbCancelDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	DolceSurveillanceView *view = static_cast<DolceSurveillanceView *>(userdata);
	if (view != NULL) {
		view->setSurveillanceEvent(0);
		paf::Plugin::PageCloseParam closeParam;
		view->getViewPlugin()->PageClose(paf::IDParam(0xCA764704u), closeParam);
		view->openDolceSelectPage();
	}
}

__attribute__((noinline)) void releaseActiveUpdateHandle(SystemUpdateView *up)
{
	(void)up;
}

void onDolceSelectDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	if (userdata == NULL || self == NULL)
		return;
	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
	uint32_t id = w->m_name.GetIDHash();
	switch (id) {
	case 0xE7785AF6u:
		MainView::onDolceSurveillanceCancel();
		break;
	case 0xA7B2770Cu:
		MainView::onStartUpdateFromPc();
		break;
	case 0x2FBB361Bu: {
		SystemUpdateView *up = SystemUpdateView::getActiveView();
		if (up != NULL)
			up->closeAndReturnToMain(0x0BF085B5u, true);
		releaseActiveUpdateHandle(up);
		break;
	}
	default:
		break;
	}
}

void onUpdateSelectFocusIn(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	uint32_t id = (uint32_t)(uintptr_t)userdata;
	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
	if (id == 12 || id == 13) {
		if (w != NULL)
			static_cast<paf::ui::ButtonBase *>(w)->SetGlowAnim(7, true);
	} else if (w != NULL) {
		paf::graph::DrawObj *bg = w->GetDrawObj(0);
		if (bg != NULL)
			bg->SetColor(colorFocusBlue());
		paf::graph::DrawObj *label = w->GetDrawObj(1);
		if (label != NULL)
			label->SetColor(colorBlack());
	}
}

void onUpdateSelectFocusOut(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	uint32_t id = (uint32_t)(uintptr_t)userdata;
	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
	if (id == 12 || id == 13) {
		if (w != NULL)
			static_cast<paf::ui::ButtonBase *>(w)->SetGlowAnim(0, true);
	} else if (w != NULL) {
		if (id == 0x2BB4DF9Eu || id == 0x72A611B7u || id == 0xF585D1B7u) {
			paf::graph::DrawObj *bg = w->GetDrawObj(0);
			if (bg != NULL)
				bg->SetColor(colorBlack());
		} else {
			paf::graph::DrawObj *bg = w->GetDrawObj(0);
			if (bg != NULL)
				bg->SetColor(colorUnfocusDark());
		}
		paf::graph::DrawObj *label = w->GetDrawObj(1);
		if (label != NULL)
			label->SetColor(colorWhite());
	}
}

void onUpdateSelectFocusUp(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			   void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	int idx = (int)(intptr_t)userdata - 1;
	for (; idx >= 0; --idx) {
		int slot = idx >= 3 ? 0 : idx;
		if (!s_updateSelectInstance->isButtonDisabled(slot)) {
			paf::ui::Scene *page = s_updateSelectInstance->getPage();
			if (page != NULL) {
				paf::ui::Widget *w = page->FindChild(
					paf::IDParam(s_updateSelectInstance->getButtonId(slot)), 0);
				if (w != NULL)
					w->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
			}
			break;
		}
	}
}

void onUpdateSelectFocusDown(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			     void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	int idx = (int)(intptr_t)userdata + 1;
	for (; idx < 3; ++idx) {
		int slot = idx < 0 ? 0 : idx;
		if (!s_updateSelectInstance->isButtonDisabled(slot)) {
			paf::ui::Scene *page = s_updateSelectInstance->getPage();
			if (page != NULL) {
				paf::ui::Widget *w = page->FindChild(
					paf::IDParam(s_updateSelectInstance->getButtonId(slot)), 0);
				if (w != NULL)
					w->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
			}
			break;
		}
	}
}

void onUpdateSelectDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	if (userdata == NULL || self == NULL)
		return;
	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
	uint32_t id = w->m_name.GetIDHash();
	switch (id) {
	case 0x2BB4DF9Eu:
		MainView::onStartUpdateFromPs3();
		break;
	case 0x72A611B7u:
		MainView::onStartUpdateFromPc();
		break;
	case 0xF585D1B7u: {
		SystemUpdateView *up = SystemUpdateView::getActiveView();
		if (up != NULL)
			up->closeAndReturnToMain(0x75FD0519u, true);
		releaseActiveUpdateHandle(up);
		break;
	}
	default:
		break;
	}
}

} // namespace

/* ---------------- DolceSurveillanceView ---------------- */

DolceSurveillanceView *DolceSurveillanceView::createInstance(paf::Plugin *plugin)
{
	if (s_dolceViewInstance == NULL)
		s_dolceViewInstance = new DolceSurveillanceView(plugin);
	return s_dolceViewInstance;
}

DolceSurveillanceView *DolceSurveillanceView::getInstance()
{
	return s_dolceViewInstance;
}

void DolceSurveillanceView::destroyInstance()
{
	if (s_dolceViewInstance != NULL) {
		delete s_dolceViewInstance;
		s_dolceViewInstance = NULL;
	}
}

DolceSurveillanceView::DolceSurveillanceView(paf::Plugin *plugin)
	: m_viewPlugin(plugin),
	  m_page(NULL),
	  m_currentEvent(0),
	  m_ctrlConnected(false),
	  m_usbConnected(false),
	  m_jobQueue(NULL),
	  m_state(0),
	  m_nextState(0),
	  m_dialogId(0)
{
	for (int i = 0; i < 3; ++i) {
		m_buttonDisabled[i] = 0;
		m_buttonIds[i] = 0;
	}
}

DolceSurveillanceView::~DolceSurveillanceView()
{
	s_dolceViewInstance = NULL;
}

void DolceSurveillanceView::open()
{
}

void DolceSurveillanceView::execute()
{
}

void DolceSurveillanceView::cancel()
{
}

int DolceSurveillanceView::initialize()
{
	if (m_jobQueue != NULL)
		return (int)0x8019000A;

	paf::job::JobQueue::Option opt;
	opt.priority = 0x10000101;
	opt.stackSize = 0x4000;
	opt.numThreads = 1;
	m_jobQueue = new paf::job::JobQueue("SceSafemodeSurveillanceJobQueue", &opt);
	if (m_jobQueue == NULL)
		return (int)0x80190001;

	paf::common::MainThreadCallList::Register(onSurveillanceMainTick, this);
	return 0;
}

int DolceSurveillanceView::finalize()
{
	if (m_job.get() != NULL) {
		m_job->requestStop();
		do {
			paf::thread::Sleep(1);
		} while (!m_job->isFinished());
		m_job.reset();
	}

	if (m_jobQueue != NULL) {
		if (m_jobQueue->NumItems() != 0) {
			m_jobQueue->CancelAllItems();
			m_jobQueue->WaitEmpty();
		}
		delete m_jobQueue;
		m_jobQueue = NULL;
	}

	paf::common::MainThreadCallList::Unregister(onSurveillanceMainTick, this);
	return 0;
}

void DolceSurveillanceView::setEnterButtonAssign(int assign)
{
	setContext(m_viewPlugin, assign);
}

void DolceSurveillanceView::setupButton(paf::ui::Widget *widget, uint32_t widgetId, int index,
					bool focused, uint8_t enableMask, int maskBit)
{
	if (focused)
		widget->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
	m_buttonIds[index] = widgetId;
	if (!widget->m_touch_region_option)
		widget->m_enable_tap = false;

	widget->AddEventCallback(UI_EVT_FOCUS_IN, onDolceButtonFocusIn,
				 (void *)(uintptr_t)widgetId);
	widget->AddEventCallback(UI_EVT_FOCUS_OUT, onDolceButtonFocusOut,
				 (void *)(uintptr_t)widgetId);
	widget->AddEventCallback(UI_EVT_FOCUS_SWITCH_UP, onDolceButtonFocusUp,
				 (void *)(intptr_t)index);
	widget->AddEventCallback(UI_EVT_FOCUS_SWITCH_DOWN, onDolceButtonFocusDown,
				 (void *)(intptr_t)index);

	if (focused) {
		paf::graph::DrawObj *label = widget->GetDrawObj(1);
		if (label != NULL)
			label->SetColor(colorBlack());
	}

	int disabled = 0;
	if ((enableMask & (uint8_t)maskBit) == 0) {
		paf::graph::DrawObj *label = widget->GetDrawObj(1);
		if (label != NULL)
			label->SetColor(colorDisabledGray());
		disabled = 1;
	}
	m_buttonDisabled[index] = disabled;
}

int DolceSurveillanceView::openDolceSelectPage()
{
	paf::Plugin::PageOpenParam openParam;
	m_page = m_viewPlugin->PageOpen(paf::IDParam(0x0BF085B5u), openParam);
	if (m_page == NULL)
		return (int)0x80190008;

	static const uint32_t kBtnIds[3] = { 0xE7785AF6u, 0xA7B2770Cu, 0x2FBB361Bu };
	for (int i = 0; i < 3; ++i) {
		paf::ui::Widget *w = m_page->FindChild(paf::IDParam(kBtnIds[i]), 0);
		if (w != NULL) {
			setupButton(w, kBtnIds[i], i, i == 0, 1, 1);
			w->AddEventCallback(UI_EVT_BTN_DECIDE, onDolceSelectDecide, this);
		}
	}

	paf::wstring guide;
	const wchar_t *enterStr = m_viewPlugin->GetString(
		paf::IDParam(m_enterButtonAssign != 0 ? 0xBCF367FFu : 0x52611FF8u));
	if (enterStr != NULL)
		guide = enterStr;
	const wchar_t *suffix = m_viewPlugin->GetString(paf::IDParam(0xB7F752B8u));
	if (suffix != NULL)
		guide.append(suffix);

	paf::ui::Widget *guideWidget = m_page->FindChild(paf::IDParam(0x7AB51987u), 0);
	if (guideWidget != NULL && guideWidget->IsInherit(paf::ui::Text::TypeName()))
		static_cast<paf::ui::Text *>(guideWidget)->SetString(guide);

	return 0;
}

int DolceSurveillanceView::startMainSurveillance()
{
	paf::Plugin::PageOpenParam openParam;
	m_page = m_viewPlugin->PageOpen(paf::IDParam(0x4A880CFCu), openParam);
	if (m_page == NULL)
		return (int)0x80190008;
	setSurveillanceEvent(0x4A880CFC);
	return 0;
}

int DolceSurveillanceView::stopSurveillance()
{
	paf::Plugin::PageCloseParam closeParam;
	m_viewPlugin->PageClose(paf::IDParam(0x4A880CFCu), closeParam);
	setSurveillanceEvent(0);
	return 0;
}

int DolceSurveillanceView::onCancelOrBack()
{
	paf::Plugin::PageCloseParam closeParam;
	m_viewPlugin->PageClose(paf::IDParam(0x0BF085B5u), closeParam);

	paf::Plugin::PageOpenParam openParam;
	m_page = m_viewPlugin->PageOpen(paf::IDParam(0xCA764704u), openParam);
	if (m_page == NULL)
		return (int)0x80190008;

	SceKernelSystemSwVersion fwInfo;
	fwInfo.size = sizeof(fwInfo);
	int ret = sceKernelGetSystemSwVersion(&fwInfo);
	if (ret != 0)
		return ret;

	paf::common::EncodedString verEnc;
	verEnc.Construct(fwInfo.versionString, paf::common::EncodedString::Encoding_Utf8);
	paf::wstring fmt;
	const wchar_t *fmtStr = m_viewPlugin->GetString(paf::IDParam(0xE6CF0DB6u));
	if (fmtStr != NULL)
		fmt = fmtStr;
	paf::wstring formatted = MsgDialogFormat(fmt.c_str(), verEnc.GetWideString());
	verEnc.Destroy();

	paf::ui::Widget *msgWidget = m_page->FindChild(paf::IDParam(0xEC6A8286u), 0);
	if (msgWidget != NULL && msgWidget->IsInherit(paf::ui::Text::TypeName()))
		static_cast<paf::ui::Text *>(msgWidget)->SetString(formatted);

	paf::ui::Widget *cancelBtn = m_page->FindChild(paf::IDParam(0xB0BE37A8u), 0);
	if (cancelBtn != NULL && cancelBtn->IsInherit(paf::ui::ButtonBase::TypeName())) {
		if (!cancelBtn->m_touch_region_option)
			cancelBtn->m_enable_tap = false;
		paf::graph::DrawObj *bg = cancelBtn->GetDrawObj(0);
		if (bg != NULL)
			bg->SetColor(colorFocusBlue());
		paf::graph::DrawObj *label = cancelBtn->GetDrawObj(1);
		if (label != NULL)
			label->SetColor(colorBlack());
		cancelBtn->AddEventCallback(UI_EVT_BTN_DECIDE, onDolceUsbCancelDecide, this);
		cancelBtn->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
	}

	paf::wstring guide;
	const wchar_t *enterStr = m_viewPlugin->GetString(
		paf::IDParam(m_enterButtonAssign != 0 ? 0xBCF367FFu : 0x52611FF8u));
	if (enterStr != NULL)
		guide = enterStr;
	const wchar_t *suffix = m_viewPlugin->GetString(paf::IDParam(0xB7F752B8u));
	if (suffix != NULL)
		guide.append(suffix);

	paf::ui::Widget *guideWidget = m_page->FindChild(paf::IDParam(0x7AB51987u), 0);
	if (guideWidget != NULL && guideWidget->IsInherit(paf::ui::Text::TypeName()))
		static_cast<paf::ui::Text *>(guideWidget)->SetString(guide);

	setSurveillanceEvent((int)0xCA764704);
	return 0;
}

int DolceSurveillanceView::closeControllerDialog()
{
	paf::Plugin::PageCloseParam closeParam;
	m_viewPlugin->PageClose(paf::IDParam(0xCA764704u), closeParam);
	setSurveillanceEvent(0);
	return 0;
}

int DolceSurveillanceView::startUsbUpdateSurveillance()
{
	paf::Plugin::PageOpenParam openParam;
	m_page = m_viewPlugin->PageOpen(paf::IDParam(0x0802EF6Du), openParam);
	if (m_page == NULL)
		return (int)0x80190008;
	setSurveillanceEvent(0x0802EF6D);
	return 0;
}

int DolceSurveillanceView::stopUsbUpdateSurveillance()
{
	paf::Plugin::PageCloseParam closeParam;
	m_viewPlugin->PageClose(paf::IDParam(0x0802EF6Du), closeParam);
	setSurveillanceEvent(0);
	return 0;
}

int DolceSurveillanceView::pollEvent() const
{
	return m_currentEvent;
}

void DolceSurveillanceView::setSurveillanceEvent(int eventId)
{
	switch (eventId) {
	case 0:
		switch (m_currentEvent) {
		case 0x0802EF6D:
		case 0x4A880CFC:
		case 0x5404540A:
		case (int)0xAB0C42F8:
			m_ctrlConnected = false;
			if (m_state != 0)
				m_nextState = 3;
			break;
		case (int)0xCA764704:
			m_usbConnected = false;
			if (m_state != 0)
				m_nextState = 6;
			break;
		default:
			break;
		}
		m_currentEvent = 0;
		break;
	case 0x0802EF6D:
	case 0x4A880CFC:
	case 0x5404540A:
	case (int)0xAB0C42F8:
		m_ctrlConnected = false;
		if (m_state != 0)
			m_nextState = 1;
		else
			m_state = 1;
		m_currentEvent = eventId;
		break;
	case (int)0xCA764704:
		m_usbConnected = false;
		if (m_state != 0)
			m_nextState = 4;
		else
			m_state = 4;
		m_currentEvent = eventId;
		break;
	default:
		break;
	}
}

bool DolceSurveillanceView::isActive() const
{
	return m_ctrlConnected;
}

bool DolceSurveillanceView::isUsbUpdateWaiting() const
{
	return m_usbConnected;
}

int DolceSurveillanceView::getSurveillanceDialogId() const
{
	return m_dialogId;
}

void DolceSurveillanceView::setSurveillanceDialogId(int dialogId)
{
	m_dialogId = dialogId;
}

void DolceSurveillanceView::onSurveillanceMainTick(void *userdata)
{
	DolceSurveillanceView *self = static_cast<DolceSurveillanceView *>(userdata);
	if (self == NULL)
		return;

	switch (self->m_state) {
	case 1:
		self->m_ctrlConnected = false;
		if (self->m_job.get() != NULL && !self->m_job->isFinished()) {
			self->m_job->requestStop();
			if (!self->m_job->isFinished())
				break;
		}
		self->m_job.reset();
		self->m_job.reset(new DolceSurveillanceProxyJob(1));
		if (self->m_job.get() != NULL) {
			paf::common::SharedPtr<paf::job::JobItem> item(self->m_job);
			self->m_jobQueue->Enqueue(item);
		}
		self->m_state = 2;
		break;
	case 2:
		if (self->m_job.get() != NULL) {
			bool connected = false;
			self->m_job->getCtrlConnected(&connected);
			self->m_ctrlConnected = connected;
			if (connected || self->m_nextState != 0) {
				self->m_job->requestStop();
				self->m_state = 3;
			}
		}
		break;
	case 3:
		if (self->m_job.get() != NULL) {
			if (!self->m_job->isFinished())
				break;
			self->m_job.reset();
		}
		self->m_state = self->m_nextState;
		self->m_nextState = 0;
		break;
	case 4:
		self->m_usbConnected = false;
		if (self->m_job.get() != NULL && !self->m_job->isFinished()) {
			self->m_job->requestStop();
			if (!self->m_job->isFinished())
				break;
		}
		self->m_job.reset();
		self->m_job.reset(new DolceSurveillanceProxyJob(2));
		if (self->m_job.get() != NULL) {
			paf::common::SharedPtr<paf::job::JobItem> item(self->m_job);
			self->m_jobQueue->Enqueue(item);
		}
		self->m_state = 5;
		break;
	case 5:
		if (self->m_job.get() != NULL) {
			bool connected = false;
			self->m_job->getUsbConnected(&connected);
			self->m_usbConnected = connected;
			if (connected || self->m_nextState != 0) {
				self->m_job->requestStop();
				self->m_state = 6;
			}
		}
		break;
	case 6:
		if (self->m_job.get() != NULL) {
			if (!self->m_job->isFinished())
				break;
			self->m_job.reset();
		}
		self->m_state = self->m_nextState;
		self->m_nextState = 0;
		break;
	default:
		break;
	}
}

/* ---------------- UpdateMethodSelectView ---------------- */

UpdateMethodSelectView *UpdateMethodSelectView::createInstance(paf::Plugin *plugin)
{
	if (s_updateSelectInstance == NULL)
		s_updateSelectInstance = new UpdateMethodSelectView(plugin);
	return s_updateSelectInstance;
}

UpdateMethodSelectView *UpdateMethodSelectView::getInstance()
{
	return s_updateSelectInstance;
}

void UpdateMethodSelectView::destroyInstance()
{
	if (s_updateSelectInstance != NULL) {
		delete s_updateSelectInstance;
		s_updateSelectInstance = NULL;
	}
}

UpdateMethodSelectView::UpdateMethodSelectView(paf::Plugin *plugin)
	: m_viewPlugin(plugin), m_page(NULL)
{
	for (int i = 0; i < 3; ++i) {
		m_buttonDisabled[i] = 0;
		m_buttonIds[i] = 0;
	}
}

UpdateMethodSelectView::~UpdateMethodSelectView()
{
	s_updateSelectInstance = NULL;
}

void UpdateMethodSelectView::open()
{
}

void UpdateMethodSelectView::execute()
{
}

void UpdateMethodSelectView::cancel()
{
}

int UpdateMethodSelectView::initialize()
{
	return 0;
}

int UpdateMethodSelectView::finalize()
{
	return 0;
}

void UpdateMethodSelectView::setEnterButtonAssign(int assign)
{
	setContext(m_viewPlugin, assign);
}

void UpdateMethodSelectView::setupButton(paf::ui::Widget *widget, uint32_t widgetId, int index,
					 bool focused, uint8_t enableMask, int maskBit)
{
	if (focused)
		widget->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
	m_buttonIds[index] = widgetId;
	if (!widget->m_touch_region_option)
		widget->m_enable_tap = false;

	widget->AddEventCallback(UI_EVT_FOCUS_IN, onUpdateSelectFocusIn,
				 (void *)(uintptr_t)widgetId);
	widget->AddEventCallback(UI_EVT_FOCUS_OUT, onUpdateSelectFocusOut,
				 (void *)(uintptr_t)widgetId);
	widget->AddEventCallback(UI_EVT_FOCUS_SWITCH_UP, onUpdateSelectFocusUp,
				 (void *)(intptr_t)index);
	widget->AddEventCallback(UI_EVT_FOCUS_SWITCH_DOWN, onUpdateSelectFocusDown,
				 (void *)(intptr_t)index);

	if (focused) {
		paf::graph::DrawObj *label = widget->GetDrawObj(1);
		if (label != NULL)
			label->SetColor(colorBlack());
	}

	int disabled = 0;
	if ((enableMask & (uint8_t)maskBit) == 0) {
		paf::graph::DrawObj *label = widget->GetDrawObj(1);
		if (label != NULL)
			label->SetColor(colorDisabledGray());
		disabled = 1;
	}
	m_buttonDisabled[index] = disabled;
}

int UpdateMethodSelectView::openSelectPage()
{
	paf::Plugin::PageOpenParam openParam;
	m_page = m_viewPlugin->PageOpen(paf::IDParam(0x75FD0519u), openParam);
	if (m_page == NULL)
		return (int)0x80190008;

	static const uint32_t kBtnIds[3] = { 0x2BB4DF9Eu, 0x72A611B7u, 0xF585D1B7u };
	for (int i = 0; i < 3; ++i) {
		paf::ui::Widget *w = m_page->FindChild(paf::IDParam(kBtnIds[i]), 0);
		if (w != NULL) {
			setupButton(w, kBtnIds[i], i, i == 0, 1, 1);
			w->AddEventCallback(UI_EVT_BTN_DECIDE, onUpdateSelectDecide, this);
		}
	}

	paf::wstring guide;
	const wchar_t *enterStr = m_viewPlugin->GetString(
		paf::IDParam(m_enterButtonAssign != 0 ? 0xBCF367FFu : 0x52611FF8u));
	if (enterStr != NULL)
		guide = enterStr;
	const wchar_t *suffix = m_viewPlugin->GetString(paf::IDParam(0xB7F752B8u));
	if (suffix != NULL)
		guide.append(suffix);

	paf::ui::Widget *guideWidget = m_page->FindChild(paf::IDParam(0x7AB51987u), 0);
	if (guideWidget != NULL && guideWidget->IsInherit(paf::ui::Text::TypeName()))
		static_cast<paf::ui::Text *>(guideWidget)->SetString(guide);

	return 0;
}

} // namespace safemode
