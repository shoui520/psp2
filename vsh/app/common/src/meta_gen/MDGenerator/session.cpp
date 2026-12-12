/*
 * Session: per-database promotion session, built-in promoter registry,
 * extension/GUID/name matching, and fallback metadata insertion.
 */
#include "md_generator.h"
#include <std/stdlib.h>
#include <std/string.h>
#include <std/stdio.h>
#include <std/ctype.h>
#include <file/localfile.h>
#include <datetime/datetime.h>

extern "C" {
extern const int SceBmpPromoter_42175267;
extern const int SceGifPromoter_64BEB5DE;
extern const int SceJpegPromoter_3AFAE967;
extern const int ScePngPromoter_0C5150AE;
extern const int SceTiffPromoter_E79C12C6;
extern const int SceMsvPromoter_0AD08C4C;
extern const int SceMp3Promoter_4D6FC690;
extern const int SceAACPromoter_CB9AB056;
extern const int SceRiffPromoter_974CC698;
}

namespace metagen {

static const char *const s_mp3Exts[] = { ".mp3", NULL };
static const char *const s_aacExts[] = {
	".mp4", ".m4a", ".ma4", ".m4b", ".aac", ".3gp", ".3g2", ".3gp2", NULL
};
static const char *const s_riffExts[] = { ".wav", NULL };
static const char *const s_jpegExts[] = { ".jpg", ".jpeg", ".mpo", NULL };
static const char *const s_gifExts[] = { ".gif", NULL };
static const char *const s_pngExts[] = { ".png", NULL };
static const char *const s_bmpExts[] = { ".bmp", NULL };
static const char *const s_tiffExts[] = { ".tif", ".tiff", NULL };
static const char *const s_msvExts[] = { ".mp4", ".mnv", ".mgv", ".m4v", NULL };

static const PromoterDesc s_builtinPromoters[9] = {
	{ 4,  1, 0, &SceBmpPromoter_42175267,  "BmpPromoter",  s_bmpExts,  "bmp_promoter.suprx",  0x10,  1 },
	{ 5,  1, 0, &SceGifPromoter_64BEB5DE,  "GifPromoter",  s_gifExts,  "gif_promoter.suprx",  0x10,  1 },
	{ 6,  1, 0, &SceJpegPromoter_3AFAE967, "JpegPromoter", s_jpegExts, "jpeg_promoter.suprx", 0x10,  1 },
	{ 7,  1, 0, &ScePngPromoter_0C5150AE,  "PngPromoter",  s_pngExts,  "png_promoter.suprx",  0x10,  1 },
	{ 8,  1, 0, &SceTiffPromoter_E79C12C6, "TiffPromoter", s_tiffExts, "tiff_promoter.suprx", 0x10,  1 },
	{ 3,  1, 0, &SceMsvPromoter_0AD08C4C,  "MsvPromoter",  s_msvExts,  "MsvPromoter.suprx",   0x100, 1 },
	{ 9,  1, 0, &SceMp3Promoter_4D6FC690,  "Mp3Promoter",  s_mp3Exts,  "Mp3Promoter.suprx",   0x1,   1 },
	{ 10, 1, 0, &SceAACPromoter_CB9AB056,  "AACPromoter",  s_aacExts,  "AACPromoter.suprx",   0x1,   1 },
	{ 11, 1, 0, &SceRiffPromoter_974CC698, "RiffPromoter", s_riffExts, "RiffPromoter.suprx",  0x1,   1 }
};

Session::Session(const DbConnectionParam *connParam, const SessionConfig *cfg,
		 bool useBuiltinPromoters, PromoterLoader *loader)
	: m_dbCtx(NULL), m_cancelCtx(NULL), m_cfg(*cfg), m_txCount(0),
	  m_conn(connParam->connection), m_promoters(), m_useBuiltins(useBuiltinPromoters),
	  m_dbAdapter(NULL), m_callbacks(), m_skipFlush(false), m_reserved(0),
	  m_loader(loader), m_configVersion(-1)
{

	if (useBuiltinPromoters) {
		for (int i = 0; i < 9; i++)
			m_promoters.push_back(&s_builtinPromoters[i]);
	}

	if (m_cfg.batchLimit == 0)
		m_cfg.batchLimit = 100;

	m_dbAdapter = new DbAdapter();
	if (m_dbAdapter == NULL)
		return;

	m_dbCtx = new DbContext();
	if (m_dbCtx == NULL) {
		if (m_dbAdapter != NULL) {
			delete m_dbAdapter;
			m_dbAdapter = NULL;
		}
		return;
	}

	m_dbCtx->connPtr = &m_conn;
	m_dbCtx->txCountPtr = &m_txCount;
	m_dbCtx->cfgPtr = &m_cfg;

	m_cancelCtx = new CancelContext();
	if (m_cancelCtx == NULL) {
		if (m_dbAdapter != NULL) {
			delete m_dbAdapter;
			m_dbAdapter = NULL;
		}
		if (m_dbCtx != NULL) {
			delete m_dbCtx;
			m_dbCtx = NULL;
		}
		return;
	}

	m_callbacks.upsertRow = &DbAdapter::UpsertRow;
	m_callbacks.deleteRow = &DbAdapter::DeleteRow;
	m_callbacks.checkCancel = &Session::CheckCancelCallback;
}

Session::~Session()
{
	if (!m_skipFlush && m_dbAdapter != NULL && m_dbCtx != NULL)
		DbAdapter::FlushTx(m_dbCtx);

	if (m_dbCtx != NULL) {
		delete m_dbCtx;
		m_dbCtx = NULL;
	}
	if (m_cancelCtx != NULL) {
		delete m_cancelCtx;
		m_cancelCtx = NULL;
	}
	if (m_dbAdapter != NULL) {
		delete m_dbAdapter;
		m_dbAdapter = NULL;
	}
}

int Session::PromoteFallbackFile(DbContext *dbCtx, int (*const *checkCancel)(DbContext *),
				 const DbCallbacks *callbacks,
				 const PromoterFileContext *fileCtx)
{
	(void)checkCancel;
	int ret;
	paf::string title;
	paf::LocalFileStat st;
	paf::string pathStr;
	paf::datetime::DateTime now = paf::datetime::DateTime::UTC();
	SceInt64 rowid = 0;

	if (fileCtx != NULL && callbacks != NULL) {
		MetadataField *fields =
			(MetadataField *)sce_paf_malloc(sizeof(MetadataField) * 8);
		if (fields != NULL) {
			for (int i = 0; i < 8; i++) {
				fields[i].isKey = false;
				fields[i].type = 0;
				fields[i].data = NULL;
				fields[i].size = 0;
			}

			if (fileCtx->filePath != NULL) {
				fields[0].isKey = true;
				fields[0].type = 2;
				fields[0].name = "content_path";

				size_t pathLen = sce_paf_strlen(fileCtx->filePath);
				char *pathBuf = (char *)sce_paf_malloc(pathLen + 1);
				if (pathBuf != NULL) {
					sce_paf_memset(pathBuf, 0, pathLen + 1);
					sce_paf_memcpy(pathBuf, fileCtx->filePath, pathLen);
					fields[0].data = pathBuf;
					fields[0].size = sce_paf_strlen(fileCtx->filePath);

					pathStr = fileCtx->filePath;
					size_t slashPos =
						pathStr.rfind("/", paf::string::npos,
							      sce_paf_strlen("/")) + 1;
					size_t dotPos =
						pathStr.rfind(".", paf::string::npos,
							      sce_paf_strlen("."));
					title = pathStr.substr(slashPos, dotPos - slashPos);

					fields[1].isKey = false;
					fields[1].type = 2;
					fields[1].name = "title";

					char *titleBuf =
						(char *)sce_paf_malloc(title.length() + 1);
					if (titleBuf != NULL) {
						sce_paf_memset(titleBuf, 0, title.length() + 1);
						sce_paf_memcpy(titleBuf, title.c_str(),
							       title.length());
						fields[1].data = titleBuf;
						fields[1].size = title.length();

						paf::LocalFile::Getstat(fileCtx->filePath, &st);
						fields[2].isKey = false;
						fields[2].type = 1;
						fields[2].name = "size";

						int32_t *sizeVal =
							(int32_t *)sce_paf_malloc(sizeof(int32_t));
						if (sizeVal != NULL) {
							*sizeVal = (int32_t)st.st_size;
							fields[2].data = sizeVal;
							fields[2].size = sizeof(int32_t);

							char *ctimeBuf =
								(char *)sce_paf_malloc(25);
							if (ctimeBuf != NULL) {
								sce_paf_memset(ctimeBuf, 0, 25);
								sce_paf_snprintf(
									ctimeBuf, 25,
									"%04d-%02d-%02dT%02d:%02d:%02d",
									st.st_ctime.m_year,
									st.st_ctime.m_month,
									st.st_ctime.m_day,
									st.st_ctime.m_hour,
									st.st_ctime.m_minute,
									st.st_ctime.m_second);
								fields[3].isKey = false;
								fields[3].type = 4;
								fields[3].name = "created_time";
								fields[3].data = ctimeBuf;
								fields[3].size = 25;

								char *mtimeBuf =
									(char *)sce_paf_malloc(25);
								if (mtimeBuf != NULL) {
									sce_paf_memset(mtimeBuf, 0,
										       25);
									sce_paf_snprintf(
										mtimeBuf, 25,
										"%04d-%02d-%02dT%02d:%02d:%02d",
										st.st_mtime.m_year,
										st.st_mtime.m_month,
										st.st_mtime.m_day,
										st.st_mtime.m_hour,
										st.st_mtime.m_minute,
										st.st_mtime.m_second);
									fields[4].isKey = false;
									fields[4].type = 4;
									fields[4].name =
										"last_updated_time";
									fields[4].data = mtimeBuf;
									fields[4].size = 25;

									char *itimeBuf =
										(char *)sce_paf_malloc(
											25);
									if (itimeBuf != NULL) {
										sce_paf_memset(
											itimeBuf,
											0, 25);
										sce_paf_snprintf(
											itimeBuf,
											25,
											"%04d-%02d-%02dT%02d:%02d:%02d",
											now.m_year,
											now.m_month,
											now.m_day,
											now.m_hour,
											now.m_minute,
											now.m_second);
										fields[5].isKey =
											false;
										fields[5].type = 4;
										fields[5].name =
											"imported_time";
										fields[5].data =
											itimeBuf;
										fields[5].size = 25;

										int32_t *ctVal =
											(int32_t *)sce_paf_malloc(
												sizeof(int32_t));
										if (ctVal != NULL) {
											fields[6].isKey =
												false;
											fields[6].type = 1;
											fields[6].name =
												"container_type";
											*ctVal = 0;
											fields[6].data =
												ctVal;
											fields[6].size =
												sizeof(int32_t);

											int32_t *statusVal =
												(int32_t *)sce_paf_malloc(
													sizeof(int32_t));
											if (statusVal !=
											    NULL) {
												fields[7].isKey =
													false;
												fields[7].type =
													1;
												fields[7].name =
													"status";
												*statusVal =
													7;
												fields[7].data =
													statusVal;
												fields[7].size =
													sizeof(int32_t);

												ret = callbacks->upsertRow(
													dbCtx,
													&dbCtx->fallbackTable,
													fields, 8,
													&rowid);
											} else {
												ret = SCE_METAGEN_ERROR_NO_MEMORY;
											}
										} else {
											ret = SCE_METAGEN_ERROR_NO_MEMORY;
										}
									} else {
										ret = SCE_METAGEN_ERROR_NO_MEMORY;
									}
								} else {
									ret = SCE_METAGEN_ERROR_NO_MEMORY;
								}
							} else {
								ret = SCE_METAGEN_ERROR_NO_MEMORY;
							}
						} else {
							ret = SCE_METAGEN_ERROR_NO_MEMORY;
						}
					} else {
						ret = SCE_METAGEN_ERROR_NO_MEMORY;
					}
				} else {
					ret = SCE_METAGEN_ERROR_NO_MEMORY;
				}
			} else {
				ret = SCE_METAGEN_ERROR_INVALID_ARG;
			}
		} else {
			ret = SCE_METAGEN_ERROR_NO_MEMORY;
		}

		if (fields != NULL) {
			for (int i = 0; i < 8; i++) {
				if (fields[i].data != NULL) {
					sce_paf_free(fields[i].data);
					fields[i].data = NULL;
				}
			}
			sce_paf_free(fields);
		}
	} else {
		ret = SCE_METAGEN_ERROR_INVALID_ARG;
	}

	return ret;
}

int Session::RunPromoter(const PromoterInterface *iface, Session *self,
			 PromoterFileContext *fileCtx)
{
	if (iface == NULL || self == NULL || fileCtx == NULL)
		return SCE_METAGEN_ERROR_INVALID_ARG;

	int ret = iface->init(self->m_dbCtx, fileCtx);
	if (ret != 0)
		return ret;

	ret = iface->promote(self->m_dbCtx, &m_callbacks.checkCancel, &m_callbacks, fileCtx);
	if (ret == 0)
		return iface->term(self->m_dbCtx, fileCtx);

	iface->term(self->m_dbCtx, fileCtx);
	return ret;
}

int Session::CheckCancelCallback(DbContext *dbCtx)
{
	if (dbCtx != NULL)
		return dbCtx->cancelCb(dbCtx->reqId);
	return 0;
}

int Session::PromoteByExtension(Session *self, const GenerateFileParam *param,
				PromoterFileContext *fileCtx)
{
	int ret = SCE_METAGEN_ERROR_NOT_PROMOTED;
	PromoterInterface *iface = NULL;

	if (self == NULL || param == NULL || fileCtx == NULL)
		return SCE_METAGEN_ERROR_INVALID_ARG;

	bool canceled = false;
	for (size_t i = 0; i < m_promoters.size() && !canceled; i++) {
		const PromoterDesc *desc = m_promoters[i];
		if (desc == NULL || (desc->mediaMask & param->mediaMask) == 0)
			continue;

		const char *const *extPtr = desc->extensions;
		if (extPtr == NULL)
			continue;

		while (*extPtr != NULL && !canceled) {
			paf::string lowerPath(param->filePath);
			for (size_t k = 0; k < lowerPath.length(); k++)
				lowerPath[k] = (char)sce_paf_tolower(lowerPath[k]);

			paf::string lowerExt(*extPtr);
			for (size_t k = 0; k < lowerExt.length(); k++)
				lowerExt[k] = (char)sce_paf_tolower(lowerExt[k]);

			size_t pos = lowerPath.rfind(lowerExt.c_str(), paf::string::npos,
						     lowerExt.length());
			if (pos != paf::string::npos &&
			    pos == lowerPath.length() - lowerExt.length()) {
				sce_paf_fseek(fileCtx->file, 0, 0);
				if (m_loader != NULL)
					m_loader->GetPromoter(desc, &iface);
				if (iface == NULL) {
					ret = SCE_METAGEN_ERROR_NO_MEMORY;
					break;
				}
				if (self->m_dbCtx != NULL &&
				    self->m_dbCtx->cancelCb(self->m_dbCtx->reqId) != 0) {
					ret = SCE_METAGEN_ERROR_CANCELED;
					canceled = true;
					break;
				}
				fileCtx->cancelCtx = self->m_cancelCtx;
				ret = RunPromoter(iface, self, fileCtx);
				if (ret != 0) {
					iface->term(self->m_dbCtx, fileCtx);
					if (iface != NULL && m_loader != NULL)
						m_loader->MaybeUnload();
					break;
				}
				if (iface != NULL && m_loader != NULL)
					m_loader->MaybeUnload();
			}
			extPtr++;
			if (extPtr == NULL)
				break;
		}
	}

	return ret;
}

int Session::PromoteByGuid(Session *self, const GenerateFileParam *param,
			   PromoterFileContext *fileCtx)
{
	PromoterInterface *iface = NULL;
	const PromoterDesc *found = NULL;
	int ret = SCE_METAGEN_ERROR_PROMOTER_NOT_FOUND;

	for (size_t i = 0; i < m_promoters.size(); ) {
		const PromoterDesc *desc = m_promoters[i];
		if (desc != NULL) {
			if ((desc->mediaMask & param->mediaMask) != 0) {
				if (desc->guid == (uint64_t)param->promoterGuid) {
					found = desc;
					ret = 0;
					break;
				}
			} else {
				i++;
			}
		}
	}

	if (ret != 0)
		return ret;

	paf::string lowerPath(param->filePath);
	for (size_t k = 0; k < lowerPath.length(); k++)
		lowerPath[k] = (char)sce_paf_tolower(lowerPath[k]);

	paf::string lowerExt(found->extensions[0]);
	for (size_t k = 0; k < lowerExt.length(); k++)
		lowerExt[k] = (char)sce_paf_tolower(lowerExt[k]);

	size_t pos = lowerPath.rfind(lowerExt.c_str(), paf::string::npos, lowerExt.length());
	if (pos != paf::string::npos && pos == lowerPath.length() - lowerExt.length()) {
		sce_paf_fseek(fileCtx->file, 0, 0);
		if (m_loader != NULL)
			m_loader->GetPromoter(found, &iface);
		if (iface == NULL)
			return SCE_METAGEN_ERROR_NO_MEMORY;

		if (self->m_dbCtx != NULL &&
		    self->m_dbCtx->cancelCb(self->m_dbCtx->reqId) != 0)
			return SCE_METAGEN_ERROR_CANCELED;

		fileCtx->cancelCtx = self->m_cancelCtx;
		ret = RunPromoter(iface, self, fileCtx);
		if (ret != 0) {
			/* a failed promoter is unloaded before the error goes back */
			if (iface != NULL && m_loader != NULL)
				m_loader->MaybeUnload();
			return ret;
		}
		if (iface != NULL && m_loader != NULL)
			m_loader->MaybeUnload();
	}

	return ret;
}

int Session::PromoteFile(Session *self, const GenerateFileParam *param)
{
	if (self == NULL || param == NULL || param->filePath == NULL)
		return SCE_METAGEN_ERROR_INVALID_ARG;

	bool validPath = true;
	{
		paf::string pathStr(param->filePath);
		size_t dotPos = pathStr.rfind(".", paf::string::npos, sce_paf_strlen("."));
		size_t slashPos = pathStr.rfind("/", paf::string::npos, sce_paf_strlen("/"));
		if ((int)(dotPos - slashPos) <= 1)
			validPath = false;
	}
	if (!validPath)
		return SCE_METAGEN_ERROR_INVALID_PATH;

	PromoterFileContext fileCtx;
	fileCtx.cancelCtx = NULL;
	fileCtx.param = param;
	fileCtx.extraFlags = 0;
	fileCtx.configVersion = -1;
	if (param->extraFlags != 0)
		fileCtx.extraFlags = param->extraFlags;
	fileCtx.filePath = param->filePath;
	fileCtx.promoterGuid = param->promoterGuid;
	fileCtx.mrid = param->mrid;

	sce_paf_FILE *fp = sce_paf_fopen(param->filePath, "r");
	if (fp == NULL)
		return SCE_METAGEN_ERROR_FILE_OPEN;

	fileCtx.file = fp;

	if (m_configVersion == -1) {
		int32_t val = 1;
		if (ReadConfigInt(self->m_conn, 0, &val) != 0)
			m_configVersion = 1;
		else
			m_configVersion = val;
	}
	fileCtx.configVersion = m_configVersion;

	int ret;
	if (param->promoterGuid != 0)
		ret = PromoteByGuid(self, param, &fileCtx);
	else
		ret = PromoteByExtension(self, param, &fileCtx);

	if (ret == SCE_METAGEN_ERROR_NOT_PROMOTED && !self->m_dbCtx->fallbackTable.empty())
		ret = PromoteFallbackFile(self->m_dbCtx, &m_callbacks.checkCancel,
					  &m_callbacks, &fileCtx);

	sce_paf_fclose(fp);
	return ret;
}

int Session::PromoteByName(Session *self, const GenerateByNameParam *param)
{
	PromoterInterface *iface = NULL;
	int ret = SCE_METAGEN_ERROR_NOT_PROMOTED;

	if (self == NULL || param == NULL || param->filePath == NULL)
		return SCE_METAGEN_ERROR_INVALID_ARG;

	bool validPath = true;
	{
		paf::string pathStr(param->filePath);
		size_t dotPos = pathStr.rfind(".", paf::string::npos, sce_paf_strlen("."));
		size_t slashPos = pathStr.rfind("/", paf::string::npos, sce_paf_strlen("/"));
		if ((int)(dotPos - slashPos) <= 1)
			validPath = false;
	}
	if (!validPath)
		return SCE_METAGEN_ERROR_INVALID_PATH;

	PromoterGroupContext grpCtx;
	grpCtx.cancelCtx = NULL;
	grpCtx.param = param;
	grpCtx.extraFlags = 0;
	grpCtx.configVersion = -1;
	if (param->extraFlags != 0)
		grpCtx.extraFlags = param->extraFlags;
	grpCtx.filePath = param->filePath;
	grpCtx.promoterName = param->promoterName;
	grpCtx.promoterArg = param->promoterArg;
	grpCtx.promoterArgSize = param->promoterArgSize;
	grpCtx.promoteFileCb = &Session::PromoteFileCallback;

	int32_t cfgVer = m_configVersion;
	if (cfgVer == -1) {
		int32_t val = 1;
		if (ReadConfigInt(self->m_conn, 0, &val) != 0) {
			m_configVersion = 1;
			cfgVer = 1;
		} else {
			m_configVersion = val;
			cfgVer = val;
		}
	}
	grpCtx.configVersion = cfgVer;

	for (size_t i = 0; i < m_promoters.size(); i++) {
		const PromoterDesc *desc = m_promoters[i];
		if (desc == NULL)
			continue;

		paf::string descName(desc->name);
		paf::string reqName(param->promoterName);
		if (reqName != descName)
			continue;

		if (m_loader != NULL)
			m_loader->GetPromoter(desc, &iface);
		if (iface == NULL)
			return SCE_METAGEN_ERROR_NO_MEMORY;

		grpCtx.cancelCtx = self->m_cancelCtx;
		if (self->m_dbCtx != NULL &&
		    self->m_dbCtx->cancelCb(self->m_dbCtx->reqId) != 0)
			return SCE_METAGEN_ERROR_CANCELED;

		ret = iface->init(self->m_dbCtx, &grpCtx);
		if (ret != 0) {
			if (iface != NULL && m_loader != NULL)
				m_loader->MaybeUnload();
			break;
		}

		ret = iface->promote(self->m_dbCtx, &m_callbacks.checkCancel, &m_callbacks,
				     &grpCtx);
		if (ret == 0) {
			ret = iface->term(self->m_dbCtx, &grpCtx);
			if (iface != NULL && m_loader != NULL)
				m_loader->MaybeUnload();
			continue;
		}

		iface->term(self->m_dbCtx, &grpCtx);
		if (iface != NULL && m_loader != NULL)
			m_loader->MaybeUnload();
		break;
	}

	if (ret == SCE_METAGEN_ERROR_NOT_PROMOTED && !self->m_dbCtx->fallbackTable.empty())
		ret = PromoteFallbackFile(self->m_dbCtx, &m_callbacks.checkCancel,
					  &m_callbacks,
					  (const PromoterFileContext *)(const void *)&grpCtx);

	return ret;
}

int Session::Begin(DbContext *ctx, int32_t mode)
{
	if (ctx != NULL && m_dbAdapter != NULL)
		return DbAdapter::Begin(ctx, mode);
	return SCE_METAGEN_ERROR_INVALID_ARG;
}

int Session::Commit(DbContext *ctx)
{
	if (ctx != NULL)
		return DbAdapter::Commit(ctx);
	return SCE_METAGEN_ERROR_INVALID_ARG;
}

int Session::Rollback(DbContext *ctx)
{
	if (ctx != NULL)
		return DbAdapter::Rollback(ctx);
	return SCE_METAGEN_ERROR_INVALID_ARG;
}

bool Session::IsManualTx()
{
	return m_cfg.txMode == 2;
}

int Session::SetSkipFlush(bool skip)
{
	m_skipFlush = skip;
	return 0;
}

bool Session::IsSupported(paf::string fileName, uint32_t mediaMask)
{
	for (size_t i = 0; i < m_promoters.size(); i++) {
		const PromoterDesc *desc = m_promoters[i];
		if (desc == NULL || (desc->mediaMask & mediaMask) == 0)
			continue;

		const char *const *extPtr = desc->extensions;
		if (extPtr == NULL)
			continue;

		do {
			const char *ext = *extPtr;
			if (ext == NULL)
				break;

			for (size_t k = 0; k < fileName.length(); k++)
				fileName[k] = (char)sce_paf_tolower(fileName[k]);

			paf::string lowerExt(ext);
			for (size_t k = 0; k < lowerExt.length(); k++)
				lowerExt[k] = (char)sce_paf_tolower(lowerExt[k]);

			size_t pos = fileName.rfind(lowerExt.c_str(), paf::string::npos,
						    lowerExt.length());
			if (pos != paf::string::npos &&
			    pos == fileName.length() - lowerExt.length())
				return true;

			extPtr++;
		} while (extPtr != NULL);
	}

	return false;
}

int Session::PromoteFileCallback(DbContext *dbCtx, PromoterGroupContext *grpCtx)
{
	if (dbCtx != NULL && dbCtx->session != NULL && grpCtx != NULL)
		return dbCtx->session->PromoteFile(dbCtx->session,
						   (const GenerateFileParam *)grpCtx->param);
	return SCE_METAGEN_ERROR_INVALID_ARG;
}

} /* namespace metagen */
