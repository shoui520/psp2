/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * FriendSelectDBVisualizer (0x81018f50..0x81019968).
 */
#include "fl_icon_job.h"

namespace fl_dlg {

namespace {

class MaxSelectionDialogListener : public CommonGuiDialogHandler {
public:
	virtual ~MaxSelectionDialogListener() {}
	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(dialogId);
	}
};

} /* namespace */

FriendSelectDBVisualizer::FriendSelectDBVisualizer(
	paf::ui::Widget *parent, paf::Plugin *plugin,
	const paf::IDParam &templateId,
	paf::intrusive_ptr<filelist::DBRecordAccessor> accessor,
	SceInt32 listKind)
	: FriendDBVisualizer(parent, plugin, templateId, accessor, listKind)
{
	InitSelectWidgets();
}

/* 0x81018f50 */
__attribute__((noinline)) void FriendSelectDBVisualizer::InitSelectWidgets()
{
	paf::ui::ListItem *item = GetListItem();
	if (item != NULL) {
		paf::ui::CheckBox *cb = FindCheckBoxByHash(item, 0x2EC71343u);
		if (cb != NULL) {
			cb->AddEventCallback(kEvCheckBoxChanged, OnCheckBoxChanged,
					     item);
		}
		paf::ui::Button *btn = FindButtonByHash(item, 0x65BC308Du);
		if (btn != NULL) {
			btn->AddEventCallback(kEvDecide, OnRowDecide, item);
		}
	}
}

FriendSelectDBVisualizer::~FriendSelectDBVisualizer() {}

/* 0x81019102 */
void FriendSelectDBVisualizer::OnAccessorUpdated()
{
	FriendDBVisualizer::OnAccessorUpdated();
	paf::ui::ListItem *item = GetListItem();
	if (item == NULL || m_recordAccessor.get() == NULL)
		return;
	paf::ui::CheckBox *cb = FindCheckBoxByHash(item, 0x2EC71343u);
	if (cb == NULL)
		return;
	const void *npIdBlob = m_recordAccessor->GetBlob("sce_np_id", NULL);
	if (npIdBlob != NULL && SceFriendListData::GetInstance() != NULL) {
		SceInt32 st = SceFriendListData::GetInstance()->GetEntryStatus(
			static_cast<const SceNpId *>(npIdBlob));
		cb->SetCheck(st == 1, 0.0f, false);
	}
}

/* 0x81019236 */
void FriendSelectDBVisualizer::OnCheckBoxChanged(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			      void *userdata)
{
	(void)type;
	(void)e;
	paf::ui::CheckBox *cb = static_cast<paf::ui::CheckBox *>(self);
	paf::ui::ListItem *item = static_cast<paf::ui::ListItem *>(userdata);
	if (cb == NULL || item == NULL)
		return;
	paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
		paf::ui::filelist::GetVisualizer(item);
	if (vis.get() == NULL || !vis->IsInherit(kVisFriend))
		return;
	FriendDBVisualizer *fv = static_cast<FriendDBVisualizer *>(vis.get());
	SceFriendListData *listData = SceFriendListData::GetInstance();
	if (listData == NULL)
		return;

	const void *npIdBlob = (fv->m_recordAccessor.get() != NULL)
				       ? fv->m_recordAccessor->GetBlob("sce_np_id", NULL)
				       : NULL;
	if (cb->IsChecked()) {
		if (fv->m_plugin != NULL && npIdBlob != NULL)
			listData->SelectEntry(static_cast<const SceNpId *>(npIdBlob));
		SceInt32 maxSel = listData->GetMaxSelection();
		if (maxSel > 0 && listData->GetSelectedCount() > maxSel) {
			cb->SetCheck(false, -0.1f, false);
			wchar_t numBuf[4];
			sce_paf_memset(numBuf, 0, sizeof(numBuf));
			sce_paf_swprintf(numBuf, 4, L"%ld", static_cast<long>(maxSel));
			paf::wstring fmt = GetPluginString(fv->m_plugin, kStrMaxSelectMsg);
			paf::wstring msg = shellFormatText(
				fmt.c_str(), numBuf, L"", L"", L"", L"",
				L"", L"", L"", L"", L"", L"");
			CommonGuiMessageDialogParam dlgParam;
			dlgParam.message = msg;
			dlgParam.defaultButton = 0;
			dlgParam.cancelButton = 0;
			dlgParam.modal = true;
			dlgParam.handler = new MaxSelectionDialogListener();
			SceCommonGuiDialog_20B141F1(&dlgParam);
		}
	} else if (fv->m_plugin != NULL && npIdBlob != NULL) {
		listData->DeselectEntry(static_cast<const SceNpId *>(npIdBlob));
	}

	if (fv->m_plugin != NULL) {
		paf::ui::Scene *scene = fv->m_plugin->PageRoot(
			paf::IDParam(paf::s_empty_name, kPageFriendSelect));
		paf::ui::Button *okBtn = FindButtonByHash(scene, kWidgetSelectOkBtn);
		if (okBtn != NULL) {
			if (listData->GetDeltaSelectedCount() != 0)
				okBtn->Enable(false);
			else
				okBtn->Disable(false);
		}
	}
}

/* 0x8101970a */
void FriendSelectDBVisualizer::OnRowDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			void *userdata)
{
	(void)type;
	(void)e;
	paf::ui::ListItem *item = static_cast<paf::ui::ListItem *>(userdata);
	if (self == NULL || item == NULL)
		return;
	paf::ui::CheckBox *cb = FindCheckBoxByHash(item, 0x2EC71343u);
	if (cb == NULL)
		return;
	paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
		paf::ui::filelist::GetVisualizer(item);
	if (vis.get() == NULL || !vis->IsInherit(kVisFriend))
		return;
	cb->SetCheck(!cb->IsChecked(), -0.1f, false);
}

} /* namespace fl_dlg */
