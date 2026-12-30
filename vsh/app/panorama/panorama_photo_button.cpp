/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): latest-photo thumbnail button & DB query job.
 */
#include <stddef.h>
#include <stdint.h>
#include <sqlite3.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/string>
#include <dbutil/connection.h>
#include <dbutil/record.h>
#include <dbutil/rowid_result.h>
#include <dbutil/value.h>
#include <graphics/drawobj/plane_obj.h>
#include <graphics/surface/surface.h>
#include <math/using_vectormath/v3.h>
#include <math/using_vectormath/v4.h>
#include <timer/timer.h>
#include <widget/w_image_button.h>
#include <widget/w_scene.h>
#include "panorama_db_manager.h"
#include "panorama_job_queue.h"
#include "panorama_photo_button.h"
#include "panorama_photo_thumb_job.h"

using namespace paf;
using namespace paf::graph;

#define SCE_AVCONTENT_ERROR_NOT_FOUND		((int)0x80AF5500)
#define SCE_AVCONTENT_ERROR_OUT_OF_MEMORY	((int)0x80AF5507)
#define PANORAMA_THUMB_CODEC_TYPE		25
#define PANORAMA_GENRE_PANORAMA			5
#define PANORAMA_THUMB_MAX_BYTES		0x04000000

#define RCO_PHOTO_BUTTON_WIDGET_ID		0x57ABEC0Bu
#define RCO_PHOTO_BUTTON_TEMPLATE_ID		0x5787F45Au

static const math::v2 s_screenSize(960.0f, 544.0f);
static const float kShowDurationMs = 500.001f;

class PanoramaRecentPhotoThumbJob : public PanoramaDbPhotoThumbJob {
public:
	__attribute__((noinline)) PanoramaRecentPhotoThumbJob(SurfacePool *pool,
							      const Surface::LoadOption *loadOption)
		: PanoramaDbPhotoThumbJob(intrusive_ptr<filelist::DBRecordAccessor>(),
					  pool, loadOption, NULL, 0, intrusive_ptr<Surface>()),
		  m_iconData(NULL),
		  m_iconSize(0)
	{
		m_record.mrid = -1;
		m_record.contentType = 0;
		m_record.width = 0;
		m_record.height = 0;
		m_record.orientation = 0;
	}

	virtual ~PanoramaRecentPhotoThumbJob()
	{
		if (m_iconData != NULL) {
			delete[] m_iconData;
			m_iconData = NULL;
		}
	}

	__attribute__((noinline)) PanoramaPhotoRecord *GetRecord()
	{
		return &m_record;
	}

	virtual int Run()
	{
		if (QueryLatestPhoto(&m_record) <= 0)
			return -4;
		if (IsCanceled())
			return 0;
		if (QueryPhotoIcon(m_record.mrid) != 0)
			return -1;
		if (IsCanceled())
			return 0;
		return LoadSurfaceFromMemory(m_iconData, (int64_t)m_iconSize);
	}

private:
	virtual int QueryLatestPhoto(PanoramaPhotoRecord *out)
	{
		dbutil::Connection *conn = PanoramaDbManager::GetConnection(0);
		dbutil::RowidResult result;
		char buf[64];

		sce_paf_snprintf(buf, sizeof(buf), "%lld", (int64_t)PANORAMA_GENRE_PANORAMA);
		string sql = string("SELECT mrid FROM tbl_VPContent") +
			     string(" WHERE genre_type='") + string(buf) + string("'");

		sce_paf_snprintf(buf, sizeof(buf), "%lld", 1LL);
		sql.append(string(" ORDER BY created_time DESC LIMIT ") + string(buf));

		if (conn == NULL)
			return -1;

		int ret = conn->Execute(sql, 0, NULL, &result, NULL, NULL);

		if (ret != 0)
			return ret;
		if (result.m_rowids.size() <= 0)
			return 0;

		out->mrid = result.GetRowid(0);

		dbutil::RefPtr<dbutil::Record> record;

		ret = result.OpenRecord(out->mrid,
					string("content_type, width, height, orientation_type"),
					&record);
		if (ret != 0)
			return ret;

		dbutil::Value val;

		ret = record->GetValue(string("content_type"), &val);
		if (ret != 0)
			return ret;
		out->contentType = (int)val.data.integer;

		ret = record->GetValue(string("width"), &val);
		if (ret != 0)
			return ret;
		out->width = (int)val.data.integer;

		ret = record->GetValue(string("height"), &val);
		if (ret != 0)
			return ret;
		out->height = (int)val.data.integer;

		ret = record->GetValue(string("orientation_type"), &val);
		if (ret != 0)
			return ret;
		out->orientation = (int)val.data.integer;
		return 1;
	}

