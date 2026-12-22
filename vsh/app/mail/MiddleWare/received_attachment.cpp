#include <std/string.h>
#include "directory_iterator.h"
#include "mw_util.h"
#include "received_attachment.h"
#include "sync_status.h"
#include "tlv.h"

namespace msgmw {

/* the values of a file */
enum {
	ATTACHMENT_TAG_FROM		= 0,
	ATTACHMENT_TAG_TO		= 1,
	ATTACHMENT_TAG_DATE		= 2,
	ATTACHMENT_TAG_TITLE_ID		= 3,
	ATTACHMENT_TAG_TEXT		= 4,
	ATTACHMENT_TAG_ATTACHMENT	= 5,
	ATTACHMENT_TAG_PANEL_COLOR	= 6,
	ATTACHMENT_TAG_AVATAR		= 7,
	ATTACHMENT_TAG_PANEL		= 8,
	ATTACHMENT_TAG_KIND		= 9
};

void ReceivedAttachment::Next()
{
	m_valid = false;
	m_avatarSize = 0;
	m_panelSize = 0;
	m_attachmentSize = 0;
	m_panelColor = 0x8000000000000000ULL;
	sce_paf_memset(m_displayName, 0, sizeof(m_displayName));
	sce_paf_memset(m_subject, 0, sizeof(m_subject));
	sce_paf_memset(m_text, 0, sizeof(m_text));
	sce_paf_memset(m_titleId, 0, sizeof(m_titleId));

	if (m_index >= m_names.size())
		return;

	paf::string path;

	path.assign("ur0:temp/attach/received/").append(m_names[m_index]);
	{
		TlvReader reader;

		if (reader.Open(m_buffer.m_data, m_buffer.m_size, path.c_str()) == 0) {
			while (!reader.IsEnd()) {
				TlvHeader header;

				reader.ReadHeader(&header);
				switch (header.tag) {
				case ATTACHMENT_TAG_FROM:
					if (header.size < sizeof(m_displayName))
						reader.ReadValue(m_displayName, header.size);
					break;
				case ATTACHMENT_TAG_TO:
					if (header.size < sizeof(m_subject))
						reader.ReadValue(m_subject, header.size);
					break;
				case ATTACHMENT_TAG_DATE:
					reader.ReadValue(&m_date, sizeof(m_date));
					break;
				case ATTACHMENT_TAG_TITLE_ID:
					if (header.size < sizeof(m_titleId))
						reader.ReadValue(m_titleId, header.size);
					break;
				case ATTACHMENT_TAG_TEXT:
					if (header.size < sizeof(m_text))
						reader.ReadValue(m_text, header.size);
					break;
				case ATTACHMENT_TAG_ATTACHMENT:
					m_attachmentSize = header.size;
					reader.ReadValue(m_attachment.m_data, header.size);
					break;
				case ATTACHMENT_TAG_AVATAR:
					m_avatarSize = header.size;
					reader.ReadValue(m_avatar.m_data, header.size);
					break;
				case ATTACHMENT_TAG_PANEL:
					m_panelSize = header.size;
					reader.ReadValue(m_panel.m_data, header.size);
					break;
				case ATTACHMENT_TAG_PANEL_COLOR:
					reader.ReadValue(&m_panelColor, sizeof(m_panelColor));
					break;
				case ATTACHMENT_TAG_KIND:
					reader.ReadValue(&m_kind, sizeof(m_kind));
					break;
				}
				reader.Next();
			}
			m_valid = true;
			++m_status->m_localCount;
		}
	}
	FileRemove(path);
	++m_index;
}

ReceivedAttachment::ReceivedAttachment(SyncStatus *status) :
	m_valid(false), m_kind(0), m_avatarSize(0), m_avatar(0x2000), m_panelSize(0),
	m_panel(0x6000), m_attachmentSize(0), m_attachment(0x4B000), m_index(0),
	m_buffer(0x20000), m_status(status)
{
	DirectoryIterator it;
	paf::string path("ur0:temp/attach/received/");

	if (it.Open(path) == 0) {
		while (!it.IsEnd()) {
			const char *name = it.GetName();

			if (name[0] == '.' && sce_paf_strlen(name) <= 2)
				continue;	/* sic: the same entry again */
			m_names.push_back(name);
			it.Next();
		}
		it.Close();
	}
	Next();
}

ReceivedAttachment::~ReceivedAttachment()
{
}

bool ReceivedAttachment::IsEnd() const
{
	return !m_valid;
}

const char *ReceivedAttachment::GetDisplayName() const
{
	return m_displayName;
}

const char *ReceivedAttachment::GetSubject() const
{
	return m_subject;
}

SceUInt64 ReceivedAttachment::GetDate() const
{
	return m_date;
}

const char *ReceivedAttachment::GetText() const
{
	return m_text;
}

SceUInt32 ReceivedAttachment::GetKind() const
{
	if (m_kind != 0)
		return m_kind;
	return m_attachmentSize != 0 ? 302 : 300;
}

SceUInt64 ReceivedAttachment::GetPanelColor() const
{
	return m_panelColor;
}

const char *ReceivedAttachment::GetTitleId() const
{
	return m_titleId;
}

const void *ReceivedAttachment::GetAvatar(SceSize *size) const
{
	*size = m_avatarSize;
	return m_avatar.m_data;
}

const void *ReceivedAttachment::GetPanel(SceSize *size) const
{
	*size = m_panelSize;
	return m_panel.m_data;
}

const void *ReceivedAttachment::GetAttachment(SceSize *size) const
{
	*size = m_attachmentSize;
	return m_attachment.m_data;
}

}
