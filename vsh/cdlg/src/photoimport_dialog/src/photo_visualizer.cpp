/*
 * ScePhotoImportDialogPlugin: photo_visualizer.cpp
 * PhotoThumbCache, ScePhotoThumbJob, SetThumbTexture, PhotoItemVisualizer,
 * PhotoListVisualizer, and their factories.
 */
#include "photo_visualizer.h"
#include "photo_cell_source.h"
#include <std/stdio.h>
#include <std/string.h>
#include <common/string_util.h>
#include <datetime/datetime.h>
#include <rtc/rtc.h>
#include <graphics/drawobj/plane_obj.h>
#include <graphics/drawobj/text_obj.h>
#include <widget/w_button.h>
#include <widget/w_image_button.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>

extern paf::wstring NearDialogFormat(const wchar_t *format, const wchar_t *valA,
	const wchar_t *valB = L"", const wchar_t *valC = L"", const wchar_t *valD = L"",
	const wchar_t *valE = L"", const wchar_t *valF = L"", const wchar_t *valG = L"",
	const wchar_t *valH = L"", const wchar_t *valI = L"", const wchar_t *valJ = L"",
	const wchar_t *valK = L"");

namespace photoimport {

namespace {

static const char kPhotoItemVisualizerTypeName[] = "photo_item_visualizer";
static const char kPhotoListVisualizerTypeName[] = "photo_list_visualizer";

static const SceInt32 kErrThumbStatusCorrupt = -2135993087; /* 0x80AF5501 */
static const SceInt32 kErrThumbStatusUnsupported = -2135993088; /* 0x80AF5500 */
static const SceInt32 kErrThumbUnsupportedFormat = -2135993081; /* 0x80AF5507 */
static const SceInt32 kCodecTypeThumbnail = 25;
static const float kSubtitlePointSize = 56.9f;

static const paf::IDParam kTexturePhotoUnknown("filelist_texture_photo_unknown");
static const paf::IDParam kTexturePhotoBroken("filelist_texture_photo_broken");
static const paf::math::v4 kPhotoItemCellSize(122.0f, 122.0f, 122.0f, 122.0f);
static const paf::math::v4 kPhotoItemThumbSize(120.0f, 120.0f, 120.0f, 120.0f);
static const paf::math::v4 kPhotoListThumbSize(90.0f, 90.0f, 90.0f, 90.0f);

static const char *const kMonthMsgIds[13] = {
	NULL,
	"msg_mmyyyy_jan_variable",
	"msg_mmyyyy_feb_variable",
	"msg_mmyyyy_mar_variable",
	"msg_mmyyyy_apr_variable",
	"msg_mmyyyy_may_variable",
	"msg_mmyyyy_jun_variable",
	"msg_mmyyyy_jul_variable",
	"msg_mmyyyy_aug_variable",
	"msg_mmyyyy_sep_variable",
	"msg_mmyyyy_oct_variable",
	"msg_mmyyyy_nov_variable",
	"msg_mmyyyy_dec_variable"
};

static paf::string FormatInt64Str(SceInt64 value)
{
	char buf[64];
	sce_paf_snprintf(buf, sizeof(buf), "%lld", value);
	return paf::string(buf);
}

static paf::graph::PlaneObj *GetPlaneDrawObj(paf::ui::Widget *widget, SceInt32 index)
{
	paf::graph::DrawObj *obj = widget->GetDrawObj(index);
	if (obj != NULL && obj->IsInherit(paf::graph::PlaneObj::DrawObjType()))
		return static_cast<paf::graph::PlaneObj *>(obj);
	return NULL;
}

static paf::graph::TextObj *GetTextDrawObj(paf::ui::Widget *widget, SceInt32 index)
{
	paf::graph::DrawObj *obj = widget->GetDrawObj(index);
	if (obj != NULL && obj->IsInherit(paf::graph::TextObj::DrawObjType()))
		return static_cast<paf::graph::TextObj *>(obj);
	return NULL;
}

static inline __attribute__((always_inline))
void ApplyFallbackButtonTexture(paf::ui::Widget *button,
				       const paf::intrusive_ptr<paf::graph::Surface> &surf)
{
	if (button == NULL || !button->IsInherit(paf::ui::ImageButton::TypeName()))
		return;
	if (surf.get() == NULL || surf->GetMemory() == NULL)
		return;

	paf::graph::PlaneObj *plane = GetPlaneDrawObj(button, 3);
	if (plane != NULL) {
		paf::math::v4 region(0.0f, 0.0f, 1.0f, 1.0f);
		plane->SetTexRegion(region);
		plane->SetTexture(surf, 0);
		plane->SetScaleMode(paf::graph::PlaneObj::SCALE_SURFACE,
				    paf::graph::PlaneObj::SCALE_SURFACE);
		plane->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f));
	}
	paf::graph::PlaneObj *bgPlane = GetPlaneDrawObj(button, 2);
	if (bgPlane != NULL)
		bgPlane->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
}

/* Sub-query provider for album item rows (fetches content_type and duration from tbl_VPContent). */
class PhotoItemSubQueryProvider : public filelist::DBChainedSubQueryProvider {
public:
	explicit PhotoItemSubQueryProvider(
		const paf::common::SharedPtr<filelist::DBSubQueryProvider> &next)
		: filelist::DBChainedSubQueryProvider(next),
		  m_stage(0)
	{
	}

	virtual ~PhotoItemSubQueryProvider() {}

	virtual paf::string NextSql(const paf::intrusive_ptr<filelist::DBRecordAccessor> &accessor)
	{
		paf::string sql;
		if (m_stage == 0)
			sql.append("SELECT content_type,duration FROM tbl_VPContent WHERE mrid=" +
				   FormatInt64Str(accessor->m_id));
		++m_stage;
		if (!sql.empty())
			return sql;
		if (m_next.get() != NULL)
			return m_next->NextSql(accessor);
		return paf::string();
	}

	SceInt32 m_stage;
};

/* Sub-query provider for album/playlist rows (resolves cover thumbnail & content status). */
class PhotoPlaylistSubQueryProvider : public filelist::DBChainedSubQueryProvider {
public:
	explicit PhotoPlaylistSubQueryProvider(
		const paf::common::SharedPtr<filelist::DBSubQueryProvider> &next)
		: filelist::DBChainedSubQueryProvider(next),
		  m_stage(0)
	{
	}

