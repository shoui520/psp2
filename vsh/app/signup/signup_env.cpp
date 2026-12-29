/*
 * signup_env.cpp: Plugin locale/resource/page/template helpers
 * (0x81028d14..0x81028ffa).
 */
#include <stddef.h>
#include <stdint.h>
#include <versatileparam/idparam.h>
#include <framework.h>
#include <graphics/surface/surface.h>
#include <plugin.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include "signup_env.h"
#include "signup_plugin.h"
#include "signup_ui_base.h"

using namespace paf;
using namespace paf::ui;

static int32_t s_origLocale = -1;

void SignupSetLocale(int32_t locale)
{
	Plugin *plugin = (SignupPlugin::s_instance != NULL)
		? SignupPlugin::s_instance->m_plugin
		: NULL;
	if (plugin->m_locale != locale)
		plugin->SetLocale(static_cast<Locale>(locale));

	Framework *fw = Framework::Instance();
	if (fw->GetLocale() != locale) {
		fw->SetLocale(static_cast<Locale>(locale));
		fw->SetCommonResourceLocale(static_cast<Locale>(locale));
	}
}

int32_t SignupGetOrigLocale()
{
	return s_origLocale;
}

const wchar_t *SignupGetString(const IDParam &id)
{
	Plugin *plugin = (SignupPlugin::s_instance != NULL)
		? SignupPlugin::s_instance->m_plugin
		: NULL;
	return plugin->GetString(id);
}

intrusive_ptr<graph::Surface> SignupGetTexture(const IDParam &id)
{
	Plugin *plugin = (SignupPlugin::s_instance != NULL)
		? SignupPlugin::s_instance->m_plugin
		: NULL;
	return plugin->GetTexture(id);
}

Widget *SignupPageOpen(const IDParam &id, Plugin::PageOpenParam *param)
{
	Plugin *plugin = (SignupPlugin::s_instance != NULL)
		? SignupPlugin::s_instance->m_plugin
		: NULL;
	Plugin::PageCloseParam closeParam;
	plugin->PageClose(id, closeParam);
	if (param->overwrite_draw_priority >= 0)
		param->overwrite_draw_priority = plugin->m_draw_priority - param->overwrite_draw_priority;
	return plugin->PageOpen(id, *param);
}

Widget *SignupPageOpen(const IDParam &id)
{
	Plugin::PageOpenParam openParam;
	return SignupPageOpen(id, &openParam);
}

void SignupPageClose(const IDParam &id)
{
	Plugin *plugin = (SignupPlugin::s_instance != NULL)
		? SignupPlugin::s_instance->m_plugin
		: NULL;
	Plugin::PageCloseParam closeParam;
	plugin->PageClose(id, closeParam);
}

void SignupPageCloseAll()
{
	Plugin *plugin = (SignupPlugin::s_instance != NULL)
		? SignupPlugin::s_instance->m_plugin
		: NULL;
	plugin->PageCloseAll();
}

int32_t SignupTemplateOpen(Widget *parent, const IDParam &id,
			   const Plugin::TemplateOpenParam &param)
{
	Plugin *plugin = (SignupPlugin::s_instance != NULL)
		? SignupPlugin::s_instance->m_plugin
		: NULL;
	return plugin->TemplateOpen(parent, id, param);
}

Widget *SignupCreateWidget(Widget *parent, const char *type,
			   const IDParam &id, const IDParam &style)
{
	Plugin *plugin = (SignupPlugin::s_instance != NULL)
		? SignupPlugin::s_instance->m_plugin
		: NULL;
	return plugin->CreateWidget(parent, type, id, style);
}

void SignupEnvInit()
{
	s_origLocale = Framework::Instance()->GetLocale();
	int32_t locale = s_origLocale;
	if (locale >= 20)
		locale = 1;
	SignupSetLocale(locale);
}

void SignupDialogsTerm()
{
	SignupDateSelectClose();
	SignupPeriodSelectClose();
	SignupListSelectClose();
	SignupImeDialogClose();
	SignupHintDialogClose();
	SignupCommonDialogClose();
	SignupErrorDialogClose();
}

void SignupEnvTerm()
{
	SignupErrorDialogTerm();
	SignupCommonDialogTerm();
	SignupHintDialogTerm();
	SignupPeriodSelectTerm();
	SignupDateSelectTerm();
	SignupListSelectTerm();
	SignupImeDialogTerm();
	Framework *fw = Framework::Instance();
	fw->SetLocale(static_cast<Locale>(s_origLocale));
	fw->SetCommonResourceLocale(static_cast<Locale>(s_origLocale));
}

void SignupDialogsClose()
{
	SignupErrorDialogClose();
	SignupCommonDialogClose();
	SignupHintDialogClose();
	SignupPeriodSelectClose();
	SignupDateSelectClose();
	SignupListSelectClose();
	SignupImeDialogClose();
	Framework *fw = Framework::Instance();
	fw->SetLocale(static_cast<Locale>(s_origLocale));
	fw->SetCommonResourceLocale(static_cast<Locale>(s_origLocale));
}
