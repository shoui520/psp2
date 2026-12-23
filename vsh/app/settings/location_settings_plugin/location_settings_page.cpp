/*
 * SceSettings location_settings_plugin (0x8105b232..0x8105d834 CEX/TOOL):
 * Per-application and global location data permission settings.
 */
#include "location_settings_plugin.h"

#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <kernel.h>
#include <common/char_encoding.h>
#include <thread/thread.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include <telephony_internal.h>

using namespace paf;

namespace {

/* 0x81280904: empty CommonGuiDialogHandler subclass for restriction alert */
class LocationDialogCallback : public CommonGuiDialogHandler {
public:
	virtual ~LocationDialogCallback() {}
	virtual void operator()(int32_t dialogId, int32_t buttonId)
	{
		(void)buttonId;
		SceCommonGuiDialog_BC311DC0(dialogId);
	}
};

} /* namespace */

/* 0x8105b598 */
LocationSettingsPage::LocationSettingsPage(Plugin *plugin)
	: AppConfigPageBase(plugin)
	, m_fileList(NULL)
	, m_focusIndex(-1)
	, m_waitDialogId(-1)
{
}

/* 0x8105b5bc / 0x8105b5dc */
LocationSettingsPage::~LocationSettingsPage()
{
	m_fileList = NULL;
}

/* 0x8105b600 */
void LocationSettingsPage::onPageInit(const char *pageId, int32_t type, ui::Scene *page)
{
	(void)pageId;
	(void)page;
	if (type == 0) {
		m_fileList = NULL;
		m_focusIndex = -1;
		m_waitDialogId = -1;
	}
}

/* 0x8105b610 */
void LocationSettingsPage::showWaitDialog(bool transparent)
{
	if (m_waitDialogId < 0) {
		wstring msg(m_plugin->GetString(IDParam(0x632B6733u))); /* msg_wait */
		wstring emptyTitle;
		m_waitDialogId = SceCommonGuiDialog_6CE14F66(
			m_plugin, emptyTitle, msg,
			&SceCommonGuiDialog_2A68B4A4, NULL, NULL);
		if (transparent) {
			math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
			SceCommonGuiDialog_206623FF(m_waitDialogId, zero, zero);
		}
	}
}

/* 0x8105b73a */
void LocationSettingsPage::startLoadList()
{
	if (m_fileList == NULL)
		return;
	if (LocationSettingsContext::getInstance()->getPageManager()->currentPage() != this)
		return;

	intrusive_ptr<ui::filelist::SegmentSource> segSrc(m_fileList->m_segment_source);
	intrusive_ptr<ui::filelist::CellSource> cellSrc = segSrc->GetCellSource(0, 0);
	AppConfigCellSource *appCell = static_cast<AppConfigCellSource *>(cellSrc.get());
	if (appCell != NULL)
		appCell->startLoad(loadListCallback, this);
	showWaitDialog(true);
}

/* 0x8105b7cc */
void LocationSettingsPage::onPageActivate(const char *pageId, int32_t type, ui::Scene *page)
{
	(void)pageId;
	(void)page;
	if (type == 0)
		m_focusIndex = 0;
	startLoadList();
}

/* 0x8105b7dc */
void LocationSettingsPage::onPageDeactivate(const char *pageId, int32_t type, ui::Scene *page)
{
	(void)pageId;
	(void)page;
	if (type == 1 && m_fileList != NULL) {
		intrusive_ptr<ui::filelist::SegmentSource> segSrc(m_fileList->m_segment_source);
		intrusive_ptr<ui::filelist::CellSource> cellSrc = segSrc->GetCellSource(0, 0);
		AppConfigCellSource *appCell = static_cast<AppConfigCellSource *>(cellSrc.get());
		if (appCell != NULL)
			appCell->cancelLoad();
		m_fileList = NULL;
		if (m_waitDialogId >= 0) {
			SceCommonGuiDialog_BC311DC0(m_waitDialogId);
			m_waitDialogId = -1;
		}
	}
}

