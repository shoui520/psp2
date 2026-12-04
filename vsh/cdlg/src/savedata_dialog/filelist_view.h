/*
 * SceSaveDataDialogPlugin: Sony's shared file_list / basic visualizer / cell source classes.
 */
#ifndef SAVEDATA_FILELIST_VIEW_H
#define SAVEDATA_FILELIST_VIEW_H

#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <std/memory>
#include <math/ngp/v4.h>
#include <file/file.h>
#include <file/openurl.h>
#include <graphics/surface/surface.h>
#include <common/job_slots.h>
#include <job/job.h>
#include <versatileparam/idparam.h>
#include <widget/core/widget.h>
#include <widget/core/layouter.h>
#include <widget/w_file_list.h>

struct FileListCheckBoxOption {
	paf::IDParam templateId;
	bool animate;
	bool reserved;
	paf::ui::Widget *parent;

	FileListCheckBoxOption()
		: templateId((uint32_t)0)
		, animate(false)
		, reserved(false)
		, parent(NULL)
	{
	}
};

class FileListVisualizer : public paf::ui::filelist::Visualizer {
public:
	FileListVisualizer();
	FileListVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
		const paf::IDParam &templateId, const paf::IDParam &itemId);
	virtual ~FileListVisualizer();

	virtual bool IsInherit(const char *typeName) const;
	virtual const char *GetTypeName(void) const;
	virtual void Stop(void);
	virtual paf::ui::ListItem *GetListItem(void);

	virtual void OnCheckBoxCreated(paf::ui::Widget *checkBox);
	virtual void OnImageLoaded(paf::ui::Widget *targetWidget,
		const paf::intrusive_ptr<paf::graph::Surface> &surface, SceInt32 partIndex);
	virtual void OnDragStartEvent(SceInt32 type, paf::ui::Handler *handler,
		paf::ui::Event *ev);
	virtual void OnDragEndEvent(SceInt32 type, paf::ui::Handler *handler,
		paf::ui::Event *ev);
	virtual void OnTouchDownEvent(SceInt32 type, paf::ui::Handler *handler,
		paf::ui::Event *ev);
	virtual void OnTouchUpEvent(SceInt32 type, paf::ui::Handler *handler,
		paf::ui::Event *ev);

	paf::ui::ListItem *CreateItemWidget(paf::ui::Widget *parent,
		const paf::IDParam &templateId, const paf::IDParam &itemId);
	void AttachEventListeners(paf::ui::ListItem *item);
	paf::ui::ListItem *DetachWidget(void);

	void SetItemText(const paf::IDParam &partId, const paf::wstring &text,
		SceInt32 partIndex);
	void SetItemTexture(const paf::IDParam &partId,
		const paf::intrusive_ptr<paf::graph::Surface> &surface, SceInt32 partIndex);
	void RequestImage(const paf::IDParam &partId, const paf::string &path,
		SceUInt32 openFlags, paf::graph::SurfacePool *pool,
		const paf::graph::Surface::LoadOption *loadOption, SceInt32 partIndex,
		const paf::intrusive_ptr<paf::graph::Surface> &fallbackSurface,
		void *rawBuf, SceSize rawBufSize);
	void RequestImageDefault(const paf::IDParam &partId, const paf::string &path,
		paf::graph::SurfacePool *pool,
		const paf::graph::Surface::LoadOption *loadOption, SceInt32 partIndex,
		const paf::intrusive_ptr<paf::graph::Surface> &fallbackSurface,
		void *rawBuf, SceSize rawBufSize);
	void SetItemEventCallback(const paf::IDParam &partId, SceInt32 eventType,
		paf::ui::HandlerCB callback, void *userData);
	void SetCommonShadowVisible(bool visible);
	void SetCheckBoxState(SceInt32 state, const FileListCheckBoxOption &option);
	void SyncOverlayTransform(paf::ui::Widget *overlay);

	paf::ui::Widget *GetRootWidget(void) const { return m_listItem; }
	void SetRootWidget(paf::ui::Widget *widget) { m_listItem = (paf::ui::ListItem *)widget; }

	static const char *TypeName(void);

