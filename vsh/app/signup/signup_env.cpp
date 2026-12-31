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
#include <widget/core/focus.h>
#include <widget/w_scene.h>
#include "signup_env.h"
#include "signup_plugin.h"
#include "signup_ui_base.h"

using namespace paf;
using namespace paf::ui;

const float g_signupDialogOpenTime = 200.0f;
const float g_signupDialogShadowScale = 1.1f;
const float g_signupDialogShadowTime = 0.8f;
const uint32_t g_signupFieldErrorColor = 0xFF4F00E5U;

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
	plugin->PageClose(id, Plugin::PageCloseParam());
	if (param->overwrite_draw_priority >= 0)
		param->overwrite_draw_priority = plugin->m_draw_priority - param->overwrite_draw_priority;
	return plugin->PageOpen(id, *param);
}

Widget *SignupPageOpen(const IDParam &id)
{
	Plugin::PageOpenParam openParam;
	Plugin *plugin = (SignupPlugin::s_instance != NULL)
		? SignupPlugin::s_instance->m_plugin
		: NULL;
	plugin->PageClose(id, Plugin::PageCloseParam());
	if (openParam.overwrite_draw_priority >= 0)
		openParam.overwrite_draw_priority = plugin->m_draw_priority -
			openParam.overwrite_draw_priority;
	return plugin->PageOpen(id, openParam);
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

int32_t SignupFocusSearchCallback(Focuser *focuser, Widget *widget, void *data, void *move)
{
	(void)focuser;
	(void)data;
	Widget::FocusSearchInfo *info = static_cast<Widget::FocusSearchInfo *>(move);
	math::v4 from_pos;
	math::v4 from_size;
	Widget *origin = info->m_origin;
	if (origin != NULL) {
		from_pos = math::v4(info->m_pos.extract_x(), info->m_pos.extract_y(),
				    info->m_pos_zw.extract_x(), info->m_pos_zw.extract_y());
		from_size = math::v4(info->m_size.extract_x(), info->m_size.extract_y(),
				     info->m_size_zw.extract_x(), info->m_size_zw.extract_y());
	} else {
		origin = widget->m_scene;
		if (origin == NULL)
			return 0;
		from_pos = origin->GetFocusShapeWorldPos();
		from_size = origin->GetFocusShapeSize();
	}
	if (origin == widget)
		return 0;

	math::v2 half_view = math::v2(origin->m_scene->GetSize(0)->getImpl().getXY()) * 0.5f;
	math::v4 to_pos = widget->GetFocusShapeWorldPos();
	math::v4 fixed_size(470.0f, 54.0f, 0.0f, 0.0f);
	math::v4 to_size = widget->GetFocusShapeSize();
	FocusCandidate candidate;
	candidate.m_from_pos = from_pos;
	candidate.m_from_size = from_size;
	candidate.m_to_pos = to_pos + (fixed_size - to_size) * 0.5f;
	candidate.m_to_size = fixed_size;
	candidate.m_half_view = half_view;
	return ScePafWidget_5D4941E8(&candidate, info);
}

void SignupEnvInit()
{
	s_origLocale = Framework::Instance()->GetLocale();
	SignupImeDialogInit();
	SignupListSelectInit();
	SignupPeriodSelectInit();
	SignupDateSelectInit();
	SignupHintDialogInit();
	SignupCommonDialogInit();
	SignupErrorDialogInit();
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
