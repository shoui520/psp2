/*
 * VoiceMessageView: the page a voice message is recorded or played on
 * (view 12, 0x81029C44..0x8102C624).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_VIEW_VOICE_MESSAGE_VIEW_H
#define VSH_APP_MAIL_MAILCLIENTS_VIEW_VOICE_MESSAGE_VIEW_H

#include <std/string>
#include "view/include/view_stack.h"

namespace mail {

class VoiceMessageView : public MailView {
public:
	enum {
		VIEW_ID = 12
	};

	enum Mode {
		MODE_RECORD = 0,
		MODE_PLAY = 1	/* a message already recorded */
	};

	VoiceMessageView();
	virtual ~VoiceMessageView();

	virtual uint32_t GetViewId() const { return VIEW_ID; }
	virtual int32_t OnEvent(paf::intrusive_ptr<MailEvent> event);
	virtual int32_t Do(int32_t type, paf::ui::Handler *handler, paf::ui::Event *ev);
	virtual int32_t OnOpen(uint32_t prevViewId, int64_t param,
			       paf::intrusive_ptr<paf::common::RefObj> data);
	virtual void OnOpenDone();
	virtual int32_t OnClose(uint32_t nextViewId);
	virtual paf::intrusive_ptr<ViewTransition> CreateTransition(uint32_t fromId,
								    uint32_t toId);

	paf::string GetPath() const { return m_path; }

private:
	void StartIconAnim(const paf::IDParam &textureId);
	void StopIconAnim(const paf::IDParam &textureId);
	void UpdateProgress(int32_t position, bool isPlaying, int32_t level, bool isFinished);

	paf::string m_path;		/* +0x1C */
	int32_t m_duration;		/* +0x28: in milliseconds */
	int32_t m_mode;			/* +0x2C */
};

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_VIEW_VOICE_MESSAGE_VIEW_H */