	virtual ~PhotoPlaylistSubQueryProvider() {}

	virtual paf::string NextSql(const paf::intrusive_ptr<filelist::DBRecordAccessor> &accessor)
	{
		paf::string sql;
		if (m_stage == 0) {
			sql.append("SELECT id,item_id FROM tbl_avcontentitem WHERE list_id=" +
				   FormatInt64Str(accessor->m_id));
			sql.append(" ORDER BY created_time DESC");
		} else if (m_stage == 1) {
			SceInt64 itemId = accessor->GetInt64("item_id", 0);
			sql.append("SELECT path,data,size,content_id FROM tbl_icon WHERE content_id=" +
				   FormatInt64Str(itemId));
			sql.append(" AND codec_type=" + FormatInt64Str(kCodecTypeThumbnail));
		} else if (m_stage == 2) {
			SceInt64 contentId = accessor->GetInt64("content_id", 0);
			sql.append("SELECT status FROM tbl_VPContent WHERE mrid=" +
				   FormatInt64Str(contentId));
		}
		++m_stage;
		if (!sql.empty())
			return sql;
		if (m_next.get() != NULL)
			return m_next->NextSql(accessor);
		return paf::string();
	}

	SceInt32 m_stage;
};

/* Minimal layout for a photo/video count job whose finish updates PhotoListVisualizer counts. */
class PhotoCountJobBase : public paf::common::SlotJobItem {
public:
	SceInt64 m_reservedHeader;
	SceInt64 m_photoCount;
	SceInt64 m_videoCount;
};

/* Async thumbnail decoder job (248 bytes, runs on QUEUE_TYPE_SLOW). */
class ScePhotoThumbJob : public paf::common::SlotJobItem {
public:
	ScePhotoThumbJob(paf::intrusive_ptr<filelist::DBRecordAccessor> accessor,
			 void *heapAllocator,
			 paf::ui::Widget *targetButton,
			 paf::graph::SurfacePool *surfacePool,
			 const paf::graph::Surface::LoadOption *loadOption,
			 SceInt32 texIndex,
			 const paf::intrusive_ptr<paf::graph::Surface> &fallbackSurface,
			 PhotoThumbCache *cache)
		: paf::common::SlotJobItem("ScePhotoThumbJob", NULL),
		  m_accessor(accessor),
		  m_heapAllocator(heapAllocator),
		  m_targetButton(targetButton),
		  m_surfacePool(surfacePool),
		  m_loadOption(),
		  m_texIndex(texIndex),
		  m_aspect(0.0f, 0.0f, 0.0f, 0.0f),
		  m_fallbackSurface(fallbackSurface),
		  m_loadedSurface(),
		  m_contentId(0),
		  m_cache(cache),
		  m_result(-1)
	{
		if (loadOption != NULL) {
			m_loadOption.cancel = NULL;
			m_loadOption.cancel_userdata = NULL;
			sce_paf_memcpy(&m_loadOption, loadOption, sizeof(m_loadOption));
		}
		m_loadOption.cancel = IsCanceledCallback;
		m_loadOption.cancel_userdata = this;
	}

	virtual ~ScePhotoThumbJob() {}

	static bool IsCanceledCallback(void *userdata)
	{
		return static_cast<ScePhotoThumbJob *>(userdata)->IsCanceled();
	}

	virtual int Run()
	{
		m_contentId = m_accessor->m_id;

		PhotoThumbEntry cached;
		if (m_cache != NULL && m_cache->Get(m_contentId, cached) == 0) {
			m_loadedSurface = cached.surface;
			m_aspect = paf::math::v4(cached.aspectRatio, 1.0f, 0.0f, 0.0f);
			return 0;
		}

		paf::string sql;
		sql = "SELECT status FROM tbl_VPContent WHERE mrid=" +
		      FormatInt64Str(m_contentId);
		m_accessor->AppendQueryOnIterator(sql, NULL, m_heapAllocator);

		sql = "SELECT data,size,aspect_ratio FROM tbl_icon WHERE content_id=" +
		      FormatInt64Str(m_contentId) +
		      " AND codec_type=" + FormatInt64Str(kCodecTypeThumbnail);
		m_accessor->AppendQueryOnIterator(sql, NULL, m_heapAllocator);

		SceInt64 status = m_accessor->GetInt64("status", 0);
		const void *blobData = m_accessor->GetBlob("data", NULL);
		SceInt64 sizeCol = m_accessor->GetInt64("size", 0);
		SceInt64 blobSize = (SceUInt32)m_accessor->GetSize("data", 0);
		if (sizeCol < blobSize)
			blobSize = sizeCol;
		double aspectVal = m_accessor->GetDouble("aspect_ratio", 0.0);
		float aspectFloat = (aspectVal > 0.0) ? (float)aspectVal : 1.0f;
		m_aspect = paf::math::v4(aspectFloat, 1.0f, 0.0f, 0.0f);

		SceInt32 ret = -1;
		if (status == 1) {
			ret = kErrThumbStatusCorrupt;
		} else if (status == 7) {
			ret = kErrThumbStatusUnsupported;
		} else if (blobData == NULL) {
			ret = -2;
		} else if (blobSize > 0) {
			m_loadedSurface = paf::graph::Surface::Load(
				m_surfacePool, const_cast<void *>(blobData),
				blobSize, &m_loadOption);
			ret = m_loadOption.error;
		}

		if (m_cache != NULL && ret == 0) {
			PhotoThumbEntry entry;
			entry.surface = m_loadedSurface;
			entry.aspectRatio = aspectFloat;
			m_cache->Put(m_contentId, entry);
		}
		return ret;
	}