protected:
	static void OnDragStartStatic(SceInt32 type, paf::ui::Handler *handler,
		paf::ui::Event *ev, void *userData);
	static void OnDragEndStatic(SceInt32 type, paf::ui::Handler *handler,
		paf::ui::Event *ev, void *userData);
	static void OnTouchDownStatic(SceInt32 type, paf::ui::Handler *handler,
		paf::ui::Event *ev, void *userData);
	static void OnTouchUpStatic(SceInt32 type, paf::ui::Handler *handler,
		paf::ui::Event *ev, void *userData);
	static void OnCheckBoxDecideStatic(SceInt32 type, paf::ui::Handler *handler,
		paf::ui::Event *ev, void *userData);

	paf::ui::ListItem *m_listItem;
	paf::Plugin *m_plugin;
	paf::graph::SurfacePool *m_surfacePool;
	paf::common::JobSlots m_jobSlots;
};

class BasicCellSource : public paf::ui::filelist::CellSource {
public:
	BasicCellSource();
	virtual ~BasicCellSource();

	virtual bool IsInherit(const char *typeName) const;
	virtual const char *GetTypeName(void) const;
	virtual bool IsDirty(void);
	virtual void Update(paf::ui::filelist::CellListAccessor &accessor);
	virtual int64_t GetID(int32_t index);
	virtual void OnUpdated(void);

	SceUInt32 GetCellCount(void) const { return m_cellCount; }
	void SetCellCount(SceUInt32 count, SceInt32 mode);

	static const char *TypeName(void);

protected:
	SceUInt32 m_cellCount;
	SceInt32 m_displayMode;
	bool m_dirty;
};

class BasicSegmentSource : public paf::ui::filelist::SegmentSource {
public:
	BasicSegmentSource();
	virtual ~BasicSegmentSource();

	virtual bool IsInherit(const char *typeName) const;
	virtual const char *GetTypeName(void) const;
	virtual bool IsDirty(void);
	virtual void Update(paf::ui::filelist::SegmentListAccessor &accessor);
	virtual int64_t GetID(int32_t index);
	virtual paf::intrusive_ptr<paf::ui::filelist::CellSource> GetCellSource(
		int32_t index, int64_t id);
	virtual void OnUpdated(void);

	void SetSegment(SceInt32 segmentIndex,
		const paf::intrusive_ptr<paf::ui::filelist::CellSource> &source);
	SceUInt32 GetSegmentCount(void) const;

	static const char *TypeName(void);

protected:
	paf::vector<paf::intrusive_ptr<paf::ui::filelist::CellSource> > m_segments;
	bool m_dirty;
};

class BasicImageJob : public paf::common::SlotJobItem {
public:
	BasicImageJob(FileListVisualizer *visualizer, paf::ui::Widget *targetWidget,
		const paf::string &path, SceUInt32 openFlags,
		paf::graph::SurfacePool *pool,
		const paf::graph::Surface::LoadOption *loadOption, SceInt32 partIndex,
		const paf::intrusive_ptr<paf::graph::Surface> &fallbackSurface,
		void *rawBuf, SceSize rawBufSize);
	virtual ~BasicImageJob();

	virtual int Run(void);
	virtual void Finish(int result);

private:
	static bool IsJobCanceled(void *userData);

	FileListVisualizer *m_visualizer;
	paf::ui::Widget *m_targetWidget;
	const paf::File::OpenArg *m_openArg;
	paf::OpenUrl *m_openUrl;
	paf::string m_path;
	SceUInt32 m_openFlags;
	paf::graph::SurfacePool *m_surfacePool;
	paf::graph::Surface::LoadOption m_loadOption;
	SceInt32 m_partIndex;
	paf::intrusive_ptr<paf::graph::Surface> m_fallbackSurface;
	paf::intrusive_ptr<paf::graph::Surface> m_surface;
	void *m_rawBuf;
	SceSize m_rawBufSize;
};

#endif /* SAVEDATA_FILELIST_VIEW_H */
