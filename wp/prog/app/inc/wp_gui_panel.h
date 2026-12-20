#pragma once

#include <new>
#include <stddef.h>
#include <stdint.h>
#include <string>

#include "wp_bpm_loader.h"

struct WpGuiAnimPlayer {
	virtual ~WpGuiAnimPlayer() {}
	uint8_t m_animState[0x18];
	int m_mode;
	int m_frame;
};

struct WpGuiNode {
	uint8_t m_header[0x10C];
	uint32_t m_sceneFlags;
	uint32_t m_nodeFlags;
	uint8_t m_visible;
	uint8_t m_visibilityFlags[0x17];
	void *m_parent;
};

struct WpGuiResource {
	WpGuiResource()
		: m_name()
		, m_data(NULL)
		, m_owned(0)
		, m_metaA(NULL)
		, m_metaB(NULL)
	{
	}

	std::basic_string<char, std::char_traits<char>, WpGuiAllocator<char> > m_name;
	WpGuiNode *m_data;
	uint8_t m_owned;
	uint8_t m_flagsPad[3];
	void *m_metaA;
	void *m_metaB;
};

class WpGuiPanel {
public:
	WpGuiPanel();
	WpGuiPanel(const char *name, void *parent, int flag);
	WpGuiPanel(WpGuiNode *data, void *parent);
	virtual ~WpGuiPanel();

	int load(const char *name, void *parent, int flag);
	int loadFromData(WpGuiNode *data, void *parent);
	int release();

	WpGuiResource *m_resource;
	WpGuiNode *m_node;
	uint32_t m_panelState;
};

class WpGuiAnim {
public:
	WpGuiAnim();
	virtual ~WpGuiAnim();

	int load(const char *name, WpGuiPanel *panel);
	int release();

	WpGuiResource *m_resource;
	WpGuiAnimPlayer *m_player;
};
