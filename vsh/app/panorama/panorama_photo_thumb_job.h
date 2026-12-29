/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): background DB photo thumbnail job classes.
 */
#ifndef PANORAMA_PHOTO_THUMB_JOB_H
#define PANORAMA_PHOTO_THUMB_JOB_H

#include <stdint.h>
#include <common/job_slots.h>
#include <common/ref_obj.h>
#include <graphics/surface/surface.h>
#include <widget/core/widget.h>
#include <vsh/app/common/src/filelist/db_filelist.h>

class PanoramaPhotoThumbJobBase : public paf::common::SlotJobItem {
public:
	PanoramaPhotoThumbJobBase(paf::graph::SurfacePool *pool,
				  const paf::graph::Surface::LoadOption *loadOption,
				  paf::ui::Widget *widget,
				  int textureSlot,
				  const paf::intrusive_ptr<paf::graph::Surface> &fallbackSurface,
				  const char *name);
	virtual ~PanoramaPhotoThumbJobBase();

	virtual int Run() = 0;
	virtual void Finish(int result);

	paf::intrusive_ptr<paf::graph::Surface> GetSurface() const;
	int GetResult() const;

protected:
	int LoadSurfaceFromMemory(const void *data, int64_t size);
	static bool CancelCheck(void *userdata);
	void ApplyTexture(paf::ui::Widget *widget,
			  paf::intrusive_ptr<paf::graph::Surface> *surface,
			  int slot);
	void ApplyFallbackTexture();

	paf::graph::SurfacePool *m_pool;
	paf::graph::Surface::LoadOption m_loadOption;
	paf::ui::Widget *m_widget;
	int m_textureSlot;
	paf::intrusive_ptr<paf::graph::Surface> m_fallbackSurface;
	paf::intrusive_ptr<paf::graph::Surface> m_surface;
	int m_result;
	float m_aspectRatio;
};

class PanoramaDbPhotoThumbJob : public PanoramaPhotoThumbJobBase {
public:
	PanoramaDbPhotoThumbJob(const paf::intrusive_ptr<filelist::DBRecordAccessor> &accessor,
				paf::graph::SurfacePool *pool,
				const paf::graph::Surface::LoadOption *loadOption,
				paf::ui::Widget *widget,
				int textureSlot,
				const paf::intrusive_ptr<paf::graph::Surface> &fallbackSurface);
	virtual ~PanoramaDbPhotoThumbJob();

	virtual int Run();
	virtual void Finish(int result);

protected:
	int AppendThumbQueries(paf::intrusive_ptr<filelist::DBRecordAccessor> *accessor);

	paf::intrusive_ptr<filelist::DBRecordAccessor> m_accessor;
};

#endif /* PANORAMA_PHOTO_THUMB_JOB_H */