	virtual void Finish(int result)
	{
		m_result = result;
		paf::common::SlotJobItem::Finish(result);
		if (IsCanceled())
			return;

		if (m_loadedSurface.get() != NULL && m_loadedSurface->GetMemory() != NULL) {
			SetThumbTexture(m_loadedSurface, m_targetButton, m_texIndex, m_aspect);
			return;
		}

		if (m_targetButton == NULL ||
		    !m_targetButton->IsInherit(paf::ui::ImageButton::TypeName()))
			return;

		if (m_fallbackSurface.get() == NULL || m_fallbackSurface->GetMemory() == NULL)
			return;

		paf::graph::PlaneObj *plane = GetPlaneDrawObj(m_targetButton, 3);
		if (plane != NULL) {
			plane->SetScaleMode(paf::graph::PlaneObj::SCALE_SURFACE,
					    paf::graph::PlaneObj::SCALE_SURFACE);
			plane->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f));
		}
		paf::graph::PlaneObj *bgPlane = GetPlaneDrawObj(m_targetButton, 2);
		if (bgPlane != NULL)
			bgPlane->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));

		if (m_texIndex >= 0)
			m_targetButton->SetTexture(m_fallbackSurface, m_texIndex, 0);
		else
			m_targetButton->SetTexture(m_fallbackSurface);
	}

	paf::intrusive_ptr<filelist::DBRecordAccessor> m_accessor;
	void *m_heapAllocator;
	paf::ui::Widget *m_targetButton;
	paf::graph::SurfacePool *m_surfacePool;
	paf::graph::Surface::LoadOption m_loadOption;
	SceInt32 m_texIndex;
	paf::math::v4 m_aspect;
	paf::intrusive_ptr<paf::graph::Surface> m_fallbackSurface;
	paf::intrusive_ptr<paf::graph::Surface> m_loadedSurface;
	SceInt64 m_contentId;
	PhotoThumbCache *m_cache;
	SceInt32 m_result;
};

static inline __attribute__((always_inline))
paf::string GetFallbackStringUtf8(paf::Plugin *plugin, const paf::IDParam &msgId)
{
	if (msgId.GetIDHash() == 0)
		return paf::string("-");
	const wchar_t *wide = plugin->GetString(msgId);
	paf::wstring wideStr(wide != NULL ? wide : L"");
	paf::string utf8;
	paf::common::Utf16ToUtf8(wideStr, &utf8);
	return utf8;
}

} /* anonymous namespace */

__attribute__((noinline))
PhotoThumbEntry::PhotoThumbEntry()
	: surface(),
	  aspectRatio(1.0f)
{
}

PhotoThumbCache::PhotoThumbCache(SceUInt32 maxEntries)
	: m_maxEntries(maxEntries),
	  m_entries(),
	  m_lruOrder(),
	  m_mutex("ScePhotoThumbCache", 0)
{
}

PhotoThumbCache::~PhotoThumbCache()
{
}

SceInt32 PhotoThumbCache::Get(SceInt64 key, PhotoThumbEntry &outEntry)
{
	m_mutex.Lock();
	paf::map<SceInt64, CacheRecord>::iterator it = m_entries.find(key);
	if (it == m_entries.end()) {
		m_mutex.Unlock();
		return -1;
	}

	outEntry.surface = it->second.entry.surface;
	outEntry.aspectRatio = it->second.entry.aspectRatio;

	if (m_lruOrder.begin() != m_lruOrder.end()) {
		paf::list<SceInt64>::iterator last = m_lruOrder.end();
		--last;
		if (it->second.lruIter != last) {
			m_lruOrder.erase(it->second.lruIter);
			m_lruOrder.push_back(key);
			paf::list<SceInt64>::iterator newLast = m_lruOrder.end();
			--newLast;
			it->second.lruIter = newLast;
		}
	}

	m_mutex.Unlock();
	return 0;
}

void PhotoThumbCache::Erase(SceInt64 key)
{
	m_mutex.Lock();
	paf::map<SceInt64, CacheRecord>::iterator it = m_entries.find(key);
	if (it != m_entries.end()) {
		m_lruOrder.erase(it->second.lruIter);
		m_entries.erase(it);
	}
	m_mutex.Unlock();
}

void PhotoThumbCache::Put(SceInt64 key, const PhotoThumbEntry &entry)
{
	m_mutex.Lock();
	if (m_maxEntries != 0 && m_entries.size() >= m_maxEntries &&
	    m_lruOrder.begin() != m_lruOrder.end()) {
		SceInt64 evictKey = m_lruOrder.front();
		Erase(evictKey);
	}

	paf::map<SceInt64, CacheRecord>::iterator it = m_entries.find(key);
	if (it == m_entries.end()) {
		m_lruOrder.push_back(key);
		paf::list<SceInt64>::iterator last = m_lruOrder.end();
		--last;
		CacheRecord &rec = m_entries[key];
		rec.entry.surface = entry.surface;
		rec.entry.aspectRatio = entry.aspectRatio;
		rec.lruKey = key;
		rec.lruIter = last;
	}
	m_mutex.Unlock();
}

void SetThumbTexture(paf::intrusive_ptr<paf::graph::Surface> surface,
		     paf::ui::Widget *button,
		     SceInt32 texIndex,
		     const paf::math::v4 &aspect)
{
	float w = aspect.extract_x();
	float h = aspect.extract_y();
	if (w == 0.0f || h == 0.0f) {
		w = (float)surface->GetWidth();
		h = (float)surface->GetHeight();
	}

	paf::graph::PlaneObj *plane = GetPlaneDrawObj(button, texIndex);
	if (plane != NULL) {
		paf::math::v4 texRegion;
		if (h < w) {
			float ratio = h / w;
			texRegion = paf::math::v4(((w - h) * 0.5f) / w, 0.0f, ratio, 1.0f);
		} else {
			float ratio = w / h;
			texRegion = paf::math::v4(0.0f, ((h - w) * 0.5f) / h, 1.0f, ratio);
		}
		plane->SetTexRegion(texRegion);
		plane->SetScaleMode(paf::graph::PlaneObj::SCALE_SIZE,
				    paf::graph::PlaneObj::SCALE_SIZE);
		plane->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f));
	}

	paf::graph::PlaneObj *bgPlane = GetPlaneDrawObj(button, 2);
	if (bgPlane != NULL)
		bgPlane->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));

	if (texIndex >= 0)
		button->SetTexture(surface, texIndex, 0);
	else
		button->SetTexture(surface);
}

/* ==================== PhotoItemVisualizer ==================== */

bool PhotoItemVisualizer::IsInherit(const char *type) const
{
	if (type == kPhotoItemVisualizerTypeName)
		return true;
	return filelist::DBVisualizer::IsInherit(type);
}

