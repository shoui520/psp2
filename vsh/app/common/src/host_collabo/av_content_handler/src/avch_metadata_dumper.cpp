/*
 * SceAvContentHandler: the metadata dumpers and the error names (0x8101181C..0x81011B38). Sony's debug builds print
 * an object's properties through them; release builds keep only the conversions. Sony's string
 * names VarMetadataMultiDumper::dump ("AVCH: VarMetadataMultiDumper::dump(): "). The names
 * VarMetadataDumper, avchDumpPropertyValue, avchDumpPropertyList and the file name have no
 * Sony evidence; they follow that one.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <datetime/datetime.h>
#include <common/char_encoding.h>
#include "avch_internal.h"
#include "avch_mtp_client_manager.h"

VarMetadataDumper::VarMetadataDumper(const HostAvchPropertyValue &value)
	: HostAvchPropertyValue(value)
{
}

void VarMetadataDumper::dump() const
{
	switch (m_type) {
	case HOST_AVCH_PROPERTY_TYPE_INT:
		break;
	case HOST_AVCH_PROPERTY_TYPE_INT64:
		break;
	case HOST_AVCH_PROPERTY_TYPE_BOOL:
		break;
	case HOST_AVCH_PROPERTY_TYPE_STRING:
		break;
	case HOST_AVCH_PROPERTY_TYPE_OHFI:
		break;
	case HOST_AVCH_PROPERTY_TYPE_UINT64:
		break;
	case HOST_AVCH_PROPERTY_TYPE_DATETIME: {
		paf::datetime::DateTime dateTime(m_dateTime);
		wchar_t text[128];
		int length = dateTime.Format(text, 128, L"%c", false);

		if (length > 0) {
			paf::string utf8;

			paf::common::Utf16ToUtf8(paf::wstring(text), &utf8);
		}
		break;
	}
	case HOST_AVCH_PROPERTY_TYPE_NONE:
	case HOST_AVCH_PROPERTY_TYPE_BINARY:
		break;
	}
}

VarMetadataMultiDumper::VarMetadataMultiDumper(const HostAvchPropertyList &list)
	: HostAvchPropertyList(list)
{
}

void VarMetadataMultiDumper::dump() const
{
	paf::vector<HostAvchPropertyValue, dbutil::Allocator<HostAvchPropertyValue> >::iterator it;
	paf::vector<HostAvchPropertyValue, dbutil::Allocator<HostAvchPropertyValue> >::iterator last(
		m_values.ptr + m_values.count);

	for (it = m_values.ptr; it != last; ++it)
		VarMetadataDumper(*it).dump();
}

void avchDumpPropertyValue(const HostAvchPropertyValue &value)
{
	VarMetadataDumper(value).dump();
}

void avchDumpPropertyList(const HostAvchPropertyList &list)
{
	VarMetadataMultiDumper(list).dump();
}

/* the names "AVCH: ..." messages print an error with (the table's text is Sony's) */
struct AvchErrorName {
	int code;
	const char *name;
};

