/*
 * SceAvContentHandler (host_collabo/av_content_handler): the module's private declarations.
 *
 * SceHostAvch is exported by NID only and no record names its classes: the class and member
 * names here are ours (PLACEHOLDER), chosen to agree with the copy service's
 * (vsh/app/host_collabo/service). The property names and ids come from the module's own
 * property table.
 */
#pragma once

#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <datetime/datetime.h>
#include <std/map>
#include <thread/thread.h>
#include <file/localfile.h>
#include <memory/heap_allocator.h>
#include <std/list>
#include <std/memory>
#include <common/job_slots.h>
#include <job/job.h>
#include <dbutil/value.h>
#include <dbutil/connection.h>
#include <module/module.h>
#include <meta_gen/MDGenerator/md_generator.h>
#include <common/shared_ptr.h>
#include <common/ref_obj.h>
#include <libkernel/libkernel.h>
#include <mtp_client/mtp_client_lib.h>

/* a query's count that asks for all the objects */
#define AVCH_QUERY_COUNT_ALL		(-2)

/* the debug build's trace of the content cache; the release build keeps its loops only */
inline void avchCacheTrace(const char *format, ...)
{
}
#define AVCH_CACHE_TRACE(args)	avchCacheTrace args

/* avch_module.cpp */
int avchGetDeviceSize(const char *device, SceUInt64 *maxSize, SceUInt64 *freeSize);
void avchRunInitArray(void);
void avchRunFiniArray(void);

/* frees a buffer of the handler's: on its heap, or new[]'s without one (name ours) */
inline void avchFree(void *heap, void *buffer)
{
	if (heap != NULL)
		static_cast<paf::memory::HeapAllocator *>(heap)->sce_paf_free(buffer);
	else
		delete[] static_cast<char *>(buffer);
}

/* ... and allocates one the same way (name ours) */
inline void *avchAlloc(void *heap, SceSize size)
{
	if (heap != NULL)
		return static_cast<paf::memory::HeapAllocator *>(heap)->sce_paf_malloc(size);
	return new char[size];
}

/* avch_property.cpp: the UTF-8 name helpers */
void avchRemoveFileAndDir(const char *file, const char *dir);
/* "Invalid value returned. Considering to make assertion": a five-second countdown, no assertion
   (0x81012AA4; name ours) */
void avchWarnInvalidValue();
int avchGetCollaboContentType(int type);
int avchTruncateFileName(const paf::string &name, paf::string *out, SceSize outSize,
			 SceSize maxSize);
int avchTruncateFileNameKeepTwoExtensions(const paf::string &name, paf::string *out,
					  SceSize outSize, SceSize maxSize);
int avchGetUtf8CharCount(const paf::string &str, int maxChars, SceUInt32 *byteSize);
int avchTruncateUtf8(const paf::string &str, paf::string *out, int maxChars);
int avchCopyUtf8(const char *src, paf::string *out, SceSize maxSize);

/* whether id is a property the host knows, 0..77 (avch_item.cpp; name ours) */
bool avchIsValidPropertyId(int id);
/* whether id is one of the thumbnail's properties, 1 or 60..65 (avch_item.cpp; name ours) */
bool avchIsThumbnailPropertyId(int id);

/* avch_host_info.cpp: a property as an old host names it */
struct HostAvchLegacyProperty {
	const char *name;
	int legacyId;
	int type;
	int id;
};

class MtpClientManager;

/*
 * avch_host_info.cpp: the host the handler is connected to, made on first use. A host whose
 * protocol is older than 5.02.30 sends metadata in its old names (the names are ours).
 */
class HostAvchHostInfo {
public:
	HostAvchHostInfo() : m_mtpClientManager(NULL), m_majorVersion(0), m_minorVersion(0) {}

	static HostAvchHostInfo *GetInstance();
	static void Release();
	void SetMtpClientManager(MtpClientManager *manager);
	/* the host's version is read once, from the first connection that answers */
	bool IsLegacyHost();
	/* whether id is a property other than the thumbnail's */
	static bool IsMetadataPropertyId(int id);
	/* the old host's id for property id, 0 for one it does not know */
	static int GetLegacyPropertyId(int id);

	MtpClientManager *m_mtpClientManager;
	int m_majorVersion;
	int m_minorVersion;
	MtpClientStatus m_status;
};

/* the host's folder type flags as the database's folder type; sets *titleReplacementRequired
   for the folders whose title the console names */
int avchConvertHostFolderType(int flags, bool *titleReplacementRequired);
/* the host's codec and file format numbers as the database's */
int avchConvertHostCodecType(int type);
int avchConvertHostFileFormatType(int type);

/*
 * What the handler's calls return. The names are the module's own: its error-name table
 * (0x8104005C) prints them as "AVCH <NAME>".
 */
#define SCE_AVCH_ERROR_GENERIC_ERROR				((int)0x80103400)
#define SCE_AVCH_ERROR_NO_MEMORY				((int)0x80103401)
#define SCE_AVCH_ERROR_NOT_INITIALIZED				((int)0x80103402)
#define SCE_AVCH_ERROR_INVALID_ARGUMENT				((int)0x80103403)
#define SCE_AVCH_ERROR_NOT_SUPPORTED				((int)0x80103404)
#define SCE_AVCH_ERROR_HOST_NOT_FOUND				((int)0x80103405)
#define SCE_AVCH_ERROR_INTERNAL_ERROR				((int)0x80103406)
#define SCE_AVCH_ERROR_INITIALIZE_FAILED			((int)0x80103407)
#define SCE_AVCH_ERROR_INVALID_XML				((int)0x80103408)
#define SCE_AVCH_ERROR_INVALID_CONTENT				((int)0x80103409)
#define SCE_AVCH_ERROR_TOO_LARGE_SIZE				((int)0x8010340A)
#define SCE_AVCH_ERROR_BUSY					((int)0x8010340B)
#define SCE_AVCH_ERROR_ABORTED					((int)0x8010340C)
#define SCE_AVCH_ERROR_NO_FREE_SPACE				((int)0x8010340D)
#define SCE_AVCH_ERROR_HOST_NOT_READY				((int)0x8010340E)
#define SCE_AVCH_ERROR_ITEMCOUNT_LIMIT_EXCEEDED			((int)0x8010340F)
#define SCE_AVCH_ERROR_HOST_CONTENTFILE_WRITE_PROTECTED		((int)0x80103410)
#define SCE_AVCH_ERROR_HOST_CONTENTFOLDER_WRITE_PROTECTED	((int)0x80103411)
#define SCE_AVCH_ERROR_HOST_STORAGE_DISCONNECTED		((int)0x80103412)
#define SCE_AVCH_ERROR_LICENSE_AFTER_TIMELIMIT			((int)0x80103413)
#define SCE_AVCH_ERROR_LICENSE_BEFORE_TIMESTART			((int)0x80103414)
#define SCE_AVCH_ERROR_HOST_REGISTERED_CONSOLE_LIMIT_EXCEEDED	((int)0x80103415)
#define SCE_AVCH_ERROR_LOCAL_REGISTERED_CONSOLE_LIMIT_EXCEEDED	((int)0x80103416)
#define SCE_AVCH_ERROR_TOO_LONG_FILENAME			((int)0x80103417)
#define SCE_AVCH_ERROR_HOST_NOT_RESPOND				((int)0x80103418)
#define SCE_AVCH_ERROR_WIFI_UNAVAILABLE				((int)0x80103419)
#define SCE_AVCH_ERROR_PAUSED					((int)0x8010341C)
#define SCE_AVCH_ERROR_INVALID_PROCEDURE			((int)0x8010341D)
#define SCE_AVCH_ERROR_TOO_MANY_BG_COPY_TASKS			((int)0x8010341E)
#define SCE_AVCH_ERROR_INVALID_BG_COPY_DATA			((int)0x8010341F)
#define SCE_AVCH_INFO_GENERIC_WARNING				((int)0x00103400)
#define SCE_AVCH_INFO_MULTIPLE_INITIALIZED			((int)0x00103401)
#define SCE_AVCH_INFO_EMPTY_DATA				((int)0x00103402)
#define SCE_AVCH_INFO_LOW_BATTERY				((int)0x00103403)

/* the kind of value a property holds */
enum HostAvchPropertyType {
	HOST_AVCH_PROPERTY_TYPE_NONE = 0,
	HOST_AVCH_PROPERTY_TYPE_INT = 1,
	HOST_AVCH_PROPERTY_TYPE_INT64 = 2,
	HOST_AVCH_PROPERTY_TYPE_BOOL = 3,
	HOST_AVCH_PROPERTY_TYPE_DATETIME = 4,
	HOST_AVCH_PROPERTY_TYPE_STRING = 5,
	HOST_AVCH_PROPERTY_TYPE_BINARY = 6,
	HOST_AVCH_PROPERTY_TYPE_OHFI = 7,
	HOST_AVCH_PROPERTY_TYPE_UINT64 = 8
};

/*
 * The properties the module looks at by id, named after the property table's names; 73..76
 * are the database's own (names ours).
 */
enum HostAvchPropertyId {
	HOST_AVCH_PROPERTY_THUMBNAIL = 1,
	HOST_AVCH_PROPERTY_TITLE = 2,
	HOST_AVCH_PROPERTY_SUBTITLE = 3,
	HOST_AVCH_PROPERTY_PARENTAL_LEVEL = 4,
	HOST_AVCH_PROPERTY_TIME_CREATED = 5,
	HOST_AVCH_PROPERTY_TIME_MODIFIED = 6,
	HOST_AVCH_PROPERTY_DESCRIPTION = 7,
	HOST_AVCH_PROPERTY_CONTENT_SIZE = 8,
	HOST_AVCH_PROPERTY_CONTENT_STATUS = 9,
	HOST_AVCH_PROPERTY_DURATION = 10,
	HOST_AVCH_PROPERTY_WIDTH = 11,
	HOST_AVCH_PROPERTY_HEIGHT = 12,
	HOST_AVCH_PROPERTY_TIME_START = 13,
	HOST_AVCH_PROPERTY_TIME_LIMIT = 14,
	HOST_AVCH_PROPERTY_COPYRIGHT = 15,
	HOST_AVCH_PROPERTY_TIME_RELEASED = 16,
	HOST_AVCH_PROPERTY_OHFI_PARENT = 17,
	HOST_AVCH_PROPERTY_ORIENTATION = 18,
	HOST_AVCH_PROPERTY_FOLDER_TOTAL_NUM_OF_CONTENTS = 19,
	HOST_AVCH_PROPERTY_FOLDER_NUM_OF_CHILD_FOLDERS = 21,
	HOST_AVCH_PROPERTY_FORMAT = 23,
	HOST_AVCH_PROPERTY_CODEC = 24,
	HOST_AVCH_PROPERTY_ARTIST = 25,
	HOST_AVCH_PROPERTY_ALBUM = 26,
	HOST_AVCH_PROPERTY_HOST_FILE_NAME = 41,
	HOST_AVCH_PROPERTY_HAS_LICENSE = 44,
	HOST_AVCH_PROPERTY_LICENSE_TYPE = 45,
	HOST_AVCH_PROPERTY_HAS_PLAYED = 46,
	HOST_AVCH_PROPERTY_DURATION_AVAILABLE = 47,
	HOST_AVCH_PROPERTY_IS_TITLE_REPLACEMENT_REQUIRED = 48,
	HOST_AVCH_PROPERTY_FOLDER_TYPE = 49,
	HOST_AVCH_PROPERTY_IS_DRM = 50,
	HOST_AVCH_PROPERTY_IS_COPY_PROHIBITED = 51,
	HOST_AVCH_PROPERTY_CONSOLE_NUM_OF_MAX = 55,
	HOST_AVCH_PROPERTY_CONSOLE_NUM_OF_CURRENT = 56,
	HOST_AVCH_PROPERTY_THUMBNAIL_SOURCE_TYPE = 60,
	HOST_AVCH_PROPERTY_THUMBNAIL_ORIENTATION = 61,
	HOST_AVCH_PROPERTY_THUMBNAIL_WIDTH = 62,
	HOST_AVCH_PROPERTY_THUMBNAIL_HEIGHT = 63,
	HOST_AVCH_PROPERTY_THUMBNAIL_CODEC = 64,
	HOST_AVCH_PROPERTY_THUMBNAIL_ASPECT_RATIO = 65,
	HOST_AVCH_PROPERTY_VITA_MOVIE_PROFILE = 66,
	HOST_AVCH_PROPERTY_ID_MAX = 67,
	HOST_AVCH_PROPERTY_LICENSE_ID = 68,
	HOST_AVCH_PROPERTY_MARLIN_ID = 69,
	HOST_AVCH_PROPERTY_AVCH_ID = 70,
	HOST_AVCH_PROPERTY_CC_FILE_ID = 71,
	HOST_AVCH_PROPERTY_CONTENT_PATH = 73,
	HOST_AVCH_PROPERTY_ICON_PATH = 74,
	HOST_AVCH_PROPERTY_ICON_OFFSET = 75,
	HOST_AVCH_PROPERTY_ICON_SIZE = 76
};

/* an entry of the property table: the name the host knows a property by */
struct HostAvchPropertyInfo {
	const char *name;
	int id;
	int type;
};

/* one property's value, of the kind its type says */
class HostAvchPropertyValue {
public:
	HostAvchPropertyValue();
	explicit HostAvchPropertyValue(void *heap);
	__attribute__((noinline)) HostAvchPropertyValue(const HostAvchPropertyValue &other);

	~HostAvchPropertyValue()
	{
	}

	HostAvchPropertyValue &operator=(const HostAvchPropertyValue &other);

	int Clear();
	int SetInt(int id, const SceInt32 *value);

	/* the type of property id, 0 for an unknown id */
	static int GetPropertyType(int id);
	/* the name of property id, "" for an unknown id */
	static const char *GetPropertyName(int id);

	union {
		SceInt64 m_int64;
		SceInt32 m_int;
		bool m_bool;
	};
	paf::datetime::DateTime m_dateTime;
	paf::string m_string;
	paf::vector<SceUInt8, dbutil::Allocator<SceUInt8> > m_binary;
	int m_id;
	int m_type;
};

/* Sony calls a property list's clear out of line */
PAF_VECTOR_NOINLINE_CLEAR(HostAvchPropertyValue, dbutil::Allocator<HostAvchPropertyValue>)

/* the properties of an object */
typedef paf::vector<HostAvchPropertyValue, dbutil::Allocator<HostAvchPropertyValue> >
	HostAvchPropertyValueList;

class HostAvchPropertyList {
public:
	HostAvchPropertyList()
	{
	}

