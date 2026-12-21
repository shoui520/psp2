#include "wp_fade.h"
#include "sh_heap.h"

#include "render_system.h"

WpFadeState::WpFadeState()
{
	m_mode = 3;
}

void WpFadeState::start(int mode, uint32_t color, float duration)
{
	m_mode = mode;
	m_duration = duration;
	m_color = color;
	m_elapsed = 0.0f;
	if (mode == 0)
		m_alpha = 255;
	else if (mode == 1)
		m_alpha = 0;
}

int WpFadeState::update(float dt)
{
	int mode = m_mode;
	if (mode > 0) {
		if (mode <= 1) {
			float duration = m_duration;
			float elapsed = m_elapsed + dt;
			m_elapsed = elapsed;
			unsigned int alpha = static_cast<unsigned int>((255.0f / duration) * elapsed);
			m_alpha = alpha;
			if (alpha > 255u)
				m_alpha = 255;
			if (duration <= elapsed) {
				m_mode = 2;
				m_alpha = 255;
			}
			return 0;
		}
		return mode <= 3;
	}
	if (mode >= 0) {
		float duration = m_duration;
		float elapsed = m_elapsed + dt;
		m_elapsed = elapsed;
		unsigned int alpha = 255u - static_cast<unsigned int>((255.0f / duration) * elapsed);
		m_alpha = alpha;
		if (alpha > 255u)
			m_alpha = 0;
		if (duration <= elapsed) {
			m_alpha = 0;
			m_mode = 2;
		}
	}
	return 0;
}

void WpFadeState::draw(GxmCmdBuffer *buffer)
{
	if (m_mode != 3)
		wpDrawRect2D(this, buffer, m_color | (m_alpha << 24), 0.0f, 0.0f, 960.0f, 544.0f);
}

int WpFadeState::isFinished() const
{
	return m_mode == 2;
}

int WpFadeState::isIdle() const
{
	return m_mode == 3;
}

void WpFadeState::reset()
{
	m_mode = 3;
}
