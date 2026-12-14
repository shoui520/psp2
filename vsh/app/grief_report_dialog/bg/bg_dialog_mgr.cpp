/*
 * SceCommonGuiDialog singleton wrapper for background error dialogs
 * (0x81002b36..0x81002d76).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/new>
#include <plugin.h>
#include <versatileparam/idparam.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "grief_report_bg.h"

using namespace paf;

namespace {

BgDialogManager *s_dialogMgr = NULL;
bool s_dialogMgrReady = false;

} /* namespace */

BgDialogManager *BgDialogManager::GetInstance()
{
	return s_dialogMgr;
}

void BgDialogManager::Close()
{
	m_open = false;
	if (m_dialogId >= 0)
		SceCommonGuiDialog_BC311DC0(m_dialogId);
	m_dialogId = -1;
}

void BgDialogManager::ShowError(CommonGuiDialogHandler *handler, uint32_t msgId, int errCode)
{
	s_dialogMgr->Close();

	CommonGuiMessageDialogParam param;
	param.resourcePlugin = m_plugin;
	param.type = errCode;
	param.defaultButton = 2;
	param.messageId = 0;
	param.handler = handler;
	if (msgId != 0)
		param.message = m_plugin->GetString(IDParam(msgId));

	SceCommonGuiDialog_20B141F1(&param);
}

void BgDialogManager::Create(Plugin *plugin)
{
	if (s_dialogMgr == NULL) {
		BgDialogManager *mgr = new BgDialogManager;
		if (mgr != NULL) {
			mgr->m_plugin = plugin;
			mgr->m_reserved = 0;
			mgr->m_dialogId = -1;
			mgr->m_open = false;
		}
		s_dialogMgr = mgr;
		s_dialogMgrReady = (mgr != NULL);
	}
}

void BgDialogManager::Destroy()
{
	BgDialogManager *mgr = s_dialogMgr;
	if (mgr != NULL) {
		mgr->Close();
		delete mgr;
		s_dialogMgr = NULL;
	}
}

bool BgDialogManager::IsInitialized()
{
	return s_dialogMgrReady;
}
