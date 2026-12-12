/*
 * BECore's events: the notifications the player's components send their listeners ("decode_error",
 * "cc_data_ready", ...), each an object carrying its event id.
 *
 * The event names are Sony's; the class, function and constant names are ours.
 */
#ifndef BE_EVENT_H
#define BE_EVENT_H

#include <stdint.h>
#include <scetypes.h>
#include "be_object.h"

#define BE_EVENT_INTERFACE_KIND	100000
/* The interface kind of an object that listens for events. */
#define BE_EVENT_LISTENER_KIND	110000

enum BeEventId {
	BE_EVENT_INVALID = 0,
	BE_EVENT_PORT_TO_CONNECT = 1,
	BE_EVENT_DECODE_ERROR = 1000,
	BE_EVENT_FILEIO_ERROR = 1001,
	BE_EVENT_DECODER_INIT_ERROR = 2000,
	BE_EVENT_TSDEC_PAT_PARSED = 10000,
	BE_EVENT_TSDEC_PMT_PARSED = 10001,
	BE_EVENT_TSDEC_CHK_STRTYPE = 10002,
	BE_EVENT_TSDEC_CHK_STRTYP_EX = 10003,
	BE_EVENT_MP4DEC_INFO_PARSED = 10010,
	BE_EVENT_BMFDEC_HDR_PARSED = 10020,
	BE_EVENT_BMFDEC_TRK_PARSED = 10021,
	BE_EVENT_BMFDEC_NO_MOOV_BOX = 10022,
	BE_EVENT_BMFDEC_NO_MEM = 10023,
	BE_EVENT_AVIDEC_INFO_PARSED = 10030,
	BE_EVENT_MKVDEC_INFO_PARSED = 10040,
	BE_EVENT_AVSYNC_READY_OUT = 20000,
	BE_EVENT_DECFRAMES_OUT = 30000,
	BE_EVENT_LASTFRAME_DECODED = 30001,
	BE_EVENT_CC_DATA_READY = 50000,
	BE_EVENT_SRST_DLOG_AVCPSET = 100000,
	BE_EVENT_SRST_DLOG_OUTPTS = 100001,
	BE_EVENT_SRST_DLOG_REMAPPTS = 100002,
	BE_EVENT_SRST_DLOG_MUXRATE = 100003,
	BE_EVENT_AVP_COMP_INIT_FAIL = 200000,
	BE_EVENT_AVP_PLUG_MPORT_FAIL = 200001,
	BE_EVENT_PROBE_CMD = 0x7ffffffe,
	BE_EVENT_PROBE_DATA = 0x7fffffff,
	BE_EVENT_USERDEF = 0x80000000
};

#define BE_EVENT_NAME_MAX	20

/* Returns the event's name; every user-defined event prints as "USERDEF_<id>". */
const char *beGetEventName(uint32_t id);

class BeEvent : public BeNamedObject {
public:
	BeEvent();

	static int GetVersion()
	{
		return 1;
	}

	static bool IsKindOf(int kind)
	{
		return kind == BE_EVENT_INTERFACE_KIND;
	}

	virtual bool GetInterface(BeInterface *iface)
	{
		if (this == 0 || iface == 0)
			return false;
		iface->object = this;
		iface->kind = BE_EVENT_INTERFACE_KIND;
		iface->getVersion = GetVersion;
		iface->isKindOf = IsKindOf;
		return true;
	}

	uint32_t m_id;
};

/* An object events are sent to, with the object that sends them. */
class BeEventListener : public BeObject {
public:
	virtual ~BeEventListener() = 0;
	virtual bool OnEvent(BeObject *sender, BeEvent *event) = 0;
};

inline BeEventListener::~BeEventListener()
{
}

#endif
