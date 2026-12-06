/*
 * SceVideoImportDialogPlugin: VideoListBase base class for video FileList views
 * (0x810088C0..0x810095F3).
 */
#ifndef VIDEOIMPORT_VIDEO_LIST_BASE_H
#define VIDEOIMPORT_VIDEO_LIST_BASE_H

#include <scetypes.h>
#include <plugin.h>
#include <math/math.h>
#include <common/shared_ptr.h>
#include <common/job_slots.h>
#include <job/job.h>
#include <versatileparam/idparam.h>
#include <widget/core/widget.h>
#include <widget/core/animlistener.h>
#include <widget/w_file_list.h>
#include "event_dispatcher.h"
#include "filelist/db_filelist.h"

struct VideoListLayoutParam {
	paf::math::v4 size;
	paf::math::v4 pos;
	paf::math::v2 axisPadding;
	paf::math::v2 generateMargin;
	paf::math::v4 vbarMargin;
	paf::math::v4 color;
};

/* Base EventDispatcher managing a PAF FileList, selection manager, and empty-info overlay. */
class VideoListBase : public EventDispatcher {
public:
	typedef void (*EmptyInfoCallback)(const paf::IDParam &templateId, paf::ui::Widget *widget,
					  void *userdata);

	static const char *TypeName();

	explicit VideoListBase(paf::Plugin *plugin);
	virtual ~VideoListBase();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual paf::ui::FileList *Create(paf::ui::Widget *parent);
	virtual void Destroy();
	virtual void OnDestroy();
	virtual bool IsMultiSelect() const;
	virtual void BeginMultiSelect(paf::ui::FileList *fileList);
	virtual void EndMultiSelect(paf::ui::FileList *fileList);
	virtual void UpdateCheckBoxes(paf::ui::FileList *fileList);
	virtual paf::intrusive_ptr<filelist::BasicSelectionManager> GetSelectionManager();
	virtual void OnSuspend();
	virtual void OnResume();
	virtual paf::intrusive_ptr<paf::ui::filelist::SegmentSource> CreateSegmentSource(
		paf::ui::Widget *parent) = 0;
	virtual void OnJobRemoved(uint32_t slotIndex, paf::common::SharedPtr<paf::job::JobItem> job);
	virtual void OnCreated();

	VideoListLayoutParam &GetLayoutParam();
	void SetLayoutParam(const VideoListLayoutParam &param);
	void SetEmptyTemplateId(const paf::IDParam &templateId);
	void SetEmptyInfoCallback(EmptyInfoCallback callback, void *userdata);
	void SetHeap(void *heap);

	void ShowEmptyInfo();
	void HideEmptyInfo();
	void PlaySelectSE();

protected:
	paf::ui::FileList *CreateFileListWidget(paf::ui::Widget *parent, const paf::string &name);

private:
	static void EmptyInfoHiddenCallback(paf::Timer *timer, paf::ui::AnimListener *listener,
					    void *argA, void *userdata, void *argC);
	static void JobRemovedCB(uint32_t slotIndex, paf::common::SharedPtr<paf::job::JobItem> job,
				 void *userdata);

	static const paf::math::v4 s_defaultVbarMargin;
	static const paf::math::v4 s_multiSelectVbarMargin;
	static const paf::math::v4 s_defaultPos;
	static const paf::math::v2 s_defaultAxisPadding;
	static const paf::math::v4 s_defaultSize;

public:
	paf::Plugin *m_plugin;
	paf::ui::Widget *m_parentWidget;
	paf::intrusive_ptr<filelist::BasicSelectionManager> m_selection;
	bool m_multiSelect;
	paf::ui::FileList *m_fileList;
	VideoListLayoutParam m_layout;
	paf::IDParam m_emptyTemplateId;
	void *m_heap;
	EmptyInfoCallback m_emptyInfoCallback;
	void *m_emptyInfoCallbackArg;
	paf::common::JobSlots m_jobSlots;
};

#endif /* VIDEOIMPORT_VIDEO_LIST_BASE_H */