const char *PhotoItemVisualizer::GetTypeName() const
{
	return kPhotoItemVisualizerTypeName;
}

const char *PhotoItemVisualizer::TypeName()
{
	return kPhotoItemVisualizerTypeName;
}

PhotoItemVisualizer::PhotoItemVisualizer(
	paf::ui::Widget *parent,
	paf::Plugin *plugin,
	const paf::IDParam &templateId,
	const paf::IDParam &itemId,
	paf::intrusive_ptr<filelist::DBRecordAccessor> accessor,
	SceInt32 queryType,
	SceInt32 hidePanoramaFlag,
	PhotoThumbCache *thumbCache)
	: filelist::DBVisualizer(parent, plugin, paf::IDParam(""), paf::IDParam(""), accessor),
	  m_queryType(queryType),
	  m_hidePanoramaFlag(hidePanoramaFlag),
	  m_thumbSize(0.0f, 0.0f),
	  m_checkCallback(NULL),
	  m_checkCallbackArg(NULL),
	  m_thumbCache(thumbCache),
	  m_thumbAppliedFromCache(false),
	  m_thumbState(0)
{
	CreateOrPopCacheItem((SceUInt32)(uintptr_t)kPhotoItemVisualizerTypeName,
			     parent, templateId, itemId);

	paf::ui::ListItem *item = GetListItem();
	if (item != NULL) {
		paf::ui::Widget *button = item->FindChild(
			paf::IDParam("filelist_widget_photo_item_button"), 2);
		if (button != NULL && button->IsInherit(paf::ui::ImageButton::TypeName())) {
			paf::ui::FocusShape shape;
			shape.m_shape = 2;
			ScePafWidget_13B246E0(button, &shape);

			paf::graph::PlaneObj *thumbPlane = GetPlaneDrawObj(button, 3);
			if (thumbPlane != NULL)
				thumbPlane->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			paf::graph::PlaneObj *bgPlane = GetPlaneDrawObj(button, 2);
			if (bgPlane != NULL)
				bgPlane->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f));

			paf::intrusive_ptr<paf::graph::Surface> nullSurf;
			button->SetTexture(nullSurf, 3, 0);

			paf::ui::Widget *icon = button->FindChild(
				paf::IDParam("filelist_widget_photo_item_icon"), 2);
			if (icon != NULL && icon->IsInherit(paf::ui::Plane::TypeName())) {
				paf::graph::PlaneObj *iconPlane = GetPlaneDrawObj(icon, 0);
				if (iconPlane != NULL)
					iconPlane->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));

				paf::ui::Widget *text = icon->FindChild(
					paf::IDParam("filelist_widget_photo_item_text"), 2);
				if (text != NULL && text->IsInherit(paf::ui::Text::TypeName())) {
					text->SetString(paf::wstring());
					text->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f),
						       NULL, paf::ui::Widget::ANIM_COLOR,
						       0, 0.0f, NULL, NULL);
					paf::graph::TextObj *textObj = GetTextDrawObj(text, 0);
					if (textObj != NULL)
						textObj->SetColor(
							paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
				}
			}

			paf::ui::Widget *pano = button->FindChild(
				paf::IDParam("filelist_widget_photo_item_panorama_icon"), 2);
			if (pano != NULL && pano->IsInherit(paf::ui::Plane::TypeName())) {
				paf::graph::PlaneObj *panoPlane = GetPlaneDrawObj(pano, 0);
				if (panoPlane != NULL)
					panoPlane->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			}
		}

		m_thumbSize = paf::math::v2(kPhotoItemThumbSize.extract_x(),
					    kPhotoItemThumbSize.extract_y());
		HideCheckBox(0.0f);
	}
}

void PhotoItemVisualizer::Start()
{
	paf::ui::filelist::Visualizer::Start();
}

void PhotoItemVisualizer::Stop()
{
	m_accessorJobSlots.CancelAll();
	paf::intrusive_ptr<paf::graph::Surface> nullSurf;
	SetImageSurface(paf::IDParam("filelist_widget_photo_item_button"), nullSurf, 3);
	PushCacheItem((SceUInt32)(uintptr_t)kPhotoItemVisualizerTypeName);
	filelist::DBVisualizer::Stop();
}

void PhotoItemVisualizer::RequestUpdateEx(
	const paf::string &columns,
	const paf::common::SharedPtr<filelist::DBSubQueryProvider> &subQuery)
{
	paf::string queryCols;
	paf::common::SharedPtr<filelist::DBSubQueryProvider> provider = subQuery;

	if (m_queryType == PHOTO_QUERY_ALBUM_ITEMS) {
		queryCols = "";
		provider = paf::common::SharedPtr<filelist::DBSubQueryProvider>(
			new PhotoItemSubQueryProvider(subQuery));
	} else {
		queryCols = "content_type,genre_type,duration";
	}

	if (!columns.empty()) {
		if (!queryCols.empty())
			queryCols.append(",");
		queryCols.append(columns);
	}

	filelist::DBVisualizer::RequestUpdateEx(queryCols, provider);
}

void PhotoItemVisualizer::OnAccessorUpdated()
{
	OnPreStartThumb();
	StartThumbJob();
	filelist::DBVisualizer::OnAccessorUpdated();
}

void PhotoItemVisualizer::OnPreStartThumb()
{
}

void PhotoItemVisualizer::StartThumbJob()
{
	if (m_thumbSize.extract_x() == 0.0f && m_thumbSize.extract_y() == 0.0f)
		return;
	if (m_listItem == NULL || m_thumbAppliedFromCache)
		return;

	paf::graph::Surface::LoadOption loadOpt;
	loadOpt.decode_heap = static_cast<paf::memory::HeapAllocator *>(m_heap);
	loadOpt.data_load_heap = static_cast<paf::memory::HeapAllocator *>(m_heap);
	loadOpt.resize_type = static_cast<paf::image::ImageResizeType>(2);

	paf::ui::Widget *button = m_listItem->FindChild(
		paf::IDParam("filelist_widget_photo_item_button"), 2);

	paf::intrusive_ptr<paf::graph::Surface> nullFallback;
	paf::common::SharedPtr<paf::job::JobItem> job(
		new ScePhotoThumbJob(m_recordAccessor, m_heap, button, m_surfacePool,
				     &loadOpt, 3, nullFallback, m_thumbCache));
	paf::job::JobQueue *queue = paf::ui::filelist::Manager::GetJobQueue(
		paf::ui::filelist::Manager::QUEUE_TYPE_SLOW);
	m_accessorJobSlots.Enqueue(1, queue, job);
}

