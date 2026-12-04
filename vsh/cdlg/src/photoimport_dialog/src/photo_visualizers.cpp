/*
 * ScePhotoImportDialogPlugin: photo_item_visualizer, photo_list_visualizer,
 * and photo_icon_list_visualizer implementations.
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include <versatileparam/idparam.h>
#include <graphics/surface/surface.h>
#include <widget/core/event.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include <widget/w_check_box.h>
#include <widget/w_image_button.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>
#include "photo_visualizers.h"

using namespace paf;

struct PhotoCellClickPayload {
	PhotoItemActionCallback callback;
	void *userData;
	SceInt64 itemId;
	SceUInt32 index;
};

static void FormatDurationLabel(SceInt32 durationSec, wstring &outLabel)
{
	if (durationSec < 0)
		durationSec = 0;
	SceInt32 hours = durationSec / 3600;
	SceInt32 mins = (durationSec % 3600) / 60;
	SceInt32 secs = durationSec % 60;
	char buf[32];
	if (hours > 0)
		sce_paf_snprintf(buf, sizeof(buf), "%d:%02d:%02d", hours, mins, secs);
	else
		sce_paf_snprintf(buf, sizeof(buf), "%d:%02d", mins, secs);
	common::Utf8ToUtf16(string(buf), &outLabel, 8);
}

PhotoGridVisualizer::PhotoGridVisualizer(Plugin *plugin, PhotoDBManager *dbManager,
					 common::JobSlots *thumbSlots,
					 DBResultIterator32 *iterator)
	: DBVisualizer(plugin, iterator)
	, m_dbManager(dbManager)
	, m_thumbSlots(thumbSlots)
	, m_actionCb(NULL)
	, m_actionUserData(NULL)
{
}

PhotoGridVisualizer::~PhotoGridVisualizer()
{
}

bool PhotoGridVisualizer::IsInherit(const char *typeName) const
{
	if (typeName != NULL && sce_paf_strcmp(typeName, TypeName()) == 0)
		return true;
	return DBVisualizer::IsInherit(typeName);
}

const char *PhotoGridVisualizer::GetTypeName(void) const
{
	return TypeName();
}

void PhotoGridVisualizer::SetActionCallback(PhotoItemActionCallback cb, void *userData)
{
	m_actionCb = cb;
	m_actionUserData = userData;
}

void PhotoGridVisualizer::OnPhotoButtonDecide(SceInt32 eventId, ui::Handler *handler,
					      ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	PhotoCellClickPayload *payload = (PhotoCellClickPayload *)userData;
	if (payload != NULL && payload->callback != NULL)
		payload->callback(payload->itemId, payload->index, payload->userData);
}

ui::ListItem *PhotoGridVisualizer::CreatePhotoCell(ui::Widget *parent, SceUInt32 index)
{
	(void)index;
	if (m_plugin == NULL || parent == NULL)
		return NULL;
	ui::ListItem *item = CreateItemWidget(parent,
		IDParam("filelist_template_photo_item"),
		IDParam("filelist_widget_photo_item"));
	if (item != NULL)
		SetRootWidget(item);
	return item;
}

void PhotoGridVisualizer::ApplyStatusTexture(ui::Widget *iconWidget, SceInt32 status,
					     SceInt32 contentType)
{
	if (m_plugin == NULL || iconWidget == NULL)
		return;
	const char *texName = "filelist_texture_photo_default";
	if (status == 2)
		texName = "filelist_texture_photo_broken";
	else if (status == 1 || contentType < 0)
		texName = "filelist_texture_photo_unknown";

	intrusive_ptr<graph::Surface> fallbackTex = m_plugin->GetTexture(IDParam(texName));
	if (fallbackTex.get() != NULL)
		iconWidget->SetTexture(fallbackTex);
}

void PhotoGridVisualizer::UpdatePanoramaBadge(ui::Widget *cell, SceInt32 genreType,
					      SceInt32 width, SceInt32 height)
{
	if (cell == NULL)
		return;
	ui::Widget *panoBadge = cell->FindChild(
		IDParam("filelist_widget_photo_item_panorama_icon"), 0);
	if (panoBadge == NULL)
		return;
	bool isPanorama = (genreType == 2) ||
		(width > 0 && height > 0 && (width >= height * 3 || height >= width * 3));
	panoBadge->SetMetaAlpha(isPanorama ? 1.0f : 0.0f);
}

void PhotoGridVisualizer::UpdateDurationBadge(ui::Widget *cell, SceInt32 contentType,
					      SceInt32 durationSec)
{
	if (cell == NULL)
		return;
	ui::Widget *textW = cell->FindChild(IDParam("filelist_widget_photo_item_text"), 0);
	if (textW == NULL)
		return;
	if (contentType == 2 && durationSec > 0) {
		wstring durLabel;
		FormatDurationLabel(durationSec, durLabel);
		SetItemText(IDParam("filelist_widget_photo_item_text"), durLabel, 0);
		textW->SetMetaAlpha(1.0f);
	} else {
		SetItemText(IDParam("filelist_widget_photo_item_text"), wstring(), 0);
		textW->SetMetaAlpha(0.0f);
	}
}

void PhotoGridVisualizer::BindPhotoRecord(ui::Widget *cell, const PhotoRecordInfo &rec,
					  SceUInt32 index, bool multiSelect, bool selected)
{
	if (cell == NULL)
		return;
	SetRootWidget(cell);
	ApplySelectionVisuals(true, multiSelect, selected, cell);

	ui::Widget *iconW = cell->FindChild(IDParam("filelist_widget_photo_item_icon"), 0);
	if (iconW != NULL)
		ApplyStatusTexture(iconW, 0, rec.contentType);

	UpdatePanoramaBadge(cell, rec.genreType, rec.width, rec.height);
	UpdateDurationBadge(cell, rec.contentType, rec.duration);

	ui::Widget *buttonW = cell->FindChild(IDParam("filelist_widget_photo_item_button"), 0);
	if (buttonW != NULL) {
		if (m_actionCb != NULL) {
			PhotoCellClickPayload *payload = new PhotoCellClickPayload();
			payload->callback = m_actionCb;
			payload->userData = m_actionUserData;
			payload->itemId = rec.mrid;
			payload->index = index;
			buttonW->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				new ui::EventCBListener(OnPhotoButtonDecide, payload), false);
		}
		if (m_dbManager != NULL && m_thumbSlots != NULL && rec.mrid > 0) {
			ui::Widget *thumbTarget = (iconW != NULL) ? iconW : buttonW;
			ScePhotoThumbJob *thumbJob =
				new ScePhotoThumbJob(m_dbManager, rec.mrid, 2, thumbTarget);
			if (thumbJob != NULL) {
				common::SharedPtr<job::JobItem> jobRef(thumbJob);
				m_thumbSlots->Enqueue(0, job::JobQueue::default_queue, jobRef);
			}
		}
	}
}

PhotoListVisualizer::PhotoListVisualizer(Plugin *plugin, PhotoDBManager *dbManager,
					 common::JobSlots *thumbSlots)
	: FileListVisualizer()
	, m_dbManager(dbManager)
	, m_thumbSlots(thumbSlots)
	, m_actionCb(NULL)
	, m_actionUserData(NULL)
{
	m_plugin = plugin;
}

PhotoListVisualizer::~PhotoListVisualizer()
{
}

bool PhotoListVisualizer::IsInherit(const char *typeName) const
{
	if (typeName != NULL && sce_paf_strcmp(typeName, TypeName()) == 0)
		return true;
	return FileListVisualizer::IsInherit(typeName);
}

const char *PhotoListVisualizer::GetTypeName(void) const
{
	return TypeName();
}

void PhotoListVisualizer::SetActionCallback(PhotoItemActionCallback cb, void *userData)
{
	m_actionCb = cb;
	m_actionUserData = userData;
}

void PhotoListVisualizer::OnListButtonDecide(SceInt32 eventId, ui::Handler *handler,
					     ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	PhotoCellClickPayload *payload = (PhotoCellClickPayload *)userData;
	if (payload != NULL && payload->callback != NULL)
		payload->callback(payload->itemId, payload->index, payload->userData);
}

ui::ListItem *PhotoListVisualizer::CreateListCell(ui::Widget *parent, SceUInt32 index)
{
	(void)index;
	if (m_plugin == NULL || parent == NULL)
		return NULL;
	ui::ListItem *item = CreateItemWidget(parent,
		IDParam("filelist_template_photo_list"),
		IDParam("filelist_widget_photo_list"));
	if (item != NULL)
		SetRootWidget(item);
	return item;
}

void PhotoListVisualizer::BindCategoryRow(ui::Widget *cell, const PhotoCategoryRow &row,
					  SceUInt32 index)
{
	if (cell == NULL)
		return;
	SetRootWidget(cell);
	SetCommonShadowVisible(true);

	wstring fullLabel = row.title;
	if (row.countLabel.size() != 0) {
		wstring sp;
		common::Utf8ToUtf16(string("  ("), &sp, 8);
		wstring endP;
		common::Utf8ToUtf16(string(")"), &endP, 8);
		fullLabel.append(sp);
		fullLabel.append(row.countLabel);
		fullLabel.append(endP);
	}
	SetItemText(IDParam("filelist_widget_photo_list_button"), fullLabel, 0);

	ui::Widget *btn = cell->FindChild(IDParam("filelist_widget_photo_list_button"), 0);
	if (btn != NULL) {
		if (m_actionCb != NULL) {
			PhotoCellClickPayload *payload = new PhotoCellClickPayload();
			payload->callback = m_actionCb;
			payload->userData = m_actionUserData;
			payload->itemId = row.previewMrid;
			payload->index = index;
			btn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				new ui::EventCBListener(OnListButtonDecide, payload), false);
		}
		if (m_dbManager != NULL && m_thumbSlots != NULL && row.previewMrid > 0) {
			ScePhotoThumbJob *thumbJob =
				new ScePhotoThumbJob(m_dbManager, row.previewMrid, 2, btn);
			if (thumbJob != NULL) {
				common::SharedPtr<job::JobItem> jobRef(thumbJob);
				m_thumbSlots->Enqueue(0, job::JobQueue::default_queue, jobRef);
			}
		} else if (m_plugin != NULL) {
			intrusive_ptr<graph::Surface> defTex =
				m_plugin->GetTexture(IDParam("filelist_texture_photo_default"));
			if (defTex.get() != NULL)
				btn->SetTexture(defTex);
		}
	}
}

PhotoIconListVisualizer::PhotoIconListVisualizer(Plugin *plugin, PhotoDBManager *dbManager,
						 common::JobSlots *thumbSlots)
	: FileListVisualizer()
	, m_dbManager(dbManager)
	, m_thumbSlots(thumbSlots)
	, m_actionCb(NULL)
	, m_actionUserData(NULL)
{
	m_plugin = plugin;
}

PhotoIconListVisualizer::~PhotoIconListVisualizer()
{
}

bool PhotoIconListVisualizer::IsInherit(const char *typeName) const
{
	if (typeName != NULL && sce_paf_strcmp(typeName, TypeName()) == 0)
		return true;
	return FileListVisualizer::IsInherit(typeName);
}

const char *PhotoIconListVisualizer::GetTypeName(void) const
{
	return TypeName();
}

void PhotoIconListVisualizer::SetActionCallback(PhotoItemActionCallback cb, void *userData)
{
	m_actionCb = cb;
	m_actionUserData = userData;
}

void PhotoIconListVisualizer::OnSmallListButtonDecide(SceInt32 eventId, ui::Handler *handler,
						      ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	PhotoCellClickPayload *payload = (PhotoCellClickPayload *)userData;
	if (payload != NULL && payload->callback != NULL)
		payload->callback(payload->itemId, payload->index, payload->userData);
}

ui::ListItem *PhotoIconListVisualizer::CreateSmallListCell(ui::Widget *parent,
							   SceUInt32 index)
{
	(void)index;
	if (m_plugin == NULL || parent == NULL)
		return NULL;
	ui::ListItem *item = CreateItemWidget(parent,
		IDParam("filelist_template_photo_list_small"),
		IDParam("filelist_widget_photo_list"));
	if (item != NULL)
		SetRootWidget(item);
	return item;
}

void PhotoIconListVisualizer::BindSmallCategoryRow(ui::Widget *cell,
						   const PhotoCategoryRow &row,
						   SceUInt32 index)
{
	if (cell == NULL)
		return;
	SetRootWidget(cell);
	SetCommonShadowVisible(true);
	SetItemText(IDParam("filelist_widget_photo_list_button"), row.title, 0);

	ui::Widget *btn = cell->FindChild(IDParam("filelist_widget_photo_list_button"), 0);
	if (btn != NULL) {
		if (m_actionCb != NULL) {
			PhotoCellClickPayload *payload = new PhotoCellClickPayload();
			payload->callback = m_actionCb;
			payload->userData = m_actionUserData;
			payload->itemId = row.previewMrid;
			payload->index = index;
			btn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				new ui::EventCBListener(OnSmallListButtonDecide, payload), false);
		}
		if (m_dbManager != NULL && m_thumbSlots != NULL && row.previewMrid > 0) {
			ScePhotoThumbJob *thumbJob =
				new ScePhotoThumbJob(m_dbManager, row.previewMrid, 2, btn);
			if (thumbJob != NULL) {
				common::SharedPtr<job::JobItem> jobRef(thumbJob);
				m_thumbSlots->Enqueue(0, job::JobQueue::default_queue, jobRef);
			}
		}
	}
}
