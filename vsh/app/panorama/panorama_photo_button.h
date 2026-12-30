/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): latest-photo thumbnail button & DB query job.
 */
#ifndef PANORAMA_PHOTO_BUTTON_H
#define PANORAMA_PHOTO_BUTTON_H

#include <stdint.h>
#include <common/job_slots.h>
#include <common/shared_ptr.h>
#include <math/using_vectormath/v2.h>
#include <plugin.h>
#include <versatileparam/idparam.h>
#include <vsh/cdlg/src/photoreview_dialog/src/event_dispatcher.h>

struct PanoramaPhotoRecord {
	int64_t mrid;
	int contentType;
	int width;
	int height;
	int orientation;
};

class PanoramaPhotoButton : public EventDispatcher {
public:
	enum State {
		STATE_HIDDEN = 0,
		STATE_VISIBLE = 1,
		STATE_LOADING = 2,
		STATE_FIRST_SHOW = 3,
		STATE_ERROR = 4
	};

	PanoramaPhotoButton(paf::Plugin *plugin, const paf::IDParam &pageId);
	virtual ~PanoramaPhotoButton();

	void OnCreate(paf::ui::Widget *parent);
	void OnDestroy();
	bool Refresh();
	bool EnqueueLoadJob();
	void SetState(int state);

	static void ComputeDisplaySize(paf::math::v2 *outSize, const paf::math::v2 *srcSize);
	static void OnShowAnimFinished(paf::Timer *timer, paf::ui::AnimListener *listener,
				       void *tickContext, void *userContext, void *extraContext);
	static void OnButtonDecide(int32_t event, paf::ui::Handler *handler,
				   paf::ui::Event *e, void *userdata);
	static void JobRemovedCB(uint32_t slot, paf::common::SharedPtr<paf::job::JobItem> item,
				 void *userdata);

private:
	void OnJobRemoved(uint32_t slot, paf::common::SharedPtr<paf::job::JobItem> item);
	paf::ui::Widget *FindButton() const;

	/* set to 0 by the constructor; not read anywhere in the module (name ours) */
	uint32_t m_unused0;
	paf::Plugin *m_plugin;
	paf::IDParam m_pageId;
	int64_t m_lastMrid;
	float m_width;
	float m_height;
	int m_state;
	bool m_created;
	int m_thumbFallbackKind;
	paf::common::JobSlots m_jobSlots;
};

#endif /* PANORAMA_PHOTO_BUTTON_H */
