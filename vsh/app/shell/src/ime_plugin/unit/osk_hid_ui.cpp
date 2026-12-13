#include "osk_common.h"
#include "osk_key_tables.h"
#include "ime_ui.h"
#include "ime_resource.h"
#include <graphics/surface/surface.h>
#include <math/ngp/v4.h>
#include <std/string>
#include <stdlib.h>
#include <timer/timer.h>
#include <widget/core/animlistener.h>
#include <widget/w_text.h>

extern "C" float sce_paf_expf(float x);
extern "C" float sce_paf_sinf(float x);
extern "C" int sce_paf_rand(void);

namespace {

static float LinearGlowCurve(float t)
{
	return t;
}

static float PinDotGlowCurve(float t)
{
	float rise = 1.0f - sce_paf_expf(t * -20.0f);
	float wave = (sce_paf_sinf((__builtin_sqrtf(t) + 0.5f) * 3.1415927f) + 1.0f) * 0.5f;
	return (rise * wave * 0.8f + rise) * 0.6f;
}

struct PinAnimVisitArgs {
	OskHidUi *owner;
	int phase;
	ImeAnimFinishCallback *next;
};

} // namespace

OskHidUi::OskHidUi()
	: m_pinPanel(NULL), m_digitCount(0), m_confirmed(false), m_promptText(NULL)
{
}

OskHidUi::~OskHidUi()
{
}

void OskHidUi::IncrementPinDot()
{
	paf::intrusive_ptr<paf::graph::Surface> surf =
		ImeResource::GetInstance()->GetTexture(0xA76581FDu);
	float duration = static_cast<float>(sce_paf_rand() % 200) + 600.0f;
	switch (m_digitCount) {
	case 0:
		ImeUpdatePanelButtonGlow(m_pinPanel, 67328, surf, PinDotGlowCurve, duration);
		break;
	case 1:
		ImeUpdatePanelButtonGlow(m_pinPanel, 67329, surf, PinDotGlowCurve, duration);
		break;
	case 2:
		ImeUpdatePanelButtonGlow(m_pinPanel, 67330, surf, PinDotGlowCurve, duration);
		break;
	case 3:
		ImeUpdatePanelButtonGlow(m_pinPanel, 67331, surf, PinDotGlowCurve, duration);
		break;
	}
	++m_digitCount;
}

void OskHidUi::DecrementPinDot()
{
	switch (m_digitCount) {
	case 1:
		ImeUpdatePanelButtonGlow(m_pinPanel, 67328,
					 paf::intrusive_ptr<paf::graph::Surface>(), NULL, 0.0f);
		break;
	case 2:
		ImeUpdatePanelButtonGlow(m_pinPanel, 67329,
					 paf::intrusive_ptr<paf::graph::Surface>(), NULL, 0.0f);
		break;
	case 3:
		ImeUpdatePanelButtonGlow(m_pinPanel, 67330,
					 paf::intrusive_ptr<paf::graph::Surface>(), NULL, 0.0f);
		break;
	case 4:
		ImeUpdatePanelButtonGlow(m_pinPanel, 67331,
					 paf::intrusive_ptr<paf::graph::Surface>(), NULL, 0.0f);
		break;
	default:
		return;
	}
	--m_digitCount;
}

int OskHidUi::Prepare()
{
	m_pinPanel = ImeAddSubPanel(this, this, &g_oskHidPinTable, 17);
	SwitchPanel(m_pinPanel);

	m_promptText = new (ImeGetHeap()) paf::ui::Text(GetRoot(), NULL);
	paf::math::v4 pos(0.0f, 203.0f, 0.0f, 1.0f);
	m_promptText->SetPos(pos);

	const wchar_t *msg = ImeResource::GetInstance()->GetString(0xBAAA38F8u);
	m_promptText->SetString(paf::wstring(msg));
	scePafWidgetSetFontSize(m_promptText, 28.0f, paf::graph::TextStyleAttribute_Point, 0, 0);
	m_promptText->SetStyleAttribute(paf::graph::TextStyleAttribute_Bold, 0, 0, true);
	paf::math::v4 color(0.9f, 0.9f, 0.9f, 0.9f);
	m_promptText->SetStyleAttribute(paf::graph::TextStyleAttribute_Color, 0, 0, color);
	m_promptText->SetAdjust(2, m_promptText->m_adjust_y, m_promptText->m_adjust_z);
	paf::math::v4 size(200.0f, 40.0f, 0.0f, 1.0f);
	m_promptText->SetSize(size, NULL, 0x10004);
	m_promptText->EnableFocusEvent(false);

	int pinSlotKeyCodes[4] = { 67328, 67329, 67330, 67331 };
	for (uint32_t i = 0; i < 4; ++i) {
		ImeButton *dotBtn = ImeFindPanelButton(m_pinPanel, pinSlotKeyCodes[i]);
		dotBtn->EnableFocusEvent(false);
		ImeUpdatePanelButtonGlow(m_pinPanel, pinSlotKeyCodes[i],
					 paf::intrusive_ptr<paf::graph::Surface>(), NULL, 0.0f);
	}

	return 0;
}