void PhotoItemVisualizer::TryApplyCachedThumb()
{
	m_thumbAppliedFromCache = false;
	if (m_listItem == NULL || m_recordAccessor.get() == NULL || m_thumbCache == NULL)
		return;

	PhotoThumbEntry cached;
	if (m_thumbCache->Get(m_recordAccessor->m_id, cached) == 0) {
		paf::ui::Widget *button = m_listItem->FindChild(
			paf::IDParam("filelist_widget_photo_item_button"), 2);
		paf::math::v4 aspect(cached.aspectRatio, 1.0f, 0.0f, 0.0f);
		SetThumbTexture(cached.surface, button, 3, aspect);
		m_thumbAppliedFromCache = true;
		m_thumbState = 3;
	}
}

void PhotoItemVisualizer::OnCheckChanged(bool checked)
{
	if (m_checkCallback != NULL)
		m_checkCallback(this, checked, m_checkCallbackArg);
}

void PhotoItemVisualizer::LayoutCheckBox(paf::ui::Widget *checkBox)
{
	if (checkBox != NULL)
		checkBox->SetUpdateParam(0);
}

void PhotoItemVisualizer::ShowDurationOverlay(paf::ui::Widget *button, SceInt64 durationMs)
{
	if (button == NULL)
		return;

	paf::ui::Widget *icon = button->FindChild(
		paf::IDParam("filelist_widget_photo_item_icon"), 2);
	if (icon == NULL || !icon->IsInherit(paf::ui::Plane::TypeName()))
		return;

	paf::graph::PlaneObj *iconPlane = GetPlaneDrawObj(icon, 0);
	if (iconPlane != NULL)
		iconPlane->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f));

	paf::ui::Widget *text = icon->FindChild(
		paf::IDParam("filelist_widget_photo_item_text"), 2);
	if (text == NULL || !text->IsInherit(paf::ui::Text::TypeName()))
		return;

	SceInt32 totalSeconds = (SceInt32)(durationMs / 1000);
	char buf[6];
	sce_paf_memset(buf, 0, sizeof(buf));
	sce_paf_snprintf(buf, sizeof(buf), "%02d:%02d",
			 (totalSeconds / 60) % 60, totalSeconds % 60);
	buf[5] = '\0';

	paf::string utf8(buf);
	paf::wstring wide;
	paf::common::Utf8ToUtf16(utf8, &wide, 0);
	text->SetString(wide, 0);

	paf::math::v4 white(1.0f, 1.0f, 1.0f, 1.0f);
	text->SetColor(white, NULL, paf::ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
	paf::graph::TextObj *textObj = GetTextDrawObj(text, 0);
	if (textObj != NULL)
		textObj->SetColor(white);
}

void PhotoItemVisualizer::ShowPanoramaOverlay(paf::ui::Widget *button)
{
	if (button == NULL)
		return;

	if (button->FindChild(paf::IDParam("filelist_widget_photo_item_panorama_icon"), 2) == NULL ||
	    !button->FindChild(paf::IDParam("filelist_widget_photo_item_panorama_icon"), 2)
		     ->IsInherit(paf::ui::Plane::TypeName()))
		return;

	paf::ui::Widget *pano =
		button->FindChild(paf::IDParam("filelist_widget_photo_item_panorama_icon"), 2);
	if (pano != NULL && pano->GetDrawObj(0) != NULL &&
	    pano->GetDrawObj(0)->IsInherit(paf::graph::PlaneObj::DrawObjType())) {
		paf::graph::PlaneObj *panoPlane =
			static_cast<paf::graph::PlaneObj *>(pano->GetDrawObj(0));
		if (panoPlane != NULL)
			panoPlane->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f));
	}
}

void PhotoItemVisualizer::OnAccessorJobRemoved(
	uint32_t slotIndex,
	paf::common::SharedPtr<paf::job::JobItem> job)
{
	if (slotIndex != 1) {
		filelist::DBVisualizer::OnAccessorJobRemoved(slotIndex, job);
		return;
	}

	ScePhotoThumbJob *thumbJob = static_cast<ScePhotoThumbJob *>(job.get());
	m_thumbState = 3;
	if (thumbJob->m_result == 0) {
		SceInt64 contentType = m_recordAccessor->GetInt64("content_type", 0);
		SceInt64 genreType = m_recordAccessor->GetInt64("genre_type", 0);
		if (contentType == 5) {
			SceInt64 durationMs = m_recordAccessor->GetInt64("duration", 0);
			ShowDurationOverlay(thumbJob->m_targetButton, durationMs);
		}
		if (m_hidePanoramaFlag == 0 && genreType == 5)
			ShowPanoramaOverlay(thumbJob->m_targetButton);
	} else if (thumbJob->m_result < 0) {
		paf::intrusive_ptr<paf::graph::Surface> fallback;
		if (thumbJob->m_result == -2 ||
		    thumbJob->m_result == kErrThumbUnsupportedFormat ||
		    thumbJob->m_result == kErrThumbStatusUnsupported) {
			fallback = m_plugin->GetTexture(kTexturePhotoUnknown);
			m_thumbState = 1;
		} else {
			fallback = m_plugin->GetTexture(kTexturePhotoBroken);
			m_thumbState = 2;
		}
		ApplyFallbackButtonTexture(thumbJob->m_targetButton, fallback);
	}
}