/* 0x8105b860 */
int32_t LocationSettingsPage::onPostCreate(const char *elementId, ui::Widget *widget)
{
	if (sce_paf_strcmp(elementId, "list") == 0) {
		Plugin::TemplateOpenParam openParam;
		m_plugin->TemplateOpen(widget, IDParam(0x3F187491u), openParam); /* template_list */

		ui::Widget *child = widget->FindChild(IDParam(0x38B62BE4u), 0); /* list */
		if (child != NULL && child->IsInherit(ui::FileList::TypeName()))
			m_fileList = static_cast<ui::FileList *>(widget->FindChild(IDParam(0x38B62BE4u), 0));
		else
			m_fileList = NULL;

		filelist::BasicSegmentSource *segSrc = new filelist::BasicSegmentSource();
		m_fileList->SetSegmentSource(intrusive_ptr<ui::filelist::SegmentSource>(segSrc));

		intrusive_ptr<ui::filelist::CellSource> cellSrc(new LocationCellSource(m_plugin));
		ui::filelist::SegmentListAccessor::OptionParam opt(
			(ui::ListView::LayoutType)0, NULL, false, true);
		segSrc->InsertSegment(0, cellSrc, opt);
	}
	return 0;
}

/* 0x8105bb12 */
void LocationSettingsPage::showRestrictionDialog(const IDParam &msgId)
{
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = m_plugin;
	param.text = m_plugin->GetString(msgId);
	param.layout = SceCommonGuiDialog_AF75CA6D;
	param.handler = new LocationDialogCallback();
	SceCommonGuiDialog_CCFCD9A6(&param);
}

/* 0x8105bc2c */
int32_t LocationSettingsPage::onPress(const char *elementId, const char *newValue,
				      ui::Widget *widget)
{
	(void)widget;
	if (sce_paf_strcmp(elementId, "main_switch") != 0 || m_fileList == NULL)
		return 0;

	if (sce_paf_strcmp(newValue, "-1") == 0) {
		int32_t reason = LocationSettingsContext::getInstance()->getRestrictionReason();
		uint32_t msgHash = 0;
		if (reason == 1)
			msgHash = 0x5AAF0082u;
		else if (reason == 2)
			msgHash = 0x10601D30u;
		else if (reason == 3)
			msgHash = 0xE1FE3C09u;
		else
			return 0;
		showRestrictionDialog(IDParam(msgHash));
	} else if (m_fileList != NULL) {
		int32_t count = m_fileList->GetGeneratedNum();
		for (int32_t i = 0; i < count; ++i) {
			ui::listview::ListPos pos = m_fileList->GetGeneratedPos(i);
			ui::ListItem *item = m_fileList->GetListItem(pos.m_segment, pos.m_cell);
			if (item != NULL) {
				intrusive_ptr<ui::filelist::Visualizer> vis =
					ui::filelist::GetVisualizer(item);
				if (vis.get() != NULL)
					static_cast<AppConfigVisualizer *>(vis.get())->updateEnabled(true);
			}
		}
	}
	return 0;
}

/* 0x8105bd66 */
void LocationSettingsPage::onCustomEvent(SceAppMgrAppEvent *event)
{
	if (m_fileList != NULL && event->eventId == 0x10000003u)
		startLoadList();
}

/* 0x8105bd7e */
void LocationSettingsPage::onLoadListFinished(int32_t result)
{
	if (m_waitDialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(m_waitDialogId);
		m_waitDialogId = -1;
	}
	if (m_fileList == NULL)
		return;

	if (result != 0) {
		CommonGuiMessageDialogParam param(result);
		param.messageId = 0xC51AA4A4u; /* msg_error_occurred */
		SceCommonGuiDialog_20B141F1(&param);
	} else if (m_focusIndex >= 0) {
		m_fileList->SetFocus(0, m_focusIndex, (ui::ListView::FocusAlignType)0, NULL);
		m_focusIndex = -1;
	}
}

/* 0x8105beb6 */
void LocationSettingsPage::loadListCallback(int32_t result, void *userdata)
{
	LocationSettingsPage *self = static_cast<LocationSettingsPage *>(userdata);
	if (self != NULL)
		self->onLoadListFinished(result);
}