	explicit HostAvchPropertyList(const dbutil::Allocator<HostAvchPropertyValue> &alloc)
		: m_values(alloc)
	{
	}

	int Get(int id, HostAvchPropertyValue *value) const;
	int Add(const HostAvchPropertyValue &value);

	paf::vector<HostAvchPropertyValue, dbutil::Allocator<HostAvchPropertyValue> > m_values;
};

/*
 * avch_item.cpp: a property value built from nothing, then given one value of one type
 * (0x810127EA..0x81012876; the class, member and method names are ours). Its constructor
 * builds the value as a whole object, so the value is a member, not a base.
 */
class HostAvchPropertyVar {
public:
	HostAvchPropertyVar();

	void Clear();
	void SetInt(int id, SceInt32 value);
	void SetInt64(int id, SceInt64 value);
	void SetString(int id, const paf::string &value);
	void SetBool(int id, bool value);
	void SetDateTime(int id, const paf::datetime::DateTime &value);
	void SetOhfi(int id, SceUInt64 value);
	void SetUInt64(int id, SceUInt64 value);

	HostAvchPropertyValue m_value;
};

/*
 * avch_item.cpp: gives a property value someone else owns one value of one type, after
 * clearing it (0x81012876..0x810128E2; the class and method names are ours)
 */
class HostAvchPropertySetter {
public:
	explicit HostAvchPropertySetter(HostAvchPropertyValue *value);

	void SetString(int id, const char *value);
	void SetInt(int id, SceInt32 value);
	void SetInt64(int id, SceInt64 value);

	HostAvchPropertyValue *m_value;
};

/* avch_metadata_dumper.cpp: an object's properties as the debug build prints them */
class VarMetadataDumper : public HostAvchPropertyValue {
public:
	explicit VarMetadataDumper(const HostAvchPropertyValue &value);

	~VarMetadataDumper()
	{
	}

	__attribute__((noinline)) void dump() const;
};

class VarMetadataMultiDumper : public HostAvchPropertyList {
public:
	explicit VarMetadataMultiDumper(const HostAvchPropertyList &list);

	~VarMetadataMultiDumper()
	{
	}

	__attribute__((noinline)) void dump() const;
};

void avchDumpPropertyValue(const HostAvchPropertyValue &value);
void avchDumpPropertyList(const HostAvchPropertyList &list);
const char *avchGetErrorString(int error);

/* what a copy reports as it goes */
class HostAvchProgressInfo {
public:
	HostAvchProgressInfo();

	int GetProperty(int id, HostAvchPropertyValue *value) const;

	void *m_userdata;
	paf::vector<SceUInt64> m_stats;
	HostAvchPropertyList m_properties;
};

typedef int (*HostAvchProgressCallback)(int event, int arg, HostAvchProgressInfo *info);
typedef bool (*HostAvchCancelCallback)(void *userdata);

/* the callbacks of a call that runs in the background: its progress, and whether to stop */
class HostAvchCallbackParam {
public:
	HostAvchCallbackParam() : m_progressCb(NULL), m_progressArg(NULL), m_cancelCb(NULL),
				  m_cancelArg(NULL)
	{
	}

	HostAvchProgressCallback m_progressCb;
	void *m_progressArg;
	HostAvchCancelCallback m_cancelCb;
	void *m_cancelArg;
};

/* asks the host for an object's properties */
class HostAvchMetadataRequest {
public:
	explicit HostAvchMetadataRequest(SceUInt64 ohfi);

	SceUInt64 m_ohfi;
	paf::vector<int> m_propertyIds;
	HostAvchCallbackParam m_callback;
};

/* names the object a background call is about */
class HostAvchObjectRequest {
public:
	explicit HostAvchObjectRequest(SceUInt64 ohfi);

	SceUInt64 m_ohfi;
	HostAvchCallbackParam m_callback;
};

/* what importObjects() gives back: the imported file's id and where it was put (names ours) */
class HostAvchImportResult {
public:
	SceUInt64 m_id;
	paf::string m_path;
};

/* the content cache's size: objects per block, and blocks (names ours) */
class HostAvchCacheParam {
public:
	HostAvchCacheParam();

	SceUInt32 m_blockSize;
	SceUInt32 m_numBlocks;
};

/* the content kinds a call covers, and how */
class HostAvchFlags {
public:
	HostAvchFlags();

	bool IsContentType(int type) const;
	HostAvchFlags &SetContentType(int type);
	HostAvchFlags &Set(SceUInt32 bits);
	HostAvchFlags &SetSkipExisting(bool enable);
	HostAvchFlags &SetUnknownFolder(bool enable);
	HostAvchFlags &SetRegisterOnly(bool enable);

	SceUInt32 m_bits;
};

/* the object kinds, as HostAvchObjectInfo::m_kind */
#define AVCH_KIND_FOLDER		1
#define AVCH_KIND_PHOTO			2
#define AVCH_KIND_MUSIC			3
#define AVCH_KIND_VIDEO			4

/* an object on the host: what it is, where it is and its properties */
class HostAvchObjectInfo {
public:
	HostAvchObjectInfo();
	__attribute__((noinline)) HostAvchObjectInfo(const HostAvchObjectInfo &other);

	~HostAvchObjectInfo()
	{
	}

	__attribute__((noinline)) int GetProperty(int id, HostAvchPropertyValue *value) const;
	bool IsTitleReplacementRequired() const;
	int GetFolderType() const;

	int m_kind;
	SceUInt64 m_ohfi;
	SceUInt64 m_ohfiParent;
	bool m_isNew;
	int m_status;
	paf::string m_title;
	paf::string m_path;
	HostAvchPropertyList m_properties;
};

/* an object that may have been given a folder type of its own */
class HostAvchFolderInfo : public HostAvchObjectInfo {
public:
	HostAvchFolderInfo();

	bool HasFolderType() const;
	/* gives the folder the folder type *type (SceHostAvch 0xCE46651F; name ours) */
	int SetFolderType(const int *type);

	bool m_hasFolderType;
};

/*
 * An object's ohfi carries its kind in its high word, and the group of the folder it was listed
 * from: the folder's type 1, 2 or 7 (names ours).
 */
#define HOST_AVCH_OHFI_FOLDER		0x0000000200000000ULL
#define HOST_AVCH_OHFI_PHOTO		0x0000000400000000ULL
#define HOST_AVCH_OHFI_MUSIC		0x0000000800000000ULL
#define HOST_AVCH_OHFI_VIDEO		0x0000001000000000ULL
#define HOST_AVCH_OHFI_GROUP_1		0x0000002000000000ULL
#define HOST_AVCH_OHFI_GROUP_2		0x0000004000000000ULL
#define HOST_AVCH_OHFI_GROUP_3		0x0000008000000000ULL
#define HOST_AVCH_OHFI_DRM		0x0001000000000000ULL
#define HOST_AVCH_OHFI_CC		0x0002000000000000ULL

/* the group bits of ohfi as 1..3, 0 for none (avch_item.cpp; name ours) */
int avchGetOhfiGroup(SceUInt64 ohfi);
/* the lowest of bits 33..36 of ohfi as 1..4, 0 for none: the storage the object is on
   (avch_item.cpp; name ours) */
int avchGetOhfiStorage(SceUInt64 ohfi);
/* the handle the host knows its storage root by */
#define AVCH_ROOT_OHFI		170

/* the host's handle as an object: its storages are the root (name ours) */
SceUInt64 avchHandleToOhfi(SceUInt32 handle);

/*
 * avch_item.cpp: the object the metadata parser fills from a document's element, with the
 * element's type attribute (names ours)
 */
class HostAvchMetadataObject : public HostAvchObjectInfo {
public:
	HostAvchMetadataObject() : m_type(0) {}

	void Clear();

	int m_type;
};

/* the param element type that sets a value, and the origin of the power settings */
#define AVCH_HOST_PARAM_TYPE_SET	1
#define AVCH_HOST_PARAM_POWER		3

/* avch_item.cpp: a host setting a document's param element gives (names ours) */
/* the types of HostAvchCapability's value (names ours) */
#define HOST_AVCH_CAPABILITY_NONE	0
#define HOST_AVCH_CAPABILITY_INT	1
#define HOST_AVCH_CAPABILITY_INT64	2
#define HOST_AVCH_CAPABILITY_BOOL	3
#define HOST_AVCH_CAPABILITY_DATE_TIME	4
/* the capability avchGetCapability answers itself: the host takes the background copy */
#define HOST_AVCH_CAPABILITY_BG_COPY	10

/* one capability of the host avchGetCapability answers (names ours) */
class HostAvchCapability {
public:
	HostAvchCapability();
	HostAvchCapability(const HostAvchCapability &other);
	HostAvchCapability &operator=(const HostAvchCapability &other);

	int m_id;
	int m_type;			/* HOST_AVCH_CAPABILITY_* */
	union {
		SceInt64 m_int64;
		SceInt32 m_int;
		bool m_bool;
	};
	paf::datetime::DateTime m_dateTime;
};

/* the 16 bytes that name this console to the host (export D27FCD3B; name ours) */
class HostAvchDeviceId {
public:
	HostAvchDeviceId();

	SceUInt8 m_data[16];
};

/* a four-byte value the application copies (exports 4608ED6B, 3F5884F9; name ours) */
class HostAvchVersion {
public:
	HostAvchVersion(const HostAvchVersion &other);
	HostAvchVersion &operator=(const HostAvchVersion &other);

	SceUInt8 m_data[4];
};

class HostAvchHostParam {
public:
	HostAvchHostParam(int type, int id, int index, int value);

	int m_id;
	int m_index;
	SceUInt64 m_value;
};

/*
 * avch_item.cpp: the settings the host's param elements give, by the param's origin. Only the
 * power settings (origin 3) and the setting override (origin 9, which the MTP setting query
 * answers with "on" without asking the host) are read; the other names are ours, from the
 * values' layout and defaults. Origin 6 has no param that sets it.
 */
class HostAvchHostConfig {
public:
	HostAvchHostConfig();

	int m_powerMode;		/* 1: copy on battery, 2: never on battery, else by level */
	int m_powerSubMode;
	int m_minBatteryLevel;		/* percent */
	int m_timeoutMode;		/* origin 1 */
	int m_timeout;			/* 15000 by default */
	int m_notifyMode;		/* origin 2 */
	int m_notifyLevel;
	int m_retryMode;		/* origin 4 */
	int m_retryTimeout;		/* 15000 by default */
	SceUInt64 m_reservedSize;	/* origin 5 */
	SceUInt64 m_reservedLimit;
	int m_option;			/* origin 7 */
	int m_flags;			/* origin 8 */
	int m_settingOverride;		/* origin 9 */
};

/* av_content_handler_base.cpp: the host's settings, and a param element's setting */
HostAvchHostConfig *avchGetHostConfig();
int avchSetHostParam(const HostAvchHostParam &param);

/* whether ohfi carries a group, the export 303CF92B (avch_item.cpp; name ours) */
bool avchHasOhfiGroup(SceUInt64 ohfi);

typedef void (*HostAvchItemCallback)(const HostAvchObjectInfo &item, void *userdata);
/* what the metadata parser hands each object to; the receiver may fill in its parent */
typedef void (*HostAvchObjectCallback)(HostAvchObjectInfo &object, void *userdata);

/* how a folder's contents are browsed (the field names are guesses: PLACEHOLDER) */
class HostAvchBrowseParam {
public:
	__attribute__((noinline)) HostAvchBrowseParam();
	explicit HostAvchBrowseParam(const HostAvchFolderInfo &target);
	HostAvchBrowseParam(const HostAvchBrowseParam &other);

	SceUInt64 m_ohfi;		/* the folder the search starts from, 170 by default */
	int m_offset;
	int m_count;			/* the objects one query lists */
	int m_retryCount;
	HostAvchCancelCallback m_cancelCb;
	void *m_cancelArg;
	int m_maxCount;			/* the search stops once this many are found */
	HostAvchFolderInfo m_target;	/* the folder searched for: its folder type (49) */
};

/*
 * An object as a query's raw item callback is handed it: its kind, handles and title only
 * (vtable 0x8103EC38). The class name is ours.
 */
class HostAvchItemInfo {
public:
	HostAvchItemInfo(int kind, SceUInt64 ohfi, SceUInt64 ohfiParent, const paf::string &title);

	virtual ~HostAvchItemInfo()
	{
	}

	int m_kind;
	SceUInt64 m_ohfi;
	SceUInt64 m_ohfiParent;
	paf::string m_title;
};

typedef void (*HostAvchRawItemCallback)(const HostAvchItemInfo *item, void *userdata);

/* what a cell source asks the host for */
class HostAvchQueryParam {
public:
	HostAvchQueryParam();
	HostAvchQueryParam(SceUInt64 ohfi, int offset, int count);
	HostAvchQueryParam(const HostAvchQueryParam &other);

	SceUInt64 m_ohfi;
	int m_offset;
	int m_count;
	HostAvchRawItemCallback m_rawItemCb;
	HostAvchItemCallback m_itemCb;
	void *m_itemArg;
	HostAvchCancelCallback m_cancelCb;
	void *m_cancelArg;
	HostAvchBrowseParam m_browse;
	bool m_countOnly;		/* count the objects only; the content cache reads them */
	bool m_excludeFolders;		/* the count leaves the folder's child folders out */
	bool m_refresh;			/* the host lists the folder again first */
};

/* what avchSearchObject looks for: a name under an object (names ours) */
class HostAvchSearchQuery {
public:
	HostAvchSearchQuery();

	SceUInt64 m_ohfi;
	paf::string m_name;
	int m_flags;		/* what the name is matched against: bits 0..6 */
};

/* what avchSearchObject found: the object, and how many (names ours) */
class HostAvchSearchResult {
public:
	SceUInt64 m_ohfi;
	int m_count;
};

/*
 * What a stage filter is called with: its argument, the stage, and the property ids the status
 * is to report at that stage, which the filter fills (names ours).
 */
class HostAvchFilterParam {
public:
	HostAvchFilterParam(void *userdata, int stage, paf::vector<int> *propertyIds);

	void *m_userdata;
	int m_stage;
	paf::vector<int> *m_propertyIds;
};

typedef void (*HostAvchFilterFunc)(HostAvchFilterParam *param);

/* a callback and its argument */
class HostAvchCallback {
public:
	HostAvchCallback(void *func, void *userdata);

	void *m_func;
	void *m_userdata;
};

/* the filter the handler runs at one stage of a copy (none until export 2B38AEB4 sets one) */
class HostAvchStageFilter {
public:
	HostAvchStageFilter() : m_callback(NULL, NULL)
	{
	}

	HostAvchCallback m_callback;
};

