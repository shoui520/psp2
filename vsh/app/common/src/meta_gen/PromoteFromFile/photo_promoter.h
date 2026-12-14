/*
 * Shared photo promoter infrastructure for gif_promoter, bmp_promoter,
 * tiff_promoter, png_promoter, and jpeg_promoter.
 */
#ifndef META_GEN_PHOTO_PROMOTER_H
#define META_GEN_PHOTO_PROMOTER_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <std/stdio.h>
#include <std/string.h>
#include <common/shared_ptr.h>
#include <file/localfile.h>
#include <allocator/heap_allocator.h>
#include <thread/thread.h>
#include "../MDGenerator/md_generator.h"

/* Photo promoter error codes */
#define SCE_PHOTO_ERROR_IO		((int)0x80103F21)
#define SCE_PHOTO_ERROR_NOT_OPENED	((int)0x80103F22)
#define SCE_PHOTO_ERROR_THUMB		((int)0x80101AF0)
#define SCE_PHOTO_ERROR_DB_WRITE	((int)0x80101AF1)
#define SCE_PHOTO_ERROR_HEADER		((int)0x80101AF2)
#define SCE_PHOTO_ERROR_UNSUPPORTED	((int)0x80101AF3)

/* Photo codec types (tbl_Photo.codec_type) */
#define PHOTO_CODEC_JPEG		17
#define PHOTO_CODEC_PNG			18
#define PHOTO_CODEC_TIFF		19
#define PHOTO_CODEC_BMP			20
#define PHOTO_CODEC_GIF			21
#define PHOTO_CODEC_MPO			27

/* PhotoField value types */
#define PHOTO_FIELD_INT32		1
#define PHOTO_FIELD_INT64		2
#define PHOTO_FIELD_STRING		3
#define PHOTO_FIELD_FLOAT		5
#define PHOTO_FIELD_DOUBLE		6
#define PHOTO_FIELD_BLOB		7

/* Database table indices in PhotoPromoter::m_tables */
#define PHOTO_TABLE_VPCONTENT		0
#define PHOTO_TABLE_PHOTO		1
#define PHOTO_TABLE_GPS			2
#define PHOTO_TABLE_ICON		3
#define PHOTO_TABLE_COUNT		4
#define PHOTO_TABLE_MAX_COLS		26

/* Shared field indices (0..46; format-specific fields start at 47) */
enum PhotoFieldIndex {
	PHOTO_F_TITLE = 0,
	PHOTO_F_GENRE_TYPE = 1,
	PHOTO_F_DURATION = 2,
	PHOTO_F_CREATED_TIME = 3,
	PHOTO_F_LAST_UPDATED_TIME = 4,
	PHOTO_F_IMPORTED_TIME = 5,
	PHOTO_F_SIZE = 6,
	PHOTO_F_CONTENT_TYPE = 7,
	PHOTO_F_CONTAINER_TYPE = 8,
	PHOTO_F_CONTENT_PATH = 9,
	PHOTO_F_CONTENT_PATH_EXT = 10,
	PHOTO_F_APPLI_TITLE = 11,
	PHOTO_F_APPLI_TITLE_ID = 12,
	PHOTO_F_APPLI_CONTENT_ID = 13,
	PHOTO_F_APPLI_DESCRIPTION = 14,
	PHOTO_F_STATUS = 15,
	PHOTO_F_PERMISSION_TYPE = 16,
	PHOTO_F_ORIENTATION_TYPE = 17,
	PHOTO_F_APPLI_TITLE_FOR_SORT = 18,
	PHOTO_F_CREATED_LOCAL_TIME_MONTH = 19,
	PHOTO_F_SUPPORTED_VERSION = 20,
	PHOTO_F_CODEC_TYPE = 21,
	PHOTO_F_PIXEL_ASPECT_RATIO = 22,
	PHOTO_F_EXIF_VERSION = 23,
	PHOTO_F_MPO_TYPE = 24,
	PHOTO_F_LATITUDE = 25,
	PHOTO_F_LONGITUDE = 26,
	PHOTO_F_ALTITUDE = 27,
	PHOTO_F_ACCURACY = 28,
	PHOTO_F_IMG_DIRECTION = 29,
	PHOTO_F_IMG_DIRECTION_REF = 30,
	PHOTO_F_MAP_DATUM = 31,
	PHOTO_F_REP_IMAGE_OFFSET = 32,
	PHOTO_F_REP_IMAGE_SIZE = 33,
	PHOTO_F_GPS_CONTENT_ID = 34,
	PHOTO_F_PHOTO_GPS_ID = 35,
	PHOTO_F_PHOTO_BASE_ID = 36,
	PHOTO_F_ICON_CONTENT_TABLE_TYPE = 37,
	PHOTO_F_ICON_DATA_TYPE = 38,
	PHOTO_F_ICON_PATH = 39,
	PHOTO_F_ICON_WIDTH = 40,
	PHOTO_F_ICON_HEIGHT = 41,
	PHOTO_F_ICON_CODEC_TYPE = 42,
	PHOTO_F_ICON_SIZE = 43,
	PHOTO_F_ICON_DATA = 44,
	PHOTO_F_ICON_CONTENT_ID = 45,
	PHOTO_F_ICON_ASPECT_RATIO = 46,
	PHOTO_F_COMMON_COUNT = 47
};

