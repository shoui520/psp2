/*
 * paf::graph::EarthObj: 3D globe draw object and environment draw hooks for initialsetup
 * (0x81033c74..0x810349d0).
 */
#include <stdint.h>
#include <framework.h>
#include <widget/core/environment.h>
#include <graphics/color.h>
#include <graphics/drawobj/draw_env.h>
#include <graphics/drawobj/draw_env_flush.h>
#include <graphics/drawobj/earth_obj.h>
#include <graphics/drawobj/earth_renderer.h>
#include <../src/graphics/arl/gxm/gxm_arl_frontend.h>
#include <math/using_vectormath/matrix.h>
#include <math/using_vectormath/quaternion.h>
#include <math/using_vectormath/v3.h>
#include <math/using_vectormath/v4.h>
#include <std/string>

namespace paf {
namespace graph {

const char EarthObj::m_drawobj_type[] = "EarthObj";
const DrawStyle EarthObj::s_default_style(0);

static int32_t g_earth_count;
static int32_t g_draws_earth;
static bool g_earth_objs_ready;
static bool g_earth_iboot_mode;

static inline Renderer *EarthLayerRenderer()
{
	return ScePafGraphics_4E038C05()->m_ptr;
}

static inline EarthRenderer *GetEarthRenderer(bool create)
{
	return reinterpret_cast<EarthRenderer *>(
		ScePafGraphics_71E2CB77(EarthLayerRenderer(), create).get());
}

bool EarthObj::IsInherit(const char *type) const
{
	if (type == m_drawobj_type)
		return true;
	return DrawObj::IsInherit(type);
}

const char *EarthObj::GetDrawObjType() const
{
	return m_drawobj_type;
}

void UpdateEarthLayers()
{
	if (!g_earth_objs_ready)
		return;

	int32_t mode = 2;

	if (g_earth_count > 0)
		mode = 1;
	if (g_draws_earth == 0)
		mode = 2;
	g_draws_earth = 0;

	Renderer *renderer = EarthLayerRenderer();
	DrawLayer *earth_layer = GetEarthRenderer(false)->m_rs_earth;

	renderer->SetDrawMode(earth_layer, mode);
}

void FlushEarthLayers()
{
	if (!g_earth_objs_ready || g_earth_count <= 0)
		return;

	DrawLayer *earth_layer = GetEarthRenderer(false)->m_rs_earth;

	if (earth_layer->m_state == 1) {
		DrawEnv *draw_env = EarthLayerRenderer()->m_draw_env.get();
		DrawLayer *layer = GetEarthRenderer(false)->m_rs_earth;

		draw_env->FlushLayers(layer);
	}
}

void EarthObj::SetMode(int32_t mode, float time)
{
	if (!g_earth_objs_ready || (int32_t)g_earth_iboot_mode == mode)
		return;

	g_earth_iboot_mode = (mode != 0);
	if (mode == 1) {
		EarthRenderer *er = GetEarthRenderer(false);

		er->m_manager.StartTransition(string("iboot"), time, 0, 0.09f);
	} else {
		EarthRenderer *er = GetEarthRenderer(false);

		er->m_manager.StartTransition(string("default"), time, 0, 0.09f);
	}
}

EarthObj::EarthObj(const DrawStyle &style) : DrawObj(style)
{
	g_earth_count++;
	if (!g_earth_objs_ready)
		ScePafGraphics_71E2CB77(EarthLayerRenderer(), true);
	g_earth_objs_ready = true;
}

EarthObj::~EarthObj()
{
	g_earth_count--;
}

void EarthObj::OnDraw(const math::matrix &parent, uint32_t color, float alpha, DrawInfo &info)
{
	if (!m_flags.m_visible || !g_earth_objs_ready)
		return;

	ScePafGraphics_B7EB9246(this, &color, &alpha);
	if (alpha < 0.05f)
		return;

	common::SharedPtr<EffectRenderer> &er_ref =
		ScePafGraphics_71E2CB77(EarthLayerRenderer(), false);
	EarthRenderer *er = reinterpret_cast<EarthRenderer *>(er_ref.get());

	er->m_transform_locked = true;
	float diameter = vget_lane_f32(
		vmin_f32(vdup_n_f32(m_size.extract_x()), vdup_n_f32(m_size.extract_y())), 0);
	er->SetRadius(diameter);

	math::matrix world = parent;

	CalcWorldMatrix(world, parent, false);

	reinterpret_cast<EarthRenderer *>(er_ref.get())->m_transform.SetWorld(world);
	g_draws_earth++;
}

void EarthObj::SetSize(math::v3 size)
{
	DrawObj::SetSize(size);
}

void EarthObj::SetPos(math::v3 pos)
{
	DrawObj::SetPos(pos);
}

void EarthObj::SetColor(math::v4 color)
{
	DrawObj::SetColor(color);
}

void EarthObj::SetRot(math::v3 rot)
{
	DrawObj::SetRot(rot);
}

void EarthObj::CalcWorldMatrix(math::matrix &world_mat, const math::matrix &parent, bool unscaled)
{
	arl::ArlInstance *gl = arl::Gl();
	const arl::Rect &vp = gl->m_viewport.Top().m_viewport;
	float half_w = (float)(vp.m_x1 - vp.m_x0) * 0.5f;

	world_mat = parent;

	math::v4 col3 = parent.w() / half_w;

	col3.set_w(1.0f);
	world_mat.set_w(col3);
}

}
}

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
