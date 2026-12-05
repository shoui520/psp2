/*
 * ScePngPromoter (vs0:vsh/common/mms/png_promoter.suprx): PNG IHDR/psvD chunk
 * parser and metadata promoter.
 */
#include "../photo_promoter.h"
#include <photo_makernote/photo_makernote.h>
#include <module/module.h>

namespace metagen {

static inline uint32_t SwapU32(uint32_t v)
{
	return ((v & 0x000000FFu) << 24) |
	       ((v & 0x0000FF00u) << 8) |
	       ((v & 0x00FF0000u) >> 8) |
	       ((v & 0xFF000000u) >> 24);
}

static const uint8_t kPngSignature[8] = {
	0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A
};

static const PhotoColumnMapEntry kPngColumnMap[33] = {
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
	{ PHOTO_F_APPLI_TITLE_ID,		PHOTO_TABLE_VPCONTENT, 13 },
	{ PHOTO_F_APPLI_CONTENT_ID,		PHOTO_TABLE_VPCONTENT, 14 },
	{ PHOTO_F_APPLI_DESCRIPTION,		PHOTO_TABLE_VPCONTENT, 15 },
	{ PHOTO_F_STATUS,			PHOTO_TABLE_VPCONTENT, 17 },
	{ PHOTO_F_APPLI_TITLE_FOR_SORT,		PHOTO_TABLE_VPCONTENT, 23 },
	{ PHOTO_F_CREATED_LOCAL_TIME_MONTH,	PHOTO_TABLE_VPCONTENT, 24 },
	{ PHOTO_F_SUPPORTED_VERSION,		PHOTO_TABLE_VPCONTENT, 25 },
	{ 47,					PHOTO_TABLE_VPCONTENT, 19 },
	{ 48,					PHOTO_TABLE_VPCONTENT, 20 },
	{ PHOTO_F_CODEC_TYPE,			PHOTO_TABLE_PHOTO,     0 },
	{ PHOTO_F_PHOTO_BASE_ID,		PHOTO_TABLE_PHOTO,     3 },
	{ PHOTO_F_ICON_CONTENT_ID,		PHOTO_TABLE_ICON,      0 },
	{ PHOTO_F_ICON_CONTENT_TABLE_TYPE,	PHOTO_TABLE_ICON,      1 },
	{ PHOTO_F_ICON_DATA_TYPE,		PHOTO_TABLE_ICON,      5 },
	{ PHOTO_F_ICON_WIDTH,			PHOTO_TABLE_ICON,      3 },
	{ PHOTO_F_ICON_HEIGHT,			PHOTO_TABLE_ICON,      4 },
	{ PHOTO_F_ICON_PATH,			PHOTO_TABLE_ICON,      2 },
	{ PHOTO_F_ICON_SIZE,			PHOTO_TABLE_ICON,      7 },
	{ PHOTO_F_ICON_DATA,			PHOTO_TABLE_ICON,      9 },
	{ PHOTO_F_ICON_CODEC_TYPE,		PHOTO_TABLE_ICON,      8 },
	{ PHOTO_F_ICON_ASPECT_RATIO,		PHOTO_TABLE_ICON,      10 }
};

class PngParserBase : public PhotoPromoter {
public:
	__attribute__((noinline)) PngParserBase();
	virtual int ParseHeader();
	virtual bool ValidateDimensions();
	virtual int FillTableFields() = 0;
	virtual int EmitColumn(int fieldId, int *outErr, bool isKey) = 0;
	virtual ~PngParserBase();