PhotoItemVisualizerParam::PhotoItemVisualizerParam(
	paf::Plugin *pluginArg,
	SceInt32 queryTypeArg,
	SceInt32 hidePanoramaFlagArg,
	const paf::string &extraColsArg,
	filelist::DBVisualizer::UpdatedCallback recordCb,
	void *recordCbArg,
	CheckChangedCallback checkCb,
	void *checkCbArg)
	: plugin(pluginArg),
	  templateId("filelist_template_photo_item"),
	  itemId("filelist_widget_photo_item"),
	  cellSize(kPhotoItemCellSize),
	  queryType(queryTypeArg),
	  hidePanoramaFlag(hidePanoramaFlagArg),
	  extraColumns(extraColsArg),
	  recordCallback(recordCb),
	  recordCallbackArg(recordCbArg),
	  checkCallback(checkCb),
	  checkCallbackArg(checkCbArg),
	  thumbCache(NULL)
{
}

PhotoItemVisualizerFactory::PhotoItemVisualizerFactory(const PhotoItemVisualizerParam &param)
	: m_param(param)
{
}

paf::intrusive_ptr<paf::ui::filelist::Visualizer> PhotoItemVisualizerFactory::CreateVisualizer(
	paf::ui::Widget *parent,
	paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
{
	paf::intrusive_ptr<PhotoItemVisualizer> vis(
		new PhotoItemVisualizer(parent, m_param.plugin, m_param.templateId,
					m_param.itemId, accessor, m_param.queryType,
					m_param.hidePanoramaFlag, m_param.thumbCache));
	if (vis.get() != NULL) {
		vis->SetUpdatedCallback(m_param.recordCallback, m_param.recordCallbackArg);
		vis->m_checkCallback = m_param.checkCallback;
		vis->m_checkCallbackArg = m_param.checkCallbackArg;
		vis->RequestUpdateEx(m_param.extraColumns,
				     paf::common::SharedPtr<filelist::DBSubQueryProvider>());
	}
	return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(vis.get());
}

paf::math::v4 PhotoItemVisualizerFactory::GetVisualSize()
{
	return m_param.cellSize;
}

/* ==================== PhotoListVisualizer ==================== */

bool PhotoListVisualizer::IsInherit(const char *type) const
{
	if (type == kPhotoListVisualizerTypeName)
		return true;
	return filelist::DBVisualizer::IsInherit(type);
}

const char *PhotoListVisualizer::GetTypeName() const
{
	return kPhotoListVisualizerTypeName;
}

const char *PhotoListVisualizer::TypeName()
{
	return kPhotoListVisualizerTypeName;
}

PhotoListVisualizer::PhotoListVisualizer(
	paf::ui::Widget *parent,
	paf::Plugin *plugin,
	const paf::IDParam &templateId,
	const paf::IDParam &itemId,
	paf::intrusive_ptr<filelist::DBRecordAccessor> accessor,
	SceInt32 queryType,
	PhotoThumbCache *thumbCache,
	const paf::IDParam &fallbackMsgId)
	: filelist::DBVisualizer(parent, plugin, paf::IDParam(""), paf::IDParam(""), accessor),
	  m_queryType(queryType),
	  m_thumbSize(kPhotoListThumbSize.extract_x(), kPhotoListThumbSize.extract_y()),
	  m_updateCallback(NULL),
	  m_updateCallbackArg(NULL),
	  m_checkCallback(NULL),
	  m_checkCallbackArg(NULL),
	  m_photoCount(-1),
	  m_videoCount(-1),
	  m_thumbCache(thumbCache),
	  m_thumbAppliedFromCache(false),
	  m_fallbackMsgId(fallbackMsgId)
{
	CreateOrPopCacheItem((SceUInt32)(uintptr_t)kPhotoListVisualizerTypeName,
			     parent, templateId, itemId);

	paf::ui::ListItem *item = GetListItem();
	if (item != NULL) {
		paf::ui::Widget *button = item->FindChild(
			paf::IDParam("filelist_widget_photo_list_button"), 0);
		paf::ui::FocusShape shape;
		shape.m_shape = 3;
		ScePafWidget_13B246E0(button, &shape);

		if (button != NULL && button->IsInherit(paf::ui::ImageButton::TypeName())) {
			paf::graph::DrawObj *thumbObj = button->GetDrawObj(3);
			if (thumbObj != NULL) {
				thumbObj->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
				m_thumbSize = paf::math::v2(thumbObj->m_size.extract_x(),
							    thumbObj->m_size.extract_y());
			}
			paf::graph::PlaneObj *bgPlane = GetPlaneDrawObj(button, 2);
			if (bgPlane != NULL)
				bgPlane->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f));

			paf::intrusive_ptr<paf::graph::Surface> nullSurf;
			button->SetTexture(nullSurf, 3, 0);
		}
		HideCheckBox(0.0f);
	}
}

void PhotoListVisualizer::SetUpdateCallback(UpdateCallback cb, void *userdata)
{
	m_updateCallback = cb;
	m_updateCallbackArg = userdata;
}

void PhotoListVisualizer::SetCheckChangedCallback(CheckChangedCallback cb, void *userdata)
{
	m_checkCallback = cb;
	m_checkCallbackArg = userdata;
}

void PhotoListVisualizer::OnPreStartThumb()
{
}

void PhotoListVisualizer::OnRecordUpdated()
{
	UpdateLabel();
	if (m_updateCallback != NULL)
		m_updateCallback(this, m_updateCallbackArg);
}

void PhotoListVisualizer::Stop()
{
	m_accessorJobSlots.CancelAll();
	PushCacheItem((SceUInt32)(uintptr_t)kPhotoListVisualizerTypeName);
	filelist::DBVisualizer::Stop();
}

void PhotoListVisualizer::RequestUpdateEx(
	const paf::string &columns,
	const paf::common::SharedPtr<filelist::DBSubQueryProvider> &subQuery)
{
	paf::string queryCols;
	paf::common::SharedPtr<filelist::DBSubQueryProvider> provider = subQuery;

	switch (m_queryType) {
	case PHOTO_QUERY_SCREENSHOT_GROUPS:
		queryCols = "appli_title,appli_title_for_sort";
		break;
	case PHOTO_QUERY_ALBUMS:
		queryCols = "title,type";
		provider = paf::common::SharedPtr<filelist::DBSubQueryProvider>(
			new PhotoPlaylistSubQueryProvider(subQuery));
		break;
	case PHOTO_QUERY_YEARS:
	case PHOTO_QUERY_MONTHS:
		queryCols = "created_time,created_local_time_month";
		break;
	default:
		break;
	}

	if (!columns.empty()) {
		if (!queryCols.empty())
			queryCols.append(",");
		queryCols.append(columns);
	}

	filelist::DBVisualizer::RequestUpdateEx(queryCols, provider);
}

