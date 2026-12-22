/*
 * SceSaveDataDialogPlugin: FileList framework headers (BasicSegmentSource,
 * BasicVisualizer, NullVisualizerFactory, NullCellSource).
 */
#ifndef SAVEDATA_FILELIST_VIEW_H
#define SAVEDATA_FILELIST_VIEW_H

#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <std/memory>
#include <plugin.h>
#include <math/math.h>
#include <common/ref_obj.h>
#include <common/shared_ptr.h>
#include <common/job_slots.h>
#include <graphics/surface/surface.h>
#include <widget/core/widget.h>
#include <widget/core/layouter.h>
#include <widget/core/animlistener.h>
#include <widget/core/event.h>
#include <widget/core/environment.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_file_list.h>
#include <widget/w_check_box.h>
#include <timer/timer.h>
#include <system/system.h>

namespace filelist {

/*
 * BasicSegmentSource: FileList SegmentSource that queues insert/remove operations
 * and applies them during FileList::Update.
 */
class BasicSegmentSource : public paf::ui::filelist::SegmentSource {
public:
	struct SegmentEntry {
		SceInt64 segmentId;
		paf::intrusive_ptr<paf::ui::filelist::CellSource> cellSource;
	};

	struct PendingOp {
		PendingOp();
		PendingOp(int segIndex, const paf::common::SharedPtr<SegmentEntry> &segEntry,
			const paf::ui::filelist::SegmentListAccessor::OptionParam &opt);

		int opType;
		int index;
		paf::common::SharedPtr<SegmentEntry> entry;
		paf::ui::filelist::SegmentListAccessor::OptionParam option;
	};

	static const char *TypeName();

#ifdef FILELIST_NOINLINE_SEGMENT_CTOR
	__attribute__((noinline)) BasicSegmentSource() {}
#else
	inline __attribute__((always_inline)) BasicSegmentSource() {}
#endif
	virtual ~BasicSegmentSource();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual bool IsDirty();
	virtual void Update(paf::ui::filelist::SegmentListAccessor &accessor);
	virtual int64_t GetID(int32_t index);
	virtual paf::intrusive_ptr<paf::ui::filelist::CellSource> GetCellSource(
		int32_t index, int64_t id);

	void InsertSegment(int index,
		const paf::intrusive_ptr<paf::ui::filelist::CellSource> &cellSource,
		const paf::ui::filelist::SegmentListAccessor::OptionParam &option);
	void RemoveSegment(int index);
	paf::intrusive_ptr<paf::ui::filelist::CellSource> GetSegmentCellSource(int index);

	paf::vector<paf::common::SharedPtr<SegmentEntry> > m_segments;
	paf::vector<PendingOp> m_pendingOps;
};

/* Parameters for BasicVisualizer::SetCheckBoxState */
struct CheckBoxStateParam {
#ifdef PHOTOIMPORT_NOINLINE_CHECKBOX_PARAM
	__attribute__((noinline))
	CheckBoxStateParam(const paf::IDParam &id = paf::IDParam(),
			   bool anim = false,
			   bool res = false,
			   paf::ui::Widget *parent = NULL)
		: templateId(id), animate(anim), reserved(res), parentWidget(parent)
	{
	}
#ifdef VIDEOIMPORT_NOINLINE_CHECKBOX_PARAM_WIDGET
	__attribute__((noinline))
	explicit CheckBoxStateParam(paf::ui::Widget *parent)
		: templateId(), animate(false), reserved(false), parentWidget(parent)
	{
	}
#endif
#else
	CheckBoxStateParam()
		: templateId(), animate(false), reserved(false), parentWidget(NULL)
	{
	}
#endif

	paf::IDParam templateId;
	bool animate;
	bool reserved;
	paf::ui::Widget *parentWidget;
};

/*
 * BasicVisualizer: FileList Visualizer base managing a ListItem template,
 * shadow/checkbox overlays, async image loading, text helpers, and event forwarding.
 */
class BasicVisualizer : public paf::ui::filelist::Visualizer {
public:
	static const char *TypeName();

	BasicVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
		const paf::IDParam &templateId, const paf::IDParam &itemId);
	explicit BasicVisualizer(paf::Plugin *plugin);
	virtual ~BasicVisualizer() {}

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void Stop();
	virtual paf::ui::ListItem *GetListItem();

