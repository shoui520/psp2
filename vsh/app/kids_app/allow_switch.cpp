/*
 * AllowSwitch (allow_switch.h).
 */
#include <stddef.h>
#include <std/new>
#include <math/math.h>
#include "allow_switch.h"
#include "app_view.h"

using namespace paf;

#define ID_TEMPLATE		0x54E1833F
#define ID_BUTTON_ALLOW		0x55AD1B9D
#define ID_BUTTON_BLOCK		0x46FF85AB
#define ID_TEXT			0xB49216C1
/* the two buttons' textures, for a button that can be pressed and for the current state's */
#define ID_TEX_ALLOW		0x50D601A3
#define ID_TEX_ALLOW_OFF	0x431B4F16
#define ID_TEX_BLOCK		0xBE108BEA
#define ID_TEX_BLOCK_OFF	0xEFF07B63
#define ID_MSG_NOT_BLOCKED	0x803D03B1
#define ID_MSG_BLOCKED		0x32400CCC

/* the focus cursor's shape around the buttons */
#define FOCUS_SHAPE_ARROW	6

void AllowSwitch::Update()
{
	if (m_allowButton == NULL || m_blockButton == NULL || m_text == NULL)
		return;
	if (m_allowed) {
		m_allowButton->SetTexture(m_plugin->GetTexture(IDParam((uint32_t)ID_TEX_ALLOW_OFF)));
		m_allowButton->Disable(false);
		m_allowButton->EnableFocusEvent(false);
		m_blockButton->SetTexture(m_plugin->GetTexture(IDParam((uint32_t)ID_TEX_BLOCK)));
		m_blockButton->Enable(false);
		m_blockButton->EnableFocusEvent(true);
		m_text->SetString(m_plugin->GetString(IDParam((uint32_t)ID_MSG_NOT_BLOCKED)));
	} else {
		m_allowButton->SetTexture(m_plugin->GetTexture(IDParam((uint32_t)ID_TEX_ALLOW)));
		m_allowButton->Enable(false);
		m_allowButton->EnableFocusEvent(true);
		m_blockButton->SetTexture(m_plugin->GetTexture(IDParam((uint32_t)ID_TEX_BLOCK_OFF)));
		m_blockButton->Disable(false);
		m_blockButton->EnableFocusEvent(false);
		m_text->SetString(m_plugin->GetString(IDParam((uint32_t)ID_MSG_BLOCKED)));
	}
}

AllowSwitch::AllowSwitch(Plugin *plugin, ui::Widget *parent)
	: m_allowButton(NULL), m_blockButton(NULL), m_plugin(plugin), m_parent(parent), m_text(NULL),
	  m_allowed(false), m_changed(NULL), m_changedUserdata(NULL)
{
	if (plugin == NULL || parent == NULL)
		return;
	plugin->TemplateOpen(parent, IDParam((uint32_t)ID_TEMPLATE), Plugin::TemplateOpenParam());
	m_allowButton = APP_FIND_CHILD(m_parent, ui::Button, ID_BUTTON_ALLOW);
	if (m_allowButton != NULL) {
		m_allowButton->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
						NewListener(this,
										   &AllowSwitch::OnAllow));
		m_allowButton->SetDisableColor(math::v4(1.0f, 1.0f, 1.0f, 1.0f));

		ui::FocusShape shape;

		shape.m_shape = FOCUS_SHAPE_ARROW;
		ScePafWidget_13B246E0(m_allowButton, &shape);
	}
	m_blockButton = APP_FIND_CHILD(m_parent, ui::Button, ID_BUTTON_BLOCK);
	if (m_blockButton != NULL) {
		m_blockButton->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
						NewListener(this,
										   &AllowSwitch::OnBlock));
		m_blockButton->SetDisableColor(math::v4(1.0f, 1.0f, 1.0f, 1.0f));

		ui::FocusShape shape;

		shape.m_shape = FOCUS_SHAPE_ARROW;
		shape.m_rot = math::v3(0.0f, 0.0f, 3.14159265f);
		ScePafWidget_13B246E0(m_blockButton, &shape);
	}
	m_text = APP_FIND_CHILD(m_parent, ui::Text, ID_TEXT);
	Update();
}

AllowSwitch::~AllowSwitch()
{
	m_changed = NULL;
	m_changedUserdata = NULL;
	m_allowButton = NULL;
	m_blockButton = NULL;
	m_plugin = NULL;
	m_text = NULL;
	m_parent = NULL;
}

void AllowSwitch::SetChangedFunction(ChangedFunction function, void *userdata)
{
	m_changed = function;
	m_changedUserdata = userdata;
}

void AllowSwitch::OnAllow()
{
	m_allowed = true;
	Update();
	if (m_changed != NULL)
		m_changed(1, m_changedUserdata);
	if (m_blockButton != NULL)
		m_blockButton->SetFocus(NULL);
}

void AllowSwitch::OnBlock()
{
	m_allowed = false;
	Update();
	if (m_changed != NULL)
		m_changed(0, m_changedUserdata);
	if (m_allowButton != NULL)
		m_allowButton->SetFocus(NULL);
}
