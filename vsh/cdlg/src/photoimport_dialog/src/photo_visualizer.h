/*
 * ScePhotoImportDialogPlugin: photo_visualizer.h
 * PhotoThumbCache, PhotoItemVisualizer/Factory/Param, PhotoListVisualizer/Factory/Param,
 * and shared thumbnail decoding helpers.
 */
#ifndef PHOTOIMPORT_PHOTO_VISUALIZER_H
#define PHOTOIMPORT_PHOTO_VISUALIZER_H

#include <scetypes.h>
#include <std/string>
#include <std/map>
#include <std/list>
#include <plugin.h>
#include <math/math.h>
#include <common/shared_ptr.h>
#include <common/job_slots.h>
#include <thread/thread.h>
#include <graphics/surface/surface.h>
#include <widget/core/widget.h>
#include "filelist/db_filelist.h"

namespace photoimport {

/* Cached decoded thumbnail surface paired with its aspect ratio. */
struct PhotoThumbEntry {
	PhotoThumbEntry();

	paf::intrusive_ptr<paf::graph::Surface> surface;
	float aspectRatio;
};

/* Thread-safe LRU cache mapping photo content IDs to decoded thumbnail surfaces. */
class PhotoThumbCache {
public:
	struct CacheRecord {
		CacheRecord() : entry(), lruKey(0), lruIter() {}

		PhotoThumbEntry entry;
		SceInt64 lruKey;
		paf::list<SceInt64>::iterator lruIter;
	};

	explicit PhotoThumbCache(SceUInt32 maxEntries = 0);
	virtual ~PhotoThumbCache();

	SceInt32 Get(SceInt64 key, PhotoThumbEntry &outEntry);
	void Erase(SceInt64 key);
	void Put(SceInt64 key, const PhotoThumbEntry &entry);

	SceUInt32 m_maxEntries;
	paf::map<SceInt64, CacheRecord> m_entries;
	paf::list<SceInt64> m_lruOrder;
	paf::thread::RMutex m_mutex;
};

/* Applies a thumbnail surface to a button widget with center-cropped square UVs. */
void SetThumbTexture(paf::intrusive_ptr<paf::graph::Surface> surface,
		     paf::ui::Widget *button,
		     SceInt32 texIndex,
		     const paf::math::v4 &aspect);

class PhotoItemVisualizer;
class PhotoListVisualizer;

/* Construction parameters for PhotoItemVisualizerFactory (96 bytes). */
struct PhotoItemVisualizerParam {
	typedef void (*CheckChangedCallback)(PhotoItemVisualizer *vis, bool checked, void *userdata);

	PhotoItemVisualizerParam(paf::Plugin *plugin,
				 SceInt32 queryType,
				 SceInt32 hidePanoramaFlag,
				 const paf::string &extraColumns,
				 filelist::DBVisualizer::UpdatedCallback recordCb,
				 void *recordCbArg,
				 CheckChangedCallback checkCb,
				 void *checkCbArg);

	paf::Plugin *plugin;
	paf::IDParam templateId;
	paf::IDParam itemId;
	paf::math::v4 cellSize;
	SceInt32 queryType;
	SceInt32 hidePanoramaFlag;
	paf::string extraColumns;
	filelist::DBVisualizer::UpdatedCallback recordCallback;
	void *recordCallbackArg;
	CheckChangedCallback checkCallback;
	void *checkCallbackArg;
	PhotoThumbCache *thumbCache;
};

/* Grid cell visualizer for individual photos and videos. */
class PhotoItemVisualizer : public filelist::DBVisualizer {
public:
	typedef PhotoItemVisualizerParam::CheckChangedCallback CheckChangedCallback;

	static const char *TypeName();

	PhotoItemVisualizer(paf::ui::Widget *parent,
			    paf::Plugin *plugin,
			    const paf::IDParam &templateId,
			    const paf::IDParam &itemId,
			    paf::intrusive_ptr<filelist::DBRecordAccessor> accessor,
			    SceInt32 queryType,
			    SceInt32 hidePanoramaFlag,
			    PhotoThumbCache *thumbCache);
	virtual ~PhotoItemVisualizer() {}

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void Start();
	virtual void Stop();
	virtual void OnCheckChanged(bool checked);
	virtual void LayoutCheckBox(paf::ui::Widget *checkBox);
	virtual void RequestUpdateEx(
		const paf::string &columns,
		const paf::common::SharedPtr<filelist::DBSubQueryProvider> &subQuery);
	virtual void OnAccessorUpdated();
	virtual void OnAccessorJobRemoved(uint32_t slotIndex,
					  paf::common::SharedPtr<paf::job::JobItem> job);

	virtual void OnPreStartThumb();
	virtual void StartThumbJob();
	virtual void TryApplyCachedThumb();

	void ShowDurationOverlay(paf::ui::Widget *button, SceInt64 durationMs);
	void ShowPanoramaOverlay(paf::ui::Widget *button);

