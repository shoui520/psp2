/*
 * SceGifPromoter (vs0:vsh/common/mms/gif_promoter.suprx): GIF image header
 * parser and metadata promoter.
 */
#include "../photo_promoter.h"
#include <module/module.h>

namespace metagen {

static const PhotoColumnMapEntry kGifColumnMap[31] = {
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

class GifPromoter : public PhotoPromoter {
public:
	__attribute__((noinline)) GifPromoter();
	virtual int ParseHeader();
	virtual bool ValidateDimensions();
	virtual int FillTableFields();
	virtual int EmitColumn(int fieldId, int *outErr, bool isKey);
	virtual ~GifPromoter();

	__attribute__((noinline)) int Init(DbContext *dbCtx, PromoterFileContext *fileCtx);
	__attribute__((noinline)) int Term(DbContext *dbCtx);

private:
	paf::thread::Mutex m_mutex;	/* +0x58 */
};

GifPromoter::GifPromoter()
	: PhotoPromoter(), m_mutex("SceGifPromoter", 0)
{
}

GifPromoter::~GifPromoter()
{
}

int GifPromoter::Init(DbContext *dbCtx, PromoterFileContext *fileCtx)
{
	(void)dbCtx;
	return AllocFields(fileCtx, 49, PHOTO_CODEC_GIF);
}

int GifPromoter::Term(DbContext *dbCtx)
{
	(void)dbCtx;
	return ResetFields();
}

int GifPromoter::ParseHeader()
{
	uint8_t header[16];
	m_reader->InitFileSize();
	if (m_reader->Seek(0, true) != 0)
		return SCE_PHOTO_ERROR_HEADER;

	if (m_reader->Read(sizeof(header), header) != (int)sizeof(header))
		return SCE_PHOTO_ERROR_HEADER;

	if (sce_paf_strncmp((const char *)header, "GIF", 3) != 0)
		return SCE_PHOTO_ERROR_HEADER;

	if (sce_paf_strncmp((const char *)(header + 3), "89a", 3) != 0 &&
	    sce_paf_strncmp((const char *)(header + 3), "87a", 3) != 0)
		return SCE_PHOTO_ERROR_HEADER;

	uint16_t width = (uint16_t)((uint32_t)header[6] | ((uint32_t)header[7] << 8));
	uint16_t height = (uint16_t)((uint32_t)header[8] | ((uint32_t)header[9] << 8));

	m_fields[47].i32 = (int32_t)width;
	m_fields[47].valid = true;
	m_fields[47].type = PHOTO_FIELD_INT32;
	m_fields[47].count = 1;

	m_fields[48].i32 = (int32_t)height;
	m_fields[48].valid = true;
	m_fields[48].type = PHOTO_FIELD_INT32;
	m_fields[48].count = 1;

	return 0;
}

bool GifPromoter::ValidateDimensions()
{
	int64_t pixels = (int64_t)m_fields[47].i32 * (int64_t)m_fields[48].i32;
	if (pixels > 0 && pixels <= 0x7F800)
		return true;
	return false;
}

int GifPromoter::FillTableFields()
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

int GifPromoter::EmitColumn(int fieldId, int *outErr, bool isKey)
{
	for (unsigned int i = 0; i < 31; ++i) {
		if (kGifColumnMap[i].fieldId == fieldId) {
			int32_t tblId = kGifColumnMap[i].tableId;
			int32_t colIdx = kGifColumnMap[i].colIdx;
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

extern "C" int GifPromoterInit(metagen::DbContext *dbCtx, void *promoterCtx)
{
	(void)dbCtx;
	(void)promoterCtx;
	return 0;
}

extern "C" int GifPromoterTerm(metagen::DbContext *dbCtx, void *promoterCtx)
{
	(void)dbCtx;
	(void)promoterCtx;
	return 0;
}

extern "C" int GifPromoterPromote(metagen::DbContext *dbCtx,
				  int (*const *checkCancel)(metagen::DbContext *),
				  const metagen::DbCallbacks *callbacks,
				  metagen::PromoterFileContext *fileCtx)
{
	int ret;
	metagen::GifPromoter *promoter = new metagen::GifPromoter();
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

extern "C" metagen::PromoterInterface SceGifPromoter_64BEB5DE = {
	&GifPromoterInit,
	&GifPromoterTerm,
	(int (*)(metagen::DbContext *, int (*const *)(metagen::DbContext *),
		 const metagen::DbCallbacks *, void *))&GifPromoterPromote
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
	mod->SetInterface(1, &SceGifPromoter_64BEB5DE);
	return 0;
}

extern "C" int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	runFini();
	return 0;
}
