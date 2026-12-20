#pragma once

#include <stdint.h>
#include <vectormath/cpp/vectormath_aos.h>

#include "wp_gui_material.h"
#include "wp_gui_panel.h"

struct WpGuiTransformNode {
	uint8_t m_header[0x114];
	uint8_t m_visible;
	uint8_t m_visibilityFlags[7];
	int m_dirty;
	uint8_t m_matrixState[0x40];
	sce::Vectormath::Simd::Aos::Vector4 m_position;
};

struct WpGuiMaterialNode {
	uint8_t m_header[0x354];
	WpGuiMaterial *m_material;
};

struct WpGuiFinderPlane {
	WpGuiFinderPlane(WpGuiPanel *panel, const char *name, void *owner);
	~WpGuiFinderPlane();
	void setTexture(WpGuiMaterialBase *tex);

	WpGuiMaterialNode *m_node;
	WpGuiMaterial *m_prevMaterial;
	WpGuiMaterial *m_material;
};

struct WpGuiObjectBase {
	virtual ~WpGuiObjectBase() {}
};

struct WpGuiHitObject {
	virtual ~WpGuiHitObject() {}
	virtual void setActive(int active) = 0;
};

struct WpGuiButtonBase {
	virtual ~WpGuiButtonBase() {}
};

struct WpGuiButton : public WpGuiButtonBase, public virtual WpGuiObjectBase, public virtual WpGuiHitObject {
	WpGuiButton(const char *name, int x, int y, int radius);
	virtual ~WpGuiButton();
	virtual void setActive(int active);
	uint8_t m_buttonState[0x2C];
};

class WpGuiBg {
public:
	explicit WpGuiBg(void *parent);
	~WpGuiBg();
	void playEffect();

	WpGuiPanel m_panel;
	WpGuiAnim m_anim;
};

class WpGuiDemoOverlay {
public:
	explicit WpGuiDemoOverlay(void *parent);
	~WpGuiDemoOverlay();
	void setState(int state);

	WpGuiPanel m_panel;
	WpGuiAnim m_anim;
};

class WpGuiFingerHand {
public:
	explicit WpGuiFingerHand(void *parent);
	~WpGuiFingerHand();
	void setState(int state);

	int m_state;
	WpGuiPanel m_panel;
	WpGuiAnim m_anim;
};

class WpGuiFinderFrame {
public:
	explicit WpGuiFinderFrame(void *owner);
	~WpGuiFinderFrame();
	void show();
	void setOpen(unsigned char open);

	WpGuiPanel m_panel;
	WpGuiAnim m_anim;
	WpGuiFinderPlane *m_plane;
};

class WpGuiShutterButton {
public:
	WpGuiShutterButton();
	~WpGuiShutterButton();
	void setMode(int mode);
	void setOpen(unsigned char open);
	void playShutter();
	void press();

	WpGuiPanel m_panel;
	WpGuiAnim m_animInOut;
	WpGuiAnim m_animShutter;
	WpGuiAnim m_animRainbow;
	WpGuiAnim m_animFlying;
	int m_mode;
	WpGuiButton *m_button;
	int m_lockCount;
	uint8_t m_flagA;
	uint8_t m_flagB;
};

extern WpGuiBg *g_guiBg;
extern WpGuiDemoOverlay *g_guiDemoOverlay;
extern WpGuiFingerHand *g_guiFingerHand;
