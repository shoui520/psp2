/*
 * SceCompatDialogPlugin (vs0:sys/external/libcdlg_compat.suprx):
 * FurlPageController and PS1 offscreen title renderer
 * (0x81027AEA..0x81028482).
 */
#ifndef COMPAT_OFFSCREEN_H
#define COMPAT_OFFSCREEN_H

#include <scetypes.h>
#include <std/string>
#include <std/memory>
#include <plugin.h>
#include <graphics/surface/surface.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include "../companion_dialog/src/furl_stack.h"

typedef void (*CompatOffscreenDoneCallback)(void);

class FurlPageController {
public:
	static void Create(paf::Plugin *plugin, paf::ui::Widget *rootWidget);
	static void Destroy(void);
	static inline FurlPageController *Instance(void)
	{
		return s_instance;
	}

	static FurlPageController *s_instance;

	paf::ui::Widget *Pop(void);
	void PushWithFade(paf::ui::Widget *widget);

	paf::Plugin *m_plugin;
	paf::ui::Widget *m_rootWidget;
	FurlStack m_furlStack;
	SceUInt32 m_extra[3];
};

typedef char FurlPageControllerSizeCheck[sizeof(FurlPageController) == 104 ? 1 : -1];

class CompatOffscreen {
public:
	CompatOffscreen(paf::Plugin *plugin, paf::ui::Widget *hostWidget, void *bgBandDst);
	~CompatOffscreen();

	void StartRender(const paf::wstring &title, CompatOffscreenDoneCallback onDone);

	paf::Plugin *m_plugin;
	paf::ui::Widget *m_hostWidget;
	void *m_osMem;
	paf::intrusive_ptr<paf::graph::Surface> m_screenSurface;
	paf::ui::Scene *m_scene;
	paf::ui::Screen *m_screen;
	paf::ui::Widget *m_textWidget;
	void *m_bgBandDst;
	SceInt32 m_state;
	paf::intrusive_ptr<paf::graph::Surface> m_bgBandSurface;
};

typedef char CompatOffscreenSizeCheck[sizeof(CompatOffscreen) == 40 ? 1 : -1];

void CompatOffscreenCreate(paf::Plugin *plugin, paf::ui::Widget *hostWidget, void *bgBandDst);
void CompatOffscreenDestroy(void);
void CompatOffscreenDrawText(const paf::wstring &title, CompatOffscreenDoneCallback onDone);
void CompatOffscreenCopyPixels(void *dstBuffer);

#endif /* COMPAT_OFFSCREEN_H */
