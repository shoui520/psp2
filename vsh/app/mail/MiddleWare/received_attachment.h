/* The messages that clients left as files, one after the other. */
#ifndef MAIL_MIDDLEWARE_RECEIVED_ATTACHMENT_H
#define MAIL_MIDDLEWARE_RECEIVED_ATTACHMENT_H

#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include "mw_buffer.h"

namespace msgmw {

struct SyncStatus;

class ReceivedAttachment {
public:
	explicit ReceivedAttachment(SyncStatus *status);
	~ReceivedAttachment();

	/* reads the next file and removes it */
	void Next();
	bool IsEnd() const;

	const char *GetFrom() const;
	const char *GetTo() const;
	SceUInt64 GetDate() const;
	const char *GetText() const;
	int GetKind() const;
	SceUInt64 GetPanelColor() const;
	const char *GetTitleId() const;
	const void *GetAvatar(SceSize *size) const;
	const void *GetPanel(SceSize *size) const;
	const void *GetAttachment(SceSize *size) const;

private:
	bool m_valid;				/* +0x000 */
	char m_from[0x181];			/* +0x001 */
	char m_to[0x181];			/* +0x182 */
	char m_text[0x601];			/* +0x303 */
	char m_titleId[0xA];			/* +0x904 */
	SceUInt64 m_date;			/* +0x910 */
	SceUInt64 m_panelColor;			/* +0x918 */
	int m_kind;				/* +0x920 */
	SceSize m_avatarSize;			/* +0x924 */
	Buffer m_avatar;			/* +0x928 */
	SceSize m_panelSize;			/* +0x948 */
	Buffer m_panel;				/* +0x950 */
	SceSize m_attachmentSize;		/* +0x970 */
	Buffer m_attachment;			/* +0x978 */
	SceSize m_index;			/* +0x998 */
	paf::vector<paf::string> m_names;	/* +0x99C */
	Buffer m_buffer;			/* +0x9B0 */
	SyncStatus *m_status;			/* +0x9D0 */
};

}

#endif