/* hands the application the cleanup job's state to keep (it gives it back at the next start) */
typedef void (*HostAvchCleanupSaveCallback)(const void *contextData, void *arg);

/*
 * What the cleanup job ("SceAvchCleanupJob") runs with: the state it saved last time
 * ("CleanupContextData", 1024 bytes ending with a checksum) and where it saves the new one.
 */
class HostAvchCleanupParam {
public:
	HostAvchCleanupParam(HostAvchCleanupSaveCallback saveCb, void *saveArg);
	HostAvchCleanupParam(const HostAvchCleanupParam &other);

	HostAvchCleanupSaveCallback m_saveCb;
	void *m_saveArg;
	SceUInt8 m_contextData[1024];
};

/* what a folder handler's calls answer */
enum HostAvchHandlerStatus {
	HOST_AVCH_STATUS_OK = 1,
	HOST_AVCH_STATUS_OVERWRITE = 3,
	HOST_AVCH_STATUS_ERROR = 4,
	HOST_AVCH_STATUS_SKIP = 5,
	/* the handler leaves the step to the module */
	HOST_AVCH_STATUS_DEFAULT = 0x101
};

/* how many items a folder handler takes at once when it does not say */
#define HOST_AVCH_DEFAULT_MAX_ITEM_COUNT	10
/* what onFolderEntered's maximum holds until the handler sets it (name ours) */
#define HOST_AVCH_MAX_ITEM_COUNT_UNSET		0xFFFFFFFEu

/*
 * HostAvchItem::m_conflictResult: the item is skipped, kept beside the same-named object
 * (name ours: neither skipped nor overwriting), or overwrites it
 */
#define AVCH_CONFLICT_SKIP		1
#define AVCH_CONFLICT_RENAME		2
#define AVCH_CONFLICT_OVERWRITE		3

/* a folder's status before the folder handler was asked about it (name ours) */
#define HOST_AVCH_FOLDER_STATUS_UNKNOWN		0x102


/* what onFolderInitialize is told (names ours) */
class HostAvchHandlerInitInfo {
public:
	dbutil::Connection *m_connection;	/* the handler's database */
};

/* the property indices a copy reads, which onFolderInitialize may add to (names ours) */
class HostAvchPropertyRequest {
public:
	paf::vector<int> *m_folderIndices;
	paf::vector<int> *m_itemIndices;
};

/* what onFolderConflictCheck is told about a folder a copy files items in (names ours) */
class HostAvchFolderLookupInfo {
public:
	HostAvchFolderLookupInfo() : m_ohfi((SceUInt64)-1), m_kind(1)
	{
	}

	~HostAvchFolderLookupInfo()
	{
	}

	SceUInt64 m_ohfi;
	int m_kind;				/* 1: a folder of the request, 0: a loose object's */
	HostAvchPropertyValueList m_properties;	/* the folder's, those the status reports */
};

/* what onFolderEntered is told about a folder a copy goes into (names ours) */
class HostAvchFolderPrepareInfo {
public:
	HostAvchFolderPrepareInfo() : m_ohfi((SceUInt64)-1), m_kind(1), m_itemCount(0)
	{
	}

	~HostAvchFolderPrepareInfo()
	{
	}

	SceUInt64 m_ohfi;
	int m_kind;
	SceUInt32 m_itemCount;			/* the objects the folder holds */
	HostAvchPropertyValueList m_properties;
};

/* what onFolderEntered answers besides its status (names ours) */
class HostAvchFolderPrepareOption {
public:
	HostAvchFolderPrepareOption() : m_maxItemCount(HOST_AVCH_MAX_ITEM_COUNT_UNSET), m_whole(false)
	{
	}

	SceUInt32 m_maxItemCount;	/* a folder holding more is copied as one object */
	bool m_whole;			/* the folder is copied as one object */
};

/* what onFolderTerminate is given; the module fills nothing in (names ours) */
class HostAvchHandlerTermInfo {
public:
	int m_reserved;
};

/* what getNumOfOverallCopyItems is told (names ours) */
class HostAvchFolderCountInfo {
public:
	const paf::vector<SceUInt64> *m_objects;	/* the copy's request */
};

/* what onFolderRegister is told about a folder a copy files items in (names ours) */
class HostAvchFolderRegisterInfo {
public:
	SceUInt64 m_parentListId;
	int m_kind;			/* the copy's: 1 import, 2 copy */
};

/* what onContentRegistered is told about an item a folder copy filed (names ours) */
class HostAvchCopiedItemInfo {
public:
	SceUInt64 m_srcHandle;
	int m_kind;			/* as HostAvchFolderRegisterInfo's */
	SceUInt64 m_ohfi;		/* the object the copy registered, or the one a skipped item left */
	SceUInt64 m_listId;
};

/* what onContentConflictCheck is told about an item a folder copy files (names ours) */
class HostAvchContentLookupInfo {
public:
	HostAvchContentLookupInfo() : m_srcHandle((SceUInt64)-1), m_kind(1)
	{
	}

	~HostAvchContentLookupInfo()
	{
	}

	SceUInt64 m_srcHandle;
	int m_kind;				/* as HostAvchFolderRegisterInfo's */
	HostAvchPropertyValueList m_properties;	/* the item's, those the status reports */
};

/* what onContentConflictCheck answers: the content the item is a copy of (names ours) */
class HostAvchContentConflict {
public:
	HostAvchContentConflict() : m_ohfi((SceUInt64)-1)
	{
	}

	~HostAvchContentConflict()
	{
	}

	SceUInt64 m_ohfi;			/* -1: none */
	paf::string m_name;
};
struct ContentOperationEntry;
struct ContentOperation;

/*
 * What the application gives the handler to file copied content (export 0x4C3A3F7E is the
 * folder handler's vtable): the application derives from it and implements the pure calls.
 */
class HostAvchBaseHandler {
public:
	virtual ~HostAvchBaseHandler()
	{
	}

	virtual int onFolderInitialize(const HostAvchHandlerInitInfo *info,
				       HostAvchPropertyRequest *request) = 0;
	virtual int onFolderTerminate(HostAvchHandlerTermInfo *info) = 0;
};

class HostAvchFolderHandler : public HostAvchBaseHandler {
public:
	virtual ~HostAvchFolderHandler()
	{
	}

	virtual int onFolderEntered(const HostAvchFolderPrepareInfo *info,
				    HostAvchFolderPrepareOption *option);
	virtual int getNumOfOverallCopyItems(const HostAvchFolderCountInfo *info, int *count);
	virtual int onFolderConflictCheck(const HostAvchFolderLookupInfo *info, SceInt64 *listId);
	virtual int onContentConflictCheck(const HostAvchContentLookupInfo *info,
					   HostAvchContentConflict *conflict);
	virtual int onFolderRegister(const HostAvchFolderRegisterInfo *info, SceInt64 *listId);
	virtual int onContentRegistered(const HostAvchCopiedItemInfo *info, SceInt64 *itemId);
};

/* the handler's job queues: the priority and stack of each */
class HostAvchJobQueueParam {
public:
	HostAvchJobQueueParam();

	bool m_createQueues;			/* false: the queues below are used where given */
	int m_priority[4];
	SceSize m_stackSize[4];
	paf::job::JobQueue *m_queues[4];	/* the caller's own */
};

/*
 * What the handler is set up with (1124 bytes; the init export copies it into the handler).
 * The module loads and cleanup choices are read in TU1/TU2 (0x8100232C, 0x8100457E, 0x81012ADC).
 */
class HostAvchInitParam {
public:
	HostAvchInitParam();

	int m_contentType;
	dbutil::Connection *m_connection;	/* a database already open, else NULL */
	bool m_loadSqlite;
	bool m_loadDbutil;
	bool m_loadBxce;
	bool m_useMetagen;			/* loads vs0:vsh/common/mms/meta_gen.suprx */
	bool m_loadMtpClient;
	bool m_loadContentOperation;
	bool m_loadNp;
	bool m_removeTempDir;			/* "<root>temp/avch/" at init */
	bool m_runCleanup;			/* starts "SceAvchCleanupJob" */
	void *m_heap;				/* the context scePafMallocWithContext takes */
	HostAvchCacheParam m_cacheParam;	/* the content cache manager's */
	HostAvchJobQueueParam m_jobQueue;
	int m_metagenManualTx;			/* metagen SessionConfig: manual transactions */
	int m_option;				/* 0 by default; no reader found */
	HostAvchCleanupParam m_cleanup;
};

/* which cached object to wait for, and how long: timeout per wait, retryCount waits at most */
struct HostContentCacheRequest {
	SceUInt64 parentOhfi;
	int index;
	HostAvchCancelCallback cancelCb;
	void *cancelArg;
	int timeout;
	SceUInt32 retryCount;
};

/* an object the content cache read from the host (name ours) */
class HostContentCacheObject : public paf::common::RefObj {
public:
	explicit HostContentCacheObject(const HostAvchObjectInfo &info) : m_info(info), m_cached(true)
	{
	}

	virtual ~HostContentCacheObject()
	{
	}

	HostAvchObjectInfo m_info;
	bool m_cached;
};

PAF_VECTOR_INLINE_DTOR(paf::intrusive_ptr<HostContentCacheObject>)
PAF_VECTOR_NOINLINE_PUSH_BACK(paf::intrusive_ptr<HostContentCacheObject>,
			      paf::allocator<paf::intrusive_ptr<HostContentCacheObject> >)

/* a folder position the content cache reads from: the folder and an index in it (name ours) */
struct HostContentCacheKey {
	bool operator==(const HostContentCacheKey &other) const
	{
		return folder == other.folder && index == other.index;
	}

	SceUInt64 folder;
	SceUInt32 index;
};

/*
 * One block of the content cache: blockSize objects of one folder from m_start on
 * ("SceHostContentCacheBlk"). Only m_targetFolder is Sony's name (an assert prints it).
 */
class HostContentCacheBlock : public paf::common::RefObj {
public:
	enum State {
		STATE_EMPTY = 0,
		STATE_LOADING = 1,
		STATE_CANCELED = 2,
		STATE_DONE = 3
	};

	HostContentCacheBlock(int id, const HostAvchCacheParam &param);
	virtual ~HostContentCacheBlock();

	void clear();
	/* object is the one at index of folder; -1 once the block is full */
	int insert(SceUInt64 folder, SceUInt32 index,
		   paf::intrusive_ptr<HostContentCacheObject> object);
	paf::intrusive_ptr<HostContentCacheObject> get(SceUInt32 index);

	/* the job reading the block stopped; the waiters may look again */
	void finish(int state)
	{
		paf::thread::MutexLock lock(&m_mutex);
		int newState = STATE_EMPTY;

		if (m_objects.size() != 0) {
			m_ready = true;
			newState = state;
		}
		m_state = newState;
		m_cond.Notify();
	}

	void setStart(SceUInt32 start)
	{
		paf::thread::MutexLock lock(&m_mutex);

		m_start = start;
	}

	int m_id;
	bool m_ready;
	SceUInt32 m_start;
	SceUInt32 m_last;
	paf::vector<paf::intrusive_ptr<HostContentCacheObject> > m_objects;
	paf::thread::Mutex m_mutex;
	paf::thread::Cond m_cond;
	SceUInt32 m_size;
	SceUInt64 m_targetFolder;
	int m_state;
};

PAF_LIST_INLINE_DTOR(paf::intrusive_ptr<HostContentCacheBlock>)
/* the cache's block list erases inline (getBlock); Sony kept no copy of it */
namespace paf {
template<> __attribute__((always_inline)) inline
list<intrusive_ptr<HostContentCacheBlock>, allocator<intrusive_ptr<HostContentCacheBlock> > >::iterator
list<intrusive_ptr<HostContentCacheBlock>, allocator<intrusive_ptr<HostContentCacheBlock> > >::erase(
	iterator where)
{
	_Node *node = where.node;
	_Node *next = node->next;

	node->next->prev = node->prev;
	node->prev->next = node->next;
	destroy(&node->value);
	PAF_NODE_FREE(node);
	--count;
	return iterator(next);
}
}
PAF_LIST_INLINE_DTOR(HostContentCacheKey)
PAF_LIST_INLINE_DTOR(int)

class HostContentCacheJob;

/*
 * The content cache ("SceHostContentCacheMgr"): a few blocks of host objects around what the
 * application shows, the least used one read again from the host when it asks for another
 * part of the folder. Only checkUpdating and cbJobCancelled are Sony's names (asserts).
 */
class HostContentCacheMgr {
public:
	typedef paf::list<paf::intrusive_ptr<HostContentCacheBlock> > BlockList;

	explicit HostContentCacheMgr(const HostAvchCacheParam &param);
	~HostContentCacheMgr();

	/* waits until the cache has read the object request names (0x8100F1D2) */
	int waitForObject(const HostContentCacheRequest &request);
	/* the cache lists parentOhfi from now on; refresh (or another folder) drops what it read */
	void setParent(SceUInt64 parentOhfi, bool refresh);
	/* the folder has count objects; another count drops what the cache read */
	void setCount(SceUInt64 parentOhfi, int count);
	/* asks for the object at index in parentOhfi (count is not read) */
	void requestObject(SceUInt64 parentOhfi, int count, int index);
	/* the object at index in parentOhfi once read, else NULL */
	paf::intrusive_ptr<HostContentCacheObject> findObject(SceUInt64 parentOhfi, int index);
	/* the cache no longer lists a folder */
	void clearParent();
	/* drops every block and request (the host reset) */
	void clear();

	static void cbJobCancelled(HostContentCacheJob *job, void *userdata);
	static void cbJobRemoved(uint32_t slot, paf::common::SharedPtr<paf::job::JobItem> job,
				 void *userdata);

private:
	int createBlocks();
	int startJob(SceUInt64 folder, SceUInt32 index,
		     paf::intrusive_ptr<HostContentCacheBlock> block);
	/* a job reads the block of index already */
	bool isRequested(SceUInt64 folder, SceUInt32 index);
	/* from it on: the position of the block holding index, -1 (it at the end) without one */
	int findBlock(SceUInt64 folder, SceUInt32 index, BlockList::iterator &it);
	/* reads key's block into victim unless a block has it or a job reads it */
	int checkUpdating(const HostContentCacheKey &key, BlockList::iterator &victim);
	__attribute__((noinline)) void dumpBlocks();
	void dumpRequests()
	{
		paf::list<HostContentCacheKey>::iterator end = m_requests.end();

		for (paf::list<HostContentCacheKey>::iterator it = m_requests.begin(); it != end;
		     ++it)
			AVCH_CACHE_TRACE(("request %llx %u\n", it->folder, it->index));
	}
	/* the block holding index, moved to the front; a block read for it without one */
	paf::intrusive_ptr<HostContentCacheBlock> getBlock(SceUInt64 folder, SceUInt32 index);
	int waitForBlock(const HostContentCacheRequest &request,
			 paf::intrusive_ptr<HostContentCacheBlock> block);

