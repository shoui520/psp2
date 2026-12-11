/*
 * SceAvContentHandler: what the handler knows about the host it is connected to
 * (0x81016B3A..0x81016E60). A host older than protocol 5.02.30 sends object metadata in the
 * old element and attribute names; the metadata parser and the specified-metadata request
 * translate for it. The file, class and method names are ours.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include "avch_internal.h"
#include "avch_mtp_client_manager.h"

/* the first host protocol version (major * 10000 + minor * 10) that speaks today's names */
#define AVCH_HOST_VERSION_CURRENT_METADATA	50230

static HostAvchHostInfo *s_instance;

/* the properties an old host knows, by its own names and ids; ends at a NULL name */
static HostAvchLegacyProperty s_legacyPropertyTable[] = {
	{"album", 1, HOST_AVCH_PROPERTY_TYPE_STRING, 26},
	{"artist", 2, HOST_AVCH_PROPERTY_TYPE_STRING, 25},
	{"bitrate", 5, HOST_AVCH_PROPERTY_TYPE_INT, 29},
	{"codecType", 7, HOST_AVCH_PROPERTY_TYPE_INT, 24},
	{"fileFormatType", 8, HOST_AVCH_PROPERTY_TYPE_INT, 23},
	{"copyright", 9, HOST_AVCH_PROPERTY_TYPE_STRING, 15},
	{"dateTimeCreated", 10, HOST_AVCH_PROPERTY_TYPE_DATETIME, 5},
	{"dateTimeEnd", 11, HOST_AVCH_PROPERTY_TYPE_DATETIME, 14},
	{"dateTimeOriginal", 12, HOST_AVCH_PROPERTY_TYPE_DATETIME, 0},
	{"dateTimeReleased", 44, HOST_AVCH_PROPERTY_TYPE_DATETIME, 16},
	{"dateTimeStart", 13, HOST_AVCH_PROPERTY_TYPE_DATETIME, 13},
	{"dateTimeUpdated", 14, HOST_AVCH_PROPERTY_TYPE_DATETIME, 6},
	{"duration", 17, HOST_AVCH_PROPERTY_TYPE_INT, 10},
	{"durationAvailable", 18, HOST_AVCH_PROPERTY_TYPE_INT, 47},
	{"explanation", 19, HOST_AVCH_PROPERTY_TYPE_STRING, 7},
	{"fileName", 20, HOST_AVCH_PROPERTY_TYPE_STRING, 41},
	{"hasLicense", 22, HOST_AVCH_PROPERTY_TYPE_BOOL, 44},
	{"hasPlayed", 23, HOST_AVCH_PROPERTY_TYPE_BOOL, 46},
	{"height", 24, HOST_AVCH_PROPERTY_TYPE_INT, 12},
	{"licenseType", 26, HOST_AVCH_PROPERTY_TYPE_INT, 45},
	{"marlinID", 27, HOST_AVCH_PROPERTY_TYPE_STRING, 0},
	{"name", 28, HOST_AVCH_PROPERTY_TYPE_STRING, 0},
	{"numOfAlbums", 29, HOST_AVCH_PROPERTY_TYPE_INT, 21},
	{"numOfItems", 30, HOST_AVCH_PROPERTY_TYPE_INT, 19},
	{"ohfiLicense", 32, HOST_AVCH_PROPERTY_TYPE_OHFI, 0},
	{"ohfiParent", 33, HOST_AVCH_PROPERTY_TYPE_OHFI, 17},
	{"ohfiCcFile", 48, HOST_AVCH_PROPERTY_TYPE_OHFI, 71},
	{"orientationType", 34, HOST_AVCH_PROPERTY_TYPE_INT, 18},
	{"parentalLevel", 35, HOST_AVCH_PROPERTY_TYPE_INT, 4},
	{"size", 37, HOST_AVCH_PROPERTY_TYPE_INT64, 8},
	{"statusType", 38, HOST_AVCH_PROPERTY_TYPE_INT, 9},
	{"subtitle", 39, HOST_AVCH_PROPERTY_TYPE_STRING, 3},
	{"title", 41, HOST_AVCH_PROPERTY_TYPE_STRING, 2},
	{"type", 42, HOST_AVCH_PROPERTY_TYPE_INT, 0},
	{"width", 43, HOST_AVCH_PROPERTY_TYPE_INT, 11},
	{"vitaMovieProfile", 47, HOST_AVCH_PROPERTY_TYPE_STRING, 66},
	{"<drm>", 41, HOST_AVCH_PROPERTY_TYPE_BOOL, 50},
	{NULL, 0, 0, 0}
};