namespace metagen {

/* Optional caller-supplied photo metadata attached via CancelContext::userData */
struct PhotoPromoteOptions {
	PhotoPromoteOptions() : updateOnly(0)
	{
	}

	paf::string title;		/* +0x00 */
	paf::string appliTitle;		/* +0x0C */
	paf::string appliDescription;	/* +0x18 */
	paf::string altThumbPath;	/* +0x24 */
	int32_t updateOnly;		/* +0x30 */
};

struct PhotoUserData {
	PhotoPromoteOptions *options;	/* +0x00 */
	uint32_t reserved;		/* +0x04 */
	int32_t kind;			/* +0x08: 0 = photo options */
};

/* Column mapping entry used by each promoter's EmitColumn() */
struct PhotoColumnMapEntry {
	int32_t fieldId;
	int32_t tableId;
	int32_t colIdx;
};

/* Typed metadata slot (80 bytes, 8-byte aligned) */
struct PhotoField {
	PhotoField()
		: valid(false), isDynamic(false), subType(-1), type(0), count(0),
		  floatVal(0.0f), doubleVal(0.0), intVal(0), int64Val(0),
		  blobPtr(NULL), allocBuf(NULL), allocSize(0),
		  strPtr(NULL), strLen(0), altStrPtr(NULL), altStrLen(0),
		  useAltStr(false)
	{
	}

	~PhotoField()
	{
		if (allocBuf != NULL) {
			sce_paf_free(allocBuf);
			allocBuf = NULL;
		}
	}

	void FreeBuffer()
	{
		if (allocBuf != NULL) {
			sce_paf_free(allocBuf);
			allocBuf = NULL;
		}
		valid = false;
	}

	int AllocBuffer(SceSize size)
	{
		FreeBuffer();
		allocBuf = sce_paf_malloc(size);
		if (allocBuf == NULL)
			return 1;
		sce_paf_memset(allocBuf, 0, size);
		allocSize = size;
		valid = false;
		return 0;
	}

	void SetInt32(int32_t val)
	{
		intVal = val;
		useAltStr = false;
		valid = true;
		isDynamic = false;
		type = PHOTO_FIELD_INT32;
		count = 1;
	}

	void SetInt64(int64_t val)
	{
		int64Val = val;
		useAltStr = false;
		valid = true;
		isDynamic = false;
		type = PHOTO_FIELD_INT64;
		count = 1;
	}

	void SetFloat(float val)
	{
		floatVal = val;
		useAltStr = false;
		valid = true;
		isDynamic = false;
		type = PHOTO_FIELD_FLOAT;
		count = 1;
	}

	void SetDouble(double val)
	{
		doubleVal = val;
		useAltStr = false;
		valid = true;
		isDynamic = false;
		type = PHOTO_FIELD_DOUBLE;
		count = 1;
	}