	__attribute__((noinline)) int InitPng(PromoterFileContext *fileCtx);
	__attribute__((noinline)) int TermPng();
	__attribute__((noinline)) int ParsePsvD();
	__attribute__((noinline)) int ParseIHDR();

protected:
	uint32_t m_chunkLen;		/* +0x58 */
	uint32_t m_chunkType;		/* +0x5C */
	uint32_t m_chunkCrc;		/* +0x60 */
	PhotoMakerNote *m_makerNote;	/* +0x64 */
};

PngParserBase::PngParserBase()
	: PhotoPromoter(), m_makerNote(NULL)
{
	sce_paf_memset(&m_chunkLen, 0, 12);
}

int PngParserBase::TermPng()
{
	if (m_makerNote != NULL) {
		delete m_makerNote;
		m_makerNote = NULL;
	}
	return ResetFields();
}

PngParserBase::~PngParserBase()
{
	TermPng();
}

int PngParserBase::InitPng(PromoterFileContext *fileCtx)
{
	if (m_makerNote != NULL) {
		delete m_makerNote;
		m_makerNote = NULL;
	}
	m_makerNote = new PhotoMakerNote();
	return AllocFields(fileCtx, 51, 18);
}

int PngParserBase::ParsePsvD()
{
	uint8_t *buf = (uint8_t *)sce_paf_malloc(m_chunkLen);
	if (buf == NULL)
		return SCE_PHOTO_ERROR_HEADER;

	int ret;
	if (m_reader->Read(m_chunkLen, buf) == (int)m_chunkLen) {
		ret = m_makerNote->Parse(buf, m_chunkLen);
		if (ret == 0) {
			PhotoMakerNoteText txt;
			if (m_makerNote->GetTag(PHOTO_MAKERNOTE_TAG_GDSC, &txt, 1) == 0)
				SetStringField(PHOTO_F_APPLI_DESCRIPTION, txt.text);
			if (m_makerNote->GetTag(PHOTO_MAKERNOTE_TAG_GPNM, &txt, 1) == 0)
				SetStringField(PHOTO_F_APPLI_TITLE_ID, txt.text);
			if (m_makerNote->GetTag(PHOTO_MAKERNOTE_TAG_GCID, &txt, 1) == 0)
				SetStringField(PHOTO_F_APPLI_CONTENT_ID, txt.text);
			ret = m_makerNote->GetTag(PHOTO_MAKERNOTE_TAG_ALBM, &txt, 1);
			if (ret == 0 && !m_fields[PHOTO_F_APPLI_TITLE].valid)
				SetStringField(PHOTO_F_APPLI_TITLE, txt.text);
		}
	} else {
		ret = SCE_PHOTO_ERROR_HEADER;
	}
	sce_paf_free(buf);
	return ret;
}

int PngParserBase::ParseIHDR()
{
	uint32_t rawW = 0;
	uint32_t rawH = 0;
	uint8_t ihdrFlags[4] = { 0, 0, 0, 0 };
	uint8_t interlace = 0;

	if (m_reader->Read(4, &rawW) != 4)
		return SCE_PHOTO_ERROR_HEADER;
	if (m_reader->Read(4, &rawH) != 4)
		return SCE_PHOTO_ERROR_HEADER;

	uint32_t width = SwapU32(rawW);
	uint32_t height = SwapU32(rawH);
	if (width == 0 || height == 0 || width >= 0x80000000u || height >= 0x80000000u)
		return SCE_PHOTO_ERROR_HEADER;

	m_fields[47].intVal = (int32_t)width;
	m_fields[47].valid = true;
	m_fields[47].type = PHOTO_FIELD_INT32;
	m_fields[47].count = 1;

	m_fields[48].intVal = (int32_t)height;
	m_fields[48].valid = true;
	m_fields[48].type = PHOTO_FIELD_INT32;
	m_fields[48].count = 1;

	if (m_reader->Read(1, &ihdrFlags[0]) != 1)
		return SCE_PHOTO_ERROR_HEADER;
	if (m_reader->Read(1, &ihdrFlags[1]) != 1)
		return SCE_PHOTO_ERROR_HEADER;

	m_fields[49].intVal = (int32_t)ihdrFlags[1];
	m_fields[49].valid = true;
	m_fields[49].type = PHOTO_FIELD_INT32;
	m_fields[49].count = 1;

	if (m_reader->Read(1, &ihdrFlags[2]) != 1)
		return SCE_PHOTO_ERROR_HEADER;
	if (ihdrFlags[2] != 0)
		return SCE_PHOTO_ERROR_UNSUPPORTED;

	if (m_reader->Read(1, &ihdrFlags[3]) != 1)
		return SCE_PHOTO_ERROR_HEADER;
	if (ihdrFlags[3] != 0)
		return SCE_PHOTO_ERROR_UNSUPPORTED;

	if (m_reader->Read(1, &interlace) != 1)
		return SCE_PHOTO_ERROR_HEADER;

	m_fields[50].intVal = (int32_t)interlace;
	m_fields[50].valid = true;
	m_fields[50].type = PHOTO_FIELD_INT32;
	m_fields[50].count = 1;
	return 0;
}

int PngParserBase::ParseHeader()
{
	uint8_t sig[8];
	bool foundEnd = false;

	m_reader->InitFileSize();
	if (m_reader->Seek(0, true) != 0)
		return SCE_PHOTO_ERROR_HEADER;

	if (m_reader->Read(sizeof(sig), sig) != (int)sizeof(sig))
		return SCE_PHOTO_ERROR_HEADER;

	if (sce_paf_memcmp(kPngSignature, sig, sizeof(sig)) != 0)
		return SCE_PHOTO_ERROR_HEADER;

	int ret = 0;
	while (1) {
		if (m_reader->GetPos() >= m_reader->GetFileSize() && foundEnd)
			break;

		sce_paf_memset(&m_chunkLen, 0, 12);
		if (m_reader->Read(4, &m_chunkLen) != 4) {
			ret = SCE_PHOTO_ERROR_HEADER;
			break;
		}
		m_chunkLen = SwapU32(m_chunkLen);
		if (m_chunkLen > 0x7FFFFFFFu) {
			ret = SCE_PHOTO_ERROR_HEADER;
			break;
		}

		if (m_reader->Read(4, &m_chunkType) != 4) {
			ret = SCE_PHOTO_ERROR_HEADER;
			break;
		}
		m_chunkType = SwapU32(m_chunkType);

		switch (m_chunkType) {
		case 0x70737644u: /* 'psvD' */
			ret = ParsePsvD();
			break;
		case 0x49484452u: /* 'IHDR' */
			ret = ParseIHDR();
			break;
		case 0x49454E44u: /* 'IEND' */
			foundEnd = true;
			break;
		case 0x49444154u: /* 'IDAT' */
			if (m_reader->Seek((int64_t)m_chunkLen, false) != 0)
				ret = SCE_PHOTO_ERROR_HEADER;
			break;
		default:
			if (m_reader->Seek((int64_t)m_chunkLen, false) != 0)
				ret = SCE_PHOTO_ERROR_HEADER;
			break;
		}

		if (ret != 0) {
			if (ret != SCE_PHOTO_ERROR_UNSUPPORTED)
				ret = SCE_PHOTO_ERROR_HEADER;
			break;
		}

		if (m_reader->Read(4, &m_chunkCrc) != 4) {
			ret = SCE_PHOTO_ERROR_HEADER;
			break;
		}
	}

	if (!m_fields[47].valid || !m_fields[48].valid || !m_fields[49].valid)
		ret = SCE_PHOTO_ERROR_HEADER;

	return ret;
}

bool PngParserBase::ValidateDimensions()
{
	int32_t pixels = m_fields[47].intVal * m_fields[48].intVal;
	if (pixels <= 0)
		return false;

	if (m_fields[50].valid && m_fields[50].intVal == 1)
		return pixels <= 0x7F800;

	if (m_fields[49].intVal == 3)
		return pixels <= 0x7F800;

	return pixels <= 0x1E0000;
}

class PngPromoter : public PngParserBase {
public:
	__attribute__((noinline)) PngPromoter();
	virtual int FillTableFields();
	virtual int EmitColumn(int fieldId, int *outErr, bool isKey);
	virtual ~PngPromoter();

