#pragma once

#include <stdint.h>

struct GxmCmdBuffer;

class WpFadeState {
public:
	WpFadeState();
	void start(int mode, uint32_t color, float duration);
	int update(float dt);
	void draw(GxmCmdBuffer *buffer);
	int isFinished() const;
	int isIdle() const;
	void reset();

	int m_owner;
	int m_mode;
	uint32_t m_color;
	unsigned int m_alpha;
	float m_duration;
	float m_elapsed;
};