	bool valid;		/* +0x00 */
	bool isDynamic;		/* +0x01 */
	int32_t subType;	/* +0x04 */
	int32_t type;		/* +0x08 */
	int32_t count;		/* +0x0C */
	float floatVal;		/* +0x10 */
	double doubleVal;		/* +0x18 */
	int32_t intVal;		/* +0x20 */
	int64_t int64Val;		/* +0x28 */
	void *blobPtr;		/* +0x30 */
	void *allocBuf;		/* +0x34 */
	SceSize allocSize;	/* +0x38 */
	char *strPtr;		/* +0x3C */
	SceSize strLen;		/* +0x40 */
	char *altStrPtr;	/* +0x44 */
	SceSize altStrLen;	/* +0x48 */
	bool useAltStr;		/* +0x4C */
};

/* Per-table array of MetadataField entries passed to DbCallbacks::upsertRow */
struct PhotoTable {
	int32_t count;
	MetadataField *fields;
};

/* File reader wrapper over paf::LocalFile (32 bytes) */
class PhotoFileReader {
public:
	PhotoFileReader(const char *path);
	~PhotoFileReader();

	int Read(size_t size, void *buf);
	int Seek(int64_t offset, bool fromStart);
#ifdef PHOTO_FILE_READER_OVERRIDE_SIZE
	int InitFileSize(int64_t overrideSize = 0);
#else
	int InitFileSize();
#endif

	int64_t GetFileSize() const { return m_fileSize; }
	int64_t GetPos() const { return m_pos; }
	bool IsOpened() const { return m_opened; }

private:
	paf::common::SharedPtr<paf::File> m_file;	/* +0x00 */
	int64_t m_fileSize;				/* +0x08 */
	int64_t m_pos;					/* +0x10 */
	bool m_opened;					/* +0x18 */
};

/* Abstract base class for image promoters (88 bytes) */
class PhotoPromoter {
public:
	PhotoPromoter();
	virtual int ParseHeader() = 0;
	virtual bool ValidateDimensions() = 0;
	virtual int FillTableFields() = 0;
	virtual int EmitColumn(int fieldId, int *outErr, bool isKey) = 0;
	~PhotoPromoter();

	int Execute(DbContext *dbCtx, int (*const *checkCancel)(DbContext *),
		    const DbCallbacks *callbacks, PromoterFileContext *fileCtx);
	int AllocFields(PromoterFileContext *fileCtx, int count, int codecType);
	int ResetFields();

	int PopulateCommonFields(PromoterFileContext *fileCtx);
	int WriteToDb(DbContext *dbCtx, const DbCallbacks *callbacks);
	__attribute__((noinline)) int GenerateThumbFromTempFile(void *dstBuf, float *outAspect);
	__attribute__((noinline)) int GenerateThumbFromImage(const char *srcPath, void *dstBuf, float *outAspect);

	__attribute__((noinline)) int SetBlobField(int fieldId, const void *data, SceSize size);
	__attribute__((noinline)) int SetStringField(int fieldId, const char *str);
#ifdef PHOTO_PROMOTER_EXTRA_SETTERS
	__attribute__((noinline)) int SetIntField(int fieldId, int32_t val);
	__attribute__((noinline)) int SetDoubleField(int fieldId, double val);
#endif
	__attribute__((noinline)) int BuildSortKeyField(const paf::string &text, int fieldId);
	__attribute__((noinline)) int SetLocalMonthField(const paf::string &utcStr, int fieldId);
	__attribute__((noinline)) int ConvertFieldToDbField(const char *colName, const PhotoField *src,
							    int *outErr, MetadataField *dst, bool isKey);

protected:
	PhotoFileReader *m_reader;			/* +0x04 */
	PhotoField *m_fields;				/* +0x08 */
	PhotoTable *m_tables;				/* +0x0C */
	paf::string m_altThumbPath;			/* +0x10 */
	int64_t m_thumbOffset;				/* +0x20 */
	size_t m_thumbSize;				/* +0x28 */
	int32_t m_width;				/* +0x2C */
	int32_t m_height;				/* +0x30 */
	int32_t m_unused;				/* +0x34 */
	int32_t m_genreType;				/* +0x38 */
	paf::memory::HeapAllocator *m_allocator;	/* +0x3C */
	int32_t m_updateOnly;				/* +0x40 */
	int32_t m_codecType;				/* +0x44 */
	paf::string m_filePath;				/* +0x48 */
	dbutil::Connection *m_dbConn;			/* +0x54 */
};

extern const char *g_photoColumnNames[PHOTO_TABLE_COUNT][PHOTO_TABLE_MAX_COLS];

} /* namespace metagen */

#endif /* META_GEN_PHOTO_PROMOTER_H */