	paf::thread::RMutex m_lock;
	int m_direction;		/* 1 while the application moves down the folder, else -1 */
	SceUInt32 m_lastIndex;
	int m_count;
	SceUInt64 m_parent;
	BlockList m_blocks;		/* the most recently used first */
	paf::list<HostContentCacheKey> m_requests;	/* the blocks jobs read now */
	HostAvchCacheParam m_param;
	paf::common::JobSlots m_jobSlots;
	SceUInt64 m_unusedFolder;	/* nothing reads these two */
	paf::list<int> m_unusedList;
	paf::thread::RMutex m_accessLock;	/* "SceHostContentCacheAccess"; nothing takes it */
};

class MetagenSession;

/*
 * A file the handler wrote for an id (the maps' values; slots 7 and 8 remove or register it):
 * importObjects() stores the file, a zero size and the host object it came from.
 */
class HostAvchFileRecord {
public:
	paf::string m_path;
	SceUInt64 m_size;
	SceUInt64 m_ohfi;
};

/* a cancel check and its argument, as the handler hands it to its jobs */
class HostAvchCancelCheck {
public:
	HostAvchCancelCheck(HostAvchCancelCallback func, void *userdata)
		: m_func(func), m_userdata(userdata)
	{
	}

	HostAvchCancelCallback m_func;
	void *m_userdata;
};

/*
 * The parameters of the call in progress: a copy of the init parameters, and the cancel check
 * the handler's jobs get (the metagen session copies both, 0x81012ADC)
 */
class HostAvchCurrentParam : public HostAvchInitParam {
public:
	HostAvchCurrentParam(HostAvchCancelCallback func, void *userdata) : m_cancelCheck(func, userdata)
	{
	}

	HostAvchCancelCheck m_cancelCheck;	/* isCanceledCallback with the handler */
};

/*
 * The handler's session on SceMetaGen (0x81012ADC..0x81012F4C; 1184 bytes): the content database
 * it puts the files the handler wrote into, through vs0:vsh/common/mms/meta_gen.suprx. The class
 * and member names are ours.
 */
class MetagenSession {
public:
	explicit MetagenSession(const HostAvchCurrentParam &param);
	~MetagenSession();

	/* the database at dbPath opened (unless the handler's is shared) and a session on it
	   created for storageType's files */
	int open(const paf::string &dbPath, int storageType);
	/* the session, its configuration and the database (unless shared) closed */
	int close();
	/* SceMetaGen's session on the database, its transactions manual when the handler asks */
	int createSession();
	/* the file at path put into the database; *mrid (when given) is the row to update, and
	   then the row it was put in */
	int generateFile(const paf::string &path, SceUInt64 *mrid);
	int beginTransaction();
	/* the transaction committed when status is 0, rolled back when it is 1 */
	int endTransaction(int status);

	/* while either is set, a generation is not canceled by the handler's cancel check */
	static void setReceivingItem(bool on);
	static void setFinishingCopy(bool on);

	dbutil::Connection *m_connection;
	metagen::MDGenerator *m_generator;
	metagen::Session *m_session;
	metagen::DbConnectionParam *m_connectionParam;
	metagen::SessionConfig *m_config;
	int m_storageType;
	paf::Module *m_module;			/* meta_gen.suprx, when the parameters ask for it */
	bool m_sharedConnection;		/* the parameters' database is used, not opened */
	bool m_ready;
	HostAvchCurrentParam m_param;
	SceUInt64 m_lastRowId;			/* the row the last generation put the file in */
	int m_lastStatus;			/* ... and its status */
};

/* the object ids a copy works through (the register call's request is one) */
typedef paf::vector<SceUInt64> HostAvchOhfiList;

class HostAvchContentRecord;

/*
 * avch_content_db.cpp: the handler's table in the content database, read through the
 * connection the handler was set up with (16 bytes; the class, method and file names are ours)
 */
class HostAvchContentDb {
public:
	HostAvchContentDb(dbutil::Connection *connection, const paf::string &tableName);
	~HostAvchContentDb();

	/* the properties request names, read from the columns of row ohfi */
	int getMetadata(SceUInt64 ohfi, const HostAvchMetadataRequest *request,
			HostAvchPropertyList *list);
	/*
	 * Runs sql and adds its first value to list as property id. Text longer than maxSize (0:
	 * no limit) is cut to it, and the call answers 0x00103406 then.
	 */
	int queryProperty(const paf::string &sql, int id, HostAvchPropertyList *list,
			  SceSize maxSize);
	/* the content_path of row mrid into record's path, on music0: for a music file */
	int getContentPath(SceUInt64 mrid, HostAvchContentRecord *record);
	/* the Marlin id tbl_video keeps for base_id into record's */
	int getMarlinId(SceUInt64 baseId, HostAvchContentRecord *record);
	/* the base_id of the tbl_video row whose Marlin id begins with marlinId */
	int findMarlinId(const paf::string &marlinId, SceUInt64 *baseId);
	/* the rows of table (name ours) */
	int getCount(const paf::string &table, int *count);
	/* the mrid of the row whose content path is path (name ours) */
	int findMrid(const paf::string &path, SceUInt64 *mrid);

	dbutil::Connection *m_connection;
	paf::string m_tableName;
};

/* path on ux0:/music/ moved to music0:/ (to 1: back); -1 when it is on neither (names ours) */
int avchConvertMusicPath(paf::string *path, int to);
int avchToMusicDevicePath(paf::string *path);

class HostAvchStatusMgr;
class HostAvchItem;
class HostAvchCopyItem;
class HostAvchExportItem;
struct MtpClientObjectData;
struct MtpClientStorageSize;
class AvContentHandlerBase;
/* the bytes an object is saved to between calls */
typedef paf::vector<SceUInt8, dbutil::Allocator<SceUInt8> > HostAvchSerialBuffer;

/*
 * An object that saves itself to a byte buffer and loads itself back (vtable 0x8103EC48). Each
 * method takes the offset to start at and returns the offset after its bytes. The class and
 * method names are ours.
 */
class HostAvchSerializable {
public:
	virtual ~HostAvchSerializable()
	{
	}

	virtual SceUInt32 Serialize(HostAvchSerialBuffer *buffer, SceUInt32 offset) const = 0;
	virtual SceUInt32 Deserialize(const HostAvchSerialBuffer &buffer, SceUInt32 offset) = 0;
};

/*
 * avch_content_db.cpp: what the handler reads of one row of its table (vtable 0x8103EE38, 64
 * bytes; names ours). Clear() empties it; the values marked unused are only cleared, saved and
 * loaded here.
 */
class HostAvchContentRecord : public HostAvchSerializable {
public:
	HostAvchContentRecord()
	{
		Clear();
	}

	virtual ~HostAvchContentRecord()
	{
	}

	virtual SceUInt32 Serialize(HostAvchSerialBuffer *buffer, SceUInt32 offset) const;
	virtual SceUInt32 Deserialize(const HostAvchSerialBuffer &buffer, SceUInt32 offset);
	void Clear();

	SceUInt64 m_unusedId;
	int m_unusedKind;
	paf::string m_contentPath;	/* content_path */
	paf::string m_unusedText;
	int m_unusedValues[2];
	paf::string m_marlinId;		/* tbl_video's marlin_id */
};

/* the MTP object format codes the handlers give the host (the MTP specification's names) */
#define AVCH_MTP_FORMAT_UNDEFINED		0x3000
#define AVCH_MTP_FORMAT_UNDEFINED_IMAGE		0x3800
#define AVCH_MTP_FORMAT_UNDEFINED_AUDIO		0xB900
#define AVCH_MTP_FORMAT_UNDEFINED_VIDEO		0xB980
/* the formats the handlers give by file name extension (m4t's code is the console's own) */
#define AVCH_MTP_FORMAT_MP3			0x3009
#define AVCH_MTP_FORMAT_EXIF_JPEG		0x3801
#define AVCH_MTP_FORMAT_PNG			0x380B
#define AVCH_MTP_FORMAT_MNL			0xB400
#define AVCH_MTP_FORMAT_M4T			0xB402
#define AVCH_MTP_FORMAT_AAC			0xB903
#define AVCH_MTP_FORMAT_MP4_CONTAINER		0xB982

/* the background copy service's data blocks start with it */
#define HOST_AVCH_BGCOPY_DATA_MAGIC	0xFEDCBA98
/* the background copy service's data channels (names ours) */
#define HOST_AVCH_BGCOPY_DATA_RESUME	2
#define HOST_AVCH_BGCOPY_DATA_OBJECT	3
#define HOST_AVCH_BGCOPY_DATA_RESULT	4

/* the kinds of HostAvchBgCopyResume */
#define HOST_AVCH_BGCOPY_RESUME_COPY	1
#define HOST_AVCH_BGCOPY_RESUME_EXPORT	2

/* what a paused copy or export leaves the background copy service to go on with (names ours) */
struct HostAvchBgCopyResume {
	int m_type;				/* HOST_AVCH_BGCOPY_RESUME_* */
	int m_contentType;
	paf::vector<SceUInt64> *m_copyOhfis;	/* a copy's objects */
	paf::vector<SceUInt64> *m_exportOhfis;	/* an export's objects */
};

/* what the handler reaches the host through (vtable 0x8103EC60) */
class HostAvchHostConnection {
public:
	explicit HostAvchHostConnection(MtpClientManager *mtpClientManager)
		: m_mtpClientManager(mtpClientManager)
	{
	}

	virtual ~HostAvchHostConnection()
	{
	}

	int writeResume(const HostAvchBgCopyResume *resume);
	int writeItem(const paf::common::SharedPtr<HostAvchItem> &item);
	int writeResult(bool done, int result);
	int writeObject(const HostAvchSerializable *object);
	int readData(HostAvchSerialBuffer *data, int channel);
	int readItem(const paf::common::SharedPtr<HostAvchItem> &item);
	int readObject(HostAvchSerializable *object);
	int readResume(HostAvchBgCopyResume *resume);
	int readResult(bool *done, int *result);

	MtpClientManager *m_mtpClientManager;
};

/*
 * avch_status_mgr.cpp: what one step of a call is estimated to take (the tables at
 * 0x81040590..0x81040B38; names ours). A table ends with state AVCH_STEP_END.
 */
/* the rate a transfer starts from, in bytes a millisecond (over USB; Wi-Fi divides it by 8) */
#define AVCH_DEFAULT_RATE	0x800000ULL
#define AVCH_STEP_END		65

struct HostAvchStepCost {
	int state;	/* the step, as HostAvchStatusMgr::m_state counts them */
	int cost;	/* its time in ms */
	int count;	/* 0: once for the call; 1 or 2: that many times for each item */
};

/* the time one item's slot in HostAvchStatusMgr::m_stepTimes adds up (name ours) */
struct HostAvchStepTime {
	SceUInt64 time;
	int count;
};

/*
 * avch_status_mgr.cpp: the status of a running call (vtable 0x8103F4D0, 1640 bytes). It works
 * the call's progress out from the time each step is estimated to take and tells the caller's
 * progress callback. The class, member and method names are ours, from their users.
 */
/*
 * An object and its parent: reportError's callers pass none (-1) or object 0, and reportError does
 * not read it; getObjectSize reads the object only (names ours).
 */
class HostAvchObjectRef {
public:
	HostAvchObjectRef() : m_ohfi((SceUInt64)-1), m_parent((SceUInt64)-1)
	{
	}

	explicit HostAvchObjectRef(SceUInt64 ohfi) : m_ohfi(ohfi), m_parent((SceUInt64)-1)
	{
	}

	SceUInt64 m_ohfi;
	SceUInt64 m_parent;
};

class HostAvchStatusMgr : public HostAvchSerializable {
public:
	HostAvchStatusMgr(const HostAvchCallbackParam &callback, int contentType);
	virtual ~HostAvchStatusMgr();

	virtual SceUInt32 Serialize(HostAvchSerialBuffer *buffer, SceUInt32 offset) const;
	virtual SceUInt32 Deserialize(const HostAvchSerialBuffer &buffer, SceUInt32 offset);
	virtual int resume(const void *request)
	{
		return SCE_AVCH_ERROR_NOT_SUPPORTED;
	}

	virtual int start(const HostAvchOhfiList &list)
	{
		return SCE_AVCH_ERROR_NOT_SUPPORTED;
	}

	virtual int start(const HostAvchOhfiList &list, HostAvchContentDb *db)
	{
		return SCE_AVCH_ERROR_NOT_SUPPORTED;
	}

	virtual SceUInt64 getProgress();
	virtual void notifyProgress();
	/* the call failed with error: asks the caller what to do (4: stop) */
	virtual int reportError(int reserved, SceUInt64 ohfi, SceUInt64 parent, int error,
				void *detail, HostAvchObjectRef object = HostAvchObjectRef());
	/* item's name is taken where it goes: asks the caller what to do */
	virtual int reportConflict(int reserved, SceUInt64 ohfi, int error, HostAvchItem *ctx);
	virtual int reportEnd(int result);
	virtual int requestCopyDetermination(HostAvchCopyItem *ctx);
	virtual SceUInt32 setItemCount(SceUInt32 count, SceUInt64 totalSize);
	virtual void setTotalCount(SceUInt32 count);
	virtual SceUInt64 getObjectSize(const HostAvchObjectRef *object)
	{
		return 0;
	}

	virtual void recordUsage(int contentType);
	virtual SceUInt64 getRemainingTime();
	virtual SceUInt32 updateProgress(HostAvchItem *item);
	virtual void onTransferProgress(HostAvchItem *item, SceUInt64 done, SceUInt64 total);
	virtual SceUInt32 getStepCost(int state, HostAvchItem *item);
	virtual SceUInt32 getItemStepsCost(int state, HostAvchItem *item);
	virtual void updateRate();
	virtual int getUsageId(int contentType, int hostKind);

	int SetState(int event, HostAvchItem *item);
	int start(void *heap);
	/* item's name (property 2) as the one in progress */
	void setCurrentItemName(HostAvchItem *item);
	int isCanceled();
	const HostAvchStepCost *getStepTable();
	void computeItemCost(int kind);
	SceUInt32 computeTotalCost();
	void startNotifier(AvContentHandlerBase *handler);
	void stopNotifier();
	SceUInt32 addItemCost(int kind);
	void setPropertyIds(int kind, const paf::vector<int> &ids);
	void addPropertyIds(int kind, paf::vector<int> *ids);
	void addItemIndices(paf::vector<int> *indices);
	void setRegisterCount(int count);
	/* the metagen transaction flags */
	void setBeginTransaction(bool on);
	bool isBeginTransaction();
	void setCommitTransaction(bool on);
	bool isCommitTransaction();
	void setInTransaction(bool on);
	bool isInTransaction();
	SceUInt32 growTotalCount(SceUInt32 count);

