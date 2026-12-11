/*
 * BECore's payloads.
 */
#include "be_mem.h"
#include "be_os.h"
#include "be_component_desc.h"
#include "be_payload.h"

BePayload::~BePayload()
{
	if (m_owner != 0)
		m_owner->OnPayloadDeleted(this);
	if (g_beComponentDescRegistry != 0 && m_links != 0)
		g_beComponentDescRegistry->Release(m_links);
	m_tag = BE_PAYLOAD_TAG_RAWDATA;
	if ((m_flags & BE_PAYLOAD_FLAG_BORROWED) == 0 && m_data != 0) {
		beFree(m_data);
		m_data = 0;
	}
}

bool BePayload::Set(const void *data, uint32_t size, uint16_t flags, SceUInt64 tag, BeComponentLink *links,
	BePayloadOwner *owner)
{
	if (m_data != 0)
		return false;
	if (data == 0 && size == 0) {
		m_data = 0;
	} else if (data == 0 || size == 0) {
		char tagName[8];

		/* the tag's characters, for a message the release build leaves out */
		g_beOsClib.memcpy(tagName, &tag, sizeof(tagName));
		return false;
	} else if ((flags & BE_PAYLOAD_FLAG_BORROWED) != 0) {
		m_data = (void *)data;
	} else {
		m_data = beMalloc(size);
		if (m_data == 0)
			return false;
		g_beOsClib.memcpy(m_data, data, size);
	}
	m_size = size;
	m_offset = 0;
	m_flags = flags;
	m_tag = tag;
	m_owner = owner;
	m_links = links;
	return true;
}

BePayload::BePayload()
{
	m_data = 0;
	m_size = 0;
	m_links = 0;
	m_offset = 0;
	m_flags = 0;
	m_owner = 0;
	m_tag = BE_PAYLOAD_TAG_RAWDATA;
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}
