/*
 * The renderer (the file's name ours): the renderers of the effects, made when they are first
 * asked for, the backgrounds they are drawn over, and the layers of the draw calls that capture
 * the screen for the reflections, the refractions and the blur.
 */
#include <stdint.h>
#include <graphics/drawobj/effect_path.h>
#include <graphics/color.h>
#include <../src/graphics/arl/gxm/gxm_arl_frontend.h>
#include <graphics/camera.h>
#include <graphics/drawobj/draw_env.h>
#include <graphics/drawobj/background.h>
#ifdef PAF_BUILD_2014
#include <graphics/drawobj/earth_renderer.h>
#include <graphics/drawobj/particles.h>
#endif
#include <graphics/drawobj/page_turn_renderer.h>
#include <graphics/drawobj/panel_renderer.h>
#include <graphics/drawobj/post_effects.h>
#include <graphics/drawobj/wave_renderer.h>
#include <graphics/drawobj/fft_wave.h>
#include <inputdevice/inputlistener.h>
#include <math/using_vectormath/matrix.h>
#include <math/using_vectormath/v2.h>
#include <src/common/frame_count.h>

namespace paf {
namespace common {

/* Sony's Renderer constructor calls the draw environment's and the motion listener's
   assignments out of line. */
template<>
inline __attribute__((noinline)) SharedPtr<graph::DrawEnv> &
SharedPtr<graph::DrawEnv>::operator=(const SharedPtr &src)
{
	graph::DrawEnv *ptr = src.m_ptr;
	RefCounter *counter = src.m_ref_counter;

	if (m_ptr != ptr) {
		Release();
		m_ptr = ptr;
		m_ref_counter = counter;
		if (m_ptr != NULL)
			sceAtomicIncrement32AcqRel(&m_ref_counter->m_counter);
	}
	return *this;
}

template<>
inline __attribute__((noinline)) SharedPtr<graph::MotionListener> &
SharedPtr<graph::MotionListener>::operator=(const SharedPtr &src)
{
	graph::MotionListener *ptr = src.m_ptr;
	RefCounter *counter = src.m_ref_counter;

	if (m_ptr != ptr) {
		Release();
		m_ptr = ptr;
		m_ref_counter = counter;
		if (m_ptr != NULL)
			sceAtomicIncrement32AcqRel(&m_ref_counter->m_counter);
	}
	return *this;
}

}

namespace graph {

/* the folder the renderers load their resources from: the one given, else the firmware's */
static inline const string &ResourcePath(const string &path)
{
	return path.empty() ? s_effects_path : path;
}

void Renderer::DrawDummyBackground()
{
	if (m_backgrounds.get() != NULL)
		m_backgrounds->Draw();
}

void Renderer::CaptureBlur()
{
	arl::ArlInstance *gl = arl::Gl();

	m_blur.Capture(*arl::Gl()->GetCopyTexture(0), _ZNK3paf5graph3arl11ArlInstance18GetFrameBufferSizeEv(gl),
		       math::v2(0.0f, 1.0f));
}

void Renderer::DrawBlur()
{
	m_blur.Draw(m_blur_amount);
}

void Renderer::DrawNothing()
{
}

Renderer::Renderer(common::SharedPtr<DrawEnv> draw_env)
	: m_frame(-1), m_reserved_frame(-1), m_blur_amount(0.0f), m_reserved_flag(false),
	  m_rs_world_grid(NULL), m_rs_dummy_background(NULL), m_rs_capture_reflections(NULL),
	  m_rs_copy_screen_for_refractions(NULL), m_rs_capture_blur(NULL), m_reserved_word(0)
#ifndef PAF_BUILD_2014
	  , m_effect_renderer_factory(NULL), m_custom_renderer_factory(NULL)
#endif
{
	m_draw_env = draw_env;

	m_listener = common::SharedPtr<MotionListener>(new MotionListener());
	{
		common::SharedPtr<inputdevice::InputListener> listener = m_listener;

		inputdevice::AddInputListener(listener);
	}

	m_camera = common::SharedPtr<Camera>(new Camera(Camera::FLAG_2D));
	m_camera_2d = common::SharedPtr<Camera>(new Camera(*m_camera));
	m_texture_ops = common::SharedPtr<TextureOps>(new TextureOps());
	m_blur.SetTextureOps(m_texture_ops);
	m_shared_texture = common::SharedPtr<SharedTexture>(new SharedTexture());

	m_backgrounds = common::SharedPtr<BackgroundList>(new BackgroundList());
	m_backgrounds->Add(common::SharedPtr<EnvProbeBackground>(new EnvProbeBackground(false)));
	m_backgrounds->Add(common::SharedPtr<ProbeBackground>(new ProbeBackground()));
	m_backgrounds->Init(m_camera_2d, m_shared_texture);
	m_backgrounds->Load(ResourcePath(m_resource_path));
	m_backgrounds->Select(m_backgrounds->m_backgrounds.size() - 1);
	m_background = m_backgrounds;

	m_env = common::SharedPtr<EnvAuto>(new EnvAuto());
	m_env->Init(m_camera_2d, m_shared_texture);
	m_env->SetTextureOps(m_texture_ops);
	m_env->Load(ResourcePath(m_resource_path));
	m_background = m_env;

#ifdef PAF_BUILD_2014
	const uint32_t k_layer_kind = 0;
	const uint32_t k_blur_kind = 0x10000000;
#else
	const uint32_t k_layer_kind = 0x40000000;
	const uint32_t k_blur_kind = 0x50000000;
#endif

	m_rs_world_grid = m_draw_env->AddLayer("m_rs_world_grid", 101, 2, 0x4000);
	m_rs_world_grid->Push(k_layer_kind, 0, &Camera::DrawNothing, m_camera_2d.get());
	m_rs_world_grid->m_draw_mode = 2;

	m_rs_dummy_background = m_draw_env->AddLayer("m_rs_dummy_background", 10, 2, 0x4000);
	m_rs_dummy_background->Push(k_layer_kind, 0, &Renderer::DrawDummyBackground, this);
	m_rs_dummy_background->m_draw_mode = 2;

	m_rs_capture_reflections = m_draw_env->AddLayer("m_rs_capture_reflections", 200, 2, 0x4000);
	m_rs_capture_reflections->Push(k_layer_kind, 0, &EnvAuto::captureReflections, m_env.get());
	m_rs_capture_reflections->m_draw_mode = 2;

	m_rs_copy_screen_for_refractions =
		m_draw_env->AddLayer("m_rs_copy_screen_for_refractions", 202, 2, 0x4000);
	m_rs_copy_screen_for_refractions->Push(k_layer_kind, 0, &EnvAuto::CopyScreenForRefractions,
					       m_env.get());
	m_rs_copy_screen_for_refractions->m_draw_mode = 2;

	m_rs_capture_blur = m_draw_env->AddLayer("m_rs_capture_blur", 500, 2, 0x4000);
	m_rs_capture_blur->Push(k_layer_kind, 0, &Renderer::CaptureBlur, this);
	m_rs_capture_blur->Push(k_blur_kind, 0, &Renderer::DrawBlur, this);
	m_rs_capture_blur->m_draw_mode = 2;

	arl::ArlInstance *gl = arl::Gl();
	arl::RenderTargetPool::Key small = { 64, 64, 0 };
	arl::RenderTargetPool::Key large = { 128, 128, 0 };

	gl->AddScenes(small, 4);
	gl->AddScenes(large, 1);
}

#ifdef PAF_BUILD_2014
Renderer::~Renderer()
{
}
#endif

common::SharedPtr<PanelRenderer> &Renderer::GetPanelRenderer(bool create)
{
	if (m_panel_renderer.get() == NULL && create) {
		m_panel_renderer = common::SharedPtr<PanelRenderer>(new PanelRenderer());
		m_panel_renderer->Init(m_camera, m_camera_2d, m_background, m_draw_env);
		m_panel_renderer->Load(ResourcePath(m_resource_path));
	}
	return m_panel_renderer;
}

common::SharedPtr<WaveRenderer> &Renderer::GetWaveRenderer(bool create)
{
	if (m_wave_renderer.get() == NULL && create) {
		m_wave_renderer = common::SharedPtr<WaveRenderer>(new WaveRenderer());
		m_wave_renderer->Init(m_camera_2d, m_background, m_draw_env, m_texture_ops,
				      m_listener);
		m_wave_renderer->Load(ResourcePath(m_resource_path), 1);
	}
	return m_wave_renderer;
}

#ifdef PAF_BUILD_2014
common::SharedPtr<Particles> &Renderer::GetCustomRenderer(bool create)
{
	if (m_custom_renderer.get() == NULL && create) {
		m_custom_renderer = common::SharedPtr<Particles>(new Particles());
		m_custom_renderer->Init(m_camera_2d, m_draw_env);
		m_custom_renderer->Load(ResourcePath(m_resource_path), 1024,
					ResourcePath(m_resource_path), 256);
	}
	return m_custom_renderer;
}
#else
common::SharedPtr<CustomRenderer> &Renderer::GetCustomRenderer(bool create)
{
	if (m_custom_renderer.get() == NULL && create) {
		if (m_custom_renderer_factory == NULL)
			common_internal::on_error();
		m_custom_renderer = common::SharedPtr<CustomRenderer>(m_custom_renderer_factory());
		m_custom_renderer->Init(m_camera_2d, m_draw_env);
		m_custom_renderer->Load(ResourcePath(m_resource_path), 1024,
					ResourcePath(m_resource_path), 256);
	}
	return m_custom_renderer;
}
#endif

common::SharedPtr<PageTurnRenderer> &Renderer::GetPageTurnRenderer(bool create)
{
	if (m_page_turn_renderer.get() == NULL && create)
		m_page_turn_renderer = common::SharedPtr<PageTurnRenderer>(
			new PageTurnRenderer(ResourcePath(m_resource_path)));
	return m_page_turn_renderer;
}

}
}

