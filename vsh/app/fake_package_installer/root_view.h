/*
 * fake_package_installer (vs0:app/NPXS10031/eboot.bin): root menu visualizer
 * factory shared between sample_plugin.cpp and mtp_host_view.cpp.
 */
#ifndef FPKG_ROOT_VIEW_H
#define FPKG_ROOT_VIEW_H

#include <libkernel/libkernel.h>
#include <savedata_filelist.h>
#include "fpkg_common.h"

#define FPKG_TIMER_ROOT_POLL_ID		0x01000003

void CbPollRootAvailability(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data);

class RootVisualizerFactory : public filelist::NullVisualizerFactory {
public:
	RootVisualizerFactory()
	{
		if (g_fpkgViewStack != NULL) {
			sceClibPrintf("[%4s/%6s: %-26s] m_furl_size:%d\n",
				      "FPKG", "ROOTVW", "EntryVisualizerFactory",
				      g_fpkgViewStack->stack.GetCount());
			if (g_fpkgViewStack->rootBg != NULL) {
				g_fpkgViewStack->rootBg->SetTimerListener(
					FPKG_TIMER_ROOT_POLL_ID, 1000.0f,
					new paf::ui::EventCBListener(CbPollRootAvailability, NULL));
			}
		}
	}

	virtual ~RootVisualizerFactory();
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent, SceInt32 index);
	virtual paf::math::v4 GetCellSize(void);
};

#endif /* FPKG_ROOT_VIEW_H */