HostAvchHostInfo *HostAvchHostInfo::GetInstance()
{
	if (s_instance == NULL)
		s_instance = new HostAvchHostInfo();
	return s_instance;
}

void HostAvchHostInfo::SetMtpClientManager(MtpClientManager *manager)
{
	m_mtpClientManager = manager;
}

void HostAvchHostInfo::Release()
{
	if (s_instance != NULL) {
		delete s_instance;
		s_instance = NULL;
	}
}

bool HostAvchHostInfo::IsLegacyHost()
{
	if (m_majorVersion == 0) {
		int ret;

		if (m_mtpClientManager == NULL)
			return false;
		ret = m_mtpClientManager->GetHostStatus(&m_status);
		if (ret >= 0) {
			m_majorVersion = m_status.version / 10000;
			m_minorVersion = m_status.version % 10000 / 10;
		}
		if (ret != 0)
			return false;
	}
	return m_status.version < AVCH_HOST_VERSION_CURRENT_METADATA;
}

bool HostAvchHostInfo::IsMetadataPropertyId(int id)
{
	if (avchIsThumbnailPropertyId(id))
		return false;
	return true;
}

int HostAvchHostInfo::GetLegacyPropertyId(int id)
{
	const HostAvchLegacyProperty *property;

	for (property = s_legacyPropertyTable; property->name != NULL; property++) {
		if (property->id == id)
			return property->legacyId;
	}
	return 0;
}

int avchConvertHostFolderType(int flags, bool *titleReplacementRequired)
{
	int type = 0;

	if ((flags & 0x2000000) != 0)
		type = 1;
	if ((flags & 0x1000000) != 0)
		type |= 2;
	if ((flags & 0x4000000) != 0)
		type |= 4;
	if ((flags & 0x100) != 0) {
		*titleReplacementRequired = true;
		type |= 0x20000;
	}
	if ((flags & 0x200) != 0) {
		*titleReplacementRequired = true;
		type |= 0x40000;
	}
	if ((flags & 0x10000) != 0) {
		*titleReplacementRequired = true;
		type |= 0x10000;
	}
	switch ((SceUInt8)flags) {
	case 1:
		type |= 0xA00;
		break;
	case 2:
		type |= 0xB00;
		break;
	case 4:
		type |= 0x500;
		break;
	case 5:
		type |= 0x600;
		break;
	case 6:
		type |= 0x700;
		break;
	case 7:
		type |= 0x400;
		break;
	case 8:
		type |= 0x800;
		break;
	case 10:
		*titleReplacementRequired = true;
		type |= 0x300;
		break;
	case 11:
		*titleReplacementRequired = true;
		type |= 0x200;
		break;
	case 12:
		*titleReplacementRequired = true;
		type |= 0x10;
		break;
	case 14:
		*titleReplacementRequired = true;
		type |= 0x8;
		break;
	case 15:
		*titleReplacementRequired = true;
		type |= 0x900;
		break;
	}
	return type;
}

int avchConvertHostCodecType(int type)
{
	switch (type) {
	case 1:
		return 20;
	case 2:
		return 21;
	case 3:
		return 22;
	case 4:
		return 19;
	case 5:
		return 23;
	case 6:
		return 24;
	case 7:
		return 25;
	case 8:
	case 10:
		return 12;
	case 9:
		return 13;
	case 11:
		return 14;
	case 12:
		return 11;
	case 13:
		return 10;
	case 14:
	case 15:
		return 15;
	case 16:
		return 16;
	case 17:
		return 1;
	case 18:
		return 2;
	case 19:
		return 3;
	case 20:
		return 4;
	case 21:
		return 5;
	case 22:
		return 7;
	case 23:
		return 8;
	case 24:
		return 9;
	case 27:
		return 6;
	}
	return 0;
}

int avchConvertHostFileFormatType(int type)
{
	switch (type) {
	case 1:
		return 0x4000B;
	case 20:
		return 0x30019;
	case 21:
		return 0x3001A;
	case 22:
		return 0x30018;
	case 28:
		return 0x20001;
	case 29:
		return 0x2000B;
	case 30:
		return 0x20002;
	case 31:
		return 0x20018;
	case 32:
		return 0x20005;
	case 50:
		return 0x4000C;
	case 52:
		return 0x20019;
	}
	return 0;
}
