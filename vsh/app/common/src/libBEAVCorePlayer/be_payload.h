/*
 * BECore's payloads: a block of data passed down a component chain, with the tag saying what it
 * holds ("rawdata", "esstream"), the component links it is to run through and the object told
 * when it goes. The payload copies the data unless it is told to borrow it.
 *
 * The class, member, function and constant names are ours: Sony's binary carries none.
 */
#ifndef BE_PAYLOAD_H
#define BE_PAYLOAD_H

#include <stdint.h>
#include <scetypes.h>
#include "be_object.h"

#define BE_PAYLOAD_KIND		70000

/* The payload's flags: the data stays the caller's. */
#define BE_PAYLOAD_FLAG_BORROWED	0x1

/* The tags, eight characters read as one big-endian number. */
#define BE_PAYLOAD_TAG_RAWDATA		0x7261776461746100ULL	/* "rawdata" */
#define BE_PAYLOAD_TAG_ESSTREAM		0x657373747265616DULL	/* "esstream" */
#define BE_PAYLOAD_TAG_AVSTREAM		0x617673747265616DULL	/* "avstream" */

class BePayload;
class BeComponentLink;

/* The object told when one of its payloads is deleted. */
class BePayloadOwner {
public:
	virtual ~BePayloadOwner() {}
	virtual void OnPayloadDeleted(BePayload *payload) = 0;
	/* Empty in every owner: nothing in the library overrides or calls it. */
	virtual void OnPayloadReleased(BePayload *payload) {}
};

class BePayload : public BeNamedObject {
public:
	virtual ~BePayload();

	static int GetVersion()
	{
		return 1;
	}

	static bool IsKindOf(int kind)
	{
		return kind == BE_PAYLOAD_KIND;
	}

	virtual bool GetInterface(BeInterface *iface)
	{
		if (this == 0 || iface == 0)
			return false;
		iface->object = this;
		iface->kind = BE_PAYLOAD_KIND;
		iface->getVersion = GetVersion;
		iface->isKindOf = IsKindOf;
		return true;
	}

	/*
	 * Takes size bytes at data (none when both are 0), the tag, the links and the owner; false
	 * when the payload already holds data or only one of data and size is given.
	 */
	bool Set(const void *data, uint32_t size, uint16_t flags, SceUInt64 tag, BeComponentLink *links,
		BePayloadOwner *owner);
	BePayload();

	void *m_data;
	uint32_t m_size;
	uint32_t m_length;		/* the bytes of m_data in use */
	uint16_t m_flags;
	BeComponentLink *m_links;
	SceUInt64 m_tag;
	BePayloadOwner *m_owner;
};

#endif