	virtual int QueryPhotoIcon(int64_t contentId)
	{
		dbutil::Connection *conn = PanoramaDbManager::GetConnection(0);
		dbutil::RowidResult result;
		char buf[64];

		sce_paf_snprintf(buf, sizeof(buf), "%lld", contentId);
		string sql = string("SELECT id FROM tbl_Icon WHERE content_id=") + string(buf) +
			     string(" AND codec_type=");

		sce_paf_snprintf(buf, sizeof(buf), "%lld", (int64_t)PANORAMA_THUMB_CODEC_TYPE);
		sql.append(buf);

		if (conn == NULL)
			return -1;

		int ret = conn->Execute(sql, 0, NULL, &result, NULL, NULL);

		if (ret != 0)
			return ret;
		if (result.m_rowids.size() <= 0)
			return -1;

		int64_t rowid = result.GetRowid(0);
		dbutil::RefPtr<dbutil::Record> record;

		ret = result.OpenRecord(rowid, string("data,size,aspect_ratio"), &record);
		if (ret != 0)
			return ret;

		dbutil::Value val;

		ret = record->GetValue(string("data"), &val);
		if (ret == 0 && val.type == SQLITE_BLOB) {
			if (val.size == 0)
				return -2;
			if (val.size <= 0 || val.size >= PANORAMA_THUMB_MAX_BYTES)
				return -1;
			m_iconData = new uint8_t[val.size];
			if (m_iconData != NULL) {
				m_iconSize = (uint32_t)val.size;
				sce_paf_memcpy(m_iconData, val.data.blob, (size_t)val.size);
			} else {
				return SCE_AVCONTENT_ERROR_OUT_OF_MEMORY;
			}
		}
		return 0;
	}

	PanoramaPhotoRecord m_record;
	uint8_t *m_iconData;
	uint32_t m_iconSize;
};

PanoramaPhotoButton::PanoramaPhotoButton(Plugin *plugin, const IDParam &pageId)
	: m_unused0(0),
	  m_plugin(plugin),
	  m_pageId(pageId),
	  m_lastMrid(-1),
	  m_width(0.0f),
	  m_height(0.0f),
	  m_state(STATE_HIDDEN),
	  m_created(false),
	  m_thumbFallbackKind(0)
{
	m_jobSlots.Grow(1);
	m_jobSlots.SetRemovedFunction(JobRemovedCB, this);
}

PanoramaPhotoButton::~PanoramaPhotoButton()
{
}

ui::Widget *PanoramaPhotoButton::FindButton() const
{
	if (m_plugin == NULL)
		return NULL;
	ui::Scene *root = m_plugin->PageRoot(m_pageId);

	if (root == NULL)
		return NULL;
	return root->FindChild(IDParam("", RCO_PHOTO_BUTTON_WIDGET_ID), 0);
}