void OskHidUi::Release()
{
	m_promptText->DestroyWidget();
	m_promptText = NULL;
	SwitchPanel(NULL);
	if (m_pinPanel != NULL)
		delete m_pinPanel;
	m_pinPanel = NULL;
}

void OskHidUi::BeginOpenAnimation(paf::ui::Widget *widget)
{
	widget->Show(0xff, NULL, NULL, 0.0f);
	widget->KillAnim(0x1000D);
	widget->SetMetaAlpha(1.0f);
	paf::math::v4 pos(0.0f, 0.0f, 0.0f, 1.0f);
	widget->SetPos(pos);

	SpringAnimListener *listener = new (ImeGetHeap()) SpringAnimListener(
		this, new (ImeGetHeap()) paf::Timer(1000.0f, 0, 0, -1, NULL),
		widget, 0, NULL);
	widget->SetAnimListener(0x1000D, listener, 0);
}

void OskHidUi::BeginCloseAnimation(paf::ui::Widget *widget, ImeAnimFinishCallback *next)
{
	int funcType = 2;
	int phase = 1;
	if (m_confirmed) {
		funcType = 4;
		phase = 2;
	}
	widget->KillAnim(0x1000D);
	SpringAnimListener *listener = new (ImeGetHeap()) SpringAnimListener(
		this, new (ImeGetHeap()) paf::Timer(400.0f, funcType, 0, -1, NULL),
		widget, phase, next);
	widget->SetAnimListener(0x1000E, listener, 0);
}

void OskHidUi::UpdateButtonAnim(ImeButton *btn, float t)
{
	paf::ui::Widget *widget = btn;
	uint32_t labelTex = btn->m_desc.labelTexId;
	bool isKey = false;
	bool isPrompt = false;
	bool isBg = false;

	if (labelTex == 0xE67DAF48u || labelTex == 0x9A7C387Bu || labelTex == 0x7CE71C88u) {
		isKey = true;
	} else if (labelTex == 0xBDED84DDu) {
		isPrompt = true;
	} else if (labelTex == 0xB8A10D0Du) {
		isBg = true;
	} else {
		return;
	}

	float alpha = t;
	if (isKey) {
		int code = static_cast<int>(btn->m_desc.keyCode);
		float p = 0.0f;
		switch (code) {
		case '0':
			p = 1.5f * t;
			break;
		case '1':
		case '2':
		case '3':
			p = 1.5f * t - 0.05f;
			break;
		case '4':
		case '5':
		case '6':
			p = 1.5f * t - 0.09f;
			break;
		case '7':
		case '8':
		case '9':
		case 0x10001:
		case 0x10003:
			p = 1.5f * t - 0.13f;
			break;
		default:
			break;
		}

		int col = (static_cast<int>(btn->m_desc.bytes.keyIndex) % 11) % 2;
		p += static_cast<float>(col) * 0.04f;
		if (p < 0.0f)
			p = 0.0f;
		if (p > 1.0f)
			p = 1.0f;

		float e = sce_paf_expf(p * -10.0f);
		float s = sce_paf_sinf((__builtin_sqrtf(p) + 0.5f) * 3.1415927f);
		float oneMinusE = 1.0f - e;
		alpha = oneMinusE * ((s + 1.0f) * 0.5f * 0.3f + 1.0f) +
			((1.0f - oneMinusE) * p) * 0.3f;
		float y = static_cast<float>(btn->m_desc.y) + alpha * 100.0f - 100.0f;
		paf::math::v4 pos(static_cast<float>(btn->m_desc.x), y, 0.0f, 1.0f);
		widget->SetPos(pos);
	} else if (isPrompt) {
		alpha = 1.0f - sce_paf_expf(t * -20.0f);
		paf::math::v4 pos(static_cast<float>(btn->m_desc.x),
				  static_cast<float>(btn->m_desc.y) - alpha * 100.0f + 100.0f,
				  0.0f, 1.0f);
		widget->SetPos(pos);
		paf::math::v4 pPos(0.0f, 203.0f - alpha * 100.0f + 100.0f, 0.0f, 1.0f);
		m_promptText->SetPos(pPos);
		m_promptText->SetMetaAlpha(alpha);
	} else if (isBg) {
		float d = t - 1.0f;
		alpha = __builtin_sqrtf(1.0f - d * d);
	}
	widget->SetMetaAlpha(alpha);
}