	virtual void OnCheckChanged(bool checked);
	virtual void LayoutCheckBox(paf::ui::Widget *checkBox);
	virtual void SetIconTexture(paf::ui::Widget *widget,
		const paf::intrusive_ptr<paf::graph::Surface> &surf,
		int texIndex);
	virtual void OnFocusIn(int eventId, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnFocusOut(int eventId, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnDecide(int eventId, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnKeyEvent(int eventId, paf::ui::Handler *handler, paf::ui::Event *event);

	paf::ui::ListItem *CreateListItemWidget(paf::ui::Widget *parent,
		const paf::IDParam &templateId, const paf::IDParam &itemId);
	void AttachListItemEvents(paf::ui::ListItem *item);
	void SetText(const paf::IDParam &childId, const paf::wstring &text, SceInt32 objIndex);
	void SetText(const paf::IDParam &childId, const paf::string &utf8Text, SceInt32 objIndex);
	void SetImageFromPathEx(const paf::IDParam &childId, const paf::string &path,
		SceUInt32 openFlags, paf::graph::SurfacePool *pool,
		const paf::graph::Surface::LoadOption *option, SceInt32 texIndex,
		const paf::intrusive_ptr<paf::graph::Surface> &fallback,
		const void *buf, SceSize bufSize);
	void SetImageFromPath(const paf::IDParam &childId, const paf::string &path,
		paf::graph::SurfacePool *pool,
		const paf::graph::Surface::LoadOption *option, SceInt32 texIndex,
		const paf::intrusive_ptr<paf::graph::Surface> &fallback,
		const void *buf, SceSize bufSize);
	void SetImageSurface(const paf::IDParam &childId,
		const paf::intrusive_ptr<paf::graph::Surface> &surf, SceInt32 texIndex);
	void AddChildEventCallback(const paf::IDParam &childId, SceInt32 eventId,
		paf::ui::HandlerCB cb, void *userData);
#ifdef FILELIST_WITH_DELETE_CHILD_EVENT_CALLBACK
	void DeleteChildEventCallback(const paf::IDParam &childId, SceInt32 eventId,
		paf::ui::HandlerCB cb, void *userData);
#endif
	void SetShadowVisible(bool visible);
	void SetCheckBoxState(int checkState, const CheckBoxStateParam &param);
#ifdef BASIC_VISUALIZER_HAS_CHECKBOX_VISIBLE
	bool IsCheckBoxVisible();
#endif
	void HideCheckBox(float time);
	paf::ui::ListItem *DetachListItem();
	void CreateOrPopCacheItem(SceUInt32 cacheId, paf::ui::Widget *parent,
		const paf::IDParam &templateId, const paf::IDParam &itemId);
	void PushCacheItem(SceUInt32 cacheId);

	static void FocusInHandler(int eventId, paf::ui::Handler *handler,
		paf::ui::Event *event, void *userdata);
	static void FocusOutHandler(int eventId, paf::ui::Handler *handler,
		paf::ui::Event *event, void *userdata);
	static void DecideHandler(int eventId, paf::ui::Handler *handler,
		paf::ui::Event *event, void *userdata);
	static void KeyEventHandler(int eventId, paf::ui::Handler *handler,
		paf::ui::Event *event, void *userdata);
	static void CheckBoxValueChangedHandler(int eventId, paf::ui::Handler *handler,
		paf::ui::Event *event, void *userdata);
	static void DestroyShadowCallback(paf::Timer *timer, paf::ui::AnimListener *listener,
		void *widgetArg, void *userdataArg, void *extraArg);

	paf::ui::ListItem *m_listItem;
	paf::Plugin *m_plugin;
	paf::graph::SurfacePool *m_surfacePool;
	paf::common::JobSlots m_jobSlots;
};

/*
 * NullVisualizerFactory & NullCellSource (28 bytes):
 * count-driven CellSource backed by a factory providing visualizers and cell size.
 */
class NullVisualizerFactory {
public:
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent, SceInt32 index) = 0;
	virtual paf::math::v4 GetCellSize(void) = 0;
	virtual ~NullVisualizerFactory() {}
};

class NullCellSource : public paf::ui::filelist::CellSource {
public:
	static const char *TypeName();

	NullCellSource(const paf::common::SharedPtr<NullVisualizerFactory> &factory,
		int initialCount);
	virtual ~NullCellSource();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual bool IsDirty();
	virtual void Update(paf::ui::filelist::CellListAccessor &accessor);
	virtual int64_t GetID(int32_t index);
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> GetVisualizer(
		paf::ui::filelist::VisualizerBindParam &param);
	virtual paf::math::v4 GetVisualSize();

	void SetFocus(int index, int align);

	paf::common::SharedPtr<NullVisualizerFactory> m_factory;
	int m_pendingCount;
	int m_focusIndex;
	int m_pendingFocus;
};

} /* namespace filelist */

#endif /* SAVEDATA_FILELIST_VIEW_H */