void PanoramaPhotoButton::SetState(int state)
{
	m_state = state;
	ui::Widget *btn = FindButton();

	if (btn == NULL)
		return;
	if (m_state == STATE_VISIBLE) {
		btn->m_hit_detect_mode = 0;
		btn->m_hit_detect_b_mode = 0;
		btn->EnableFocusEvent(true);
	} else {
		btn->m_hit_detect_mode = 2;
		btn->m_hit_detect_b_mode = 2;
		btn->EnableFocusEvent(false);
	}
}

void PanoramaPhotoButton::OnCreate(ui::Widget *parent)
{
	m_created = true;
	if (parent != NULL) {
		if (parent->FindChild(IDParam("", RCO_PHOTO_BUTTON_WIDGET_ID), 2) == NULL) {
			if (m_plugin != NULL &&
			    m_plugin->TemplateOpen(parent, IDParam("", RCO_PHOTO_BUTTON_TEMPLATE_ID),
						   Plugin::TemplateOpenParam()) == 0) {
				ui::Widget *btn = FindButton();

				if (btn != NULL) {
					btn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
						new ui::EventCBListener(OnButtonDecide, this), false);
				}
			}
		}
		ui::Widget *btn = FindButton();

		if (btn != NULL) {
			math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);

			btn->SetColor(zero, NULL, 0x10001, 2, 0.0f, NULL, NULL);
		}
	}
	SetState(STATE_HIDDEN);
}

void PanoramaPhotoButton::OnDestroy()
{
	m_created = false;
	SetState(STATE_HIDDEN);
	m_jobSlots.CancelAll();
}

bool PanoramaPhotoButton::EnqueueLoadJob()
{
	if (m_plugin == NULL)
		return false;

	m_jobSlots.Cancel(0);
	Surface::LoadOption opt;

	opt.decode_heap = m_plugin->m_private_heap;
	opt.data_load_heap = m_plugin->m_private_heap;
	opt.image_order = ImageOrder_NONE;
	opt.keep_aspect = true;
	opt.resize_type = image::ImageResizeType_Linear;

	common::SharedPtr<job::JobItem> item(
		new PanoramaRecentPhotoThumbJob(m_plugin->m_surface_pool, &opt));
	job::JobQueue *queue = PanoramaJobQueueGet(1);

	if (item.get() != NULL && queue != NULL &&
	    m_jobSlots.Enqueue(0, queue, item) == 0) {
		return true;
	}
	return false;
}

bool PanoramaPhotoButton::Refresh()
{
	if (!m_created || !EnqueueLoadJob())
		return false;
	ui::Widget *btn = FindButton();

	if (btn != NULL) {
		math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		paf::Timer *timer = new paf::Timer();

		if (timer != NULL)
			timer->InitTimer(250.0005f, 0, 0, -1, NULL);
		btn->SetColor(zero, timer, 0x10001, 2, 0.0f, NULL, NULL);
	}
	SetState(STATE_LOADING);
	return true;
}

void PanoramaPhotoButton::ComputeDisplaySize(math::v2 *outSize, const math::v2 *srcSize)
{
	float shortSide = srcSize->extract_x();
	float longSide = srcSize->extract_y();

	if (shortSide > longSide) {
		float tmp = shortSide;

		shortSide = longSide;
		longSide = tmp;
	}
	double aspect = (double)(longSide / shortSide);
	double baseAspect;
	double span;
	double minSize;
	double maxSize;

	if (aspect <= 1.3333333333333333) {
		baseAspect = 1.0;
		span = 0.33333333333333326;
		minSize = 60.0;
		maxSize = 80.0;
	} else {
		baseAspect = 1.3333333333333333;
		span = 0.4444444444444444;
		minSize = 80.0;
		maxSize = 82.0;
	}
	double t = (aspect - baseAspect) / span;
	uint32_t dim = (uint32_t)(t * maxSize + (1.0 - t) * minSize + 0.5);

	if (dim < 60)
		dim = 60;
	if (dim >= 82)
		dim = 82;

	float target = (float)dim;
	float outW = 0.0f;
	float outH = 0.0f;

	if (target != 0.0f && srcSize->extract_x() != 0.0f && srcSize->extract_y() != 0.0f) {
		float ratio = srcSize->extract_x() / srcSize->extract_y();

		if (1.0f < ratio) {
			outW = target;
			outH = target / ratio;
		} else {
			outH = target;
			outW = target * ratio;
		}
	}
	outSize->set_x((float)(int)outW);
	outSize->set_y((float)(int)outH);
}