void OskHidUi::UpdateButtonScatterAnim(ImeButton *btn, float t)
{
	paf::ui::Widget *widget = btn;
	uint32_t labelTex = btn->m_desc.labelTexId;

	if (widget->GetDrawObj(0) != NULL &&
	    widget->GetDrawObj(0)->IsInherit(paf::graph::PlaneObj::DrawObjType())) {
		paf::graph::PlaneObj *draw =
			static_cast<paf::graph::PlaneObj *>(widget->GetDrawObj(0));
		if (draw != NULL)
			draw->SetVisible(false);
	}

	int idx = static_cast<int>(btn->m_desc.bytes.keyIndex) % 12;
	int col = idx % 2;
	float sign = ((idx & 1) == 0) ? 1.0f : -1.0f;
	float dx = static_cast<float>(btn->m_desc.x) + static_cast<float>(col * 40 + 40);
	float dy = (static_cast<float>(btn->m_desc.y) - -240.0f) + static_cast<float>(col * 10);
	int weight = idx % 3 + 1;

	if (labelTex == 0xBDED84DDu) {
		paf::math::v4 tPos(0.0f, t * 300.0f + 203.0f, 0.0f, 1.0f);
		m_promptText->SetPos(tPos);
		m_promptText->SetMetaAlpha(1.0f - t);
		paf::math::v4 bPos(static_cast<float>(btn->m_desc.x),
				   static_cast<float>(btn->m_desc.y) + t * 300.0f,
				   0.0f, 1.0f);
		widget->SetPos(bPos);
	} else {
		sce_paf_sinf(0.47123882f);
		paf::math::v4 rot(0.0f, 0.0f,
				  sign * (t * 0.47123882f) * (static_cast<float>(weight) * 0.3f),
				  0.0f);
		widget->SetRot(rot, 0, NULL, 0x10006, 0, 0.0f, NULL, NULL);
		paf::math::v4 bPos(
			static_cast<float>(btn->m_desc.x) + (dx * 0.4f) * t,
			static_cast<float>(btn->m_desc.y) + (dy * 0.5f) * t,
			0.0f, 1.0f);
		widget->SetPos(bPos);
	}
}

void OskHidUi::UpdateButtonSlideAnim(ImeButton *btn, float t)
{
	paf::ui::Widget *widget = btn;
	uint32_t labelTex = btn->m_desc.labelTexId;
	bool moveDown = false;
	bool isPrompt = false;

	switch (labelTex) {
	case 0x7CE71C88u:
	case 0x9A7C387Bu:
	case 0xE67DAF48u:
		moveDown = true;
	case 0xB8A10D0Du:
		break;
	case 0xBDED84DDu:
		isPrompt = true;
		break;
	default:
		return;
	}

	if (moveDown) {
		paf::math::v4 pos(static_cast<float>(btn->m_desc.x),
				  static_cast<float>(btn->m_desc.y) - t * 300.0f,
				  0.0f, 1.0f);
		widget->SetPos(pos);
	} else if (isPrompt) {
		paf::math::v4 tPos(0.0f, t * 300.0f + 203.0f, 0.0f, 1.0f);
		m_promptText->SetPos(tPos);
		m_promptText->SetMetaAlpha(1.0f - t);
		paf::math::v4 bPos(static_cast<float>(btn->m_desc.x),
				   static_cast<float>(btn->m_desc.y) + t * 300.0f,
				   0.0f, 1.0f);
		widget->SetPos(bPos);
	}
	widget->SetMetaAlpha(1.0f - t);
}

void OskHidUi::Visit(ImeButton *button, void *userData)
{
	const AnimTick *tick = static_cast<const AnimTick *>(userData);
	switch (tick->phase) {
	case 0:
		UpdateButtonAnim(button, tick->t);
		break;
	case 1:
		UpdateButtonScatterAnim(button, tick->t);
		break;
	case 2:
		UpdateButtonSlideAnim(button, tick->t);
		break;
	}
}

