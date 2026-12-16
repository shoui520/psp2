/*
 * initialsetup_main/earth_draw_hook.cpp: registers the EarthRenderer draw hook with
 * paf::ui::Environment (0x81033c74..0x8103401c).
 */
#include <stdint.h>
#include <framework.h>
#include <widget/core/environment.h>
#include <graphics/color.h>
#include <graphics/drawobj/draw_env.h>
#include <graphics/drawobj/earth_obj.h>
#include <graphics/drawobj/earth_renderer.h>
#include "initialsetup_main.h"

void initialSetupRegisterDrawHook(paf::Framework *framework)
{
	if (framework != NULL) {
		paf::ui::DrawHookParam param;

		param.m_effect_renderer_factory = paf::graph::CreateEarthRenderer;
		param.m_pre_draw = paf::graph::UpdateEarthLayers;
		param.m_post_draw = paf::graph::FlushEarthLayers;

		paf::ui::Environment *env = framework->GetEnvironmentInstance();

		if (env != NULL)
			ScePafWidget_1955B85D(env, &param);
	}
}