	static bool isValidRate(SceUInt64 rate);
	void saveRate();
	void wakeNotifier();
	void fillProgressInfo(HostAvchProgressInfo *info);
	__attribute__((noinline)) SceUInt32 getListCost();
	SceUInt32 getRegisterCost();
	static void cbJobFinishedLocal(paf::common::SlotJobItem *job, void *userdata);

	paf::vector<int> m_folderIndices;	/* the folder properties a folder copy reads */
	paf::vector<int> m_itemIndices;
	SceUInt32 m_totalCount;
	SceUInt32 m_itemCount;
	int m_type;			/* 4..8 */
	int m_updateMode;		/* 1: never canceled */
	int m_state;
	int m_prevState;
	int m_registerCount;		/* 1 by default, set before state 25 */
	SceUInt32 m_doneCount;
	bool m_beginTransaction;	/* a metagen transaction is to be started */
	bool m_commitTransaction;	/* the open transaction is to be committed */
	bool m_inTransaction;
	bool m_countAll;		/* the done count runs to m_totalCount, not m_itemCount */
	bool m_itemReceived;		/* the current item's data arrived */
	bool m_quiet;			/* no progress callbacks */
	paf::string m_partPath;		/* the file the item's data goes to as it arrives */
	SceUInt64 m_partSize;		/* the size that file reaches once complete */
	SceUInt32 m_progress;		/* the cost done so far */
	SceUInt32 m_copiedCount;	/* items copied without an error */
	SceUInt32 m_childCount;
	int m_unusedCount;		/* zeroed by the constructor; no code of the module reads it */
	SceUInt32 m_receiveProgress;	/* m_progress when the data started to arrive */
	SceUInt32 m_totalCost;
	SceUInt32 m_stepBase;		/* m_progress when the step started */
	SceUInt32 m_stepEnd;		/* what m_progress may reach in the step */
	HostAvchCallbackParam m_callback;
	bool m_multiple;		/* more than one item */
	paf::map<SceUInt64, HostAvchFileRecord> *m_files;
	SceUInt64 m_stateTick;		/* when m_state was entered */
	SceUInt64 m_transferTick;	/* the last transfer progress */
	SceUInt64 m_totalSize;
	HostAvchStepTime m_stepTimes[AVCH_STEP_END];
	SceUInt64 m_startTick;
	SceUInt64 m_receiveTick;	/* when the data started to arrive (no timer) */
	SceUID m_timer;
	SceUInt64 m_receiveTime;	/* the timer's time when the data started to arrive */
	int m_conflictAnswer;		/* what the caller said to every conflict */
	int m_errorAnswer;		/* what the caller said to every error */
	paf::thread::RMutex m_notifyLock;	/* held while the caller is told */
	paf::thread::Mutex m_lock;
	paf::thread::Cond *m_notifierDone;
	bool m_canceled;
	int m_receiving;
	SceUInt64 m_rate;		/* bytes a millisecond */
	SceUInt64 m_received;		/* bytes of data that arrived */
	SceUInt64 m_rateUnit;		/* 8 over Wi-Fi, else 1 */
	HostAvchItem *m_currentItem;
	const HostAvchStepCost *m_steps;
	int m_unusedStep;		/* zeroed by the constructor; no code of the module reads it */
	int (*m_costCb)(HostAvchStatusMgr *status, void *arg);
	void *m_costArg;
	SceUInt32 m_itemCost[5];	/* the cost of one item, by kind */
	SceUInt32 m_itemTransferCost[5];
	paf::common::JobSlots m_notifier;
	HostAvchProgressInfo m_progressInfo;
	int m_hostIndex;		/* 1 over Wi-Fi */
	int m_linkKind;
	int m_contentType;
	paf::vector<int> m_propertyIds[5];
	/* the properties of the item the photos of a group are registered under (names ours) */
	paf::common::SharedPtr<HostAvchPropertyList> m_groupProperties;
	SceUInt64 m_groupOhfi;		/* a photo group's object the copy goes back for (-1: none) */
	bool m_atLastObject;		/* the copy is at the list's last object */
	paf::string m_currentItemName;
	SceUInt32 m_baseCount;		/* items done before the call */
	SceUInt64 m_estimateTime;	/* when the time left was worked out last, in seconds */
	SceUInt64 m_timeLeft;		/* in ms */
	SceUInt64 m_hostProgress;	/* what the host says is left */
};

/*
 * The status of a register call (vtable 0x8103F468; type 4), and the base of the import,
 * browse and registered-import calls' (names ours).
 */
class HostAvchRegisterStatusMgr : public HostAvchStatusMgr {
public:
	HostAvchRegisterStatusMgr(const HostAvchCallbackParam &callback, int contentType);

	virtual ~HostAvchRegisterStatusMgr()
	{
	}

	virtual int start(const HostAvchOhfiList &list);
	virtual SceUInt32 setItemCount(SceUInt32 count, SceUInt64 totalSize);
	virtual SceUInt64 getObjectSize(const HostAvchObjectRef *object);
	virtual void updateRate();
	virtual int getUsageId(int contentType, int hostKind);
};

/* an export's (vtable 0x8103F400; type 5): sizes the objects from their files first */
class HostAvchExportStatusMgr : public HostAvchStatusMgr {
public:
	HostAvchExportStatusMgr(const HostAvchCallbackParam &callback, int contentType);

	virtual ~HostAvchExportStatusMgr()
	{
	}

	virtual int start(const HostAvchOhfiList &list, HostAvchContentDb *db);
	virtual int getUsageId(int contentType, int hostKind);

	paf::vector<SceUInt64> m_unusedList;	/* no code of the module fills it */
};

/* an import's (vtable 0x8103EA98; type 7) */
class HostAvchImportStatusMgr : public HostAvchRegisterStatusMgr {
public:
	HostAvchImportStatusMgr(const HostAvchCallbackParam &callback, int contentType);

	virtual ~HostAvchImportStatusMgr()
	{
	}
};

/* a browse's (vtable 0x8103EB00; type 6) */
class HostAvchBrowseStatusMgr : public HostAvchRegisterStatusMgr {
public:
	HostAvchBrowseStatusMgr(const HostAvchCallbackParam &callback, int contentType);

	virtual ~HostAvchBrowseStatusMgr()
	{
	}
};

/* the registering of an imported object's (vtable 0x8103EB68; type 8) */
class HostAvchRegisterImportedStatusMgr : public HostAvchRegisterStatusMgr {
public:
	HostAvchRegisterImportedStatusMgr(const HostAvchCallbackParam &callback, int contentType);

	virtual ~HostAvchRegisterImportedStatusMgr()
	{
	}
};

/*
 * What a video import leaves behind for an item (vtable 0x8103EFD8, 28 bytes; names ours): the
 * file it receives into before the item is done. The three values are only zeroed here and saved
 * and loaded with the item.
 */
class HostAvchItemRecord : public HostAvchSerializable {
public:
	HostAvchItemRecord()
	{
		m_saved[0] = 0;
		m_saved[1] = 0;
		m_saved[2] = 0;
	}

	virtual ~HostAvchItemRecord()
	{
	}

	virtual SceUInt32 Serialize(HostAvchSerialBuffer *buffer, SceUInt32 offset) const;
	virtual SceUInt32 Deserialize(const HostAvchSerialBuffer &buffer, SceUInt32 offset);

	int m_saved[3];
	paf::string m_tempPath;	/* the file the import receives into */
};

/* a property value as it is saved with an item (vtable 0x8103F008; name ours) */
class HostAvchSerialProperty : public HostAvchSerializable {
public:
	HostAvchSerialProperty()
	{
	}

	explicit HostAvchSerialProperty(const HostAvchPropertyValue &value) : m_value(value)
	{
	}

	virtual ~HostAvchSerialProperty()
	{
	}

	virtual SceUInt32 Serialize(HostAvchSerialBuffer *buffer, SceUInt32 offset) const;
	virtual SceUInt32 Deserialize(const HostAvchSerialBuffer &buffer, SceUInt32 offset);

	HostAvchPropertyValue m_value;
};

/* the kinds of HostAvchItem (names ours) */
#define HOST_AVCH_ITEM_COPY	1
#define HOST_AVCH_ITEM_EXPORT	2

/*
 * One object a call works through (vtable 0x8103EFF0). The status manager reads it while the
 * call runs and saves it with the call. The class and member names are ours, from their users.
 */
class HostAvchItem : public HostAvchSerializable {
public:
	HostAvchItem(int type, HostAvchStatusMgr *statusMgr)
		: m_type(type), m_statusMgr(statusMgr), m_conflictResult(0), m_conflictOption(0),
		  m_size(0), m_state(0), m_error(0), m_storageIndex(0), m_parentOhfi(0)
	{
	}

	virtual ~HostAvchItem()
	{
	}

	virtual SceUInt32 Serialize(HostAvchSerialBuffer *buffer, SceUInt32 offset) const;
	virtual SceUInt32 Deserialize(const HostAvchSerialBuffer &buffer, SceUInt32 offset);

	int m_type;			  /* 1 for a file */
	paf::string m_path;		  /* the local file */
	HostAvchStatusMgr *m_statusMgr;	  /* the call's status manager */
	int m_conflictResult;		  /* how a same-named object is handled: 1..4 */
	int m_conflictOption;
	SceUInt64 m_size;
	HostAvchPropertyList m_properties; /* the object's properties */
	int m_state;
	int m_error;
	paf::common::SharedPtr<HostAvchItemRecord> m_record;
	int m_storageIndex;		  /* from the avchId property */
	SceUInt64 m_parentOhfi;
};

/*
 * The folders above an item a folder copy walked into (vtable 0x8103F854; names ours): how deep
 * the walk is and the objects it went through.
 */
class HostAvchFolderPath : public HostAvchSerializable {
public:
	HostAvchFolderPath() : m_count(0), m_limit(0)
	{
	}

	virtual ~HostAvchFolderPath()
	{
	}

	virtual SceUInt32 Serialize(HostAvchSerialBuffer *buffer, SceUInt32 offset) const;
	virtual SceUInt32 Deserialize(const HostAvchSerialBuffer &buffer, SceUInt32 offset);

	SceUInt32 m_count;		/* the objects in m_ohfis */
	SceUInt32 m_limit;		/* the most a folder copy takes of the folder */
	paf::vector<SceUInt64> m_ohfis;	/* the folder's objects other than folders */
};

/*
 * Where a folder copy files an item (vtable 0x8103F86C, 72 bytes; names ours): the folder
 * handler's list for the item's folder, registered once through onFolderRegister.
 */
class HostAvchFolderState : public HostAvchSerializable {
public:
	HostAvchFolderState() : m_registered(false), m_folderOhfi((SceUInt64)-1),
				m_folderStatus(HOST_AVCH_FOLDER_STATUS_UNKNOWN),
				m_parentListId((SceUInt64)-1), m_listId((SceUInt64)-1),
				m_conflictStatus(HOST_AVCH_STATUS_OK), m_quiet(false)
	{
	}

	virtual ~HostAvchFolderState()
	{
	}

	virtual SceUInt32 Serialize(HostAvchSerialBuffer *buffer, SceUInt32 offset) const;
	virtual SceUInt32 Deserialize(const HostAvchSerialBuffer &buffer, SceUInt32 offset);

	bool m_registered;		/* m_listId holds the folder's list */
	SceUInt64 m_folderOhfi;
	int m_folderStatus;		/* what onFolderEntered answered */
	HostAvchFolderPath m_path;
	SceUInt64 m_parentListId;	/* what onFolderRegister is given */
	SceUInt64 m_listId;		/* what onFolderRegister answered */
	int m_conflictStatus;		/* what onFolderConflictCheck answered */
	bool m_quiet;			/* no state change is reported for the item's registration */
};

/*
 * One object a copy moves (vtable 0x8103F824, 208 bytes). The member names are ours, from their
 * users.
 */
class HostAvchCopyItem : public HostAvchItem {
public:
	HostAvchCopyItem(HostAvchStatusMgr *statusMgr, SceUInt64 srcHandle)
		: HostAvchItem(HOST_AVCH_ITEM_COPY, statusMgr), m_srcHandle(srcHandle),
		  m_dstOhfi((SceUInt64)-1), m_hasBackup(false), m_registeredOhfi((SceUInt64)-1),
		  m_transferred(0), m_fileNameSet(false)
	{
		m_storageIndex = avchGetOhfiStorage(srcHandle);
	}

	virtual ~HostAvchCopyItem()
	{
	}

	virtual SceUInt32 Serialize(HostAvchSerialBuffer *buffer, SceUInt32 offset) const;
	virtual SceUInt32 Deserialize(const HostAvchSerialBuffer &buffer, SceUInt32 offset);

	SceUInt64 m_srcHandle;		/* the object on the other side */
	SceUInt64 m_dstOhfi;		/* the same-named object already there, -1 for none */
	paf::string m_dstName;
	paf::string m_backupPath;	/* the old file while it is overwritten */
	bool m_hasBackup;
	paf::string m_dir;		/* the folder the file is written to */
	SceUInt64 m_registeredOhfi;	/* the object the copy registered */
	paf::common::SharedPtr<HostAvchFolderState> m_folderState;	/* in a folder copy */
	SceUInt64 m_transferred;
	paf::string m_tempPath;
	paf::string m_fileName;
	bool m_fileNameSet;
	SceUInt64 m_resumeOffset;	/* what a partial file already holds; -1 before it is read */
};

/* the copy item a slot of a copy's item ring holds */
static inline HostAvchCopyItem *copyItemOf(const paf::common::SharedPtr<HostAvchItem> &slot)
{
	return static_cast<HostAvchCopyItem *>(slot.get());
}

/*
 * The item of a file registered on the console (vtable 0x8103EDD8, 220 bytes; names ours): a
 * copy item that also holds the file the register moves into the import folder.
 */
class HostAvchRegisterItem : public HostAvchCopyItem {
public:
	HostAvchRegisterItem(HostAvchStatusMgr *statusMgr, SceUInt64 ohfi, const paf::string &file)
		: HostAvchCopyItem(statusMgr, ohfi)
	{
		m_file = file;
	}

	virtual ~HostAvchRegisterItem()
	{
	}

	paf::string m_file;
};

/* what SceContentOperation reads an item's data back through, to tell it from a copy (name ours) */
struct HostAvchCopyQuery {
	HostAvchCopyItem *item;
	AvContentHandlerBase *handler;
};

