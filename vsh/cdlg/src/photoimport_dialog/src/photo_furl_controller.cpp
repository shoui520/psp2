/*
 * ScePhotoImportDialogPlugin: FurlStack animated navigation controller
 * (0x81018CB2 / 0x8101AADE), multi-selection session state (0x8100513E /
 * 0x8100692C), and Sony top-category metadata builder (0x810082CC / 0x8100BA6A).
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include <versatileparam/idparam.h>
#include <math/ngp/v4.h>
#include <widget/w_text.h>
#include "photo_furl_controller.h"

using namespace paf;

static float ClampUnit(float value)
{
	if (value < 0.0f)
		return 0.0f;
	if (value > 1.0f)
		return 1.0f;
	return value;
}

static float EaseOutCubic(float progress)
{
	float inv = 1.0f - ClampUnit(progress);
	return 1.0f - (inv * inv * inv);
}

static const PhotoTopCategorySpec kPhotoCategoryTable[] = {
	{
		PHOTO_CATEGORY_ALL,
		"msg_all",
		"filelist_texture_photo_default",
		"filelist_template_photo_list_small",
		PHOTO_QUERY_ALL_PHOTOS,
		0x01u,
		false,
		false
	},
	{
		PHOTO_CATEGORY_CAMERA,
		"msg_camera",
		"filelist_texture_photo_default",
		"filelist_template_photo_list_small",
		PHOTO_QUERY_ALL_PHOTOS,
		0x02u,
		false,
		false
	},
	{
		PHOTO_CATEGORY_SCREENSHOT,
		"msg_screenshots",
		"filelist_texture_photo_default",
		"filelist_template_photo_list_small",
		PHOTO_QUERY_SCREENSHOT_GROUPS,
		0x04u,
		true,
		false
	},
	{
		PHOTO_CATEGORY_BY_YEAR,
		"msg_by_year",
		"filelist_texture_photo_default",
		"filelist_template_photo_list_small",
		PHOTO_QUERY_BY_YEAR_GROUP,
		0x01u,
		false,
		false
	},
	{
		PHOTO_CATEGORY_BY_MONTH,
		"msg_by_month",
		"filelist_texture_photo_default",
		"filelist_template_photo_list_small",
		PHOTO_QUERY_BY_MONTH_GROUP,
		0x01u,
		false,
		false
	},
	{
		PHOTO_CATEGORY_PLAYLIST,
		"msg_albums",
		"filelist_texture_photo_default",
		"filelist_template_photo_list_small",
		PHOTO_QUERY_PLAYLISTS,
		0x02u,
		false,
		true
	}
};

PhotoFurlStackController::PhotoFurlStackController(Plugin *plugin,
						   ui::Widget *rootPlane)
	: m_plugin(plugin)
	, m_rootPlane(rootPlane)
	, m_overlayButton(NULL)
	, m_layers()
	, m_pendingCommands()
	, m_state(PHOTO_FURL_IDLE)
	, m_screenWidth(960.0f)
	, m_screenHeight(544.0f)
	, m_animElapsed(0.0f)
	, m_animDuration(0.24f)
	, m_dragStartX(0.0f)
	, m_dragCurrentX(0.0f)
	, m_dragVelocityX(0.0f)
	, m_viewSerial(0)
{
	if (m_rootPlane != NULL) {
		m_overlayButton = m_rootPlane->FindChild(
			IDParam("furl_stack_overlay_button"), 0);
	}
}

PhotoFurlStackController::~PhotoFurlStackController()
{
	ClearAllLayers();
}

string PhotoFurlStackController::MakeUniqueViewName(const void *ownerPtr,
						    SceUInt32 serial) const
{
	char buf[96];
	sce_paf_snprintf(buf, sizeof(buf), "view_%p_%p_%p_%u",
			 (const void *)this, (const void *)m_rootPlane,
			 ownerPtr, (unsigned int)serial);
	return string(buf);
}

SceInt32 PhotoFurlStackController::PushLayer(PhotoListBaseView *viewObject,
					     const wstring &title,
					     SceInt32 viewKind, bool animate)
{
	if (viewObject == NULL)
		return -1;

	if (m_state != PHOTO_FURL_IDLE) {
		PhotoFurlPendingCommand cmd;
		cmd.isPush = true;
		cmd.viewObject = viewObject;
		cmd.title = title;
		cmd.viewKind = viewKind;
		m_pendingCommands.push_back(cmd);
		return SCE_OK;
	}

	PhotoFurlLayer layer;
	layer.widgetId = MakeUniqueViewName(viewObject, ++m_viewSerial);
	layer.headerTitle = title;
	layer.viewObject = viewObject;
	layer.viewKind = viewKind;
	layer.depthIndex = (SceUInt32)m_layers.size();
	layer.offsetX = (animate && !m_layers.empty()) ? m_screenWidth : 0.0f;
	layer.targetOffsetX = 0.0f;
	layer.alpha = (animate && !m_layers.empty()) ? 0.0f : 1.0f;
	layer.scale = 1.0f;

	if (m_rootPlane != NULL) {
		layer.containerWidget = m_rootPlane->FindChild(
			IDParam("plane"), 0);
	}

	m_layers.push_back(layer);
	if (animate && m_layers.size() > 1) {
		m_state = PHOTO_FURL_PUSHING;
		m_animElapsed = 0.0f;
		SetOverlayVisible(true, 0.35f);
	} else {
		m_state = PHOTO_FURL_IDLE;
		SetOverlayVisible(m_layers.size() > 1, m_layers.size() > 1 ? 0.35f : 0.0f);
	}
	ApplyLayerLayout();
	return SCE_OK;
}

SceInt32 PhotoFurlStackController::PopLayer(bool animate)
{
	if (m_layers.size() <= 1)
		return -1;

	if (m_state != PHOTO_FURL_IDLE) {
		PhotoFurlPendingCommand cmd;
		cmd.isPush = false;
		cmd.viewObject = NULL;
		cmd.viewKind = 0;
		m_pendingCommands.push_back(cmd);
		return SCE_OK;
	}

	if (animate) {
		m_state = PHOTO_FURL_POPPING;
		m_animElapsed = 0.0f;
		m_layers.back().targetOffsetX = m_screenWidth;
		ApplyLayerLayout();
		return SCE_OK;
	}

	PhotoFurlLayer &top = m_layers.back();
	if (top.viewObject != NULL) {
		top.viewObject->TeardownView();
		delete top.viewObject;
		top.viewObject = NULL;
	}
	m_layers.pop_back();
	SetOverlayVisible(m_layers.size() > 1, m_layers.size() > 1 ? 0.35f : 0.0f);
	ApplyLayerLayout();
	return SCE_OK;
}

SceInt32 PhotoFurlStackController::PopToRoot(bool animate)
{
	if (m_layers.size() <= 1)
		return SCE_OK;
	while (m_layers.size() > 2) {
		PhotoFurlLayer &layer = m_layers[m_layers.size() - 2];
		if (layer.viewObject != NULL) {
			layer.viewObject->TeardownView();
			delete layer.viewObject;
			layer.viewObject = NULL;
		}
		m_layers.erase(m_layers.begin() + (ptrdiff_t)(m_layers.size() - 2));
	}
	return PopLayer(animate);
}

void PhotoFurlStackController::UpdateAnimation(float deltaSeconds)
{
	if (m_state == PHOTO_FURL_IDLE || m_state == PHOTO_FURL_DRAGGING)
		return;
	if (deltaSeconds <= 0.0f)
		deltaSeconds = 0.016f;

	m_animElapsed += deltaSeconds;
	float progress = EaseOutCubic(m_animElapsed / m_animDuration);

	if (m_layers.size() >= 2) {
		PhotoFurlLayer &top = m_layers[m_layers.size() - 1];
		PhotoFurlLayer &under = m_layers[m_layers.size() - 2];

		if (m_state == PHOTO_FURL_PUSHING) {
			top.offsetX = m_screenWidth * (1.0f - progress);
			top.alpha = 0.25f + 0.75f * progress;
			under.offsetX = -96.0f * progress;
			under.scale = 1.0f - 0.04f * progress;
			under.alpha = 1.0f - 0.35f * progress;
		} else if (m_state == PHOTO_FURL_POPPING ||
			   m_state == PHOTO_FURL_SNAPPING_POP) {
			float startX = (m_state == PHOTO_FURL_SNAPPING_POP)
				? m_dragCurrentX : 0.0f;
			top.offsetX = startX + (m_screenWidth - startX) * progress;
			top.alpha = 1.0f - 0.85f * progress;
			under.offsetX = -96.0f * (1.0f - progress);
			under.scale = 0.96f + 0.04f * progress;
			under.alpha = 0.65f + 0.35f * progress;
		} else if (m_state == PHOTO_FURL_SNAPPING_BACK) {
			top.offsetX = m_dragCurrentX * (1.0f - progress);
			top.alpha = 1.0f;
			under.offsetX = -96.0f;
			under.scale = 0.96f;
			under.alpha = 0.65f;
		}
	}

	ApplyLayerLayout();
	if (m_animElapsed >= m_animDuration)
		CompleteTransition();
}

void PhotoFurlStackController::BeginEdgeDrag(float pointerX, float pointerY)
{
	(void)pointerY;
	if (m_layers.size() <= 1 || m_state != PHOTO_FURL_IDLE)
		return;
	m_state = PHOTO_FURL_DRAGGING;
	m_dragStartX = pointerX;
	m_dragCurrentX = 0.0f;
	m_dragVelocityX = 0.0f;
}

void PhotoFurlStackController::UpdateEdgeDrag(float pointerX, float pointerY,
					      float velocityX)
{
	(void)pointerY;
	if (m_state != PHOTO_FURL_DRAGGING || m_layers.size() < 2)
		return;
	float deltaX = pointerX - m_dragStartX;
	if (deltaX < 0.0f)
		deltaX = 0.0f;
	if (deltaX > m_screenWidth)
		deltaX = m_screenWidth;

	m_dragCurrentX = deltaX;
	m_dragVelocityX = velocityX;
	float ratio = deltaX / m_screenWidth;

	PhotoFurlLayer &top = m_layers[m_layers.size() - 1];
	PhotoFurlLayer &under = m_layers[m_layers.size() - 2];
	top.offsetX = deltaX;
	top.alpha = 1.0f - 0.30f * ratio;
	under.offsetX = -96.0f * (1.0f - ratio);
	under.scale = 0.96f + 0.04f * ratio;
	under.alpha = 0.65f + 0.35f * ratio;
	SetOverlayVisible(true, 0.35f * (1.0f - ratio));
	ApplyLayerLayout();
}

void PhotoFurlStackController::EndEdgeDrag(float pointerX, float velocityX)
{
	if (m_state != PHOTO_FURL_DRAGGING)
		return;
	float deltaX = pointerX - m_dragStartX;
	if (deltaX < 0.0f)
		deltaX = 0.0f;
	m_dragCurrentX = deltaX;
	m_dragVelocityX = velocityX;
	m_animElapsed = 0.0f;

	if (deltaX >= m_screenWidth * 0.33f || velocityX >= 480.0f)
		m_state = PHOTO_FURL_SNAPPING_POP;
	else
		m_state = PHOTO_FURL_SNAPPING_BACK;
}

void PhotoFurlStackController::SaveTopFocus(SceInt32 focusedIndex, float scrollY)
{
	PhotoFurlLayer *top = GetTopLayer();
	if (top != NULL) {
		top->focusedIndex = focusedIndex;
		top->scrollPositionY = scrollY;
	}
}

SceInt32 PhotoFurlStackController::RestoreTopFocus(float &outScrollY) const
{
	const PhotoFurlLayer *top = GetTopLayer();
	if (top == NULL) {
		outScrollY = 0.0f;
		return 0;
	}
	outScrollY = top->scrollPositionY;
	return top->focusedIndex;
}

void PhotoFurlStackController::SetOverlayVisible(bool visible, float dimAlpha)
{
	if (m_overlayButton == NULL)
		return;
	m_overlayButton->SetMetaAlpha(visible ? ClampUnit(dimAlpha) : 0.0f);
}

void PhotoFurlStackController::HandleOverlayCancelTap()
{
	if (m_layers.size() > 1 && m_state == PHOTO_FURL_IDLE)
		PopLayer(true);
}

PhotoFurlLayer *PhotoFurlStackController::GetTopLayer()
{
	if (m_layers.empty())
		return NULL;
	return &m_layers.back();
}

const PhotoFurlLayer *PhotoFurlStackController::GetTopLayer() const
{
	if (m_layers.empty())
		return NULL;
	return &m_layers[m_layers.size() - 1];
}

void PhotoFurlStackController::ClearAllLayers()
{
	for (size_t i = 0; i < m_layers.size(); ++i) {
		if (m_layers[i].viewObject != NULL) {
			m_layers[i].viewObject->TeardownView();
			delete m_layers[i].viewObject;
			m_layers[i].viewObject = NULL;
		}
	}
	m_layers.clear();
	for (size_t i = 0; i < m_pendingCommands.size(); ++i) {
		if (m_pendingCommands[i].viewObject != NULL)
			delete m_pendingCommands[i].viewObject;
	}
	m_pendingCommands.clear();
	m_state = PHOTO_FURL_IDLE;
}

void PhotoFurlStackController::ApplyLayerLayout()
{
	for (size_t i = 0; i < m_layers.size(); ++i) {
		ui::Widget *w = m_layers[i].containerWidget;
		if (w == NULL)
			continue;
		w->SetPos(math::v4(m_layers[i].offsetX, 0.0f, 0.0f, 0.0f));
		w->SetMetaAlpha(ClampUnit(m_layers[i].alpha));
		w->SetSize(math::v4(m_screenWidth * m_layers[i].scale,
				    m_screenHeight * m_layers[i].scale, 0.0f, 0.0f));
	}
}

void PhotoFurlStackController::CompleteTransition()
{
	bool wasPop = (m_state == PHOTO_FURL_POPPING ||
		       m_state == PHOTO_FURL_SNAPPING_POP);
	m_state = PHOTO_FURL_IDLE;
	m_animElapsed = 0.0f;

	if (wasPop && m_layers.size() > 1) {
		PhotoFurlLayer &top = m_layers.back();
		if (top.viewObject != NULL) {
			top.viewObject->TeardownView();
			delete top.viewObject;
			top.viewObject = NULL;
		}
		m_layers.pop_back();
	}

	if (!m_layers.empty()) {
		PhotoFurlLayer &active = m_layers.back();
		active.offsetX = 0.0f;
		active.alpha = 1.0f;
		active.scale = 1.0f;
	}

	SetOverlayVisible(m_layers.size() > 1, m_layers.size() > 1 ? 0.35f : 0.0f);
	ApplyLayerLayout();
	DrainPendingCommands();
}

void PhotoFurlStackController::DrainPendingCommands()
{
	if (m_pendingCommands.empty() || m_state != PHOTO_FURL_IDLE)
		return;
	PhotoFurlPendingCommand cmd = m_pendingCommands[0];
	m_pendingCommands.erase(m_pendingCommands.begin());
	if (cmd.isPush)
		PushLayer(cmd.viewObject, cmd.title, cmd.viewKind, true);
	else
		PopLayer(true);
}

PhotoSelectionSession::PhotoSelectionSession()
	: m_multiSelect(false)
	, m_maxSelectionCount(1)
	, m_allowedCodecMask(0xFFFFFFFFu)
	, m_selectedMrids()
	, m_selectedRecords()
{
}

PhotoSelectionSession::~PhotoSelectionSession()
{
	ClearSelection();
}

void PhotoSelectionSession::Configure(bool multiSelect, SceUInt32 maxSelectionCount,
				      SceUInt32 allowedCodecMask)
{
	m_multiSelect = multiSelect;
	m_maxSelectionCount = maxSelectionCount > 0 ? maxSelectionCount : 1;
	m_allowedCodecMask = allowedCodecMask;
	ClearSelection();
}

bool PhotoSelectionSession::ToggleSelection(SceInt64 mrid, const PhotoRecordInfo &info)
{
	if (IsSelected(mrid)) {
		RemoveSelection(mrid);
		return false;
	}
	return AddSelection(mrid, info);
}

bool PhotoSelectionSession::AddSelection(SceInt64 mrid, const PhotoRecordInfo &info)
{
	if (mrid <= 0 || IsSelected(mrid))
		return false;
	if (!m_multiSelect)
		ClearSelection();
	if (!CanSelectMore())
		return false;
	m_selectedMrids.push_back(mrid);
	m_selectedRecords.push_back(info);
	return true;
}

bool PhotoSelectionSession::RemoveSelection(SceInt64 mrid)
{
	for (size_t i = 0; i < m_selectedMrids.size(); ++i) {
		if (m_selectedMrids[i] == mrid) {
			m_selectedMrids.erase(m_selectedMrids.begin() + (ptrdiff_t)i);
			if (i < m_selectedRecords.size())
				m_selectedRecords.erase(m_selectedRecords.begin() + (ptrdiff_t)i);
			return true;
		}
	}
	return false;
}

bool PhotoSelectionSession::IsSelected(SceInt64 mrid) const
{
	return GetSelectionOrder(mrid) >= 0;
}

SceInt32 PhotoSelectionSession::GetSelectionOrder(SceInt64 mrid) const
{
	for (size_t i = 0; i < m_selectedMrids.size(); ++i) {
		if (m_selectedMrids[i] == mrid)
			return (SceInt32)i;
	}
	return -1;
}

void PhotoSelectionSession::ClearSelection()
{
	m_selectedMrids.clear();
	m_selectedRecords.clear();
}

bool PhotoSelectionSession::CanSelectMore() const
{
	return m_selectedMrids.size() < m_maxSelectionCount;
}

SceInt64 PhotoSelectionSession::GetSelectedMrid(SceUInt32 index) const
{
	if (index >= m_selectedMrids.size())
		return 0;
	return m_selectedMrids[index];
}

void PhotoSelectionSession::SyncCellSelectionVisual(ui::Widget *cellWidget,
						    SceInt64 mrid) const
{
	if (cellWidget == NULL)
		return;
	bool selected = IsSelected(mrid);
	ui::Widget *checkBox = cellWidget->FindChild(
		IDParam("filelist_widget_common_check_box"), 0);
	if (checkBox != NULL)
		checkBox->SetMetaAlpha(m_multiSelect ? 1.0f : 0.0f);

	ui::Widget *checkBody = cellWidget->FindChild(
		IDParam("filelist_widget_common_check_box_body"), 0);
	if (checkBody != NULL)
		checkBody->SetMetaAlpha((m_multiSelect && selected) ? 1.0f : 0.0f);

	ui::Widget *shadowBody = cellWidget->FindChild(
		IDParam("filelist_widget_common_shadow_body"), 0);
	if (shadowBody != NULL)
		shadowBody->SetMetaAlpha(selected ? 0.5f : 0.0f);
}

void PhotoSelectionSession::UpdateSelectionCountWidget(ui::Widget *statusWidget) const
{
	if (statusWidget == NULL)
		return;
	char buf[32];
	sce_paf_snprintf(buf, sizeof(buf), "%u / %u",
			 (unsigned int)m_selectedMrids.size(),
			 (unsigned int)m_maxSelectionCount);
	wstring text;
	common::Utf8ToUtf16(string(buf), &text, 8);
	statusWidget->SetString(text);
}

SceInt32 PhotoSelectionSession::BuildBatchImportResults(
	PhotoDBManager *dbManager, const char *mountPoint,
	vector<ScePhotoImportDialogResult> &outResults,
	vector<PhotoRecordInfo> &outRecords) const
{
	outResults.clear();
	outRecords.clear();
	if (dbManager == NULL)
		return -1;

	SceInt32 validCount = 0;
	for (size_t i = 0; i < m_selectedMrids.size(); ++i) {
		ScePhotoImportDialogResult res;
		PhotoRecordInfo rec;
		SceInt32 err = PhotoQueryBuilder::ValidateAndFillImportResult(
			dbManager, mountPoint, m_selectedMrids[i],
			m_allowedCodecMask, res, rec);
		if (err == SCE_OK) {
			outResults.push_back(res);
			outRecords.push_back(rec);
			++validCount;
		}
	}
	return validCount > 0 ? SCE_OK : -1;
}

SceUInt32 PhotoTopCategoryBuilder::GetDefaultCategorySpecs(
	const PhotoTopCategorySpec **outTable)
{
	if (outTable != NULL)
		*outTable = kPhotoCategoryTable;
	return (SceUInt32)(sizeof(kPhotoCategoryTable) / sizeof(kPhotoCategoryTable[0]));
}

SceInt32 PhotoTopCategoryBuilder::PopulateCategoryRows(
	Plugin *plugin, PhotoDBManager *dbManager, SceUInt32 visibleMask,
	SceInt32 dialogMode, vector<PhotoCategoryRow> &outRows)
{
	outRows.clear();
	if (dbManager == NULL)
		return -1;

	SceUInt32 count = (SceUInt32)(sizeof(kPhotoCategoryTable) /
				      sizeof(kPhotoCategoryTable[0]));
	for (SceUInt32 i = 0; i < count; ++i) {
		const PhotoTopCategorySpec &spec = kPhotoCategoryTable[i];
		if ((visibleMask & spec.visibilityBit) == 0)
			continue;
		if (dialogMode == 1 && spec.requiresPlaylists)
			continue;

		PhotoCategoryRow row;
		row.key = spec.resourceMsgKey;
		row.targetView = spec.categoryId;
		row.itemCount = 0;
		row.previewMrid = 0;
		if (plugin != NULL) {
			const wchar_t *lbl = plugin->GetString(IDParam(spec.resourceMsgKey));
			if (lbl != NULL && lbl[0] != 0)
				row.title = wstring(lbl);
		}
		if (row.title.empty()) {
			common::Utf8ToUtf16(string(spec.resourceMsgKey), &row.title, 8);
		}

		PhotoQueryFilter filter;
		ResolveCategoryQueryFilter(spec.categoryId, PHOTO_SORT_CREATED_TIME_DESC,
					   filter);
		PhotoBuiltQuery built;
		if (PhotoQueryBuilder::BuildQuery(filter, built) == SCE_OK &&
		    dbManager->GetConnection() != NULL) {
			dbutil::RefPtr<dbutil::Statement> stmt;
			if (PhotoQueryBuilder::PrepareBoundStatement(
				    dbManager->GetConnection(), built, &stmt) == SCE_OK) {
				dbutil::RowidResult rids;
				rids.Load(dbManager->GetConnection(), stmt);
				row.itemCount = (SceInt32)rids.m_rowids.size();
				if (row.itemCount > 0)
					row.previewMrid = rids.GetRowid(0);
			}
		}

		char countBuf[32];
		sce_paf_snprintf(countBuf, sizeof(countBuf), "%d", (int)row.itemCount);
		common::Utf8ToUtf16(string(countBuf), &row.countLabel, 8);

		if (spec.requiresScreenshots && row.itemCount == 0)
			continue;
		if (spec.requiresPlaylists && row.itemCount == 0)
			continue;
		outRows.push_back(row);
	}
	return SCE_OK;
}

SceInt32 PhotoTopCategoryBuilder::ResolveCategoryQueryFilter(
	SceInt32 categoryId, PhotoSortOrder sortOrder, PhotoQueryFilter &outFilter)
{
	outFilter = PhotoQueryFilter();
	outFilter.sortOrder = sortOrder;
	switch (categoryId) {
	case PHOTO_CATEGORY_ALL:
		outFilter.mode = PHOTO_QUERY_ALL_PHOTOS;
		break;
	case PHOTO_CATEGORY_CAMERA:
		outFilter.mode = PHOTO_QUERY_ALL_PHOTOS;
		outFilter.genreTypeFilter = "1";
		break;
	case PHOTO_CATEGORY_SCREENSHOT:
		outFilter.mode = PHOTO_QUERY_SCREENSHOT_GROUPS;
		break;
	case PHOTO_CATEGORY_BY_YEAR:
		outFilter.mode = PHOTO_QUERY_BY_YEAR_GROUP;
		break;
	case PHOTO_CATEGORY_BY_MONTH:
		outFilter.mode = PHOTO_QUERY_BY_MONTH_GROUP;
		break;
	case PHOTO_CATEGORY_PLAYLIST:
		outFilter.mode = PHOTO_QUERY_PLAYLISTS;
		break;
	default:
		outFilter.mode = PHOTO_QUERY_ALL_PHOTOS;
		break;
	}
	return SCE_OK;
}

intrusive_ptr<graph::Surface> PhotoTopCategoryBuilder::LoadCategoryCoverSurface(
	Plugin *plugin, PhotoDBManager *dbManager, graph::SurfacePool *pool,
	SceInt32 categoryId)
{
	if (dbManager != NULL) {
		PhotoQueryFilter filter;
		ResolveCategoryQueryFilter(categoryId, PHOTO_SORT_CREATED_TIME_DESC, filter);
		PhotoBuiltQuery built;
		if (PhotoQueryBuilder::BuildQuery(filter, built) == SCE_OK &&
		    dbManager->GetConnection() != NULL) {
			dbutil::RefPtr<dbutil::Statement> stmt;
			if (PhotoQueryBuilder::PrepareBoundStatement(
				    dbManager->GetConnection(), built, &stmt) == SCE_OK) {
				dbutil::RowidResult rids;
				rids.Load(dbManager->GetConnection(), stmt);
				if (!rids.m_rowids.empty()) {
					SceInt32 status = 0;
					intrusive_ptr<graph::Surface> surf =
						PhotoQueryBuilder::DecodeThumbnailSurface(
							dbManager, pool, rids.GetRowid(0),
							1, true, status);
					if (surf.get() != NULL)
						return surf;
				}
			}
		}
	}
	if (plugin != NULL)
		return plugin->GetTexture(IDParam("filelist_texture_photo_default"));
	return intrusive_ptr<graph::Surface>();
}
