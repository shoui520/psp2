/*
 * initialsetup_footer: wizard footer bar controller and Dolce guide bridge
 * (0x8101fb88..0x81020a84).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/map>
#include <std/new>
#include <std/string>
#include <std/string.h>
#include <std/utility>
#include <inputdevice/pad.h>
#include <math/using_vectormath/v4.h>
#include <timer/timer.h>
#include <plugin.h>
#include <widget/core/event.h>
#include <widget/w_button.h>
#include "initialsetup_plugin.h"

using namespace paf;

namespace {

const char *kButtonBack = "footer_button_back";
const char *kButtonProceed = "footer_button_proceed";
const char *kButtonOk = "footer_button_ok";

inline const char *buttonNameFromHash(uint32_t hash)
{
	switch (hash) {
	case 0x7CAB656Au:
		return kButtonBack;
	case 0x66509527u:
		return kButtonProceed;
	case 0x5C20509Du:
		return kButtonOk;
	default:
		return "";
	}
}

} /* namespace */

InitialSetupFooter::InitialSetupFooter()
	: m_listener(NULL),
	  m_root(NULL),
	  m_dolceGuide(NULL),
	  m_buttonWidths()
{
}

InitialSetupFooter::~InitialSetupFooter()
{
	if (m_dolceGuide != NULL)
		delete m_dolceGuide;
}

ui::Button *InitialSetupFooter::FindButton(const char *buttonId)
{
	if (m_root->FindChild(IDParam(buttonId), 0) != NULL &&
	    m_root->FindChild(IDParam(buttonId), 0)->IsInherit(ui::Button::TypeName()))
		return static_cast<ui::Button *>(m_root->FindChild(IDParam(buttonId), 0));
	return NULL;
}

void InitialSetupFooter::Init(ui::Widget *root)
{
	Plugin *plugin = Plugin::Find("initialsetup_plugin");
	plugin->TemplateOpen(root, IDParam(0x2CA54137u), Plugin::TemplateOpenParam());
	m_root = root->FindChild(IDParam(0x758E77F8u), 0);

	ui::Button *backBtn = FindButton(kButtonBack);
	backBtn->AddEventListener(0x10000008, new ui::EventCBListener(OnButtonDecideCallback, this),
				  false);
	backBtn->AddEventListener(0x00100004, new ui::EventCBListener(OnButtonSizeCallback, this),
				  false);
	backBtn->Hide(0xff, NULL, NULL, 0.0f);

	ui::Button *proceedBtn = FindButton(kButtonProceed);
	proceedBtn->AddEventListener(0x10000008,
				     new ui::EventCBListener(OnButtonDecideCallback, this),
				     false);
	proceedBtn->AddEventListener(0x00100004,
				     new ui::EventCBListener(OnButtonSizeCallback, this),
				     false);
	proceedBtn->Hide(0xff, NULL, NULL, 0.0f);

	ui::Button *okBtn = FindButton(kButtonOk);
	okBtn->AddEventListener(0x10000008, new ui::EventCBListener(OnButtonDecideCallback, this),
				false);
	okBtn->Hide(0xff, NULL, NULL, 0.0f);

	backBtn->m_event_enable |= 0x10u;
	ScePafWidget_21125870(backBtn, 32);

	if (isDolceModel()) {
		if (ScePafMisc_9CB5D72E() == 1)
			m_dolceGuide = new FooterGuideCircle();
		else
			m_dolceGuide = new FooterGuideCross();
		m_dolceGuide->Init(m_root->FindChild(IDParam(0x99799E14u), 0));
		m_dolceGuide->SetVisible(true);
	} else {
		math::v4 color(0.0f, 0.0f, 0.0f, 0.0f);
		m_root->SetColor(color, NULL, 0x10001, 0, 0.0f, NULL, NULL);
	}
}

void InitialSetupFooter::SetButtonVisible(const char *buttonId, bool visible)
{
	ui::Button *btn = FindButton(buttonId);
	if (btn == NULL)
		return;

	if (visible)
		btn->Show(0xff, new Timer(200.0f), NULL, 0.0f);
	else
		btn->Hide(0xff, new Timer(200.0f), NULL, 0.0f);

	if (m_dolceGuide != NULL && sce_paf_strcmp(buttonId, kButtonBack) == 0)
		m_dolceGuide->SetBackHidden(!visible);
}