/* a step of an item's export or register and the states the call goes through around it (names
   ours) */
struct HostAvchStep {
	int step;
	int beginState;		/* 0 for none */
	int endState;		/* 0 for none */
};

/* the items a copy keeps between calls, reused in turn (name ours) */
#define AVCH_COPY_ITEM_RING		10
/* one object of a copy list starts (name ours) */
#define AVCH_STATE_COPY_OBJECT		11
/* what MetagenSession::endTransaction() is told (names ours) */
#define METAGEN_SESSION_COMMIT		0
#define METAGEN_SESSION_ROLLBACK	1

/*
 * One object an export sends to the host (vtable 0x8103F83C, 184 bytes). The member names are
 * ours, from their users.
 */
class HostAvchExportItem : public HostAvchItem {
public:
	HostAvchExportItem(HostAvchStatusMgr *statusMgr, SceUInt64 ohfi, int rootHandle)
		: HostAvchItem(HOST_AVCH_ITEM_EXPORT, statusMgr), m_ohfi(ohfi),
		  m_dstOhfi((SceUInt64)-1), m_hostOhfi((SceUInt64)-3), m_rootHandle(rootHandle),
		  m_restored(false)
	{
		m_record.Clear();
	}

	virtual ~HostAvchExportItem()
	{
	}

	virtual SceUInt32 Serialize(HostAvchSerialBuffer *buffer, SceUInt32 offset) const;
	virtual SceUInt32 Deserialize(const HostAvchSerialBuffer &buffer, SceUInt32 offset);

	SceUInt64 m_ohfi;		/* the object on the console (its mrid) */
	SceUInt64 m_dstOhfi;		/* the same-named object on the host, -1 for none */
	SceUInt64 m_hostOhfi;		/* the host's object for the file, -3 before it is known */
	HostAvchContentRecord m_record;	/* the object's row */
	int m_rootHandle;		/* the host folder it goes to, -4 for none */
	bool m_restored;		/* loaded back from the background copy service */
};

namespace paf {
namespace job {
class JobQueue;
}
}

/* created once by the first handler and freed by the handler's destructor */
class HostAvchInstanceMarker {
};

/*
 * The handler (vtable 0x8103EC70, 81 slots). Sony's file is av_content_handler_base.cpp; the
 * class and method names are ours (PLACEHOLDER). Member names follow what TU2 does with each;
 * the ctor leaves the members named m_notSetByCtor alone and nothing found reads them.
 * Methods marked STUB in the comments have placeholder bodies in avch_stubs.c until written.
 */
/* str with its ASCII capitals made small (name ours) */
inline paf::string avchToLower(const paf::string &str)
{
	paf::string lower(str);

	for (paf::string::size_type i = 0; i != lower.length(); ++i) {
		char c = lower[i];

		if (c >= 'A' && c <= 'Z')
			lower[i] = c + ('a' - 'A');
	}
	return lower;
}

/* a part of an object's data read from the host into a buffer (names ours) */
class HostAvchPartialContent {
public:
	HostAvchPartialContent(SceUInt64 ohfi, void *buffer, SceSize size)
		: m_ohfi(ohfi), m_offset(0), m_buffer(buffer), m_size(size), m_received(0)
	{
	}

	SceUInt64 m_ohfi;
	SceUInt64 m_offset;
	void *m_buffer;
	SceSize m_size;
	SceSize m_received;
};

/*
 * avch_host_file.cpp: a host object read as a file, through AvContentHandlerBase::getPartialContent
 * (the SceHostAvch exports 0x8101EFB4..0x8101FA90). The lock's name "SceHostFileLock" is Sony's; the
 * class and its members are ours, after paf::LocalFile's split into a file and its implementation.
 */
class HostAvchFileImpl {
public:
	explicit HostAvchFileImpl(paf::memory::HeapAllocator *allocator)
		: m_allocator(allocator), m_ohfi((SceUInt64)-1), m_position(0), m_isAsync(false),
		  m_isEof(false), m_lock("SceHostFileLock", 0), m_asyncResult(0)
	{
		sce_paf_memset(&m_stat, 0, sizeof(m_stat));
	}

	paf::memory::HeapAllocator *m_allocator;
	SceUInt64 m_ohfi;			/* -1 while closed */
	SceInt64 m_position;
	bool m_isAsync;				/* never set in this module */
	bool m_isEof;				/* never set in this module */
	paf::thread::RMutex m_lock;
	int m_asyncResult;			/* never set in this module */
	paf::LocalFileStat m_stat;		/* the size and times of the open object */
};

class HostAvchFile {
public:
	/* what Open() takes */
	class OpenArg {
	public:
		OpenArg();

		SceUInt32 m_fileType;
		SceUInt64 m_ohfi;
		SceSize m_readUnitSize;
	};

	HostAvchFile();
	explicit HostAvchFile(paf::memory::HeapAllocator *allocator);
	virtual ~HostAvchFile();
	virtual int Open(SceUInt64 ohfi);
	virtual int Open(const OpenArg *param);
	virtual int Close();
	virtual bool IsOpened() const;
	virtual bool IsEof() const;
	virtual int Abort();
	virtual int Read(void *buf, SceSize nbyte);
	virtual SceInt64 Seek(SceInt64 offset, int whence);
	virtual int Getstat(paf::LocalFileStat *stat);
	virtual SceInt64 GetFileSize() const;

private:
	HostAvchFileImpl *m_pimpl;
	paf::memory::HeapAllocator *m_allocator;
};

class AvContentHandlerBase {
public:
	explicit AvContentHandlerBase(MtpClientManager *mtpClientManager);
	virtual ~AvContentHandlerBase();
	/*
	 * The number of objects under parent; withRefresh ORs 0x100 into m_objectFlags. Nothing
	 * reads offset (1 from the cell source's count, 0 from the export; name ours).
	 */
	virtual int getNumOfObjects(SceUInt64 parent, int offset, bool withRefresh);
	/* STUB 3..11 */
	/* lists the objects query names through its item callback; mode 1 runs it here */
	virtual int queryObjects(const HostAvchQueryParam &query, int mode,
				 HostAvchStatusMgr *status, int option);
	virtual int getSpecifiedMetadata(const HostAvchMetadataRequest &request,
					 HostAvchPropertyList *list, HostAvchStatusMgr *status);
	virtual int getPropertyValue(const int *propertyId, SceUInt64 ohfi,
				     HostAvchPropertyValue *value);
	virtual int importObjects(const void *request, void *result, HostAvchStatusMgr *status,
				  int option);
	virtual int deleteImportedObject(SceUInt64 ohfi, int mode);
	virtual int registerImportedObject(SceUInt64 ohfi, HostAvchStatusMgr *status);
	virtual int searchObject(const HostAvchSearchQuery *query, HostAvchSearchResult *result,
				 HostAvchStatusMgr *status);
	virtual int registerContents(const void *request, HostAvchStatusMgr *status);
	virtual int registerContentOperation(const void *request, HostAvchStatusMgr *status);
	virtual int prepareCopy(const void *request, HostAvchStatusMgr *status);
	/* an imported file in an object group registered on the console (names ours) */
	virtual int registerGroupFile(const paf::string &path, SceUInt64 ohfi,
				      HostAvchStatusMgr *status);
	/* STUB 14 */
	virtual int copyObjects(const HostAvchOhfiList &list, HostAvchOhfiList::iterator *begin,
				HostAvchOhfiList::iterator *end, HostAvchStatusMgr *status,
				const void *request);
	virtual int getCopyRange(HostAvchOhfiList::iterator *begin, HostAvchOhfiList::iterator *end,
				 const HostAvchOhfiList &list);
	virtual int copy(const void *request, const HostAvchOhfiList &list,
			 HostAvchStatusMgr *status);
	virtual int copyList(const void *request, const HostAvchOhfiList &list,
			     HostAvchStatusMgr *status);
	/* the metadata of the objects list names, before they are copied (name ours) */
	virtual int receiveListMetadata(const HostAvchOhfiList &list, HostAvchStatusMgr *status);
	virtual int pause();
	virtual int cancel();
	/* the host's handle for ohfi (170, the root, is the handler's own) */
	virtual int toMtpHandle(SceUInt64 ohfi);
	virtual int getHostStorageSize(int storageId, MtpClientStorageSize *size);
	virtual int getRootHandle() = 0;
	/* STUB 24 */
	virtual bool isRegisteredPath(const paf::string &path);
	/* whether path is a file the handler keeps beside its content (a thumbnail) */
	virtual int isCompanionFile(const paf::string &path);
	/* removes the files the handler keeps beside the content at path */
	virtual int removeCompanionFiles(const paf::string &path);
	virtual int onInitialize();
	virtual int onFinalize();
	/* STUB 29..39 */
	virtual int beginMetagenSession(HostAvchStatusMgr *status);
	/* whether ux0: holds what the call copies: asks the caller when it does not (name ours) */
	virtual int checkLocalFreeSpace(HostAvchStatusMgr *status);
	virtual int endMetagenSession(HostAvchStatusMgr *status);
	virtual int setupImportRequest(HostAvchMetadataRequest *request, int kind);
	virtual int importReceiveMetadata(const HostAvchMetadataRequest *request,
					  HostAvchCopyItem *item);
	virtual int importCheckContent(HostAvchCopyItem *item);
	/* the objects under the ones request names, into ids (name ours) */
	virtual int importExpandIds(const HostAvchOhfiList *request, HostAvchOhfiList *ids,
				    HostAvchStatusMgr *status);
	virtual int importPrepareItem(HostAvchCopyItem *item);
	virtual void importFinishItem(HostAvchCopyItem *item);
	virtual int importReceiveItem(HostAvchCopyItem *item);
	virtual int importRegisterContent(HostAvchCopyItem *item);
	/* registers a batch of imported items (the photo handler hands them to ScePhotoExport) */
	virtual int importRegisterContents(HostAvchCopyItem **items, int count);
	virtual int onImportItemEnd(HostAvchCopyItem *item);
	/* STUB 42 */
	virtual int deleteHostObject(const HostAvchCopyItem *item);
	virtual void normalizePath(paf::string *path);
	/* STUB 44..53 */
	virtual int setupExportRequest(HostAvchMetadataRequest *request, int kind);
	/* reads the item's content path, then checks the file is there (name ours) */
	virtual int exportWaitItem(HostAvchExportItem *item, HostAvchContentDb *db);
	/* gives the host the item's object data, adding the object or updating the one there */
	virtual int exportPrepareItem(HostAvchExportItem *item);
	virtual int exportSendObjectInfo(const MtpClientObjectData *info, HostAvchExportItem *item);
	/* whether the host has the object already: the caller says what to do */
	virtual int exportCheckItem(HostAvchExportItem *item);
	virtual int exportSendItem(HostAvchExportItem *item);
	virtual int exportFillObjectInfo(MtpClientObjectData *info, HostAvchExportItem *item);
	virtual int cancelTransfer();
	virtual int deleteContent(SceUInt64 ohfi);
	virtual void exportFinishItem(HostAvchCopyItem *item);
	/* STUB 54 */
	virtual void exportRemoveItem(HostAvchCopyItem *item);
	virtual void onExportEnd(HostAvchCopyItem *item);
	/* STUB 56 */
	/* reads the item's properties from the host and tells the subclass (name ours) */
	virtual int receiveItemMetadata(HostAvchCopyItem *item);
	virtual int notifyProgress(int event, const HostAvchPropertyList *list,
				   HostAvchStatusMgr *status);
	virtual int isExportSupported(HostAvchCopyItem *item);
	/* the SQLite schema the handler's tables are in */
	virtual paf::string getSchemaName() const
	{
		return "main";
	}
	/* the subclasses' answers: "ux0:/mms/music/AVContent.db", "tbl_music", "ux0:/music/", "/MUSIC" */
	virtual paf::string getDatabasePath() const = 0;
	virtual paf::string getTableName() const = 0;
	virtual paf::string getContentRootPath() const = 0;
	virtual paf::string getHostDirName() const = 0;
	/* STUB 64..66 */
	/* both callers pass 0 and nothing reads it: the parameter's type and name are ours */
	virtual paf::string getImportDir(SceUInt64 parentOhfi) const;
	virtual paf::string makeUniqueName() const;
	virtual paf::string getPreviewPath() const;
	virtual int getStorageType() const = 0;
	/* "music", "photo", "video" */
	virtual paf::string getContentName() const = 0;
	virtual SceUInt64 toObjectHandle(SceUInt32 handle);
	/* STUB 70 */
	virtual int receiveObjectInfo(HostAvchCopyItem *item);
	virtual int onObjectInfoReceived(HostAvchCopyItem *item);
	/* STUB 72..74 */
	virtual int checkCopyResult(HostAvchCopyItem *item);
	virtual int copyItem(HostAvchCopyItem *item);
	/* the item's row: its content path (and the video handler's Marlin id) */
	virtual int getItemPath(HostAvchContentDb *db, HostAvchExportItem *item);
	/* the MTP object format code for a file name (0x3000, undefined, unless overridden) */
	virtual int getObjectFormat(const paf::string &fileName);
	virtual int getRootHandle(int *handle);
	/* normalizePath's way back: the console's path for a path the host knows (name ours) */
	virtual void denormalizePath(paf::string *path);
	/* STUB 78, 79 */
	/* an imported file registered on the console (name ours) */
	virtual int registerFile(const paf::string &path, SceUInt64 ohfi, HostAvchStatusMgr *status);
	virtual int removePartialFile(HostAvchCopyItem *item);
	/* the thumbnail getThumbnail is to fetch for a call of type callType (names ours) */
	virtual int getThumbnailType(int callType);

	/* what the handler loads on demand: its metagen session, or content_operation.suprx
	   (names ours) */
	int loadHelper(int kind);
	int unloadHelper(int kind);
	/* a register's steps: the helpers and the metagen session loaded, the battery checked,
	   the filters run and request's objects expanded into ids, and the state put back after
	   (names ours) */
	int beginContentOperation(HostAvchStatusMgr *status);
	int endContentOperation(HostAvchStatusMgr *status);
	__attribute__((noinline)) int checkBattery(HostAvchStatusMgr *status);
	int prepareRegister(const HostAvchOhfiList *request, HostAvchStatusMgr *status,
			    HostAvchOhfiList *ids);
	int endRegister(HostAvchStatusMgr *status);
	/* the host's handles as objects of the handler's storage (flagged by the host's link
	   when grouped), added to ids (name ours) */
	void addHostHandles(const SceUInt32 *handles, SceUInt32 count, HostAvchOhfiList *ids,
			    bool grouped);
	/* the item's metagen transaction begun when its status asks for one (0x8100CFA2; name
	   ours) */
	int beginItemTransaction(HostAvchCopyItem *item);
	/* ... and committed when its status asks for that (0x81007A18; name ours) */
	int commitItemTransaction(HostAvchCopyItem *item);

