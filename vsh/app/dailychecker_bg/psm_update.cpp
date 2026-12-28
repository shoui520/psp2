#include "dailychecker_bg.h"

#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <kernel/iofilemgr.h>
#include <file/httpfile.h>
#include <file/localfile.h>
#include <resource/cxml/cxml.h>
#include <vsh/app/store/checkout/checkout_psm.h>
#include <vsh/app/store/checkout/checkout_psm_xml.h>
#include "psm_update.h"

extern "C" {
int sceNpCommonGetNpEnviroment(char *env);
int scePafResourceGetString(paf::cxml::Attribute *attr, const char **outStr,
			    SceUInt32 *outLen);
}

static paf::string dcPsmReadCurrentVersion(CheckoutPsmVersionParser &, paf::string path)
{
	paf::cxml::Document *doc = new paf::cxml::Document;
	paf::common::SharedPtr<paf::File> fp = paf::LocalFile::Open(path.c_str(), 1, 0x1FF, NULL);
	paf::cxml::Attribute attr;
	bool loaded = false;
	paf::string version;

	if (fp.get() != NULL && doc != NULL) {
		if (doc->CreateFromFile(fp, false) == 0)
			loaded = true;
		if (loaded) {
			paf::cxml::Element root = doc->GetDocumentElement();
			const char *str = NULL;
			SceUInt32 len = 0;
			if (scePafResourceGetAttribute(&root, "version", &attr) == 0 &&
			    scePafResourceGetString(&attr, &str, &len) == 0) {
				version.assign(str, len);
			}
		}
	}
	delete doc;
	if (fp.get() != NULL)
		fp->Close();
	return version;
}

static char s_psmNpEnv[16];
static char s_psmPkgUrlBuf[0x800];
static CheckoutPsmVersionParser s_psmVersionParser;
static CheckoutPsmVersionParser s_psmCurrentVersionParser;

static paf::string psmFormatContentId(const char *titleId)
{
	paf::string id(titleId != NULL ? titleId : "");
	return id + "_00";
}

paf::string psmBuildPackageUrl(const char *titleId, const char *version)
{
	const char *fmt = "http://psm-pkg.%s.dl.playstation.net/psm/%s/%s/%s/%s/%s.pkg";
	sce_paf_memset(s_psmPkgUrlBuf, 0, sizeof(s_psmPkgUrlBuf));
	paf::string contentId = psmFormatContentId(titleId);
	paf::string region = CheckoutPsmGetTitlePrefix(contentId.c_str());
	paf::string hashed = CheckoutPsmHashTitleId(contentId.c_str());
	if (version != NULL && !contentId.empty() && !region.empty() && !hashed.empty()) {
		sce_paf_snprintf(s_psmPkgUrlBuf, sizeof(s_psmPkgUrlBuf), fmt,
				 s_psmNpEnv, region.c_str(), hashed.c_str(),
				 version, contentId.c_str());
		return paf::string(s_psmPkgUrlBuf);
	}
	return paf::string(fmt);
}

paf::string psmFetchLatestVersion(const char *titleId)
{
	SceUInt8 scratch[0x40];
	sce_paf_memset(scratch, 0, sizeof(scratch));
	sceNpCommonGetNpEnviroment(s_psmNpEnv);
	paf::string contentId = psmFormatContentId(titleId);
	if (contentId.empty())
		s_psmVersionParser.Fetch(s_psmNpEnv, titleId);
	else
		s_psmVersionParser.Fetch(s_psmNpEnv, contentId.c_str());
	return s_psmVersionParser.m_appVersion;
}

static int psmBuildUpdateInfoUrl(const CheckoutPsmVersionParser &parser, paf::string *outUrl,
				 const char *version, SceUInt32 *flags)
{
	paf::string base = CheckoutFormatString("http://psm-pkg.%s.dl.playstation.net/psm/%s/",
					     parser.m_npEnv.c_str());
	paf::string prefix = CheckoutPsmGetTitlePrefix(parser.m_titleId.c_str());
	paf::string hash = CheckoutPsmHashTitleId(parser.m_titleId.c_str());
	*outUrl = base + prefix + "/" + hash + "/" + version + "/" + "updateinfo.xml";
	*flags = 1;
	return 0;
}