void PanoramaPhotoButton::OnShowAnimFinished(paf::Timer *timer, ui::AnimListener *listener,
					     void *tickContext, void *userContext, void *extraContext)
{
	(void)timer;
	(void)listener;
	(void)tickContext;
	(void)extraContext;
	PanoramaPhotoButton *self = (PanoramaPhotoButton *)userContext;

	if (self != NULL && self->m_created)
		self->SetState(STATE_VISIBLE);
}

void PanoramaPhotoButton::OnButtonDecide(int32_t event, ui::Handler *handler,
					 ui::Event *e, void *userdata)
{
	(void)event;
	(void)e;
	PanoramaPhotoButton *self = (PanoramaPhotoButton *)userdata;

	if (self != NULL && self->m_created && self->m_state == STATE_VISIBLE &&
	    handler != NULL && ((ui::Widget *)handler)->m_name.m_idhash == RCO_PHOTO_BUTTON_WIDGET_ID) {
		int64_t mrid = self->m_lastMrid;

		self->Notify(0, &mrid);
	}
}

void PanoramaPhotoButton::JobRemovedCB(uint32_t slot, common::SharedPtr<job::JobItem> item,
				       void *userdata)
{
	((PanoramaPhotoButton *)userdata)->OnJobRemoved(slot, item);
}