void PhotoListVisualizer::OnAccessorUpdated()
{
	UpdateLabel();
	StartThumbJob();
	OnPreStartThumb();
	filelist::DBVisualizer::OnAccessorUpdated();
}

void PhotoListVisualizer::OnAccessorJobRemoved(
	uint32_t slotIndex,
	paf::common::SharedPtr<paf::job::JobItem> job)
{
	filelist::DBVisualizer::OnAccessorJobRemoved(slotIndex, job);
	if (slotIndex == 1) {
		PhotoCountJobBase *countJob = static_cast<PhotoCountJobBase *>(job.get());
		m_photoCount = countJob->m_photoCount;
		m_videoCount = countJob->m_videoCount;
		OnRecordUpdated();
	} else if (slotIndex == 2) {
		ScePhotoThumbJob *thumbJob = static_cast<ScePhotoThumbJob *>(job.get());
		if (thumbJob->m_result < 0) {
			paf::intrusive_ptr<paf::graph::Surface> fallback;
			if (thumbJob->m_result == -2 ||
			    thumbJob->m_result == kErrThumbUnsupportedFormat ||
			    thumbJob->m_result == kErrThumbStatusUnsupported) {
				fallback = m_plugin->GetTexture(kTexturePhotoUnknown);
			} else {
				fallback = m_plugin->GetTexture(kTexturePhotoBroken);
			}
			ApplyFallbackButtonTexture(thumbJob->m_targetButton, fallback);
		}
	}
}

void PhotoListVisualizer::UpdateLabel()
{
	paf::ui::ListItem *item = GetListItem();
	paf::ui::Widget *button = item->FindChild(
		paf::IDParam("filelist_widget_photo_list_button"), 0);
	if (button == NULL)
		return;

	paf::string title;
	paf::string subTitle;
	paf::string fallbackText;

	switch (m_queryType) {
	case PHOTO_QUERY_SCREENSHOT_GROUPS: {
		fallbackText = GetFallbackStringUtf8(m_plugin, paf::IDParam("msg_other"));
		if ((SceUInt32)m_recordAccessor->GetSize("appli_title", 0) <= 0x80u) {
			const char *appliTitle = m_recordAccessor->GetString("appli_title", NULL);
			if (appliTitle != NULL)
				title = appliTitle;
		}
		break;
	}
	case PHOTO_QUERY_ALBUMS: {
		fallbackText = GetFallbackStringUtf8(m_plugin, paf::IDParam("-"));
		if ((SceUInt32)m_recordAccessor->GetSize("title", 0) <= 0x100u) {
			const char *albumTitle = m_recordAccessor->GetString("title", NULL);
			if (albumTitle != NULL)
				title = albumTitle;
		}
		break;
	}
	case PHOTO_QUERY_YEARS: {
		fallbackText = GetFallbackStringUtf8(m_plugin, m_fallbackMsgId);
		const char *createdStr = m_recordAccessor->GetString("created_time", NULL);
		if (createdStr != NULL)
			title = createdStr;

		char isoBuf[24];
		sce_paf_memset(isoBuf, 0, sizeof(isoBuf));
		size_t len = sce_paf_strlen(title.c_str());
		paf::datetime::DateTime utcDt(0, 0, 0, 0, 0, 0, 0);
		if (len == 16) {
			sce_paf_snprintf(isoBuf, 22, "%s:00Z", title.c_str());
			utcDt = paf::datetime::DateTime::ParseRFC3339(isoBuf);
		} else if (len == 19) {
			sce_paf_snprintf(isoBuf, 22, "%sZ", title.c_str());
			utcDt = paf::datetime::DateTime::ParseRFC3339(isoBuf);
		}

		paf::datetime::DateTime localDt(0, 0, 0, 0, 0, 0, 0);
		ConvertToLocalDateTime(utcDt, localDt);

		char yearBuf[64];
		sce_paf_snprintf(yearBuf, sizeof(yearBuf), "%i", localDt.m_year);
		paf::string yearUtf8(yearBuf);
		paf::wstring yearWide;
		paf::common::Utf8ToUtf16(yearUtf8, &yearWide, 0);

		const wchar_t *fmt = m_plugin->GetString(paf::IDParam("msg_yyyy_variable"));
		paf::wstring formatted = NearDialogFormat(fmt, yearWide.c_str());
		paf::common::Utf16ToUtf8(formatted, &title);
		break;
	}
	case PHOTO_QUERY_MONTHS: {
		fallbackText = GetFallbackStringUtf8(m_plugin, m_fallbackMsgId);
		const char *monthStr = m_recordAccessor->GetString("created_local_time_month", NULL);
		if (monthStr != NULL)
			title = monthStr;

		paf::rtc::Tick tick = 0;
		paf::rtc::SQLiteDateTimeFormatType fmtType = paf::rtc::DATE;
		paf::rtc::DateTime dt;
		sce_paf_memset(&dt, 0, sizeof(dt));
		paf::rtc::ParseSQLiteDateTime(&tick, &fmtType, title.c_str());
		paf::rtc::ConvertTickToDateTime(&tick, &dt, NULL);

		char yearBuf[64];
		sce_paf_snprintf(yearBuf, sizeof(yearBuf), "%i", dt.year);
		paf::string yearUtf8(yearBuf);
		paf::wstring yearWide;
		paf::common::Utf8ToUtf16(yearUtf8, &yearWide, 0);

		const char *monthMsgName = (dt.month <= 12) ? kMonthMsgIds[dt.month] : NULL;
		paf::IDParam monthMsgId;
		if (monthMsgName != NULL)
			monthMsgId = paf::IDParam(monthMsgName);
		const wchar_t *fmt = m_plugin->GetString(monthMsgId);
		paf::wstring formatted = NearDialogFormat(fmt, yearWide.c_str());
		paf::common::Utf16ToUtf8(formatted, &title);
		break;
	}
	default: {
		fallbackText = GetFallbackStringUtf8(m_plugin, m_fallbackMsgId);
		if ((SceUInt32)m_recordAccessor->GetSize("title", 0) <= 0x100u) {
			const char *rowTitle = m_recordAccessor->GetString("title", NULL);
			if (rowTitle != NULL)
				title = rowTitle;
		}
		break;
	}
	}

	if (!subTitle.empty()) {
		paf::string combined = title + "\n" + subTitle;
		SetText(paf::IDParam("filelist_widget_photo_list_button"), combined, -1);

		if (button->IsInherit(paf::ui::Button::TypeName())) {
			paf::graph::TextObj *textObj = GetTextDrawObj(button, 1);
			if (textObj != NULL) {
				paf::wstring titleWide;
				paf::wstring subWide;
				paf::common::Utf8ToUtf16(title, &titleWide, 0);
				paf::common::Utf8ToUtf16(subTitle, &subWide, 0);
				textObj->SetStyleAttribute(paf::graph::TextStyleAttribute_Point,
							   titleWide.length() + 1,
							   subWide.length(),
							   kSubtitlePointSize);
			}
		}
	} else {
		SetText(paf::IDParam("filelist_widget_photo_list_button"), title, -1);
	}
}