	SceInt32 m_queryType;
	SceInt32 m_hidePanoramaFlag;
	paf::math::v2 m_thumbSize;
	CheckChangedCallback m_checkCallback;
	void *m_checkCallbackArg;
	PhotoThumbCache *m_thumbCache;
	bool m_thumbAppliedFromCache;
	SceInt32 m_thumbState;
};

/* Factory producing PhotoItemVisualizer cells (104 bytes). */
class PhotoItemVisualizerFactory : public filelist::DBVisualizerFactory {
public:
	explicit PhotoItemVisualizerFactory(const PhotoItemVisualizerParam &param);
	virtual ~PhotoItemVisualizerFactory() {}

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent,
		paf::intrusive_ptr<filelist::DBRecordAccessor> accessor);
	virtual paf::math::v4 GetVisualSize();

	PhotoItemVisualizerParam m_param;
};

/* Construction parameters for PhotoListVisualizerFactory (116 bytes). */
struct PhotoListVisualizerParam {
	typedef void (*UpdateCallback)(PhotoListVisualizer *vis, void *userdata);
	typedef void (*CheckChangedCallback)(PhotoListVisualizer *vis, bool checked, void *userdata);

	PhotoListVisualizerParam(paf::Plugin *plugin,
				 SceInt32 queryType,
				 const paf::string &extraColumns,
				 filelist::DBVisualizer::UpdatedCallback recordCb,
				 void *recordCbArg,
				 UpdateCallback updateCb,
				 void *updateCbArg);

	paf::Plugin *plugin;
	paf::IDParam templateId;
	paf::IDParam itemId;
	paf::math::v4 cellSize;
	SceInt32 queryType;
	paf::string extraColumns;
	filelist::DBVisualizer::UpdatedCallback recordCallback;
	void *recordCallbackArg;
	UpdateCallback updateCallback;
	void *updateCallbackArg;
	CheckChangedCallback checkCallback;
	void *checkCallbackArg;
	paf::IDParam fallbackMsgId;
	PhotoThumbCache *thumbCache;
};

/* List-row visualizer for photo categories (years, months, screenshots, albums). */
class PhotoListVisualizer : public filelist::DBVisualizer {
public:
	typedef PhotoListVisualizerParam::UpdateCallback UpdateCallback;
	typedef PhotoListVisualizerParam::CheckChangedCallback CheckChangedCallback;

	static const char *TypeName();

	PhotoListVisualizer(paf::ui::Widget *parent,
			    paf::Plugin *plugin,
			    const paf::IDParam &templateId,
			    const paf::IDParam &itemId,
			    paf::intrusive_ptr<filelist::DBRecordAccessor> accessor,
			    SceInt32 queryType,
			    PhotoThumbCache *thumbCache,
			    const paf::IDParam &fallbackMsgId);
	virtual ~PhotoListVisualizer() {}

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void Stop();
	virtual void OnCheckChanged(bool checked);
	virtual void LayoutCheckBox(paf::ui::Widget *checkBox);
	virtual void RequestUpdateEx(
		const paf::string &columns,
		const paf::common::SharedPtr<filelist::DBSubQueryProvider> &subQuery);
	virtual void OnAccessorUpdated();
	virtual void OnAccessorJobRemoved(uint32_t slotIndex,
					  paf::common::SharedPtr<paf::job::JobItem> job);

	virtual void OnPreStartThumb();
	virtual void OnRecordUpdated();
	virtual void UpdateLabel();
	virtual void StartThumbJob();
	virtual void TryApplyCachedThumb();
	virtual void RefreshTextLayout();

	void SetUpdateCallback(UpdateCallback cb, void *userdata);
	void SetCheckChangedCallback(CheckChangedCallback cb, void *userdata);

	SceInt32 m_queryType;
	paf::math::v2 m_thumbSize;
	UpdateCallback m_updateCallback;
	void *m_updateCallbackArg;
	CheckChangedCallback m_checkCallback;
	void *m_checkCallbackArg;
	SceInt64 m_photoCount;
	SceInt64 m_videoCount;
	PhotoThumbCache *m_thumbCache;
	bool m_thumbAppliedFromCache;
	paf::IDParam m_fallbackMsgId;
};

/* Factory producing PhotoListVisualizer rows (124 bytes). */
class PhotoListVisualizerFactory : public filelist::DBVisualizerFactory {
public:
	explicit PhotoListVisualizerFactory(const PhotoListVisualizerParam &param);
	virtual ~PhotoListVisualizerFactory() {}

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent,
		paf::intrusive_ptr<filelist::DBRecordAccessor> accessor);
	virtual paf::math::v4 GetVisualSize();

	PhotoListVisualizerParam m_param;
};

} /* namespace photoimport */

#endif /* PHOTOIMPORT_PHOTO_VISUALIZER_H */
