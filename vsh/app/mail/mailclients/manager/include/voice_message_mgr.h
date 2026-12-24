/*
 * VoiceMessageManager: wrapper around SceVoiceMsg* engine (0x81058BA0..0x81058F74).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_MANAGER_VOICE_MESSAGE_MGR_H
#define VSH_APP_MAIL_MAILCLIENTS_MANAGER_VOICE_MESSAGE_MGR_H

#include <stdint.h>
#include <std/string>
#include <widget/core/handler.h>

namespace mail {

class VoiceMessageManager {
public:
	VoiceMessageManager();
	~VoiceMessageManager();

	int32_t Initialize();
	int32_t Finalize();
	int32_t Cancel();
	int32_t Stop();
	int32_t StartPlay(const paf::string &path);
	int32_t StartRecord(const paf::string &path);
	int32_t GetDuration(const paf::string &path);
	int32_t GetPosition();

	static void OnTimerUpdate(int32_t type, paf::ui::Handler *handler, paf::ui::Event *ev,
				  void *isPlaying);
	static void OnVoiceEvent(int32_t errCode, int32_t state, int32_t progress);

	static VoiceMessageManager *s_instance;
};

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_MANAGER_VOICE_MESSAGE_MGR_H */