void PanoramaPhotoButton::OnJobRemoved(uint32_t slot, common::SharedPtr<job::JobItem> item)
{
	if (!m_created || slot != 0)
		return;

	PanoramaRecentPhotoThumbJob *job = (PanoramaRecentPhotoThumbJob *)item.get();
	intrusive_ptr<Surface> surface;
	int64_t mrid = -1;
	int width = 0;
	int height = 0;
	int orientation = 0;
	int result = -1;

	if (job != NULL) {
		result = job->GetResult();
		surface = job->GetSurface();
		PanoramaPhotoRecord *rec = job->GetRecord();

		mrid = rec->mrid;
		width = rec->width;
		height = rec->height;
		orientation = rec->orientation;
	}
	if (result == -4) {
		SetState(STATE_HIDDEN);
		return;
	}

	m_thumbFallbackKind = 0;
	if (result != 0) {
		const char *texName = (result == -2 ||
				       result == SCE_AVCONTENT_ERROR_OUT_OF_MEMORY ||
				       result == SCE_AVCONTENT_ERROR_NOT_FOUND)
					      ? "filelist_texture_photo_unknown"
					      : "filelist_texture_photo_broken";

		m_thumbFallbackKind = (result == -2 ||
				       result == SCE_AVCONTENT_ERROR_OUT_OF_MEMORY ||
				       result == SCE_AVCONTENT_ERROR_NOT_FOUND)
					      ? 2
					      : 1;
		if (m_plugin != NULL)
			surface = m_plugin->GetTexture(IDParam(string(texName)));
		width = 70;
		height = 70;
		mrid = -1;
		orientation = 0;
	} else if (surface.get() == NULL || mrid == -1 || height == 0 || width == 0) {
		m_thumbFallbackKind = 2;
		if (m_plugin != NULL)
			surface = m_plugin->GetTexture(IDParam(string("filelist_texture_photo_unknown")));
		width = 70;
		height = 70;
		mrid = -1;
		orientation = 0;
	}

	m_lastMrid = mrid;
	m_width = (float)width;
	m_height = (float)height;
	if (orientation >= 5 && orientation <= 8) {
		m_width = (float)height;
		m_height = (float)width;
	}

	ui::Widget *w = FindButton();
	ui::ImageButton *btn = NULL;

	if (w != NULL && w->IsInherit(ui::ImageButton::TypeName()))
		btn = (ui::ImageButton *)w;
	if (btn == NULL) {
		SetState(STATE_ERROR);
		return;
	}

	btn->SetTexture(surface, 3, 0);

	math::v2 imgSize;
	math::v2 frameSize;
	math::v2 shadowSize;
	float base9x16;

	if (m_thumbFallbackKind != 0) {
		imgSize = math::v2(70.0f, 70.0f);
		frameSize = math::v2(80.0f, 80.0f);
		base9x16 = 70.0f * 9.0f * 0.0625f;
	} else {
		math::v2 src(m_width, m_height);

		ComputeDisplaySize(&imgSize, &src);
		float imgW = imgSize.extract_x();
		float imgH = imgSize.extract_y();
		base9x16 = imgW * 9.0f * 0.0625f;
		if ((imgW / imgH) > 1.7777777777777777 ||
		    (imgH / imgW) > 1.7777777777777777) {
			if (imgH <= imgW) {
				frameSize.set_x(imgW + 18.0f);
				frameSize.set_y(base9x16 + 18.0f);
			} else {
				frameSize.set_y(imgH + 18.0f);
				frameSize.set_x(imgH * 9.0f * 0.0625f + 18.0f);
			}
		} else {
			frameSize.set_x(imgW + 18.0f);
			frameSize.set_y(imgH + 18.0f);
		}
	}
	float imgW = imgSize.extract_x();
	float imgH = imgSize.extract_y();
	if (imgH <= imgW) {
		shadowSize.set_x(imgW + 18.0f);
		shadowSize.set_y(base9x16 + 18.0f);
	} else {
		shadowSize.set_x(base9x16 + 18.0f);
		shadowSize.set_y(imgH + 18.0f);
	}

	btn->SetSize(math::v4(frameSize.extract_x(), frameSize.extract_y(), 0.0f, 0.0f), NULL, 0x10004, 2, 0.0f, NULL, NULL);

	DrawObj *part3 = btn->GetDrawObj(3);

	if (part3 != NULL && part3->IsInherit(PlaneObj::DrawObjType()))
		((PlaneObj *)part3)->SetScaleValue(math::v3(imgW, imgH, 0.0f));

	DrawObj *part68 = btn->GetDrawObj(68);

	if (part68 != NULL && part68->IsInherit(PlaneObj::DrawObjType()))
		((PlaneObj *)part68)->SetScaleValue(math::v3(shadowSize.extract_x(), shadowSize.extract_y(), 0.0f));

	ui::Widget *focusWidget = FindButton();
	if (focusWidget != NULL) {
		ui::FocusShape shape;
		shape.m_shape = 2;
		shape.m_size = math::v2(frameSize.extract_x() - 10.0f, frameSize.extract_y() - 10.0f);
		ScePafWidget_13B246E0(focusWidget, &shape);
	}

	if (m_state == STATE_FIRST_SHOW) {
		math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		math::v4 one(1.0f, 1.0f, 1.0f, 1.0f);

		btn->SetScale(zero, NULL, 0x10005, 2, 0.0f, NULL, NULL);
		paf::Timer *t = new paf::Timer();

		if (t != NULL)
			t->InitTimer(kShowDurationMs, 32, 0, -1, NULL);
		btn->SetScale(one, t, 0x10005, 0, 0.0f, NULL, NULL);
	}
	math::v4 one(1.0f, 1.0f, 1.0f, 1.0f);
	paf::Timer *fade = new paf::Timer();

	if (fade != NULL)
		fade->InitTimer(kShowDurationMs, 0, 0, -1, NULL);
	if (btn->SetColor(one, fade, 0x10001, 2, 0.0f, OnShowAnimFinished, this) != 0)
		SetState(STATE_ERROR);
}
