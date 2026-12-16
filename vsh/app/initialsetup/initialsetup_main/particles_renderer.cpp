/*
 * initialsetup_main/particles_renderer.cpp: ParticlesRenderer factory and virtual wrapper
 * around paf::graph::Particles (0x81026e8c, 0x81028748..0x81028f54).
 */
#include <stdint.h>
#include <framework.h>
#include <graphics/drawobj/particles.h>
#include "initialsetup_main.h"

namespace paf {
namespace graph {

class ParticlesRenderer {
public:
	ParticlesRenderer()
	{
	}

	virtual ~ParticlesRenderer()
	{
	}

	virtual void Init(common::SharedPtr<Camera> camera, common::SharedPtr<DrawEnv> draw_env)
	{
		m_pattern1.Init(camera, draw_env);
		m_pattern2.Init(camera, draw_env);
		m_camera = camera;
		m_draw_env = draw_env;
	}

	virtual void Load(const string &dir_ambient, uint32_t max_ambient, const string &dir_trail,
			  uint32_t max_trail)
	{
		uint32_t shared_max = max_ambient < max_trail ? max_trail : max_ambient;

		m_graphics = common::SharedPtr<ParticlesGraphics>(
			new ParticlesGraphics(dir_ambient, shared_max, arl::Gl()->m_default_allocator));
		m_pattern1.Load(dir_ambient, m_graphics, max_ambient);
		m_pattern2.Load(dir_trail, m_graphics, max_trail);
		m_pattern1.SetEnabled(true);
		m_pattern2.SetEnabled(false);
	}

	virtual void Update(float frame_time)
	{
		m_pattern1.Update(frame_time);
		m_pattern2.Update(frame_time);
	}

	virtual void Reset()
	{
		m_pattern1.Reset();
		m_pattern2.Reset();
	}

	virtual ParticlesPattern1 *GetPattern1()
	{
		return &m_pattern1;
	}

	virtual ParticlesPattern2 *GetPattern2()
	{
		return &m_pattern2;
	}

	common::SharedPtr<Camera> m_camera;
	common::SharedPtr<DrawEnv> m_draw_env;
	common::SharedPtr<ParticlesGraphics> m_graphics;
	ParticlesPattern1 m_pattern1;
	ParticlesPattern2 m_pattern2;
};

static ParticlesRenderer *createParticlesRenderer()
{
	return new ParticlesRenderer();
}

} /* namespace graph */
} /* namespace paf */

void initialSetupRegisterRendererFactory(paf::Framework *framework)
{
	if (framework != NULL) {
		uint32_t factory = reinterpret_cast<uint32_t>(&paf::graph::createParticlesRenderer);
		paf::ui::Environment *env = framework->GetEnvironmentInstance();
		if (env != NULL)
			ScePafWidget_CE744F88(env, &factory);
	}
}
