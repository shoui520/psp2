/*
 * ScePocsDialogPlugin (vs0:sys/external/libcdlg_pocketstation.suprx):
 * Offscreen font/title renderer and MargeFontAndBgJob thumbnail generator
 * (0x8100F62C..0x8101002E, 0x81019B1C..0x8101A030).
 */
#ifndef POCKETSTATION_OFFSCREEN_H
#define POCKETSTATION_OFFSCREEN_H

#include <scetypes.h>
#include <plugin.h>
#include <std/string>
#include <std/memory>
#include <graphics/surface/surface.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>

typedef void (*PocketStationBgMergeCallback)(void);

class PocketStationOffscreen {
public:
	PocketStationOffscreen(paf::Plugin *plugin, paf::ui::Widget *hostWidget);
	~PocketStationOffscreen();

	void StartRender(void *bgBase, void *bgBandDst, paf::wstring title);

	paf::Plugin *m_plugin;
	paf::ui::Widget *m_hostWidget;
	void *m_osMem;
	paf::intrusive_ptr<paf::graph::Surface> m_screenSurface;
	paf::ui::Scene *m_scene;
	paf::ui::Screen *m_screen;
	paf::ui::Widget *m_textWidget;
	void *m_bgBase;
	void *m_bgBandDst;
	SceInt32 m_state;
	paf::intrusive_ptr<paf::graph::Surface> m_bgBandSurface;
};

extern paf::intrusive_ptr<paf::graph::Surface> g_pocsMergedBgSurface;

void PocketStationOffscreenInit(paf::Plugin *plugin, paf::ui::Widget *hostWidget);
void PocketStationOffscreenTerm(void);
void PocketStationOffscreenStartMerge(PocketStationBgMergeCallback onDone, bool drawAtTop);

#endif /* POCKETSTATION_OFFSCREEN_H */
