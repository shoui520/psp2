/*
 * BECore's event names and the event base class.
 */
#include "be_event.h"
#include "be_os.h"

typedef struct BeEventName {
	uint32_t id;
	char name[BE_EVENT_NAME_MAX];
} BeEventName;

#define BE_EVENT_NAME_COUNT 29

/* writable: the user-defined entry's name is printed for each lookup */
static BeEventName s_eventNames[BE_EVENT_NAME_COUNT] = {
	{ BE_EVENT_INVALID, "INVALID" },
	{ BE_EVENT_PORT_TO_CONNECT, "port_to_connect" },
	{ BE_EVENT_DECODE_ERROR, "decode_error" },
	{ BE_EVENT_FILEIO_ERROR, "fileio_error" },
	{ BE_EVENT_DECODER_INIT_ERROR, "decoder_init_error" },
	{ BE_EVENT_TSDEC_PAT_PARSED, "tsdec_pat_parsed" },
	{ BE_EVENT_TSDEC_PMT_PARSED, "tsdec_pmt_parsed" },
	{ BE_EVENT_TSDEC_CHK_STRTYPE, "tsdec_chk_strtype" },
	{ BE_EVENT_TSDEC_CHK_STRTYP_EX, "tsdec_chk_strtyp_ex" },
	{ BE_EVENT_MP4DEC_INFO_PARSED, "mp4dec_info_parsed" },
	{ BE_EVENT_BMFDEC_HDR_PARSED, "bmfdec_hdr_parsed" },
	{ BE_EVENT_BMFDEC_TRK_PARSED, "bmfdec_trk_parsed" },
	{ BE_EVENT_BMFDEC_NO_MOOV_BOX, "bmfdec_no_moov_box" },
	{ BE_EVENT_BMFDEC_NO_MEM, "bmfdec_no_mem" },
	{ BE_EVENT_AVIDEC_INFO_PARSED, "avidec_info_parsed" },
	{ BE_EVENT_MKVDEC_INFO_PARSED, "mkvdec_info_parsed" },
	{ BE_EVENT_AVSYNC_READY_OUT, "avsync_ready_out" },
	{ BE_EVENT_DECFRAMES_OUT, "decframes_out" },
	{ BE_EVENT_LASTFRAME_DECODED, "lastframe_decoded" },
	{ BE_EVENT_CC_DATA_READY, "cc_data_ready" },
	{ BE_EVENT_SRST_DLOG_AVCPSET, "srst_dlog_avcpset" },
	{ BE_EVENT_SRST_DLOG_OUTPTS, "srst_dlog_outpts" },
	{ BE_EVENT_SRST_DLOG_REMAPPTS, "srst_dlog_remappts" },
	{ BE_EVENT_SRST_DLOG_MUXRATE, "srst_dlog_muxrate" },
	{ BE_EVENT_AVP_COMP_INIT_FAIL, "avp_comp_init_fail" },
	{ BE_EVENT_AVP_PLUG_MPORT_FAIL, "avp_plug_mport_fail" },
	{ BE_EVENT_PROBE_CMD, "probe_cmd" },
	{ BE_EVENT_PROBE_DATA, "probe_data" },
	{ BE_EVENT_USERDEF, "USERDEF_" }
};

const char *beGetEventName(uint32_t id)
{
	uint32_t key = id;
	uint32_t index;

	if (key >= BE_EVENT_USERDEF)
		key = BE_EVENT_USERDEF;
	for (index = 0; index < BE_EVENT_NAME_COUNT; index++) {
		if (s_eventNames[index].id == key) {
			char *name = s_eventNames[index].name;

			if (key == BE_EVENT_USERDEF)
				g_beOsClib.snprintf(name, BE_EVENT_NAME_MAX, "USERDEF_%u", id);
			return name;
		}
	}
	return "Unknown";
}

BeEvent::BeEvent()
{
	m_id = 0;
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}
