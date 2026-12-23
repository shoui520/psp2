/* Makes the manual's pages for the file list. */
#ifndef GAME_MANUAL_MANUAL_PAGE_FACTORY_H
#define GAME_MANUAL_MANUAL_PAGE_FACTORY_H

#include <stdint.h>
#include <math/math.h>
#include <plugin.h>
#include "../shell/src/filelist/filelist_internal.h"

class ManualApp;

class ManualPageFactory : public filelist::NullVisualizerFactory {
public:
	class Param {
	public:
		Param(paf::Plugin *plugin, const paf::math::v4 &size, ManualApp *app);

		paf::Plugin *m_plugin;
		paf::math::v4 m_size;
		ManualApp *m_app;
	};

	ManualPageFactory(const Param &param);
	virtual ~ManualPageFactory();

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent, int index);
	virtual paf::math::v4 GetItemSize();

	Param m_param;
};

#endif
