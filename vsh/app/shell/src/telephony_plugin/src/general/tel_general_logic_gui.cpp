/*
 * tel_general_logic_gui.cpp: general telephony GUI observer.
 * 3.650.011-CEX: 0x8124EE24..0x8124F5D7, vtable 0x81536074.
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/appmgr.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <plugin.h>
#include <thread/thread.h>
#include <common/string_util.h>
#include "../../../../plugins.h"
#include "../../../livespace_db/lsdb_new_event.h"
#include "../tel_internal.h"

extern "C" {
int SceLsdb_315B9FD6(LsdbNewEvent *event, bool notify);
int SceShellUtil_636544FB(int arg);
}

namespace telephony {

namespace {

static int getEventParam(const TelEventInfo &event)
{
	return event.GetEventArg();
}

} /* anonymous namespace */

/* 0x8124EE24 */
TelGeneralLogicGui::TelGeneralLogicGui(TelGeneralLogicMediatorBase *generalMediator)
	: m_generalMediator(generalMediator),
	  m_simNotReadyShown(false),
	  m_dialogManager()
{
}

/* 0x8124EE48 / 0x8124EE72 */
TelGeneralLogicGui::~TelGeneralLogicGui()
{
}

/* 0x8124EEA2 */
TelephonyResult TelGeneralLogicGui::Attach()
{
	m_generalMediator->AddObserver(this);
	m_dialogManager.AddObserver(this);
	return TelephonyResult(TEL_OK);
}

/* 0x8124EEC0 */
TelephonyResult TelGeneralLogicGui::Detach()
{
	m_generalMediator->RemoveObserver(this);
	m_dialogManager.RemoveObserver(this);
	return TelephonyResult(TEL_OK);
}

/* 0x8124EEE0 */
void TelGeneralLogicGui::PostComUpdateNotification()
{
	LsdbNewEvent notice;
	paf::string titleId("com_update_title");
	paf::string itemId("com_update_item");
	notice.titleId = titleId;
	notice.itemId = itemId;
	notice.rowid = 0;
	notice.newFlag = true;

	paf::Plugin *plugin = paf::Plugin::Find("telephony_plugin");
	if (plugin != NULL) {
		paf::IDParam id("", 0x28EA9350u); /* msg_update_mobile_network_firmware */
		const wchar_t *msg = plugin->GetString(id);
		paf::wstring wide;
		if (msg != NULL)
			wide.assign(msg, sce_paf_wcslen(msg));
		paf::string utf8;
		paf::common::Utf16ToUtf8(wide, &utf8);
		notice.desc = utf8;
	}

	notice.execTitleId = "NPXS10016";
	notice.execArg = "updater::com";
	notice.iconPath = "vs0:app/NPXS10015/sce_sys/icon0.png";
	notice.execMode = 2;
	notice.notifyFlags = 16;

	SceLsdb_315B9FD6(&notice, true);
}

/* 0x8124F1A0 */
__attribute__((noinline)) void TelGeneralLogicGui::HandleMmRejectCause(const TelEventInfo &event)
{
	int cause = getEventParam(event);
	if (cause > 3) {
		if (cause == 6)
			m_dialogManager.ShowDialog(6);
	} else if (cause > 1) {
		if (cause <= 2)
			m_dialogManager.ShowDialog(4);
		else
			m_dialogManager.ShowDialog(5);
	}
}

/* 0x8124F21A */
void TelGeneralLogicGui::HandleDialogAccepted(const TelEventInfo &event)
{
	int func = getEventParam(event);
	if (func > 1) {
		if (func > 2)
			return;

		const char *appName = NULL;
		TelephonyResult res(TEL_OK);
		paf::Plugin *plugin = paf::Plugin::Find("telephony_plugin");
		if (plugin != NULL) {
			TelephonyPluginInterface *telIf =
				static_cast<TelephonyPluginInterface *>(plugin->GetInterface(1));
			if (telIf != NULL && telIf->getModem != NULL) {
				TelephonyModem *modem = telIf->getModem();
				if (modem != NULL && modem->vtable != NULL &&
				    modem->vtable->checkContentDownloadCode != NULL) {
					int err = modem->vtable->checkContentDownloadCode(
						modem, reinterpret_cast<int>(&appName));
					if (err != 0) {
						res = TelephonyResult(err);
						return;
					}
				}
			}
		}

		if (appName == NULL) {
			res = TelephonyResult(-2136014706); /* 0x80AF008E */
			return;
		}
		int err = sceAppMgrLaunchAppByName(0x20000, appName, NULL);
		if (err != 0)
			res = TelephonyResult(err);
	} else if (func != 0) {
		SceShellUtil_636544FB(0);
	}
}

/* 0x8124F2C8 */
void TelGeneralLogicGui::ShowErrorDialog(const TelEventInfo &event)
{
	CommonGuiMessageDialogParam param;
	param.resourcePlugin = paf::Plugin::Find("telephony_plugin");
	param.priority = 1;
	param.messageId = 0x1A5F02E9u;
	param.type = getEventParam(event);
	param.buttonCount = 1;
	param.defaultButton = 1;
	param.modal = true;

	paf::thread::RMutex::main_thread_mutex.Lock();
	SceCommonGuiDialog_20B141F1(&param);
	paf::thread::RMutex::main_thread_mutex.Unlock();
}

/* 0x8124F47A */
void TelGeneralLogicGui::OnNotify(const TelEventInfo &event)
{
	int eventId = event.GetEventId();
	if (eventId > 1028) {
		if (eventId == 34602) {
			return;
		} else if (eventId == 34601) {
			HandleDialogAccepted(event);
		} else if (eventId == 1076) {
			if (!m_simNotReadyShown) {
				m_dialogManager.ShowDialog(2);
				m_simNotReadyShown = true;
			}
		} else if (eventId == 1029) {
			if (getEventParam(event) != -2146424792) /* 0x80102828 */
				m_dialogManager.ShowDialog(0);
		}
	} else if (eventId > 782) {
		if (eventId > 827) {
			if (eventId > 1027 && getEventParam(event) == -2146424789) /* 0x8010282B */
				m_dialogManager.ShowDialog(1);
		} else if (eventId > 826) {
			PostComUpdateNotification();
		}
	} else if (eventId > 769) {
		switch (eventId) {
		case 770:
			ShowErrorDialog(event);
			break;
		case 774:
			m_dialogManager.ShowDialog(3);
			break;
		case 778:
			m_simNotReadyShown = false;
			break;
		case 781:
			HandleMmRejectCause(event);
			break;
		default:
			break;
		}
	}
}

} /* namespace telephony */
