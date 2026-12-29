/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): background DB photo thumbnail job classes.
 */
#include <stddef.h>
#include <stdint.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/string>
#include "panorama_photo_thumb_job.h"

using namespace paf;
using namespace paf::graph;

#define SCE_AVCONTENT_ERROR_NOT_FOUND		((int)0x80AF5500)
#define SCE_AVCONTENT_ERROR_UNAVAILABLE		((int)0x80AF5501)
#define PANORAMA_THUMB_CODEC_TYPE		25
#define PANORAMA_THUMB_MAX_SIZE			0x04000000LL

bool PanoramaPhotoThumbJobBase::CancelCheck(void *userdata)
{
	return ((PanoramaPhotoThumbJobBase *)userdata)->IsCanceled();
}

PanoramaPhotoThumbJobBase::PanoramaPhotoThumbJobBase(
	SurfacePool *pool,
	const Surface::LoadOption *loadOption,
	ui::Widget *widget,
	int textureSlot,
	const intrusive_ptr<Surface> &fallbackSurface,
	const char *name)
	: common::SlotJobItem(name, NULL),
	  m_pool(pool),
	  m_widget(widget),
	  m_textureSlot(textureSlot),
	  m_fallbackSurface(fallbackSurface),
	  m_result(-1),
	  m_aspectRatio(1.0f)
{
	sce_paf_memset(&m_loadOption, 0, sizeof(m_loadOption));
	if (loadOption != NULL)
		sce_paf_memcpy(&m_loadOption, loadOption, sizeof(m_loadOption));
	m_loadOption.cancel = CancelCheck;
	m_loadOption.cancel_userdata = this;
}

PanoramaPhotoThumbJobBase::~PanoramaPhotoThumbJobBase()
{
}

intrusive_ptr<Surface> PanoramaPhotoThumbJobBase::GetSurface() const
{
	return m_surface;
}

int PanoramaPhotoThumbJobBase::GetResult() const
{
	return m_result;
}

__attribute__((noinline)) void PanoramaPhotoThumbJobBase::ApplyTexture(
	ui::Widget *widget,
	intrusive_ptr<Surface> *surface,
	int slot)
{
	if (widget == NULL || surface == NULL || surface->get() == NULL ||
	    (*surface)->GetWidth() == 0) {
		return;
	}
	if (slot >= 0)
		widget->SetTexture(*surface, slot, 0);
	else
		widget->SetTexture(*surface);
}

__attribute__((noinline)) void PanoramaPhotoThumbJobBase::ApplyFallbackTexture()
{
	if (m_widget != NULL && m_fallbackSurface.get() != NULL &&
	    m_fallbackSurface->GetWidth() != 0) {
		if (m_textureSlot >= 0)
			m_widget->SetTexture(m_fallbackSurface, m_textureSlot, 0);
		else
			m_widget->SetTexture(m_fallbackSurface);
	}
}

int PanoramaPhotoThumbJobBase::LoadSurfaceFromMemory(const void *data, int64_t size)
{
	if (data == NULL)
		return -2;
	if (size <= 0)
		return -1;
	intrusive_ptr<Surface> loaded = Surface::Load(m_pool, (void *)data, (size_t)size, &m_loadOption);

	m_surface = loaded;
	return m_loadOption.error;
}

void PanoramaPhotoThumbJobBase::Finish(int result)
{
	common::SlotJobItem::Finish(result);
}

PanoramaDbPhotoThumbJob::PanoramaDbPhotoThumbJob(
	const intrusive_ptr<filelist::DBRecordAccessor> &accessor,
	SurfacePool *pool,
	const Surface::LoadOption *loadOption,
	ui::Widget *widget,
	int textureSlot,
	const intrusive_ptr<Surface> &fallbackSurface)
	: PanoramaPhotoThumbJobBase(pool, loadOption, widget, textureSlot, fallbackSurface,
				    "SceDBPhotoThumbJob"),
	  m_accessor(accessor)
{
}

PanoramaDbPhotoThumbJob::~PanoramaDbPhotoThumbJob()
{
}

int PanoramaDbPhotoThumbJob::AppendThumbQueries(
	intrusive_ptr<filelist::DBRecordAccessor> *accessor)
{
	char buf[64];
	int64_t mrid = (*accessor)->m_id;

	sce_paf_snprintf(buf, sizeof(buf), "%lld", mrid);
	string sql = string("SELECT status FROM tbl_VPContent WHERE mrid=") + string(buf);

	(*accessor)->AppendQueryOnIterator(sql, NULL, m_pool);

	sce_paf_snprintf(buf, sizeof(buf), "%lld", mrid);
	sql = string("SELECT data,size,aspect_ratio FROM tbl_icon WHERE content_id=") +
	      string(buf);

	sce_paf_snprintf(buf, sizeof(buf), "%lld", (int64_t)PANORAMA_THUMB_CODEC_TYPE);
	sql.append(string(" AND codec_type=") + string(buf));

	(*accessor)->AppendQueryOnIterator(sql, NULL, m_pool);
	return 0;
}

int PanoramaDbPhotoThumbJob::Run()
{
	if (m_accessor.get() == NULL)
		return -1;

	intrusive_ptr<filelist::DBRecordAccessor> acc = m_accessor;

	AppendThumbQueries(&acc);

	int64_t status = m_accessor->GetInt64("status", 2);
	const void *blob = m_accessor->GetBlob("data", NULL);
	int64_t size = m_accessor->GetInt64("size", 0);
	uint32_t blobSize = (uint32_t)m_accessor->GetSize("data", 0);

	if (size >= (int64_t)blobSize)
		size = (int64_t)blobSize;
	if (size >= PANORAMA_THUMB_MAX_SIZE)
		size = PANORAMA_THUMB_MAX_SIZE;

	double aspect = m_accessor->GetDouble("aspect_ratio", 1.0);
	float fAspect = (float)aspect;

	if (fAspect <= 0.0f)
		fAspect = 1.0f;

	if (status == 1)
		return SCE_AVCONTENT_ERROR_UNAVAILABLE;
	if (status == 7)
		return SCE_AVCONTENT_ERROR_NOT_FOUND;

	int ret = LoadSurfaceFromMemory(blob, size);

	if (ret == 0)
		m_aspectRatio = fAspect;
	return ret;
}

void PanoramaDbPhotoThumbJob::Finish(int result)
{
	m_result = result;
	if (!IsCanceled()) {
		if (m_widget != NULL && m_surface.get() != NULL &&
		    m_surface->GetWidth() != 0 && result == 0) {
			ApplyTexture(m_widget, &m_surface, m_textureSlot);
		} else {
			ApplyFallbackTexture();
		}
	}
	PanoramaPhotoThumbJobBase::Finish(result);
}
