/*
 * ScePhotoImportDialogPlugin: PhotoListBase base class for photo FileList views
 * (0x81007068..0x81007D8B).
 */
#ifndef PHOTOIMPORT_PHOTO_LIST_BASE_H
#define PHOTOIMPORT_PHOTO_LIST_BASE_H

#include <scetypes.h>
#include <plugin.h>
#include <math/math.h>
#include <common/shared_ptr.h>
#include <common/job_slots.h>
#include <job/job.h>
#include <versatileparam/idparam.h>
#include <widget/core/widget.h>
#include <widget/w_file_list.h>
#include "event_dispatcher.h"
#include "filelist/db_filelist.h"
#include "photo_visualizer.h"

struct PhotoListLayoutParam {
	paf::math::v4 size;
	paf::math::v4 pos;
	paf::math::v2 axisPadding;
	paf::math::v2 generateMargin;
	paf::math::v4 vbarMargin;
	paf::math::v4 color;
};

/* Base EventDispatcher managing a PAF FileList, selection manager, and empty-info overlay. */
class PhotoListBase : public EventDispatcher {
public:
	typedef void (*EmptyInfoCallback)(const paf::IDParam &templateId, paf::ui::Widget *widget,
					  void *userdata);

	static const char *TypeName();

	explicit PhotoListBase(paf::Plugin *plugin);
	virtual ~PhotoListBase();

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

	PhotoListLayoutParam &GetLayoutParam();
	void SetLayoutParam(const PhotoListLayoutParam &param);
	paf::ui::FileList *GetFileList() const;
	void SetEmptyTemplateId(const paf::IDParam &templateId);
	void SetEmptyInfoCallback(EmptyInfoCallback callback, void *userdata);
	void SetHeap(void *heap);
	void SetThumbCache(photoimport::PhotoThumbCache *cache);

	void ShowEmptyInfo();
	void HideEmptyInfo();

protected:
	paf::ui::FileList *CreateFileListWidget(paf::ui::Widget *parent, const paf::string &name);

private:
	static void EmptyInfoHiddenCallback(paf::Timer *timer, paf::ui::AnimListener *listener,
					    void *argA, void *userdata, void *argC);
	static void JobRemovedCB(uint32_t slotIndex, paf::common::SharedPtr<paf::job::JobItem> job,
				 void *userdata);

	static const paf::math::v4 s_defaultSize;
	static const paf::math::v4 s_defaultPos;
	static const paf::math::v2 s_defaultAxisPadding;
	static const paf::math::v4 s_defaultVbarMargin;
	static const paf::math::v4 s_multiSelectVbarMargin;

public:
	paf::Plugin *m_plugin;
	paf::ui::Widget *m_parentWidget;
	paf::intrusive_ptr<filelist::BasicSelectionManager> m_selection;
	bool m_multiSelect;
	paf::ui::FileList *m_fileList;
	PhotoListLayoutParam m_layout;
	paf::IDParam m_emptyTemplateId;
	void *m_heap;
	photoimport::PhotoThumbCache *m_thumbCache;
	EmptyInfoCallback m_emptyInfoCallback;
	void *m_emptyInfoCallbackArg;
	paf::common::JobSlots m_jobSlots;
};

#endif /* PHOTOIMPORT_PHOTO_LIST_BASE_H */
