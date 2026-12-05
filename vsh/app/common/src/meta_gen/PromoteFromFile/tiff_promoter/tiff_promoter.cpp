/*
 * SceTiffPromoter (vs0:vsh/common/mms/tiff_promoter.suprx): TIFF IFD header
 * parser and metadata promoter.
 */
#include "../photo_promoter.h"
#include <module/module.h>

namespace metagen {

static inline uint16_t SwapU16(uint16_t v)
{
	return (uint16_t)(((v & 0xFFu) << 8) + ((v >> 8) & 0xFFu));
}

static inline uint32_t SwapU32(uint32_t v)
{
	uint32_t hi = ((v & 0xFFu) << 24) | (((v >> 8) & 0xFFu) << 16);
	uint32_t lo = (((v >> 16) & 0xFFu) << 8) | ((v >> 24) & 0xFFu);
	return hi | lo;
}

static const PhotoColumnMapEntry kTiffColumnMap[32] = {
	{ PHOTO_F_TITLE,			PHOTO_TABLE_VPCONTENT, 0 },
	{ PHOTO_F_GENRE_TYPE,			PHOTO_TABLE_VPCONTENT, 1 },
	{ PHOTO_F_DURATION,			PHOTO_TABLE_VPCONTENT, 2 },
	{ PHOTO_F_CREATED_TIME,			PHOTO_TABLE_VPCONTENT, 4 },
	{ PHOTO_F_LAST_UPDATED_TIME,		PHOTO_TABLE_VPCONTENT, 5 },
	{ PHOTO_F_IMPORTED_TIME,		PHOTO_TABLE_VPCONTENT, 6 },
	{ PHOTO_F_SIZE,				PHOTO_TABLE_VPCONTENT, 7 },
	{ PHOTO_F_CONTENT_TYPE,			PHOTO_TABLE_VPCONTENT, 8 },
	{ PHOTO_F_CONTAINER_TYPE,		PHOTO_TABLE_VPCONTENT, 9 },
	{ PHOTO_F_CONTENT_PATH,			PHOTO_TABLE_VPCONTENT, 10 },
	{ PHOTO_F_CONTENT_PATH_EXT,		PHOTO_TABLE_VPCONTENT, 11 },
	{ PHOTO_F_APPLI_TITLE,			PHOTO_TABLE_VPCONTENT, 12 },
	{ PHOTO_F_APPLI_DESCRIPTION,		PHOTO_TABLE_VPCONTENT, 15 },
	{ PHOTO_F_STATUS,			PHOTO_TABLE_VPCONTENT, 17 },
	{ 47,					PHOTO_TABLE_VPCONTENT, 19 },
	{ 48,					PHOTO_TABLE_VPCONTENT, 20 },
	{ 49,					PHOTO_TABLE_VPCONTENT, 21 },
	{ PHOTO_F_APPLI_TITLE_FOR_SORT,		PHOTO_TABLE_VPCONTENT, 23 },
	{ PHOTO_F_CREATED_LOCAL_TIME_MONTH,	PHOTO_TABLE_VPCONTENT, 24 },
	{ PHOTO_F_SUPPORTED_VERSION,		PHOTO_TABLE_VPCONTENT, 25 },
	{ PHOTO_F_CODEC_TYPE,			PHOTO_TABLE_PHOTO,     0 },
	{ PHOTO_F_PHOTO_BASE_ID,		PHOTO_TABLE_PHOTO,     3 },
	{ PHOTO_F_ICON_CONTENT_ID,		PHOTO_TABLE_ICON,      0 },
	{ PHOTO_F_ICON_CONTENT_TABLE_TYPE,	PHOTO_TABLE_ICON,      1 },
	{ PHOTO_F_ICON_DATA_TYPE,		PHOTO_TABLE_ICON,      5 },
	{ PHOTO_F_ICON_WIDTH,			PHOTO_TABLE_ICON,      3 },
	{ PHOTO_F_ICON_HEIGHT,			PHOTO_TABLE_ICON,      4 },
	{ PHOTO_F_ICON_PATH,			PHOTO_TABLE_ICON,      2 },
	{ PHOTO_F_ICON_DATA,			PHOTO_TABLE_ICON,      9 },
	{ PHOTO_F_ICON_SIZE,			PHOTO_TABLE_ICON,      7 },
	{ PHOTO_F_ICON_CODEC_TYPE,		PHOTO_TABLE_ICON,      8 },
	{ PHOTO_F_ICON_ASPECT_RATIO,		PHOTO_TABLE_ICON,      10 }
};

class TiffPromoter : public PhotoPromoter {
public:
	__attribute__((noinline)) TiffPromoter();
	virtual int ParseHeader();
	virtual bool ValidateDimensions();
	virtual int FillTableFields();
	virtual int EmitColumn(int fieldId, int *outErr, bool isKey);
	virtual ~TiffPromoter();