void OskHidUi::OnKeyPress(const ImeUnitEvent *ev)
{
	if (ev->state == 1)
		return;

	int code = static_cast<int>(ev->type);
	ImeResource *res = ImeResource::GetInstance();
	uint32_t glowTexId = 0x5FD2B4D9u;
	switch (code) {
	case 65537:
		glowTexId = 0x056AB7D0u;
		break;
	case 65539:
		glowTexId = 0xEE9B9654u;
		break;
	case '0':
		ImeSetPanelButtonTex(m_pinPanel, code, res->GetTexture(0xBAD2EE55u));
		break;
	case '1':
		ImeSetPanelButtonTex(m_pinPanel, code, res->GetTexture(0x3CC3BAD3u));
		break;
	case '2':
		ImeSetPanelButtonTex(m_pinPanel, code, res->GetTexture(0xFD6CF901u));
		break;
	case '3':
		ImeSetPanelButtonTex(m_pinPanel, code, res->GetTexture(0x63ED51D1u));
		break;
	case '4':
		ImeSetPanelButtonTex(m_pinPanel, code, res->GetTexture(0x787EFCD0u));
		break;
	case '5':
		ImeSetPanelButtonTex(m_pinPanel, code, res->GetTexture(0x354A56FDu));
		break;
	case '6':
		ImeSetPanelButtonTex(m_pinPanel, code, res->GetTexture(0x7D4DAD33u));
		break;
	case '7':
		ImeSetPanelButtonTex(m_pinPanel, code, res->GetTexture(0x6D6D3E11u));
		break;
	case '8':
		ImeSetPanelButtonTex(m_pinPanel, code, res->GetTexture(0xF434CE9Cu));
		break;
	case '9':
		ImeSetPanelButtonTex(m_pinPanel, code, res->GetTexture(0x17176E4Au));
		break;
	default:
		return;
	}

	ImeUpdatePanelButtonGlow(m_pinPanel, code, res->GetTexture(glowTexId),
				 LinearGlowCurve, 0.0f);
}

void OskHidUi::OnKeyLongPress(const ImeUnitEvent *ev)
{
	if (ev->state == 1)
		return;

	int code = static_cast<int>(ev->type);
	ImeResource *res = ImeResource::GetInstance();
	switch (code) {
	case 65537:
	case 65539:
		break;
	case '0':
		ImeSetPanelButtonTex(m_pinPanel, code, res->GetTexture(0xF3EC391Au));
		break;
	case '1':
		ImeSetPanelButtonTex(m_pinPanel, code, res->GetTexture(0xD11A6C6Au));
		break;
	case '2':
		ImeSetPanelButtonTex(m_pinPanel, code, res->GetTexture(0x61D56DE9u));
		break;
	case '3':
		ImeSetPanelButtonTex(m_pinPanel, code, res->GetTexture(0xACCCE0C3u));
		break;
	case '4':
		ImeSetPanelButtonTex(m_pinPanel, code, res->GetTexture(0x2B776F3Fu));
		break;
	case '5':
		ImeSetPanelButtonTex(m_pinPanel, code, res->GetTexture(0xC3F85675u));
		break;
	case '6':
		ImeSetPanelButtonTex(m_pinPanel, code, res->GetTexture(0xF2A92BEDu));
		break;
	case '7':
		ImeSetPanelButtonTex(m_pinPanel, code, res->GetTexture(0x7E42841Du));
		break;
	case '8':
		ImeSetPanelButtonTex(m_pinPanel, code, res->GetTexture(0x6B1D7D95u));
		break;
	case '9':
		ImeSetPanelButtonTex(m_pinPanel, code, res->GetTexture(0xCF60AEDAu));
		break;
	default:
		return;
	}

	ImeUpdatePanelButtonGlow(m_pinPanel, code, paf::intrusive_ptr<paf::graph::Surface>(),
				 NULL, 0.0f);
}

void OskHidUi::OnKeyRelease(const ImeUnitEvent *ev)
{
	int code = static_cast<int>(ev->type);
	ImeFramework *fw = m_framework;
	switch (code) {
	case 65537:
		fw->OnBackspace();
		DecrementPinDot();
		break;
	case 65539:
		m_confirmed = true;
		fw->OnSubmit();
		break;
	case '0':
	case '1':
	case '2':
	case '3':
	case '4':
	case '5':
	case '6':
	case '7':
	case '8':
	case '9':
		if (m_digitCount < 4) {
			fw->OnInsertChar(static_cast<uint16_t>(code));
			IncrementPinDot();
		}
		break;
	default:
		break;
	}
	OnKeyLongPress(ev);
}
