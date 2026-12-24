/*
 * VoiceMessageManager implementation (0x81058BA0..0x81058F74).
 */
#include "psn_mail_main/psn_mail_plugin.h"
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/memory>
#include <common/ref_obj.h>
#include "manager/include/voice_message_mgr.h"
#include "manager/include/voice_msg_engine.h"
#include "common/include/mail_types.h"
#include "controller/include/mail_event.h"

extern "C" {
struct SceAppMgrAppState {
	uint32_t data[3];
	uint32_t state;
	uint32_t reserved[26];
};
int32_t sceAppMgrGetAppMgrState(SceAppMgrAppState *state);
}

using namespace paf;
using namespace paf::common;

namespace mail {

class MailPlugin;

VoiceMessageManager *VoiceMessageManager::s_instance = NULL;

VoiceMessageManager::VoiceMessageManager()
{
	s_instance = this;
}

VoiceMessageManager::~VoiceMessageManager()
{
}

int32_t VoiceMessageManager::Initialize()
{
	return (VoiceEngineInitialize() != 0) ? msg_api::MSG_API_ERROR_FAILED : 0;
}

int32_t VoiceMessageManager::Finalize()
{
	return (VoiceEngineFinalize() != 0) ? msg_api::MSG_API_ERROR_FAILED : 0;
}

int32_t VoiceMessageManager::Cancel()
{
	return (VoiceEngineCancel() != 0) ? MAIL_ERROR_GENERIC : 0;
}

int32_t VoiceMessageManager::Stop()
{
	return (VoiceEngineStop() != 0) ? MAIL_ERROR_GENERIC : 0;
}

int32_t VoiceMessageManager::StartPlay(const string &path)
{
	SceAppMgrAppState appState;
	if (sceAppMgrGetAppMgrState(&appState) != 0 || appState.state == 1) {
		MailEventManager *evMgr = &PsnMailPlugin::GetInstance()->m_eventMgr;
		evMgr->PostMainEvent(10, (uint32_t)MAIL_ERROR_VOICE_PLAY_UNAVAILABLE, 43,
				     intrusive_ptr<RefObj>(NULL));
		return MAIL_ERROR_GENERIC;
	}
	if (VoiceEngineSetCallback(OnVoiceEvent, VOICE_TASK_PLAY) != 0)
		return MAIL_ERROR_GENERIC;
	int32_t handle = VoiceEngineStartPlay(path.c_str());
	if (handle <= 0)
		return MAIL_ERROR_GENERIC;

	MailEventManager *evMgr = &PsnMailPlugin::GetInstance()->m_eventMgr;
	evMgr->PostMainEvent(43, (int64_t)handle, 1, intrusive_ptr<RefObj>(NULL));
	return 0;
}

int32_t VoiceMessageManager::StartRecord(const string &path)
{
	SceAppMgrAppState appState;
	if (sceAppMgrGetAppMgrState(&appState) != 0 || appState.state == 1) {
		MailEventManager *evMgr = &PsnMailPlugin::GetInstance()->m_eventMgr;
		evMgr->PostMainEvent(10, (uint32_t)MAIL_ERROR_VOICE_RECORD_UNAVAILABLE, 43,
				     intrusive_ptr<RefObj>(NULL));
		return MAIL_ERROR_GENERIC;
	}
	if (VoiceEngineSetCallback(OnVoiceEvent, VOICE_TASK_RECORD) != 0)
		return MAIL_ERROR_GENERIC;
	int32_t handle = VoiceEngineStartRecord(path.c_str());
	if (handle <= 0)
		return MAIL_ERROR_GENERIC;

	MailEventManager *evMgr = &PsnMailPlugin::GetInstance()->m_eventMgr;
	evMgr->PostMainEvent(43, (int64_t)handle, 0, intrusive_ptr<RefObj>(NULL));
	return 0;
}

int32_t VoiceMessageManager::GetDuration(const string &path)
{
	if (path.size() == 0)
		return 0;
	return VoiceEngineGetDuration(path.c_str());
}

int32_t VoiceMessageManager::GetPosition()
{
	return VoiceEngineGetPosition();
}

void VoiceMessageManager::OnTimerUpdate(int32_t, ui::Handler *, ui::Event *, void *isPlaying)
{
	int32_t position = VoiceEngineGetPosition();
	int32_t level = VoiceEngineGetLevel();

	if (position > 0) {
		if (level == VOICE_MSG_ERROR_BUSY)
			level = 0;
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			37, position, isPlaying != NULL, level, 0, intrusive_ptr<RefObj>(NULL));
	}
}

void VoiceMessageManager::OnVoiceEvent(int32_t errCode, int32_t state, int32_t progress)
{
	if (state == 0 && errCode != 0) {
		MailEventManager *evMgr = &PsnMailPlugin::GetInstance()->m_eventMgr;
		switch (errCode) {
		case VOICE_MSG_ERROR_NO_MICROPHONE:
			evMgr->PostMainEvent(10, (uint32_t)MAIL_ERROR_NO_MICROPHONE, 44,
					     intrusive_ptr<RefObj>(NULL));
			break;
		case VOICE_MSG_ERROR_MIC_DISABLED:
			evMgr->PostMainEvent(10, (uint32_t)MAIL_ERROR_MICROPHONE_DISABLED, 44,
					     intrusive_ptr<RefObj>(NULL));
			break;
		case VOICE_MSG_ERROR_MIC_MUTED:
			evMgr->PostMainEvent(10, (uint32_t)MAIL_ERROR_MICROPHONE_MUTED, 44,
					     intrusive_ptr<RefObj>(NULL));
			break;
		default:
			break;
		}
		progress = 0;
	}
	MailEventManager *evMgr = &PsnMailPlugin::GetInstance()->m_eventMgr;
	evMgr->PostMainEvent(42, (int64_t)progress, (int64_t)state, 0, 0,
			     intrusive_ptr<RefObj>(NULL));
}

} /* namespace mail */
