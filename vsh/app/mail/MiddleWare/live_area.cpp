#include <appmgr.h>
#include <kernel/sysmodule.h>
#include <kernel/sysmodule_ids.h>
#include <lsdb_new_event/lsdb_new_event.h>
#include <std/stdio.h>
#include <std/string.h>
#include "live_area.h"
#include "message_text.h"
#include "mw_buffer.h"
#include "mw_util.h"
#include "user_session.h"

extern "C" {
int sceAppMgrUmount(const char *driveId);
SceInt32 SceLiveAreaUtil_009CD8E2(const char *version, const char *frame, SceSize frameSize,
				  const char *contentsPath, SceInt32 flags, const char *titleId);
}

namespace msgmw {

LiveArea::LiveArea(UserSession *session) : m_session(session), m_hasUnread(-1)
{
}

LiveArea::~LiveArea()
{
}

int LiveArea::Init()
{
	return 0;
}

void LiveArea::Term()
{
}

int LiveArea::NotifySendFailed(const char *sentMessageId)
{
	return 0;
}

int LiveArea::NotifySent(const char *sentMessageId)
{
	return 0;
}

int LiveArea::SendEvent(const char *titleId, const char *text, const char *uri,
			const char *eventKey, bool popup)
{
	LsdbNewEventData event;

	event.appId = titleId;
	event.eventKey = eventKey;
	event.flagA = true;
	event.flagB = popup;
	event.launchParam = uri;
	event.title = text;
	event.summary = text;
	event.eventType = 256;
	event.subType = 0;
	event.launchAppId = titleId;
	event.priority = 2;
	event.launchFlags = 0x20000;
	return lsdbSendNewEvent(&event, true) == 0 ? 0 : MSG_ERROR_INIT_FAILED;
}

int LiveArea::NotifyMessages()
{
	paf::string text;
	paf::string uri;
	int err = m_session->m_messageText->GetText(MessageText::TEXT_NEW_MESSAGES, &text, NULL);

	if (err != 0)
		return err;

	uri = "psnmsg:chatview";

	char eventKey[10] = {0};

	sce_paf_snprintf(eventKey, sizeof(eventKey), "%08x", 1);
	return SendEvent("NPXS10014", text.c_str(), uri.c_str(), eventKey, true);
}

int LiveArea::NotifyMessage(const paf::string &messageUid, const paf::string &message,
			    const char *sender, bool isPartyInvitation)
{
	paf::string text;
	paf::string uri;
	int err = m_session->m_messageText->GetText(isPartyInvitation ?
							    MessageText::TEXT_PARTY_INVITATION :
							    MessageText::TEXT_NEW_MESSAGE,
						    &text, sender);

	if (err != 0)
		return err;

	AssignFormat(&uri, "psnmsg:view?uid=%s", messageUid.c_str());

	char eventKey[10] = {0};

	sce_paf_snprintf(eventKey, sizeof(eventKey), "%08x", 1);
	err = SendEvent("NPXS10014", text.c_str(), uri.c_str(), eventKey, !isPartyInvitation);
	if (isPartyInvitation) {
		AssignFormat(&uri,
			     "pspy:play?npcommid=NPXS10001_00&titleid=NPXS10001"
			     "&type=INVITATION_MESSAGE&uid=%s&titlename=Party&view=invitations",
			     messageUid.c_str());
		SendEvent("NPXS10001", text.c_str(), uri.c_str(), "0", true);
	}
	return err;
}

int LiveArea::LoadTemplate(int hasUnread, paf::string *frame)
{
	int err = 0;
	SceSize size = 0;
	bool mounted = false;
	char mountPoint[16];

	if (sce_paf_strncmp("vs0:", "vs0:", sce_paf_strlen("vs0:")) == 0) {
		mounted = true;
		err = sceAppMgrGameDataMount("vs0:app/NPXS10014", NULL, NULL, mountPoint);
		if (err < 0)
			return MSG_ERROR_FILE;
	}

	if (FileExists("vs0:app/NPXS10014/sce_sys/livearea/contents/template.xml", &size)) {
		Buffer buffer(size + 1);

		{
			FileStream file;

			if (file.Open("vs0:app/NPXS10014/sce_sys/livearea/contents/template.xml",
				      FileStream::OPEN_READ)) {
				if (file.Read(buffer.m_data, buffer.m_size) < 0)
					err = MSG_ERROR_FILE;
			} else {
				err = MSG_ERROR_FILE;
			}
		}

		if (err == 0) {
			char *begin = sce_paf_private_strtok((char *)buffer.m_data,
							     "<!--unread_frame_start-->");

			if (begin == NULL)
				err = MSG_ERROR_FILE;

			char *end = sce_paf_private_strtok((char *)buffer.m_data,
							   "<!--unread_frame_end-->");

			if (end == NULL) {
				err = MSG_ERROR_FILE;
			} else if (err == 0) {
				begin += sce_paf_strlen("<!--unread_frame_start-->");
				*end = '\0';
				if (hasUnread) {
					/* the button's comment becomes the button */
					char *mark = sce_paf_private_strtok(
						begin, "<!--unread_button_start-");

					if (mark != NULL) {
						sce_paf_memset(
							mark, ' ',
							sce_paf_strlen("<!--unread_button_start-"));
						mark = sce_paf_private_strtok(
							begin, "-unread_button_end-->");
						if (mark != NULL)
							sce_paf_memset(
								mark, ' ',
								sce_paf_strlen(
									"-unread_button_end-->"));
					}
				}
			}
			*frame = begin;
		}
	} else {
		err = MSG_ERROR_FILE;
	}

	if (mounted)
		sceAppMgrUmount(mountPoint);
	return err;
}

int LiveArea::Update(int unreadCount)
{
	int hasUnread = unreadCount > 0;

	if (m_hasUnread == hasUnread)
		return 0;
	m_hasUnread = hasUnread;

	paf::string frame;
	int err = LoadTemplate(hasUnread, &frame);

	if (err == 0) {
		if (frame.size() == 0)
			return MSG_ERROR_FILE;
		if (sceSysmoduleLoadModule(SCE_SYSMODULE_LIVEAREA) < 0)
			return MSG_ERROR_OUT_OF_MEMORY;
		err = SceLiveAreaUtil_009CD8E2("01.00", frame.c_str(), frame.size(),
					       "vs0:app/NPXS10014/sce_sys/livearea/contents", 0,
					       "NPXS10014");
		sceSysmoduleUnloadModule(SCE_SYSMODULE_LIVEAREA);
	}
	return err;
}

}