	__attribute__((noinline)) int Init(DbContext *dbCtx, PromoterFileContext *fileCtx);
	__attribute__((noinline)) int Term(DbContext *dbCtx);

private:
	paf::thread::Mutex m_mutex;	/* +0x68 */
};

PngPromoter::PngPromoter()
	: PngParserBase(), m_mutex("ScePngPromoter", 0)
{
}

PngPromoter::~PngPromoter()
{
}

int PngPromoter::Init(DbContext *dbCtx, PromoterFileContext *fileCtx)
{
	(void)dbCtx;
	return InitPng(fileCtx);
}

int PngPromoter::Term(DbContext *dbCtx)
{
	(void)dbCtx;
	return TermPng();
}

int PngPromoter::FillTableFields()
{
	int err = 0;
	EmitColumn(47, &err, false);
	EmitColumn(48, &err, false);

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
	EmitColumn(PHOTO_F_APPLI_CONTENT_ID, &err, false);
	EmitColumn(PHOTO_F_APPLI_TITLE_ID, &err, false);
	EmitColumn(PHOTO_F_APPLI_DESCRIPTION, &err, false);

	SetLocalMonthField(paf::string(m_fields[PHOTO_F_CREATED_TIME].strPtr),
			   PHOTO_F_CREATED_LOCAL_TIME_MONTH);
	EmitColumn(PHOTO_F_CREATED_LOCAL_TIME_MONTH, &err, false);
	EmitColumn(PHOTO_F_SUPPORTED_VERSION, &err, false);
	EmitColumn(PHOTO_F_CODEC_TYPE, &err, false);
	return err;
}

int PngPromoter::EmitColumn(int fieldId, int *outErr, bool isKey)
{
	for (unsigned int i = 0; i < 33; ++i) {
		if (kPngColumnMap[i].fieldId == fieldId) {
			int32_t tblId = kPngColumnMap[i].tableId;
			int32_t colIdx = kPngColumnMap[i].colIdx;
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

extern "C" int PngPromoterInit(metagen::DbContext *dbCtx, void *promoterCtx)
{
	(void)dbCtx;
	(void)promoterCtx;
	return 0;
}

extern "C" int PngPromoterTerm(metagen::DbContext *dbCtx, void *promoterCtx)
{
	(void)dbCtx;
	(void)promoterCtx;
	return 0;
}

extern "C" int PngPromoterPromote(metagen::DbContext *dbCtx,
				  int (*const *checkCancel)(metagen::DbContext *),
				  const metagen::DbCallbacks *callbacks,
				  metagen::PromoterFileContext *fileCtx)
{
	int ret;
	metagen::PngPromoter *promoter = new metagen::PngPromoter();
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

extern "C" metagen::PromoterInterface ScePngPromoter_0C5150AE = {
	&PngPromoterInit,
	&PngPromoterTerm,
	(int (*)(metagen::DbContext *, int (*const *)(metagen::DbContext *),
		 const metagen::DbCallbacks *, void *))&PngPromoterPromote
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
	mod->SetInterface(1, &ScePngPromoter_0C5150AE);
	return 0;
}

extern "C" int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	runFini();
	return 0;
}