using namespace paf;
using namespace paf::graph;

#ifdef PAF_BUILD_2014
common::SharedPtr<EarthRenderer> &ScePafGraphics_71E2CB77(Renderer *renderer, bool create)
{
	if (renderer->m_effect_renderer.get() == NULL && create) {
		renderer->m_effect_renderer =
			common::SharedPtr<EarthRenderer>(new EarthRenderer());
		renderer->m_effect_renderer->Init(renderer->m_camera, renderer->m_background,
						  renderer->m_draw_env, renderer->m_texture_ops);
		renderer->m_effect_renderer->Load(ResourcePath(renderer->m_resource_path));
	}
	return renderer->m_effect_renderer;
}
#else
common::SharedPtr<EffectRenderer> &ScePafGraphics_71E2CB77(Renderer *renderer, bool create)
{
	if (renderer->m_effect_renderer.get() == NULL && create) {
		if (renderer->m_effect_renderer_factory == NULL)
			common_internal::on_error();
		renderer->m_effect_renderer =
			common::SharedPtr<EffectRenderer>(renderer->m_effect_renderer_factory());
		renderer->m_effect_renderer->Init(renderer->m_camera, renderer->m_background,
						  renderer->m_draw_env, renderer->m_texture_ops);
		renderer->m_effect_renderer->Load(ResourcePath(renderer->m_resource_path));
	}
	return renderer->m_effect_renderer;
}
#endif