int psmGetUpdateInfoUrl(paf::string *outUrl, const char *version, SceUInt32 *flags)
{
	return psmBuildUpdateInfoUrl(s_psmVersionParser, outUrl, version, flags);
}

paf::string psmReadCurrentVersion(paf::string path)
{
	return dcPsmReadCurrentVersion(s_psmCurrentVersionParser, path);
}

static int psmDownloadUpdateInfo(const char *url, const char *path)
{
	paf::HttpFile::OpenArg httpArg;
	paf::HttpFile httpFile;
	paf::LocalFile localFile;
	paf::LocalFile::OpenArg localArg;
	SceUInt16 statusCode = 0;

	httpArg.ParseUrl(url);
	int ret = httpFile.Open(&httpArg);
	if (ret == 0) {
		ret = httpFile.GetResponseCode(statusCode);
		if (ret >= 0) {
			if (statusCode != 200) {
				ret = 15;
			} else {
				localArg.filename = path;
				localArg.flag = 0x602;
				localArg.mode = 0x186;
				ret = localFile.Open(&localArg);
				if (ret == 0) {
					SceInt64 sz = httpFile.GetFileSize();
					if ((sz <= 0 && (SceUInt32)sz != 0x80AF5051u &&
					     (SceUInt32)sz != 0x80AF5052u) ||
					    sz >= 0xFFFFFFFFLL) {
						ret = (SceInt32)0x80AF0084;
					} else if (sz < 0 && ((SceUInt32)sz == 0x80AF5051u ||
							      (SceUInt32)sz == 0x80AF5052u)) {
						void *buf = sce_paf_malloc(0x2800u);
						if (buf == NULL) {
							ret = (SceInt32)0x80AF0022;
						} else {
							SceUInt32 total = 0;
							for (;;) {
								int n = httpFile.Read(buf, 0x2800);
								if (n < 0) {
									ret = n;
									break;
								}
								if (n == 0)
									break;
								total += (SceUInt32)n;
								if (total > 0x8000u) {
									ret = (SceInt32)0x80AF0084;
									break;
								}
								int w = localFile.Write(buf, (SceSize)n);
								if (w < 0) {
									ret = w;
									break;
								}
								if (w != n) {
									ret = (SceInt32)0x80AF0084;
									break;
								}
							}
							sce_paf_free(buf);
						}
					} else if (sz > 0x8000) {
						ret = (SceInt32)0x80AF0084;
					} else {
						void *buf = sce_paf_malloc((SceSize)sz);
						if (buf == NULL) {
							ret = (SceInt32)0x80AF0022;
						} else {
							int n = httpFile.Read(buf, (SceSize)sz);
							if (n < 0) {
								ret = n;
							} else {
								int w = localFile.Write(buf, (SceSize)n);
								if (w < 0)
									ret = w;
								else if (w != n)
									ret = (SceInt32)0x80AF0084;
							}
							sce_paf_free(buf);
						}
					}
				}
			}
		}
	}
	if (httpFile.IsOpened())
		httpFile.Close();
	if (localFile.IsOpened())
		localFile.Close();
	return ret;
}

int psmWriteTextFile(const paf::string &text, const paf::string &path)
{
	SceUID fd = sceIoOpen(path.c_str(), SCE_O_RDWR | SCE_O_CREAT | SCE_O_TRUNC, 6);
	if (fd < 0)
		return -1;
	if (sceIoWrite(fd, text.c_str(), text.size()) <= 0) {
		sceIoClose(fd);
		return -1;
	}
	sceIoClose(fd);
	return 0;
}

int psmFetchUpdateInfo(const char *url, const char *path)
{
	return psmDownloadUpdateInfo(url, path);
}
