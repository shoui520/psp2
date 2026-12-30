/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): photo surface & MakerNote loader job.
 */
#ifndef PANORAMA_PHOTO_LOADER_H
#define PANORAMA_PHOTO_LOADER_H

#include <stdint.h>
#include <common/job_slots.h>
#include <graphics/surface/surface.h>
#include <graphics/surface/surface_pool.h>
#include <std/memory>
#include <std/string>
#include "panorama_mem_block.h"

struct PanoramaMakerNoteInfo {
	int status;
	int mode;
	float ratioX;
	float ratioY;
	float startPosRatio;

	PanoramaMakerNoteInfo()
		: status(-1), mode(-1), ratioX(1.0f), ratioY(1.0f), startPosRatio(0.0f)
	{
	}
};

class PanoramaPhotoSurfaceLoadJob : public paf::common::SlotJobItem {
public:
	PanoramaPhotoSurfaceLoadJob(int64_t mrid, paf::graph::SurfacePool *pool,
				    uint32_t, const char *name);
	virtual ~PanoramaPhotoSurfaceLoadJob();

	virtual int Run();

	int64_t m_mrid;
	paf::string m_contentPath;
	int m_orientation;
	paf::graph::Surface::LoadOption m_loadOption;
	PanoramaMemBlock m_clutMem;
	paf::graph::SurfacePool *m_clutPool;
	paf::graph::SurfacePool *m_surfacePool;
	paf::intrusive_ptr<paf::graph::Surface> m_surface;
	PanoramaMakerNoteInfo m_makerNote;
	int m_result;

private:
	virtual int QueryContentInfo();
	PanoramaMakerNoteInfo ParseMakerNote();
	int LoadSurface();
	void ApplyExifOrientation(int orientation);
};

#endif /* PANORAMA_PHOTO_LOADER_H */
