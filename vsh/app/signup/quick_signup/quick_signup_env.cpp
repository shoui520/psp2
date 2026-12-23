#include "quick_signup_internal.h"
#include "quick_signup_app.h"
#include "quick_signup_dialog.h"
#include <framework.h>

using paf::Plugin;

static int32_t s_savedSystemLocale = -1;

void QuickSignupEnvInit()
{
	s_savedSystemLocale = paf::Framework::Instance()->GetLocale();
	QuickSignupListDialogInit();
	QuickSignupPopupInit();
	QuickSignupErrorInit();

	int32_t locale = s_savedSystemLocale;
	if (locale >= 20)
		locale = 1;
	QuickSignupSetLanguageId(locale);
}

int32_t QuickSignupGetSystemLocale()
{
	return s_savedSystemLocale;
}

void QuickSignupSetLanguageId(int32_t locale)
{
	Plugin *plugin = QuickSignupPlugin::GetPlugin();
	if (plugin->m_locale != locale)
		plugin->SetLocale(static_cast<Locale>(locale));

	paf::Framework *framework = paf::Framework::Instance();
	if (framework->GetLocale() != locale) {
		framework->SetLocale(static_cast<Locale>(locale));
		framework->SetCommonResourceLocale(static_cast<Locale>(locale));
	}
}

void QuickSignupEnvTerm()
{
	QuickSignupErrorTerm();
	QuickSignupPopupTerm();
	QuickSignupListDialogTerm();
	paf::Framework *framework = paf::Framework::Instance();
	framework->SetLocale(static_cast<Locale>(s_savedSystemLocale));
	framework->SetCommonResourceLocale(static_cast<Locale>(s_savedSystemLocale));
}

paf::ui::Scene *QuickSignupPageOpen(const paf::IDParam &id)
{
	Plugin::PageOpenParam param;
	Plugin *plugin = QuickSignupPlugin::GetPlugin();
	plugin->PageClose(id, Plugin::PageCloseParam());
	if (param.overwrite_draw_priority >= 0)
		param.overwrite_draw_priority = plugin->m_draw_priority - param.overwrite_draw_priority;
	return plugin->PageOpen(id, param);
}

void QuickSignupPageClose(const paf::IDParam &id)
{
	QuickSignupPlugin::GetPlugin()->PageClose(id, Plugin::PageCloseParam());
}

void QuickSignupCloseAllPages()
{
	QuickSignupPlugin::GetPlugin()->PageCloseAll();
}

void QuickSignupCloseAllDialogs()
{
	QuickSignupListDialogCloseImmediate();
	QuickSignupPopupCloseImmediate();
	QuickSignupErrorCloseImmediate();
}

const wchar_t *QuickSignupGetString(const paf::IDParam &id)
{
	return QuickSignupPlugin::GetPlugin()->GetString(id);
}

paf::ui::Widget *QuickSignupCreateWidget(paf::ui::Widget *parent, const char *type,
					const paf::IDParam &id, const paf::IDParam &style)
{
	return QuickSignupPlugin::GetPlugin()->CreateWidget(parent, type, id, style);
}

paf::ui::Scene *QuickSignupPageOpenWithParam(const paf::IDParam &id, Plugin::PageOpenParam &param)
{
	Plugin *plugin = QuickSignupPlugin::GetPlugin();
	plugin->PageClose(id, Plugin::PageCloseParam());
	if (param.overwrite_draw_priority >= 0)
		param.overwrite_draw_priority = plugin->m_draw_priority - param.overwrite_draw_priority;
	return plugin->PageOpen(id, param);
}

int32_t QuickSignupTemplateOpen(paf::ui::Widget *parent, const paf::IDParam &id,
			       const Plugin::TemplateOpenParam &param)
{
	return QuickSignupPlugin::GetPlugin()->TemplateOpen(parent, id, param);
}