	static HostContentCacheMgr *getContentCacheMgr();
	/* an export the host paused goes on (0x81009720; name ours) */
	int resumeExport();
	/* sends the objects of list to the host (0x81008B82; names ours) */
	int exportObjects(HostAvchOhfiList &list, HostAvchStatusMgr *status);
	/* works through the steps of one object's export (0x81008818) */
	int exportItem(HostAvchExportItem *item, HostAvchContentDb *db);
	/* asks the caller on when the host lacks the room for the export (0x81008A3C) */
	int checkHostFreeSpace(HostAvchStatusMgr *status, int storageId);
	/* reads content->m_size bytes of an object from content->m_offset on (0x81009766) */
	int getPartialContent(HostAvchPartialContent *content);
	/* the register call 7692F67B makes: nothing to do here (0x81007A14; name ours) */
	int flushRegister(HostAvchStatusMgr *status);
	/* the bytes of the transfer under way done and in all (0x81009C4A; name ours) */
	int getTransferProgress(SceUInt64 *done, SceUInt64 *total);
	/* the first folder param's search finds (0x81009B9A; name ours) */
	int findFolder(const HostAvchBrowseParam &param, SceUInt64 *ohfi);
	/* the background copy's contents file is cut to what is left (0x81009CEC; name ours) */
	int trimBgCopyContents(HostAvchStatusMgr *status);
	/* stops the background copy of a register or export status (0x8100A112; name ours) */
	int stopBgCopy(HostAvchStatusMgr *status, int notification);
	static paf::job::JobQueue *getJobQueue(int index);
	/* the names of these two are ours */
	int receiveSpecifiedMetadata(const HostAvchMetadataRequest &request,
				     HostAvchPropertyList *list, HostAvchStatusMgr *status);
	int getThumbnail(SceUInt64 ohfi, int type, HostAvchPropertyValue *value,
			 HostAvchPropertyList *list);
	/* feeds the metadata the host sends to a parser that hands each object to callback */
	int parseRecvMetadata(HostAvchObjectCallback callback, void *userdata,
			      HostAvchStatusMgr *status, SceUInt64 ohfi);
	/* the item's size from its properties, also the status's file size (0x8100AF6C; name ours) */
	int readItemSize(HostAvchCopyItem *item);
	/*
	 * The same-named file an overwrite replaces is kept as the item's backup while ux0: has room
	 * for the new one (0x8100B278; name ours).
	 */
	bool backupDestination(HostAvchCopyItem *item);
	/*
	 * Before an overwrite (conflict result 3): deleteNow drops the old object's content at once;
	 * otherwise the old file is kept as a backup when there is room and removed when not
	 * (0x8100B2EE; name ours).
	 */
	void prepareOverwrite(HostAvchCopyItem *item, bool deleteNow);
	/* whether a query run other than here (mode 1) was canceled (name ours) */
	__attribute__((noinline)) bool isQueryCanceled(const HostAvchQueryParam &query, int mode);
	/* the objects' metadata and the properties' values as the parser gives them */
	static void mtpNotifyRecvHostObjectInfoAdapter(HostAvchObjectInfo &object, void *userdata);
	static void mtpNotifyGetSpecifiedMeta(HostAvchObjectInfo &object, void *userdata);
	static void mtpNotifyGetThumbnailMeta(HostAvchObjectInfo &object, void *userdata);
	/* the size of the data the host sends next (name ours) */
	__attribute__((noinline)) int getRecvDataSize(SceUInt64 *size, SceUInt32 maxSize);
	/* the names of these two are ours */
	int addThumbnail(const HostAvchMetadataRequest &request, int type,
			 HostAvchPropertyList *list);
	__attribute__((noinline)) bool isCanceled(HostAvchStatusMgr *status);
	/* the names of these four are ours */
	void makeUniqueImportDir(HostAvchCopyItem *item, paf::string name);
	/* the steps of registerFile(): the file to the import folder, its copy looked for (names ours) */
	__attribute__((noinline)) int moveToImportDir(HostAvchRegisterItem *item);
	int placeRegisterFile(HostAvchRegisterItem *item);
	int registerCheckContent(HostAvchRegisterItem *item);
	void addPartialExtension(paf::string &name);
	int receiveItemData(HostAvchCopyItem *item);
	int commitPartialFile(HostAvchCopyItem *item);
	/* the init export's steps and the teardown's (names ours) */
	int initialize(const HostAvchInitParam *param);
	int setMtpClientManager(MtpClientManager *mtpClientManager);
	int finalize();
	/* initialize()'s steps (names ours) */
	void getTempDir(paf::string *path);
	int openConnection();
	static int createJobQueues(const HostAvchJobQueueParam &param);
	void initSubtypeMap();
	void clearCancel();
	bool isCanceled() const;
	int getContentType() const;
	int readBgCopyResume(HostAvchBgCopyResume *resume);
	void setAccessing(bool accessing);
	/* a setAccessing(true) call is not yet undone */
	bool isAccessing();
	bool isAccessing() const;
	int setFilter(int stage, const HostAvchCallback &filter);
	int setFolderHandler(HostAvchFolderHandler *handler);
	static bool isCanceledCallback(void *userdata);
	/* the cancel check of a retry that is not to be canceled (name ours) */
	static bool notCanceledCallback(void *userdata);

	static HostContentCacheMgr *s_contentCacheMgr;	/* created by the init call */
	static paf::job::JobQueue *s_jobQueues[4];	/* "SceAvchJobQueue%u", or the init call's own */
	static HostAvchInstanceMarker *s_instanceMarker;

	paf::map<int, int> m_subtypeMap;	/* property 24's value -> SceContentOperation's */
	int m_objectFlags;			/* GetNumOfObject's flags; | 0x100 to refresh */
	HostAvchInitParam m_initParam;
	MtpClientManager *m_mtpClientManager;
	paf::map<SceInt64, HostAvchFileRecord> m_copiedFiles;
	HostAvchContentDb *m_avDb;		/* the register's database while one runs */
	paf::thread::RMutex *m_lock;		/* "SceHostAvchLock" */
	paf::thread::RMutex *m_cancelLock;	/* "SceHostAvchCancelLock" */
	paf::thread::RMutex *m_pauseLock;	/* "SceHostAvchPauseLock" */
	paf::vector<HostAvchCopyItem *> m_registerItems;	/* registered together once there are ten */
	HostAvchFolderHandler *m_folderHandler;	/* export CCCBF05D sets it */
	HostAvchRawItemCallback m_rawItemCb;	/* mtpNotifyRecvHostObjectInfoAdapter calls them */
	HostAvchItemCallback m_itemCb;
	void *m_itemArg;
	HostAvchCurrentParam m_currentParam;
	paf::map<SceUInt64, HostAvchFileRecord> m_importedFiles;
	SceUInt32 m_nextImportId;		/* the low word of the next imported file's id; from 1 */
	int m_notSetByCtor[3];
	bool m_sharedConnection;		/* m_initParam.m_connection was handed in */
	int m_cancelCount;			/* cancel requests since clearCancel() */
	SceUInt64 m_queriedParent;		/* the folder queryObjects() last listed */
	SceInt64 m_maxFileSize;			/* the largest file ux0: takes (-1: none), read at init */
	int m_numOfObjects;			/* getNumOfObjects()'s last count */
	SceUInt64 m_numOfObjectsParent;		/* ... and the object it counted under */
	SceUID m_sema;
	int m_accessCount;			/* setAccessing(true) calls not yet undone */
	HostAvchStageFilter m_filters[5];		/* per stage, export 2B38AEB4 sets them */
	bool m_paused;
	ContentOperation *m_contentOperation;	/* deletes exported contents from the database */
	MetagenSession *m_metagen;
	HostAvchHostConnection *m_hostConnection;
};

/*
 * The handlers the init export creates, one per HostAvchInitParam::m_contentType (0 this one,
 * 1 photo, 2 music, 3 video). All class names below are ours. Type 0 (vtable 0x8103EE58) is the
 * base handler on the video database with no table of its own.
 */
class AvContentHandlerDefault : public AvContentHandlerBase {
public:
	AvContentHandlerDefault();
	virtual ~AvContentHandlerDefault();

	virtual int getRootHandle()
	{
		return 0;
	}
	virtual paf::string getDatabasePath() const
	{
		return "ux0:/mms/video/AVContent.db";
	}
	virtual paf::string getTableName() const
	{
		return "";
	}
	virtual paf::string getContentRootPath() const
	{
		return "ux0:/video/";
	}
	virtual paf::string getContentName() const
	{
		return "";
	}
	virtual paf::string getHostDirName() const
	{
		return "";
	}
	virtual int getStorageType() const
	{
		return 0;
	}
};

/*
 * What the photo, music and video handlers share (vtable 0x8103F884): they register what they
 * import through SceContentOperation. Abstract like the base. Overrides not written yet are STUBs.
 */
class AvContentHandlerMedia : public AvContentHandlerBase {
public:
	AvContentHandlerMedia();
	virtual ~AvContentHandlerMedia();

	virtual int prepareCopy(const void *request, HostAvchStatusMgr *status);
	virtual int registerGroupFile(const paf::string &path, SceUInt64 ohfi,
				      HostAvchStatusMgr *status);
	virtual int importPrepareItem(HostAvchCopyItem *item);
	virtual int importRegisterContent(HostAvchCopyItem *item);
	virtual int onObjectInfoReceived(HostAvchCopyItem *item);
	virtual int checkCopyResult(HostAvchCopyItem *item);
	virtual int copyItem(HostAvchCopyItem *item);

	/*
	 * In a folder copy, the folder handler's onFolderRegister for item's folder (0x81024026) and
	 * its onContentRegistered for item (0x81023F76); names ours
	 */
	__attribute__((noinline)) int registerItemFolder(HostAvchCopyItem *item, int kind);
	__attribute__((noinline)) int notifyContentRegistered(HostAvchCopyItem *item, int kind);

	/* a folder copy (0x81021E92..0x81023DB0, 0x81025130..; names ours) */
	int copyFolderObjects(const HostAvchOhfiList *objects, HostAvchStatusMgr *status,
			      HostAvchFolderState *state, SceUInt64 *listId);
	__attribute__((noinline)) int enterFolder(HostAvchFolderState *state, SceUInt64 ohfi, SceUInt64 *listId,
			HostAvchStatusMgr *status, HostAvchOhfiList *objects);
	int copyFolder(SceUInt64 ohfi, HostAvchFolderState *state, HostAvchStatusMgr *status);
	int copyFolders(const HostAvchOhfiList *request, HostAvchStatusMgr *status);
	__attribute__((noinline)) int copyLooseObjects(const HostAvchOhfiList *objects,
						       HostAvchFolderState *state,
						       HostAvchStatusMgr *status);
	int readParentFolder(SceUInt64 ohfi, SceUInt64 *parent, HostAvchStatusMgr *status);
	int registerLooseFolder(SceUInt64 parent, HostAvchFolderState *state, SceUInt64 *listId,
				HostAvchStatusMgr *status);
	int initFolderHandler(const HostAvchOhfiList *request, HostAvchStatusMgr *status);
};

/* content type 2 (vtable 0x8103F094) */
class AvContentHandlerMusic : public AvContentHandlerMedia {
public:
	AvContentHandlerMusic();
	virtual ~AvContentHandlerMusic();

	virtual int getRootHandle()
	{
		return 1;
	}
	virtual int exportFillObjectInfo(MtpClientObjectData *info, HostAvchExportItem *item);
	virtual paf::string getDatabasePath() const
	{
		return "ux0:/mms/music/AVContent.db";
	}
	virtual paf::string getTableName() const
	{
		return "tbl_music";
	}
	virtual paf::string getContentRootPath() const;
	virtual paf::string getHostDirName() const
	{
		return "/MUSIC";
	}
	virtual paf::string getPreviewPath() const;
	virtual int getStorageType() const
	{
		return 3;
	}
	virtual paf::string getContentName() const
	{
		return "music";
	}
	virtual int getObjectFormat(const paf::string &fileName);
};

/*
 * Content type 1 (vtable 0x8103F218). It remembers the last same-name check (the object on the
 * other side, the answer and the object already here) so a repeat of it is not asked again.
 */
class AvContentHandlerPhoto : public AvContentHandlerMedia {
public:
	AvContentHandlerPhoto();
	virtual ~AvContentHandlerPhoto();

	/* over the host's link kind 2, the object count is the larger of storages storageId and 3 */
	virtual int getHostStorageSize(int storageId, MtpClientStorageSize *size);
	virtual int getRootHandle()
	{
		return 2;
	}
	/* whether path is a file the handler keeps beside its content (a thumbnail) */
	virtual int isCompanionFile(const paf::string &path);
	/* removes the files the handler keeps beside the content at path */
	virtual int removeCompanionFiles(const paf::string &path);
	virtual int onInitialize();
	virtual int onFinalize();
	virtual int beginMetagenSession(HostAvchStatusMgr *status);
	virtual int endMetagenSession(HostAvchStatusMgr *status);
	virtual int setupImportRequest(HostAvchMetadataRequest *request, int kind);
	virtual int importCheckContent(HostAvchCopyItem *item);
	virtual void importFinishItem(HostAvchCopyItem *item);
	virtual int importRegisterContent(HostAvchCopyItem *item);
	virtual int importRegisterContents(HostAvchCopyItem **items, int count);
	virtual int onImportItemEnd(HostAvchCopyItem *item);
	virtual void normalizePath(paf::string *path);
	virtual int exportFillObjectInfo(MtpClientObjectData *info, HostAvchExportItem *item);
	virtual void onExportEnd(HostAvchCopyItem *item);
	virtual int isExportSupported(HostAvchCopyItem *item);
	virtual paf::string getDatabasePath() const
	{
		return "ux0:/mms/photo/AVContent.db";
	}
	virtual paf::string getTableName() const
	{
		return "tbl_VPContent";
	}
	virtual paf::string getContentRootPath() const;
	virtual paf::string getHostDirName() const
	{
		return "/PHOTO";
	}
	virtual paf::string getPreviewPath() const;
	virtual int getStorageType() const
	{
		return 2;
	}
	virtual paf::string getContentName() const
	{
		return "photo";
	}
	virtual int onObjectInfoReceived(HostAvchCopyItem *item);
	virtual int getObjectFormat(const paf::string &fileName);
	/* photo0:/ under ux0:/picture/ */
	virtual void denormalizePath(paf::string *path);
	virtual int removePartialFile(HostAvchCopyItem *item);
	virtual int getThumbnailType(int callType);