void InitialSetupFooter::SetButtonEnabled(const char *buttonId, bool enabled)
{
	ui::Button *btn = FindButton(buttonId);
	if (btn == NULL)
		return;

	if (enabled) {
		btn->Enable(false);
		if (sce_paf_strcmp(buttonId, kButtonBack) == 0)
			ScePafWidget_21125870(btn, 32);
	} else {
		btn->Disable(false);
		if (sce_paf_strcmp(buttonId, kButtonBack) == 0)
			ScePafWidget_164BFFA5(btn, 32);
	}
}

void InitialSetupFooter::SetButtonConfirm(const char *buttonId, bool enabled)
{
	ui::Button *btn = FindButton(buttonId);
	if (btn == NULL)
		return;

	if (enabled)
		btn->SetFocus(static_cast<ui::Widget::SetFocusInfo *>(NULL));
	else
		btn->ReleaseFocus();
}

void InitialSetupFooter::SetButtonText(const char *buttonId, const wstring &text)
{
	if (sce_paf_strcmp(buttonId, kButtonProceed) == 0)
		FindButton(kButtonProceed)->SetString(text);
}

void InitialSetupFooter::ResetButtonText(const char *buttonId)
{
	if (sce_paf_strcmp(buttonId, kButtonProceed) == 0) {
		ui::Button *btn = FindButton(kButtonProceed);
		Plugin *plugin = Plugin::Find("initialsetup_plugin");
		btn->SetString(wstring(plugin->GetString(IDParam(0x1EFC6CBEu))));
	}
}

void InitialSetupFooter::UpdateLocale()
{
	Plugin *plugin = Plugin::Find("initialsetup_plugin");
	m_buttonWidths.clear();

	FindButton(kButtonProceed)->SetAdjust(2);
	FindButton(kButtonBack)->SetAdjust(2);

	FindButton(kButtonProceed)->SetString(wstring(plugin->GetString(IDParam(0x1EFC6CBEu))));
	FindButton(kButtonBack)->SetString(wstring(plugin->GetString(IDParam(0xAA2C6D2Au))));

	if (m_dolceGuide != NULL)
		m_dolceGuide->UpdateLocale();
}

void InitialSetupFooter::SetFooterVisible(bool visible)
{
	if (m_dolceGuide != NULL)
		m_dolceGuide->SetVisible(visible);
}

void InitialSetupFooter::SetFooterEnabled(bool enabled)
{
	m_root->m_composite_focus = !enabled;
}

void InitialSetupFooter::OnButtonSizeReady(ui::Widget *widget)
{
	const char *name = buttonNameFromHash(widget->m_name.GetIDHash());
	math::v4 size = *widget->GetSize(0);

	m_buttonWidths.insert(pair<string, float>(string(name), size.extract_x()));
	if (m_buttonWidths.size() == 2) {
		float maxWidth = 0.0f;
		for (map<string, float>::iterator it = m_buttonWidths.begin();
		     it != m_buttonWidths.end(); ++it) {
			if (maxWidth < it->second)
				maxWidth = it->second;
		}
		math::v4 newSize(maxWidth, size.extract_y(), size.extract_z(), 0.0f);

		FindButton(kButtonProceed)->SetAdjust(0);
		FindButton(kButtonProceed)->SetSize(newSize, NULL, 0x10004, 0, 0.0f, NULL, NULL);

		FindButton(kButtonBack)->SetAdjust(0);
		FindButton(kButtonBack)->SetSize(newSize, NULL, 0x10004, 0, 0.0f, NULL, NULL);
	}
}

void InitialSetupFooter::OnButtonSizeCallback(int32_t eventId, ui::Handler *handler,
					      ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)event;
	InitialSetupFooter *self = static_cast<InitialSetupFooter *>(userdata);
	if (self != NULL)
		self->OnButtonSizeReady(static_cast<ui::Widget *>(handler));
}

void InitialSetupFooter::OnButtonDecide(ui::Button *button)
{
	const char *buttonId = buttonNameFromHash(button->m_name.GetIDHash());

	FindButton(kButtonProceed)->ReleaseFocus();
	FindButton(kButtonBack)->ReleaseFocus();
	FindButton(kButtonOk)->ReleaseFocus();

	if (m_listener != NULL)
		m_listener->OnFooterButton(buttonId);
}

void InitialSetupFooter::OnButtonDecideCallback(int32_t eventId, ui::Handler *handler,
						ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)event;
	InitialSetupFooter *self = static_cast<InitialSetupFooter *>(userdata);
	if (self != NULL) {
		ui::Button *btn = NULL;
		if (handler != NULL &&
		    static_cast<ui::Widget *>(handler)->IsInherit(ui::Button::TypeName()))
			btn = static_cast<ui::Button *>(handler);
		self->OnButtonDecide(btn);
	}
}