	__attribute__((noinline)) int Init(DbContext *dbCtx, PromoterFileContext *fileCtx);
	__attribute__((noinline)) int Term(DbContext *dbCtx);

private:
	paf::thread::Mutex m_mutex;	/* +0x58 */
};

TiffPromoter::TiffPromoter()
	: PhotoPromoter(), m_mutex("SceTiffPromoter", 0)
{
}

TiffPromoter::~TiffPromoter()
{
}

int TiffPromoter::Init(DbContext *dbCtx, PromoterFileContext *fileCtx)
{
	(void)dbCtx;
	return AllocFields(fileCtx, 51, 19);
}

int TiffPromoter::Term(DbContext *dbCtx)
{
	(void)dbCtx;
	return ResetFields();
}

int TiffPromoter::ParseHeader()
{
	struct TiffFileHeader {
		char byteOrder[2];
		uint16_t magic;
		uint32_t ifdOffset;
	} hdr;

	bool littleEndian = false;
	m_reader->InitFileSize();
	if (m_reader->Seek(0, true) != 0)
		return SCE_PHOTO_ERROR_HEADER;

	if (m_reader->Read(sizeof(hdr), &hdr) != (int)sizeof(hdr))
		return SCE_PHOTO_ERROR_HEADER;

	if (hdr.byteOrder[0] == 'I' && hdr.byteOrder[1] == 'I')
		littleEndian = true;

	uint32_t ifdOffset = hdr.ifdOffset;
	if (!littleEndian)
		ifdOffset = SwapU32(ifdOffset);

	if (m_reader->Seek((int64_t)ifdOffset, true) != 0)
		return SCE_PHOTO_ERROR_HEADER;

	uint16_t numEntries = 0;
	if (m_reader->Read(2, &numEntries) != 2)
		return SCE_PHOTO_ERROR_HEADER;

	if (!littleEndian)
		numEntries = SwapU16(numEntries);

	int ret = SCE_PHOTO_ERROR_HEADER;
	for (unsigned int i = 0; i < numEntries; ++i) {
		uint16_t tag = 0;
		uint16_t type = 0;
		uint32_t count = 0;
		uint32_t value = 0;

		if (m_reader->Read(2, &tag) != 2)
			return SCE_PHOTO_ERROR_HEADER;
		if (m_reader->Read(2, &type) != 2)
			return SCE_PHOTO_ERROR_HEADER;
		if (m_reader->Read(4, &count) != 4)
			return SCE_PHOTO_ERROR_HEADER;
		if (m_reader->Read(4, &value) != 4)
			return SCE_PHOTO_ERROR_HEADER;

		if (!littleEndian) {
			type = SwapU16(type);
			tag = SwapU16(tag);
			count = SwapU32(count);
			if (type == 0 || type > 12)
				return SCE_PHOTO_ERROR_HEADER;
		} else {
			if (type == 0 || type > 12)
				return SCE_PHOTO_ERROR_HEADER;
		}

		switch (tag) {
		case 256: /* ImageWidth */
			if ((type == 3 || type == 4) && count == 1) {
				if (type == 3) {
					uint32_t v = (uint16_t)value;
					if (!littleEndian)
						v = SwapU16((uint16_t)value);
					value = v;
				} else if (!littleEndian) {
					value = SwapU32(value);
				}
				m_fields[47].intVal = (int32_t)value;
				m_fields[47].valid = true;
				m_fields[47].type = PHOTO_FIELD_INT32;
				m_fields[47].count = 1;
				ret = 0;
			} else {
				ret = SCE_PHOTO_ERROR_HEADER;
			}
			break;
		case 257: /* ImageLength */
			if ((type == 3 || type == 4) && count == 1) {
				if (type == 3) {
					uint32_t v = (uint16_t)value;
					if (!littleEndian)
						v = SwapU16((uint16_t)value);
					value = v;
				} else if (!littleEndian) {
					value = SwapU32(value);
				}
				m_fields[48].intVal = (int32_t)value;
				m_fields[48].valid = true;
				m_fields[48].type = PHOTO_FIELD_INT32;
				m_fields[48].count = 1;
				ret = 0;
			} else {
				ret = SCE_PHOTO_ERROR_HEADER;
			}
			break;
		case 274: /* Orientation */
			if (type == 3 && count == 1) {
				uint16_t v = (uint16_t)value;
				if (!littleEndian)
					v = SwapU16(v);
				m_fields[49].intVal = (int32_t)v;
				m_fields[49].valid = true;
				m_fields[49].type = PHOTO_FIELD_INT32;
				m_fields[49].count = 1;
				ret = 0;
			} else {
				ret = SCE_PHOTO_ERROR_HEADER;
			}
			break;
		case 262: /* PhotometricInterpretation */
			if (type == 3 && count == 1) {
				uint16_t v = (uint16_t)value;
				if (!littleEndian)
					v = SwapU16(v);
				m_fields[50].intVal = (int32_t)v;
				m_fields[50].valid = true;
				m_fields[50].type = PHOTO_FIELD_INT32;
				m_fields[50].count = 1;
				ret = 0;
			} else {
				ret = SCE_PHOTO_ERROR_HEADER;
			}
			break;
		default:
			break;
		}
	}

	if (!m_fields[47].valid || !m_fields[48].valid)
		ret = SCE_PHOTO_ERROR_HEADER;

	return ret;
}

bool TiffPromoter::ValidateDimensions()
{
	int32_t pixels = m_fields[47].intVal * m_fields[48].intVal;
	if (m_fields[50].valid && m_fields[50].intVal == 3)
		return pixels <= 0x7F800;
	return pixels <= 0x1E0000;
}

int TiffPromoter::FillTableFields()
{
	int err = 0;
	EmitColumn(47, &err, false);
	EmitColumn(48, &err, false);
	EmitColumn(49, &err, false);

	m_width = m_fields[47].intVal;
	m_height = m_fields[48].intVal;

	EmitColumn(PHOTO_F_TITLE, &err, false);
	EmitColumn(PHOTO_F_GENRE_TYPE, &err, false);
	EmitColumn(PHOTO_F_DURATION, &err, false);
	EmitColumn(PHOTO_F_CREATED_TIME, &err, false);
	EmitColumn(PHOTO_F_LAST_UPDATED_TIME, &err, false);
	EmitColumn(PHOTO_F_IMPORTED_TIME, &err, false);
	EmitColumn(PHOTO_F_SIZE, &err, false);
	EmitColumn(PHOTO_F_CONTENT_TYPE, &err, false);
	EmitColumn(PHOTO_F_CONTENT_PATH, &err, true);
	EmitColumn(PHOTO_F_CONTENT_PATH_EXT, &err, false);
	EmitColumn(PHOTO_F_APPLI_TITLE, &err, false);
	EmitColumn(PHOTO_F_APPLI_DESCRIPTION, &err, false);

	SetLocalMonthField(paf::string(m_fields[PHOTO_F_CREATED_TIME].strPtr),
			   PHOTO_F_CREATED_LOCAL_TIME_MONTH);
	EmitColumn(PHOTO_F_CREATED_LOCAL_TIME_MONTH, &err, false);
	EmitColumn(PHOTO_F_SUPPORTED_VERSION, &err, false);
	EmitColumn(PHOTO_F_CODEC_TYPE, &err, false);
	return err;
}

int TiffPromoter::EmitColumn(int fieldId, int *outErr, bool isKey)
{
	for (unsigned int i = 0; i < 32; ++i) {
		if (kTiffColumnMap[i].fieldId == fieldId) {
			int32_t tblId = kTiffColumnMap[i].tableId;
			int32_t colIdx = kTiffColumnMap[i].colIdx;
			const char *colName = g_photoColumnNames[tblId][colIdx];
			if (colName == NULL)
				return 1;
			if (!m_fields[fieldId].valid)
				return 1;
			int ret = ConvertFieldToDbField(
				colName,
				&m_fields[fieldId],
				outErr,
				&m_tables[tblId].fields[m_tables[tblId].count],
				isKey);
			++m_tables[tblId].count;
			return ret;
		}
	}
	return 1;
}

} /* namespace metagen */