namespace paf {
namespace graph {

void Renderer::SetRoll(float roll)
{
	m_camera->SetRoll(roll);
}

void Renderer::Update()
{
	m_frame = common::FrameCount();

	arl::ArlInstance *gl = arl::Gl();

	m_camera->UpdateAspect();
	*m_camera_2d = *m_camera;
	if (m_wave_renderer.get() != NULL && m_wave_renderer->m_tilt)
		m_camera_2d->m_transform.SetWorld(GetWaveRenderer(false)->GetTiltedWorld(
			m_camera_2d->GetResetWorld()));
	if (m_panel_renderer.get() != NULL)
		m_panel_renderer->Update();
	if (m_page_turn_renderer.get() != NULL)
		m_page_turn_renderer->Update();
	if (m_custom_renderer.get() != NULL) {
		if (m_wave_renderer.get() != NULL) {
#ifdef PAF_BUILD_2014
			m_custom_renderer->m_pattern1.m_wave_x = m_wave_renderer->m_wave_x;
			m_custom_renderer->m_pattern1.m_wave_y = m_wave_renderer->m_wave_y;
#else
			m_custom_renderer->m_wave_x = m_wave_renderer->m_wave_x;
			m_custom_renderer->m_wave_y = m_wave_renderer->m_wave_y;
#endif
		} else {
#ifdef PAF_BUILD_2014
			m_custom_renderer->m_pattern1.m_wave_x = 0.0f;
			m_custom_renderer->m_pattern1.m_wave_y = 0.0f;
#else
			m_custom_renderer->m_wave_x = 0.0f;
			m_custom_renderer->m_wave_y = 0.0f;
#endif
		}
	}
	if (m_effect_renderer.get() != NULL)
		m_effect_renderer->Update(gl->m_frame_time);
	if (m_fft_wave.get() != NULL) {
		m_fft_wave->Update();
		m_fft_wave->m_point_light_pack1 = GetPanelRenderer(false)->GetPointLightPack1();
		m_fft_wave->m_point_light_pack2 = GetPanelRenderer(false)->GetPointLightPack2();
	}
}

}
}