void PhotoListVisualizer::StartThumbJob()
{
	if (m_thumbSize.extract_x() == 0.0f && m_thumbSize.extract_y() == 0.0f)
		return;
	if (m_listItem == NULL || m_thumbAppliedFromCache)
		return;

	paf::graph::Surface::LoadOption loadOpt;
	loadOpt.decode_heap = static_cast<paf::memory::HeapAllocator *>(m_heap);
	loadOpt.data_load_heap = static_cast<paf::memory::HeapAllocator *>(m_heap);
	loadOpt.resize_type = static_cast<paf::image::ImageResizeType>(2);

	paf::ui::Widget *button = m_listItem->FindChild(
		paf::IDParam("filelist_widget_photo_list_button"), 2);

	paf::intrusive_ptr<paf::graph::Surface> nullFallback;
	paf::common::SharedPtr<paf::job::JobItem> job(
		new ScePhotoThumbJob(m_recordAccessor, m_heap, button, m_surfacePool,
				     &loadOpt, 3, nullFallback, m_thumbCache));
	paf::job::JobQueue *queue = paf::ui::filelist::Manager::GetJobQueue(
		paf::ui::filelist::Manager::QUEUE_TYPE_SLOW);
	m_accessorJobSlots.Enqueue(2, queue, job);
}

void PhotoListVisualizer::TryApplyCachedThumb()
{
	if (m_listItem == NULL || m_recordAccessor.get() == NULL || m_thumbCache == NULL)
		return;

	PhotoThumbEntry cached;
	if (m_thumbCache->Get(m_recordAccessor->m_id, cached) == 0) {
		paf::ui::Widget *button = m_listItem->FindChild(
			paf::IDParam("filelist_widget_photo_list_button"), 2);
		paf::math::v4 aspect(cached.aspectRatio, 1.0f, 0.0f, 0.0f);
		SetThumbTexture(cached.surface, button, 3, aspect);
		m_thumbAppliedFromCache = true;
	}
}

void PhotoListVisualizer::OnCheckChanged(bool checked)
{
	if (m_checkCallback != NULL)
		m_checkCallback(this, checked, m_checkCallbackArg);
}

void PhotoListVisualizer::LayoutCheckBox(paf::ui::Widget *checkBox)
{
	filelist::BasicVisualizer::LayoutCheckBox(checkBox);
	if (checkBox != NULL) {
		checkBox->SetHitBox(1,
				    paf::math::v4(170.0f, 0.0f, 0.0f, 0.0f),
				    paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		checkBox->SetUpdateParam(0);
	}
}

void PhotoListVisualizer::RefreshTextLayout()
{
	paf::ui::ListItem *item = GetListItem();
	if (item == NULL)
		return;

	paf::ui::Widget *button = item->FindChild(
		paf::IDParam("filelist_widget_photo_list_button"), 0);
	if (button == NULL)
		return;

	paf::graph::TextObj *textObj = GetTextDrawObj(button, 1);
	if (textObj != NULL)
		textObj->Update();
}

PhotoListVisualizerParam::PhotoListVisualizerParam(
	paf::Plugin *pluginArg,
	SceInt32 queryTypeArg,
	const paf::string &extraColsArg,
	filelist::DBVisualizer::UpdatedCallback recordCb,
	void *recordCbArg,
	UpdateCallback updateCb,
	void *updateCbArg)
	: plugin(pluginArg),
	  templateId("filelist_template_photo_list"),
	  itemId("filelist_widget_photo_list"),
	  cellSize(kPhotoListThumbSize),
	  queryType(queryTypeArg),
	  extraColumns(extraColsArg),
	  recordCallback(recordCb),
	  recordCallbackArg(recordCbArg),
	  updateCallback(updateCb),
	  updateCallbackArg(updateCbArg),
	  checkCallback(NULL),
	  checkCallbackArg(NULL),
	  fallbackMsgId(""),
	  thumbCache(NULL)
{
}

PhotoListVisualizerFactory::PhotoListVisualizerFactory(const PhotoListVisualizerParam &param)
	: m_param(param)
{
}

paf::intrusive_ptr<paf::ui::filelist::Visualizer> PhotoListVisualizerFactory::CreateVisualizer(
	paf::ui::Widget *parent,
	paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
{
	paf::intrusive_ptr<PhotoListVisualizer> vis(
		new PhotoListVisualizer(parent, m_param.plugin, m_param.templateId,
					m_param.itemId, accessor, m_param.queryType,
					m_param.thumbCache, m_param.fallbackMsgId));
	if (vis.get() != NULL) {
		vis->SetUpdatedCallback(m_param.recordCallback, m_param.recordCallbackArg);
		vis->SetUpdateCallback(m_param.updateCallback, m_param.updateCallbackArg);
		vis->SetCheckChangedCallback(m_param.checkCallback, m_param.checkCallbackArg);
		vis->RequestUpdateEx(m_param.extraColumns,
				     paf::common::SharedPtr<filelist::DBSubQueryProvider>());
	}
	return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(vis.get());
}

paf::math::v4 PhotoListVisualizerFactory::GetVisualSize()
{
	return m_param.cellSize;
}

} /* namespace photoimport */