extern "C" int TiffPromoterInit(metagen::DbContext *dbCtx, void *promoterCtx)
{
	(void)dbCtx;
	(void)promoterCtx;
	return 0;
}

extern "C" int TiffPromoterTerm(metagen::DbContext *dbCtx, void *promoterCtx)
{
	(void)dbCtx;
	(void)promoterCtx;
	return 0;
}

extern "C" int TiffPromoterPromote(metagen::DbContext *dbCtx,
				   int (*const *checkCancel)(metagen::DbContext *),
				   const metagen::DbCallbacks *callbacks,
				   metagen::PromoterFileContext *fileCtx)
{
	int ret;
	metagen::TiffPromoter *promoter = new metagen::TiffPromoter();
	if (promoter != NULL) {
		ret = promoter->Init(dbCtx, fileCtx);
		if (ret == 0) {
			ret = promoter->Execute(dbCtx, checkCancel, callbacks, fileCtx);
			if (ret == 0)
				ret = promoter->Term(dbCtx);
		}
	} else {
		ret = SCE_METAGEN_ERROR_NO_MEMORY;
	}
	if (promoter != NULL)
		delete promoter;
	return ret;
}

extern "C" metagen::PromoterInterface SceTiffPromoter_E79C12C6 = {
	&TiffPromoterInit,
	&TiffPromoterTerm,
	(int (*)(metagen::DbContext *, int (*const *)(metagen::DbContext *),
		 const metagen::DbCallbacks *, void *))&TiffPromoterPromote
};

extern "C" {
void *__dso_handle;
void __cxa_finalize(void *dso);
extern void (*__start__Zpreinit_array[])(void) __attribute__((weak));
extern void (*__stop__Zpreinit_array[])(void) __attribute__((weak));
extern void (*__start__Zinit_array[])(void) __attribute__((weak));
extern void (*__stop__Zinit_array[])(void) __attribute__((weak));
}

static __attribute__((noinline)) void runInitArray(void)
{
	void (**init)(void);

	__dso_handle = &__dso_handle;
	for (init = __start__Zpreinit_array; init < __stop__Zpreinit_array; ++init) {
		if (*init != NULL)
			(*init)();
	}
	for (init = __start__Zinit_array; init < __stop__Zinit_array; ++init) {
		if (*init != NULL)
			(*init)();
	}
}

static __attribute__((noinline)) void runFini(void)
{
	__cxa_finalize(&__dso_handle);
}

extern "C" int module_start(SceSize arglen, const void *argp)
{
	(void)arglen;
	runInitArray();
	paf::Module *mod = *(paf::Module *const *)argp;
	mod->SetInterface(1, &SceTiffPromoter_E79C12C6);
	return 0;
}

extern "C" int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	runFini();
	return 0;
}