	SceUInt64 m_lastSrcHandle;		/* -1: no check made yet */
	int m_lastConflictResult;
	SceUInt64 m_lastDstOhfi;
	paf::string m_lastDstName;
	bool m_photoExportLoaded;		/* SCE_SYSMODULE_PHOTO_EXPORT */
};

/*
 * What the video handler adds (vtable 0x8103F9D0): Marlin licences, handled by the host through
 * the MTP client. Abstract; the video handler is its only subclass.
 */
class AvContentHandlerVideoBase : public AvContentHandlerMedia {
public:
	AvContentHandlerVideoBase();
	virtual ~AvContentHandlerVideoBase();

	virtual int setupImportRequest(HostAvchMetadataRequest *request, int kind);
	virtual int importCheckContent(HostAvchCopyItem *item);
	virtual int importReceiveItem(HostAvchCopyItem *item);
	virtual int setupExportRequest(HostAvchMetadataRequest *request, int kind);
	virtual int exportCheckItem(HostAvchExportItem *item);
	virtual int exportSendItem(HostAvchExportItem *item);
	virtual int notifyProgress(int event, const HostAvchPropertyList *list,
				   HostAvchStatusMgr *status);
	virtual int copyItem(HostAvchCopyItem *item);
	virtual int marlinActivate(int request, int *result, int *status);
	/* marlinActivate; an activation the console still needs is reported for item */
	virtual int marlinActivateRequest(int request, HostAvchItem *item);
	virtual int marlinDeactivate(int request, int *result, int *status);
	virtual int marlinLicenseMove(int flags, int *result);
	virtual int marlinLicenseCopy(int flags, int *result);
	virtual int marlinLicenseCheck(int flags, int *result);
	virtual int marlinSharedInfoAcq(int *result);

	/* the Marlin steps of item's import or export (names ours) */
	int runMarlinSteps(int isExport, HostAvchItem *item);
	/* sends the .M4T file beside item's content (names ours) */
	int exportM4tFile(HostAvchExportItem *item);
	/* removes the .M4T file beside the file item overwrote */
	void removeM4tFile(HostAvchCopyItem *item);
	/* receives the .M4T file of item, the host's cc file */
	void importM4tFile(HostAvchCopyItem *item);
	/* receives item's licence into the Marlin licence folder */
	int importLicenseFile(HostAvchCopyItem *item);
	/* receives item, then its licence and its .M4T file */
	int importMarlinItem(HostAvchCopyItem *item);
	/* sends item, then its licence and its .M4T file */
	int exportMarlinItem(HostAvchExportItem *item);
	/* whether item's licence may go to the host */
	bool canSendLicense(HostAvchExportItem *item);

	paf::string m_marlinPath;		/* the licence the Marlin calls name */
	int m_unread[2];			/* zeroed by the ctor; no reader found */
};

/* content type 3 (vtable 0x8103F61C) */
class AvContentHandlerVideo : public AvContentHandlerVideoBase {
public:
	AvContentHandlerVideo();
	virtual ~AvContentHandlerVideo();

	virtual int receiveListMetadata(const HostAvchOhfiList &list, HostAvchStatusMgr *status);
	virtual int getRootHandle()
	{
		return 3;
	}
	/* whether path is a file the handler keeps beside its content (a thumbnail) */
	virtual int isCompanionFile(const paf::string &path);
	/* removes the files the handler keeps beside the content at path */
	virtual int removeCompanionFiles(const paf::string &path);
	virtual int setupImportRequest(HostAvchMetadataRequest *request, int kind);
	virtual int importCheckContent(HostAvchCopyItem *item);
	virtual int importReceiveItem(HostAvchCopyItem *item);
	virtual int setupExportRequest(HostAvchMetadataRequest *request, int kind);
	virtual int exportCheckItem(HostAvchExportItem *item);
	virtual int exportSendItem(HostAvchExportItem *item);
	virtual int exportFillObjectInfo(MtpClientObjectData *info, HostAvchExportItem *item);
	virtual int notifyProgress(int event, const HostAvchPropertyList *list,
				   HostAvchStatusMgr *status);
	/* writes the host's thumbnail of item beside it as a .thm file (names ours) */
	int saveThumbnail(HostAvchCopyItem *item);
	/* sends the thumbnail the item's icon path names, unless it is inside the file or too big */
	int exportThumbnail(HostAvchExportItem *item);
	virtual paf::string getDatabasePath() const
	{
		return "ux0:/mms/video/AVContent.db";
	}
	virtual paf::string getTableName() const
	{
		return "tbl_VPContent";
	}
	virtual paf::string getContentRootPath() const;
	virtual paf::string getHostDirName() const
	{
		return "/VIDEO";
	}
	virtual paf::string getPreviewPath() const;
	virtual int getStorageType() const
	{
		return 4;
	}
	virtual paf::string getContentName() const
	{
		return "video";
	}
	virtual int copyItem(HostAvchCopyItem *item);
	/* the item's row: its content path (and the video handler's Marlin id) */
	virtual int getItemPath(HostAvchContentDb *db, HostAvchExportItem *item);
	virtual int getObjectFormat(const paf::string &fileName);
	/* after an overwrite: the thumbnails beside the replaced file (0x8101DAFC; name ours) */
	void removeBackupCompanions(HostAvchCopyItem *item);
};

/* what the cleanup job saves ("CleanupContextData"); names ours */
struct HostAvchCleanupContext {
	HostAvchCleanupContext() : m_magic(0), m_resume(0), m_tick(0), m_checksum(0)
	{
		sce_paf_memset(m_mid, 0, sizeof(m_mid));
		sce_paf_memset(m_mid, '0', sizeof(m_mid) - 1);
		sce_paf_memset(m_lastName, 0, sizeof(m_lastName));
	}

	SceUInt16 m_magic;
	int m_resume;			/* 1: the walk stopped; it goes on after m_lastName */
	SceUInt64 m_tick;		/* when the job saved it */
	char m_mid[33];			/* the console's id.dat MID: another console's is not used */
	char m_lastName[973];		/* the directory the walk was in */
	SceUInt32 m_checksum;
};

/*
 * Removes what earlier calls left behind ("SceAvchCleanupJob", vtable 0x8103F800, 1104 bytes).
 * The init export starts one when HostAvchInitParam::m_runCleanup is set. Names ours.
 */
class HostAvchCleanupJob : public paf::job::JobItem {
public:
	HostAvchCleanupJob(int contentType, const HostAvchCleanupParam *param, int mode);
	virtual ~HostAvchCleanupJob();
	virtual void Cancel();
	virtual int Run();
	virtual void Finish(int result);

	/* queues job on job queue 2 under a shared pointer */
	static void Start(HostAvchCleanupJob *job);

private:
	int loadContext(HostAvchCleanupContext *context);
	void saveContext(HostAvchCleanupContext *context, bool reset);
	void resetContext();
	bool isExpired(const paf::string &path);
	int cleanupDir(const HostAvchCleanupContext *context, const paf::string &dir, int resume);

	int m_contentType;
	int m_mode;				/* the depth the walk goes to: 6 for photos, 7 else */
	SceUInt64 m_startTick;
	paf::string m_dir;
	HostAvchCleanupParam m_param;
	paf::string m_mid;			/* the console's id.dat MID */
};

/*
 * Holds a lock for one API call unless another call has it. RMutex::TryLock returns 0 once taken,
 * 1 while another thread holds the lock and a negative error otherwise.
 */
class HostAvchTryLock {
public:
	explicit HostAvchTryLock(paf::thread::RMutex *lock) : m_lock(lock)
	{
		m_result = lock->TryLock();
	}

	~HostAvchTryLock()
	{
		if (m_result == 0)
			m_lock->Unlock();
	}

	/* 0 once held, AVCH BUSY while another call holds the lock */
	int getResult() const
	{
		if (m_result == 0)
			return 0;
		if (m_result > 0)
			return SCE_AVCH_ERROR_BUSY;
		return m_result;
	}

	paf::thread::RMutex *m_lock;
	int m_result;
};

/*
 * avch_usage.cpp: walks the host's folders from a browse parameter's folder down, level by level,
 * for the folders of its target's folder type (vtable 0x8103EDC4; names ours)
 */
class HostAvchFolderFinder {
public:
	HostAvchFolderFinder(MtpClientManager *mtpClientManager, AvContentHandlerBase *handler);

	virtual ~HostAvchFolderFinder()
	{
	}

	/* query lists count objects */
	virtual void onListed(int count)
	{
	}

	int browseContents(const HostAvchQueryParam &query, HostAvchObjectCallback callback);
	int find(const HostAvchBrowseParam &param);
	/* the index'th folder found, (SceUInt64)-1 past the last */
	SceUInt64 getFound(SceUInt32 index);
	static void onObject(HostAvchObjectInfo &info, void *userdata);

	MtpClientManager *m_mtpClientManager;
	AvContentHandlerBase *m_handler;
	int m_reserved;
	paf::vector<SceUInt64> m_found;
	paf::vector<SceUInt64> m_pending;	/* the folders to list next */
	bool m_canceled;			/* enough folders were found */
	HostAvchBrowseParam m_browse;
};

/* av_content_handler.cpp: the module's handler and MTP client, NULL until initialised */
extern MtpClientManager *g_mtpClientManager;
extern AvContentHandlerBase *g_avContentHandler;

/* avch_error.cpp: an SceMtpClient/kernel error as the handler's own (caller is NULL throughout) */
int avchConvertError(int *error, int option);
int avchConvertError(int error);
int avchSyncSecureClock(void);

/* SceLibKernel's secure clock requests (GcAuthMgr SclkGetData1 / SclkSetData2), by NID only */
extern "C" {
int SceLibKernel_93A6570E(void *data);
int SceLibKernel_E088B0D0(const void *data);
}

/* av_content_handler.cpp: the exported API */
int avchGetConnectionType(void);
int avchConnectToHost(const SceUInt8 *hostId, int timeoutMode);
int avchGetAssignedHostId(SceUInt8 *hostId);
int avchSetFilter(int stage, const HostAvchCallback &filter);
int avchSetFolderHandler(HostAvchFolderHandler *handler);
int avchGetNumOfObjects(SceUInt64 parent);
int avchGetHostKind(void);
int avchGetHostLinkKind(void);
int avchGetHostNotifyState(void);
int avchGetHostSessionKind(void);
int avchGetHostVersionState(void);
int avchGetCurrentHostKind(void);
int avchGetPropertyValue(const int *propertyId, SceUInt64 ohfi, HostAvchPropertyValue *value);
int avchPause(void);
int avchDeleteImportedObject(SceUInt64 ohfi, int mode);
int avchCancel(void);
/* the folder param's target names, as the host knows it (2562D2D8, not written yet) */
int avchFindFolder(const HostAvchBrowseParam &param, SceUInt64 *ohfi);
/* the properties request asks for (6D03050B, not written yet) */
int avchGetSpecifiedMetadata(const HostAvchMetadataRequest &request, HostAvchPropertyList *list);
/* the exports below that start a call with a status manager (names ours) */
int avchBrowseObjects(const HostAvchQueryParam &query);
int avchRegisterContents(const void *request, HostAvchCallbackParam callback);
int avchImportObjects(const HostAvchObjectRequest &request, void *result);
int avchRegisterImportedObject(SceUInt64 ohfi, HostAvchCallbackParam callback);
int avchSearchObject(const void *query, void *result);
int avchResumeExport(void);
int avchFlushRegister(void);
int avchStopBgCopy(void);
int avchStopBgCopyNotify(int notification);
int avchStartInterface(void);
int avchStopInterface(void);
int avchHandover(const void *handover);
int avchGetDeviceId(void *deviceId);
int avchUpdateHostParam(const HostAvchHostParam &param);
int avchGetCapability(int id, HostAvchCapability *info);
int avchGetBgCopyResume(HostAvchBgCopyResume *resume);
/* 770334A5 sets the module and a handler up, 34940511 tears them down */
int avchInitialize(const HostAvchInitParam *param);
int avchFinalize(void);

/* the host the console is linked with, as the link callbacks get it (names ours) */
class HostAvchLinkInfo {
public:
	HostAvchLinkInfo() : m_link(0), m_kind(0)
	{
	}

	__attribute__((always_inline)) ~HostAvchLinkInfo()
	{
	}

	int m_link;		/* avchGetConnectionType(): 1 USB, 2 Wi-Fi */
	int m_kind;		/* avchClassifyHost(), or the assigned host's type over Wi-Fi */
	paf::string m_name;
};

/*
 * Told of a change of the host link: notify is false for a link the console asked for,
 * state 1 (reason 3), 2 (reason 8 or 9), -1 (reason 0), 3, 5 (from standby) or 0
 */
typedef void (*HostAvchLinkCallback)(bool notify, const HostAvchLinkInfo *info, int state,
				     void *arg);

/* 3FB66BFB adds a link callback and returns its id, E3435CB9 removes the one of id */
int avchRegisterLinkCallback(HostAvchLinkCallback callback, void *arg);
int avchUnregisterLinkCallback(int id);
/* E001CA4A: the host linked now */
int avchGetLinkInfo(HostAvchLinkInfo *info);
/* 146021A6: whether the host was reset since the last call; the cache is dropped if so */
int avchCheckHostReset(void);
/*
 * 6A9AF66A: the mode the init export and the photo import read; with 1 the init export reads
 * the host's details and the photo import falls back to the global heap (names ours)
 */
extern int g_avchMode;
/* avch_status_mgr.cpp: the rates the last calls measured, by link (USB, Wi-Fi) and call type */
extern SceUInt64 g_avchRates[2][9];
/* av_content_handler.cpp: the kind of host the link goes to (name ours) */
int avchGetLinkedHostKind(void);
/* avch_usage.cpp: moves a link's first usage counter to the content type's */
void avchAddContentOffset(int *id, int contentType);
/* the shell's console info store, linked in: adds to a usage counter */
int consoleInfoFileAddInt(int index, SceUInt32 value, int mode);
void avchSetMode(int mode);
/* the cell source's calls: the number of objects under parent, and the listing of query */
__attribute__((noinline)) int avchCountObjects(SceUInt64 parent, bool refresh);
__attribute__((noinline)) int avchQueryObjects(const HostAvchQueryParam &query);

/* the debug build's check: prints the failed expression and goes on */
#define AVCH_ASSERT(expr)							\
	do {									\
		if (!(expr))							\
			sceClibPrintf("AVCH: !!assert %d:%s(): " #expr " \n",	\
				      __LINE__, __func__);			\
	} while (0)
