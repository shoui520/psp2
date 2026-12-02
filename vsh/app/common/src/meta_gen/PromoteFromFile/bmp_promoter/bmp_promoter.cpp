/*
 * SceBmpPromoter (vs0:vsh/common/mms/bmp_promoter.suprx): BMP image header
 * parser and metadata promoter.
 */
#include "../photo_promoter.h"
#include <module/module.h>

namespace metagen {

static const PhotoColumnMapEntry kBmpColumnMap[31] = {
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

class BmpPromoter : public PhotoPromoter {
public:
	__attribute__((noinline)) BmpPromoter();
	virtual int ParseHeader();
	virtual bool ValidateDimensions();
	virtual int FillTableFields();
	virtual int EmitColumn(int fieldId, int *outErr, bool isKey);
	virtual ~BmpPromoter();

	__attribute__((noinline)) int Init(DbContext *dbCtx, PromoterFileContext *fileCtx);
	__attribute__((noinline)) int Term(DbContext *dbCtx);

private:
	paf::thread::Mutex m_mutex;	/* +0x58 */
};

BmpPromoter::BmpPromoter()
	: PhotoPromoter(), m_mutex("SceBmpPromoter", 0)
{
}

BmpPromoter::~BmpPromoter()
{
}

int BmpPromoter::Init(DbContext *dbCtx, PromoterFileContext *fileCtx)
{
	(void)dbCtx;
	return AllocFields(fileCtx, 50, PHOTO_CODEC_BMP);
}

int BmpPromoter::Term(DbContext *dbCtx)
{
	(void)dbCtx;
	return ResetFields();
}

int BmpPromoter::ParseHeader()
{
	uint8_t header[18];
	m_reader->InitFileSize();
	if (m_reader->Seek(0, true) != 0)
		return SCE_PHOTO_ERROR_HEADER;

	if (m_reader->Read(sizeof(header), header) != (int)sizeof(header))
		return SCE_PHOTO_ERROR_HEADER;

	if (sce_paf_strncmp((const char *)header, "BM", 2) != 0)
		return SCE_PHOTO_ERROR_HEADER;

	int32_t dibSize = (int32_t)((uint32_t)header[14] |
				    ((uint32_t)header[15] << 8) |
				    ((uint32_t)header[16] << 16) |
				    ((uint32_t)header[17] << 24));
	int ret = 0;

	if (dibSize == 124 || dibSize == 108 || dibSize == 64 || dibSize == 56 || dibSize == 40) {
		int32_t width = 0;
		if (m_reader->Read(4, &width) == 4) {
			int32_t height = 0;
			if (m_reader->Read(4, &height) == 4) {
				if (width > 0 && height != 0) {
					if (height < 0)
						height = -height;
					m_fields[47].i32 = width;
					m_fields[47].valid = true;
					m_fields[47].type = PHOTO_FIELD_INT32;
					m_fields[47].count = 1;

					m_fields[48].i32 = height;
					m_fields[48].valid = true;
					m_fields[48].type = PHOTO_FIELD_INT32;
					m_fields[48].count = 1;

					int16_t planes = 0;
					if (m_reader->Read(2, &planes) == 2) {
						int16_t bpp = 0;
						if (m_reader->Read(2, &bpp) == 2) {
							m_fields[49].i32 = (int32_t)bpp;
							m_fields[49].valid = true;
							m_fields[49].type = PHOTO_FIELD_INT32;
							m_fields[49].count = 1;

							int32_t comp = 0;
							if (m_reader->Read(4, &comp) == 4) {
								if ((bpp == 1 && comp == 0) ||
								    (bpp == 4 && comp == 0) ||
								    (bpp == 8 && comp == 0) ||
								    (bpp == 16 && (comp == 0 || comp == 3)) ||
								    (bpp == 24 && comp == 0) ||
								    (bpp == 32 && (comp == 0 || comp == 3)))
									ret = 0;
								else
									ret = SCE_PHOTO_ERROR_UNSUPPORTED;
							} else {
								ret = SCE_PHOTO_ERROR_HEADER;
							}
						} else {
							ret = SCE_PHOTO_ERROR_HEADER;
						}
					} else {
						ret = SCE_PHOTO_ERROR_HEADER;
					}
				} else {
					ret = SCE_PHOTO_ERROR_HEADER;
				}
			} else {
				ret = SCE_PHOTO_ERROR_HEADER;
			}
		} else {
			ret = SCE_PHOTO_ERROR_HEADER;
		}
	} else if (dibSize == 12) {
		int16_t width = 0;
		if (m_reader->Read(2, &width) == 2) {
			int16_t height = 0;
			if (m_reader->Read(2, &height) == 2) {
				if (width > 0 && height != 0) {
					if (height < 0)
						height = -height;
					m_fields[47].i32 = (int32_t)width;
					m_fields[47].valid = true;
					m_fields[47].type = PHOTO_FIELD_INT32;
					m_fields[47].count = 1;

					m_fields[48].i32 = (int32_t)height;
					m_fields[48].valid = true;
					m_fields[48].type = PHOTO_FIELD_INT32;
					m_fields[48].count = 1;

					int16_t planes = 0;
					if (m_reader->Read(2, &planes) == 2) {
						int16_t bpp = 0;
						if (m_reader->Read(2, &bpp) == 2) {
							m_fields[49].i32 = (int32_t)bpp;
							m_fields[49].valid = true;
							m_fields[49].type = PHOTO_FIELD_INT32;
							m_fields[49].count = 1;
						} else {
							ret = SCE_PHOTO_ERROR_HEADER;
						}
					} else {
						ret = SCE_PHOTO_ERROR_HEADER;
					}
				} else {
					ret = SCE_PHOTO_ERROR_HEADER;
				}
			} else {
				ret = SCE_PHOTO_ERROR_HEADER;
			}
		} else {
			ret = SCE_PHOTO_ERROR_HEADER;
		}
	} else {
		ret = SCE_PHOTO_ERROR_HEADER;
	}

	if (!m_fields[47].valid || !m_fields[48].valid || !m_fields[49].valid)
		ret = SCE_PHOTO_ERROR_HEADER;

	return ret;
}

bool BmpPromoter::ValidateDimensions()
{
	int64_t pixels = (int64_t)m_fields[47].i32 * (int64_t)m_fields[48].i32;
	if (pixels <= 0)
		return false;

	switch (m_fields[49].i32) {
	case 1:
	case 4:
	case 8:
	case 16:
		return pixels <= 0x7F800;
	case 24:
	case 32:
		return pixels <= 0x1E0000;
	default:
		return false;
	}
}

int BmpPromoter::FillTableFields()
{
	int err = 0;
	EmitColumn(47, &err, false);
	EmitColumn(48, &err, false);

	m_width = m_fields[47].i32;
	m_height = m_fields[48].i32;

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

int BmpPromoter::EmitColumn(int fieldId, int *outErr, bool isKey)
{
	for (unsigned int i = 0; i < 31; ++i) {
		if (kBmpColumnMap[i].fieldId == fieldId) {
			int32_t tblId = kBmpColumnMap[i].tableId;
			int32_t colIdx = kBmpColumnMap[i].colIdx;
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

extern "C" int BmpPromoterInit(metagen::DbContext *dbCtx, void *promoterCtx)
{
	(void)dbCtx;
	(void)promoterCtx;
	return 0;
}

extern "C" int BmpPromoterTerm(metagen::DbContext *dbCtx, void *promoterCtx)
{
	(void)dbCtx;
	(void)promoterCtx;
	return 0;
}

extern "C" int BmpPromoterPromote(metagen::DbContext *dbCtx,
				  int (*const *checkCancel)(metagen::DbContext *),
				  const metagen::DbCallbacks *callbacks,
				  metagen::PromoterFileContext *fileCtx)
{
	int ret;
	metagen::BmpPromoter *promoter = new metagen::BmpPromoter();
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

extern "C" metagen::PromoterInterface SceBmpPromoter_42175267 = {
	&BmpPromoterInit,
	&BmpPromoterTerm,
	(int (*)(metagen::DbContext *, int (*const *)(metagen::DbContext *),
		 const metagen::DbCallbacks *, void *))&BmpPromoterPromote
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
	mod->SetInterface(1, &SceBmpPromoter_42175267);
	return 0;
}

extern "C" int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	runFini();
	return 0;
}