static AvchErrorName s_errorNames[] = {
	{ (int)0x80103400, "AVCH GENERIC_ERROR" },
	{ (int)0x80103401, "AVCH NO_MEMORY" },
	{ (int)0x80103402, "AVCH NOT_INITIALIZED" },
	{ (int)0x80103403, "AVCH INVALID_ARGUMENT" },
	{ (int)0x80103404, "AVCH NOT_SUPPORTED" },
	{ (int)0x80103405, "AVCH HOST_NOT_FOUND" },
	{ (int)0x80103406, "AVCH INTERNAL_ERROR" },
	{ (int)0x80103407, "AVCH INITIALIZE_FAILED" },
	{ (int)0x80103408, "AVCH INVALID_XML" },
	{ (int)0x80103409, "AVCH INVALID_CONTENT" },
	{ (int)0x8010340A, "AVCH TOO_LARGE_SIZE" },
	{ (int)0x8010340B, "AVCH BUSY" },
	{ (int)0x8010340C, "AVCH ABORTED" },
	{ (int)0x8010341C, "AVCH PAUSED" },
	{ (int)0x8010340D, "AVCH NO_FREE_SPACE" },
	{ (int)0x8010340E, "AVCH HOST_NOT_READY" },
	{ (int)0x8010340F, "AVCH ITEMCOUNT_LIMIT_EXCEEDED" },
	{ (int)0x80103410, "AVCH HOST_CONTENTFILE_WRITE_PROTECTED" },
	{ (int)0x80103411, "AVCH HOST_CONTENTFOLDER_WRITE_PROTECTED" },
	{ (int)0x80103412, "AVCH HOST_STORAGE_DISCONNECTED" },
	{ (int)0x80103413, "AVCH Marlin LICENSE_AFTER_TIMELIMIT" },
	{ (int)0x80103414, "AVCH Marlin LICENSE_BEFORE_TIMESTART" },
	{ (int)0x80103415, "AVCH Marlin HOST_REGISTERED_CONSOLE_LIMIT_EXCEEDED" },
	{ (int)0x80103416, "AVCH Marlin LOCAL_REGISTERED_CONSOLE_LIMIT_EXCEEDED" },
	{ (int)0x80103417, "AVCH Too long filename" },
	{ (int)0x80103418, "AVCH Host not respond" },
	{ (int)0x80103419, "AVCH WiFi unavailable" },
	{ (int)0x8010341D, "AVCH INVALID_PROCEDURE" },
	{ (int)0x8010341E, "AVCH TOO_MANY_BG_COPY_TASKS" },
	{ (int)0x8010341F, "AVCH INVALID_BG_COPY_DATA" },
	{ 0x00103400, "AVCH INFO_GENERIC_WARNING" },
	{ 0x00103401, "AVCH INFO_MULTIPLE_INITIALIZED" },
	{ 0x00103402, "AVCH INFO_EMPTY_DATA" },
	{ 0x00103403, "AVCH INFO_LOW_BATTERY" },
	{ (int)0x80101A01, "PhotoExportUtil PARAM" },
	{ (int)0x80101A02, "PhotoExportUtil FILE_NOT_FOUND" },
	{ (int)0x80101A03, "PhotoExportUtil CONTENT_FULL" },
	{ (int)0x80101A04, "PhotoExportUtil NO_MEMORY" },
	{ (int)0x80101A05, "PhotoExportUtil SERVER_DOWN" },
	{ (int)0x80101A06, "PhotoExportUtil TOO_MANY_CLIENT" },
	{ (int)0x80101A07, "PhotoExportUtil MEDIA_FULL" },
	{ (int)0x80101A08, "PhotoExportUtil CREATE_FILE" },
	{ (int)0x80101A09, "PhotoExportUtil NOT_SUPPORTED_FORMAT" },
	{ (int)0x80101A0A, "PhotoExportUtil DECODE_FAILED" },
	{ (int)0x80101A0B, "PhotoExportUtil CANCELED" },
	{ (int)0x80101A0C, "PhotoExportUtil INTERNAL" },
	{ (int)0x80101A0D, "PhotoExportUtil MEDIA_NOT_EXIST" },
	{ (int)0x80101A0E, "PhotoExportUtil DB_CORRUPTED" },
	{ (int)0x80103F01, "METAGEN INVALID_ARGUMENT" },
	{ (int)0x80103F02, "METAGEN FATAL_ERROR" },
	{ (int)0x80103F03, "METAGEN ALREADY_EXIST" },
	{ (int)0x80103F04, "METAGEN CANNOT_ACCESS_DB" },
	{ (int)0x80103F05, "METAGEN INVALID_DB_RESOURCE" },
	{ (int)0x80103F06, "METAGEN INVALID_HANDLE" },
	{ (int)0x80103F07, "METAGEN NO_EXIST" },
	{ (int)0x80103F08, "METAGEN NOT_DB_OPENED" },
	{ (int)0x80103F09, "METAGEN NOT_EXIST_DB_FIELD" },
	{ (int)0x80103F0A, "METAGEN NOT_EXIST_DIRECTORY" },
	{ (int)0x80103F0B, "METAGEN NOT_EXIST_FIELD" },
	{ (int)0x80103F0C, "METAGEN NOT_EXIST_FILE" },
	{ (int)0x80103F0D, "METAGEN NOT_EXIST_GROUP" },
	{ (int)0x80103F0E, "METAGEN NOT_EXIST_PROFILE" },
	{ (int)0x80103F0F, "METAGEN NOW_PROMOTING" },
	{ (int)0x80103F12, "METAGEN REJECTED_ROLLBACK_OPERATION" },
	{ (int)0x80103F13, "METAGEN TOO_LARGE_TRANSACTION_VALUE" },
	{ (int)0x80103F14, "METAGEN CANNOT_USE_TRANSACTION" },
	{ (int)0x80103F15, "METAGEN NO_COMMIT_OPERATION" },
	{ (int)0x80103F16, "METAGEN OVER_MAX_HANDLER" },
	{ (int)0x80103F17, "METAGEN NO_MEMORY" },
	{ (int)0x80103F18, "METAGEN NO_HANDLER" },
	{ (int)0x80103F19, "METAGEN ADD_PROMOTER" },
	{ (int)0x80103F1A, "METAGEN SUBTRACT_PROMOTER" },
	{ (int)0x80103F1B, "METAGEN GET_DIR_ENT" },
	{ (int)0x80103F1C, "METAGEN INVALID_PROMOTE_INFORMATION" },
	{ (int)0x80103F1D, "METAGEN LONG_NAME" },
	{ (int)0x80103F1E, "METAGEN NOW_PROCESSING" },
	{ (int)0x80103F1F, "METAGEN NO_ITEMS" },
	{ (int)0x80103F20, "METAGEN GEN_CANCELED" },
	{ (int)0x80103F21, "METAGEN FS_OP" },
	{ (int)0x80103F22, "METAGEN FILE_NOT_OPEN" },
	{ (int)0x80103F23, "METAGEN FILE_OPEN" },
	{ (int)0x80103F24, "METAGEN SQL_NO_COND" },
	{ (int)0x80103F25, "METAGEN CANNOT_EXPLICIT_TRANSACTION" },
	{ (int)0x80103F26, "METAGEN INVALID_FILE" },
	{ (int)0x80103F27, "METAGEN NO_CORRESPONDED_PROMOTER" },
	{ (int)0x80103F28, "METAGEN NO_PRX" },
	{ (int)0x80103F29, "METAGEN REACH_DEPTH_LIMIT" },
	{ (int)0x80103F2A, "METAGEN GEN_SKIPPED" },
	{ 0, NULL }
};

const char *avchGetErrorString(int error)
{
	const AvchErrorName *entry;
	const char *name;

	if (error == 0)
		return "Success";
	name = "unknown error code";
	for (entry = s_errorNames; entry->code != 0; entry++) {
		if (entry->code == error)
			return entry->name;
	}
	if (((error >> 16) & 0xFFF) == 0x54) {
		if (g_mtpClientManager != NULL)
			name = g_mtpClientManager->GetErrorString(error);
		return name;
	}
	if ((SceUInt32)error < 0x80100000 || (SceUInt32)error > 0x8010FFFF)
		return name;
	switch (error & ~0xFF) {
	case (int)0x80105400:
		return "Video Export error code";
	case (int)0x80105300:
		return "Music Export error code";
	case (int)0x80103F00:
		return "Meta_gen error code";
	case (int)0x80103200:
		return "DBUtil Sqlite error code";
	case (int)0x80103100:
		return "DBUtil error code";
	case (int)0x80101A00:
		return "Photo Export error code";
	}
	return name;
}

AvContentHandlerDefault::AvContentHandlerDefault() : AvContentHandlerBase(NULL)
{
}

AvContentHandlerDefault::~AvContentHandlerDefault()
{
}
