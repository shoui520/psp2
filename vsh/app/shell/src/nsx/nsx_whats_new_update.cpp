/*
 * nsx_whats_new_update.cpp
 * WhatsNew timestamp helpers, usage counter reporting, and account query suffix
 * (3.650.011-CEX: 0x8122FED2..0x81230041, 0x812302C8..0x81230643).
 */
#include "nsx_internal.h"
#include "src/livespace_db/lsdb_keys.h"
#include "plugins.h"
#include <std/string.h>
#include <file/localfile.h>
#include <file/httpfile.h>
#include <dir/dir.h>
#include <buffer/buffer.h>
#include <datetime/datetime.h>
#include <common/string_util.h>
#include <system/system.h>
#include <std/stdio.h>
#include <kernel/iofilemgr.h>
#include <plugin.h>
#include <sbl/libaes.h>
#include <string.h>

extern "C" {
extern int SceLsdb_C2B7D81B(paf::string *outLang);
extern int SceLsdb_88FDC55C(paf::string *outCountry, int mode);
extern int sce_paf_toupper(int ch);
}
extern int shellNpHasAccountId(int *outHas);
extern paf::rtc::Tick nsxGetNextRefreshTick(void);
extern int nsxHttpOpenIfModified(paf::HttpFile *httpFile, const char *url,
				 const SceUInt64 *ifModifiedTick);
extern SceUInt64 nsxHttpGetLastModifiedTick(const paf::HttpFile *httpFile);
paf::rtc::Tick nsxGetFileMtimeTick(const char *path);
paf::rtc::Tick nsxGetFileCtimeTick(const char *path);
void nsxRecordWhatsNewUsage(bool succeeded);
paf::string nsxBuildAccountQuerySuffix(void);

extern int consoleInfoFileReadFlag(int flagId, unsigned char *outFlag, int opt);
extern int shellUsageCounterAdd(int counterId, unsigned int count, int opt);
extern int npGenerateDeviceToken(void *outToken);

/* 0x81545530..0x81545550 */
static const unsigned char kNsxSid2Key[16] = {
	0x2f, 0xac, 0x4b, 0x65, 0xb4, 0x03, 0x92, 0xf4,
	0xf5, 0x9b, 0xc6, 0x6d, 0x30, 0xee, 0xe2, 0x7b,
};
static const unsigned char kNsxSid2Iv[16] = {
	0x87, 0x1c, 0xae, 0xf1, 0x19, 0x75, 0xf8, 0x21,
	0xd3, 0x78, 0xba, 0x88, 0x98, 0xb4, 0x70, 0x2c,
};

int nsxEncryptSid2(unsigned char *buf, int len)
{
	unsigned char key[16];
	unsigned char iv[16];
	unsigned char block[32];
	unsigned char prev[16];
	SceAesContext aesCtx;

	memcpy(key, kNsxSid2Key, sizeof(key));
	memcpy(iv, kNsxSid2Iv, sizeof(iv));
	for (int i = 0; i < 16; ++i) {
		key[i] ^= 0x88;
		iv[i] ^= 0x88;
	}
	sce_paf_memset(&aesCtx, 0, sizeof(aesCtx));
	int ret = sceAesScheduleKey(&aesCtx, 128U, 128U, key);
	if (ret < 0) {
		return ret;
	}
	unsigned int blockBytes = aesCtx.blockWords * 4U;
	for (unsigned int i = 0; i < blockBytes; ++i) {
		prev[i] = iv[i];
	}
	for (int off = 0; off < len; off += 16) {
		for (unsigned int i = 0; i < blockBytes; ++i) {
			block[i] = static_cast<unsigned char>(buf[off + i] ^ prev[i]);
		}
		sceAesEncrypt(&aesCtx, block, buf + off);
		for (unsigned int i = 0; i < blockBytes; ++i) {
			prev[i] = buf[off + i];
		}
	}
	return 0;
}

int nsxUpdateFileTimestamps(const char *path, const paf::rtc::Tick *ctime, const paf::rtc::Tick *mtime)
{
	if (path == NULL) {
		return static_cast<int>(0x80109401U);
	}
	paf::LocalFileStat st;
	if (paf::LocalFile::Getstat(path, &st) != 0) {
		return static_cast<int>(0x80109405U);
	}
	unsigned int flags = 0;
	if (ctime != NULL && *ctime != 0) {
		st.st_ctime = paf::datetime::DateTime::ConvertRtcTickToDateTime(const_cast<paf::rtc::Tick *>(ctime));
		flags = 8U;
	}
	if (mtime != NULL && *mtime != 0) {
		st.st_mtime = paf::datetime::DateTime::ConvertRtcTickToDateTime(const_cast<paf::rtc::Tick *>(mtime));
		flags |= 0x20U;
	}
	if (flags != 0) {
		int ret = paf::LocalFile::Chstat(path, &st, flags);
		if (ret != 0) {
			return ret;
		}
	}
	return 0;
}

__attribute__((noinline)) int nsxCommitFileWithTimestamps(paf::thread::Mutex *mutex, const char *srcPath, const char *dstPath,
				const paf::rtc::Tick *ctime, const paf::rtc::Tick *mtime)
{
	if (dstPath == NULL || srcPath == NULL) {
		return static_cast<int>(0x80109402U);
	}
	if (ctime == NULL || mtime == NULL) {
		return static_cast<int>(0x80109402U);
	}
	if (!paf::LocalFile::Exists(srcPath) || !paf::LocalFile::IsFile(srcPath)) {
		return static_cast<int>(0x80109401U);
	}
	mutex->Lock();
	if (paf::LocalFile::Exists(dstPath)) {
		int rmRet = paf::LocalFile::RemoveFile(dstPath);
		if (rmRet != 0) {
			mutex->Unlock();
			return rmRet;
		}
	}
	int mvRet = paf::LocalFile::RenameFile(srcPath, dstPath);
	if (mvRet != 0) {
		mutex->Unlock();
		return mvRet;
	}
	nsxUpdateFileTimestamps(dstPath, ctime, mtime);
	mutex->Unlock();
	return 0;
}

static __attribute__((noinline)) int nsxDownloadHttpToFile(const paf::string &dstPath, const paf::string &url)
{
	paf::common::SharedPtr<paf::MallocBuffer> buf = paf::MallocBuffer::Allocate(0x2000U);
	if (buf.get() == NULL) {
		return static_cast<int>(0x80109403U);
	}
	int err = 0;
	paf::common::SharedPtr<paf::File> httpFile = paf::HttpFile::Open(url.c_str(), &err, 0);
	if (err != 0) {
		return err;
	}
	paf::common::SharedPtr<paf::File> localFile =
		paf::LocalFile::Open(dstPath.c_str(), 0x10602U, 6U, &err);
	if (err != 0) {
		return err;
	}
	while (!httpFile->IsEof()) {
		int n = httpFile->Read(buf->GetAddr(), buf->GetSize());
		if (n < 0) {
			return n;
		}
		int w = localFile->Write(buf->GetAddr(), n);
		if (w < 0) {
			return w;
		}
	}
	return 0;
}

struct NsxImagePair {
	paf::string fileName;
	paf::string url;
};

static __attribute__((noinline)) bool nsxWriteXmlHeader(const paf::common::SharedPtr<paf::File> &outFile,
			      const NsxXmlNode *rootNode)
{
	if (rootNode->name != kNsxTagRoot) {
		return false;
	}
	paf::string hdr("<nsx><spc>\n");
	outFile->Write(hdr.c_str(), hdr.size());
	return true;
}

static __attribute__((noinline)) bool nsxWriteXmlFooter(const paf::common::SharedPtr<paf::File> &outFile)
{
	paf::string ftr("</spc></nsx>");
	outFile->Write(ftr.c_str(), ftr.size());
	return true;
}

static bool nsxWriteXmlMaterials(const paf::common::SharedPtr<paf::File> &outFile,
				 NsxXmlNode *spcNode,
				 paf::list<NsxImagePair> *outImages,
				 bool isFinal)
{
	for (paf::list<NsxXmlNode>::iterator it = spcNode->children.begin();
	     it != spcNode->children.end();) {
		if (!isFinal && spcNode->children.size() == 1) {
			return true;
		}
		if (it->name == kNsxTagMaterial) {
			for (paf::list<NsxXmlNode>::iterator c = it->children.begin();
			     c != it->children.end();) {
				if (c->name == kNsxTagUrl ||
				    c->name == kNsxTagTarget ||
				    c->name == kNsxTagCountry ||
				    c->name == kNsxTagLang) {
					++c;
				} else {
					c = it->children.erase(c);
				}
			}
			for (paf::list<NsxXmlNode>::iterator c = it->children.begin();
			     c != it->children.end(); ++c) {
				if (c->name == kNsxTagUrl) {
					NsxImagePair pair;
					pair.url = c->text;
					paf::list<paf::string> parts;
					paf::common::string_util::tokenize(parts, c->text, 0, '/');
					if (parts.size() != 0) {
						pair.fileName = parts.back();
						outImages->push_back(pair);
						c->text = pair.fileName;
					}
				}
			}
			paf::string serialized;
			shellXmlNodeSerialize(&serialized, &(*it), 0);
			outFile->Write(serialized.c_str(), serialized.size());
		}
		it = spcNode->children.erase(it);
	}
	return false;
}

static __attribute__((noinline)) bool nsxWriteXmlSpaces(const paf::common::SharedPtr<paf::File> &outFile,
			      NsxXmlNode *rootNode,
			      paf::list<NsxImagePair> *outImages,
			      bool isFinal)
{
	for (paf::list<NsxXmlNode>::iterator it = rootNode->children.begin();
	     it != rootNode->children.end();) {
		if (!isFinal && rootNode->children.size() == 1) {
			return true;
		}
		if (it->name == kNsxTagSpace) {
			if (nsxWriteXmlMaterials(outFile, &(*it), outImages, isFinal)) {
				return true;
			}
		}
		it = rootNode->children.erase(it);
	}
	return false;
}

static int nsxRewriteXmlStream(const unsigned char *cancelFlag, paf::HttpFile *httpFile,
			       const paf::common::SharedPtr<paf::File> &outFile,
			       paf::list<NsxImagePair> *outImages)
{
	if (outFile.get() == NULL) {
		return static_cast<int>(0x80109401U);
	}
	paf::common::SharedPtr<paf::MallocBuffer> buf = paf::MallocBuffer::Allocate(0x2000U);
	if (buf.get() == NULL) {
		return static_cast<int>(0x80109403U);
	}
	NsxXmlNode root;
	NsxXmlSaxParser parser;
	shellXmlSaxCreate(&parser, &root, true, true);

	bool needHeader = true;
	bool isFinal = false;
	do {
		if (*cancelFlag != 0) {
			shellXmlSaxDestroy(&parser);
			return static_cast<int>(0x80109406U);
		}
		int readBytes = httpFile->Read(buf->GetAddr(), buf->GetSize());
		if (readBytes < 0) {
			shellXmlSaxDestroy(&parser);
			return static_cast<int>(0x80109406U);
		}
		isFinal = (readBytes < 0x2000);
		int parseRet = shellXmlSaxParse(&parser, static_cast<const char *>(buf->GetAddr()),
						readBytes, isFinal);
		if (parseRet != 0) {
			shellXmlSaxDestroy(&parser);
			return parseRet;
		}
		if (needHeader) {
			if (nsxWriteXmlHeader(outFile, &root)) {
				needHeader = false;
			}
		}
		if (!needHeader) {
			nsxWriteXmlSpaces(outFile, &root, outImages, isFinal);
		}
	} while (!isFinal);

	nsxWriteXmlFooter(outFile);
	shellXmlSaxDestroy(&parser);
	return 0;
}

static __attribute__((noinline)) int nsxRewriteHttpToTemp(const unsigned char *cancelFlag,
							  paf::HttpFile *httpFile,
							  paf::list<NsxImagePair> *outImages)
{
	int err = 0;
	if (!httpFile->IsOpened()) {
		return static_cast<int>(0x80109401U);
	}
	if (!paf::Dir::IsExist("ur0:shell/whats_new/temp")) {
		int mkRet = paf::Dir::Create("ur0:shell/whats_new/temp");
		if (mkRet != 0) {
			return mkRet;
		}
	}
	paf::common::SharedPtr<paf::File> outFile =
		paf::LocalFile::Open("ur0:shell/whats_new/temp/whatsnew_temp.xml", 0x10602U, 6U, &err);
	if (err != 0) {
		return err;
	}
	err = nsxRewriteXmlStream(cancelFlag, httpFile, outFile, outImages);
	outFile->Close();
	return err;
}

static __attribute__((noinline)) int nsxSyncImagesAndCommit(paf::thread::Mutex *mutex,
							    const paf::string &xmlPath,
							    const paf::rtc::Tick *lastMod,
							    const paf::rtc::Tick *nowTick,
							    const paf::list<NsxImagePair> &images,
							    const paf::string &lang)
{
	char baseBuf[256];
	char imgDirBuf[256];
	sce_paf_snprintf(baseBuf, sizeof(baseBuf), "ur0:shell/whats_new/%s", lang.c_str());
	paf::string baseDir(baseBuf);
	if (!paf::Dir::IsExist(baseDir.c_str())) {
		int ret = paf::Dir::Create(baseDir.c_str());
		if (ret != 0) {
			return ret;
		}
	}
	sce_paf_snprintf(imgDirBuf, sizeof(imgDirBuf), "ur0:shell/whats_new/%s/img", lang.c_str());
	paf::string imgDir(imgDirBuf);
	if (!paf::Dir::IsExist(imgDir.c_str())) {
		int ret = paf::Dir::Create(imgDir.c_str());
		if (ret != 0) {
			return ret;
		}
	}

	paf::list<NsxImagePair> existing;
	SceUID dfd = sceIoDopen(imgDir.c_str());
	if (dfd < 0) {
		return dfd;
	}
	SceIoDirent dirent;
	for (;;) {
		int rd = sceIoDread(dfd, &dirent);
		if (rd < 0) {
			sceIoDclose(dfd);
			return rd;
		}
		if (rd == 0) {
			break;
		}
		if ((dirent.d_stat.st_mode & 0xF000U) != 0x1000U &&
		    dirent.d_name[0] != '.' && dirent.d_name[0] != '\0') {
			NsxImagePair entry;
			entry.fileName = dirent.d_name;
			existing.push_back(entry);
		}
	}
	sceIoDclose(dfd);

	paf::list<NsxImagePair> toDownload;
	paf::list<NsxImagePair> &imagesRef = const_cast<paf::list<NsxImagePair> &>(images);
	for (paf::list<NsxImagePair>::iterator it = imagesRef.begin();
	     it != imagesRef.end(); ++it) {
		bool found = false;
		for (paf::list<NsxImagePair>::iterator ex = existing.begin();
		     ex != existing.end(); ++ex) {
			if (ex->fileName == it->fileName) {
				existing.erase(ex);
				found = true;
				break;
			}
		}
		if (!found) {
			toDownload.push_back(*it);
		}
	}

	for (paf::list<NsxImagePair>::iterator it = toDownload.begin();
	     it != toDownload.end(); ++it) {
		paf::string dstPath = imgDir + "/" + it->fileName;
		nsxDownloadHttpToFile(dstPath, it->url);
	}

	int commitRet = nsxCommitFileWithTimestamps(mutex,
						    "ur0:shell/whats_new/temp/whatsnew_temp.xml",
						    xmlPath.c_str(), lastMod, nowTick);
	if (commitRet != 0) {
		return commitRet;
	}

	for (paf::list<NsxImagePair>::iterator ex = existing.begin();
	     ex != existing.end(); ++ex) {
		paf::string stalePath = imgDir + "/" + ex->fileName;
		paf::LocalFile::RemoveFile(stalePath.c_str());
	}
	return 0;
}

int nsxUpdateNsxObj(void *impl, bool forceRefresh)
{
	paf::thread::Mutex *mutex = static_cast<paf::thread::Mutex *>(impl);
	const unsigned char *cancelFlag =
		static_cast<const unsigned char *>(impl) + 0x20;
	paf::Dir::RemoveRecursive("ur0:shell/whats_new/temp");
	paf::rtc::Tick nowTick = nsxGetNextRefreshTick();
	if (nowTick == 0) {
		return static_cast<int>(0x80109408U);
	}

	paf::string lang;
	SceLsdb_C2B7D81B(&lang);
	char dirBuf[256];
	sce_paf_snprintf(dirBuf, sizeof(dirBuf), "ur0:shell/whats_new/%s", lang.c_str());
	paf::string xmlPath = paf::string(dirBuf) + "/whatsnew.xml";

	if (!forceRefresh) {
		paf::rtc::Tick ctime = nsxGetFileMtimeTick(xmlPath.c_str());
		if (ctime != 0) {
			paf::rtc::TickAddHours(&ctime, &ctime, 23);
			if (nowTick < ctime) {
				return static_cast<int>(0x80109409U);
			}
		}
	}

	paf::rtc::Tick lastModReq = nsxGetFileCtimeTick(xmlPath.c_str());
	paf::HttpFile httpFile;
	paf::string env;
	paf::string country;
	SceLsdb_C2B7D81B(&env);
	SceLsdb_88FDC55C(&country, 1);
	for (SceSize i = 0; i < country.size(); ++i) {
		country[i] = static_cast<char>(sce_paf_toupper(country[i]));
	}
	paf::string querySuffix;
	int hasAccount = 0;
	if (shellNpHasAccountId(&hasAccount) == 0 && hasAccount != 0) {
		querySuffix = nsxBuildAccountQuerySuffix();
	}
	const char *modelTag = (paf::system::Model::GetType() == 1) ? "DC" : "VT";
	char urlBuf[300];
	sce_paf_snprintf(urlBuf, sizeof(urlBuf),
			 "https://nsx.sec.%s.dl.playstation.net/nsx/sec/Xz78TMQ1Uf31VCYr/c/NSXWSV/"
			 "NSXWSV-PN.%s.%s-WHATSNEW00000001.xml%s",
			 env.c_str(), modelTag, country.c_str(), querySuffix.c_str());
	paf::string url(urlBuf);

	int openRet = nsxHttpOpenIfModified(&httpFile, url.c_str(), &lastModReq);
	paf::rtc::Tick lastModResp = 0;
	int status = 0;
	if (openRet != 0) {
		unsigned short httpCode = 0;
		httpFile.GetResponseCode(httpCode);
		status = (httpCode != 0) ? 2 : static_cast<int>(0x80109407U);
	} else {
		lastModResp = nsxHttpGetLastModifiedTick(&httpFile);
		status = 1;
	}

	if (status == 1) {
		paf::list<NsxImagePair> images;
		int rwRet = nsxRewriteHttpToTemp(cancelFlag, &httpFile, &images);
		if (rwRet != 0) {
			nsxRecordWhatsNewUsage(false);
			return rwRet;
		}
		nsxRecordWhatsNewUsage(true);
		int syncRet = nsxSyncImagesAndCommit(mutex, xmlPath, &lastModResp, &nowTick, images, lang);
		if (syncRet != 0) {
			return syncRet;
		}
		return 1;
	} else if (status == 2) {
		mutex->Lock();
		nsxUpdateFileTimestamps(xmlPath.c_str(), NULL, &nowTick);
		mutex->Unlock();
		return 2;
	}
	return status;
}

static void bytesToHex(const unsigned char *src, unsigned int srcLen, char *dst, unsigned int dstSize)
{
	static const char kHexDigits[] = "0123456789abcdef";
	unsigned int outIdx = 0;
	for (unsigned int i = 0; i < srcLen && outIdx + 1 < dstSize; ++i) {
		dst[outIdx++] = kHexDigits[src[i] >> 4];
		dst[outIdx++] = kHexDigits[src[i] & 0x0F];
	}
	dst[outIdx] = '\0';
}

static paf::string buildSid2Hex(void)
{
	unsigned char raw[48];
	char hex[97];
	sce_paf_memset(raw, 0xFF, sizeof(raw));
	sce_paf_memset(raw + 45, 0, 3);
	memset(hex, 0, sizeof(hex));

	paf::rtc::Tick localTick = 0;
	unsigned int tickLow = 0;
	if (paf::rtc::GetCurrentLocalTick(&localTick) == 0) {
		tickLow = static_cast<unsigned int>(localTick);
	}
	memcpy(raw, &tickLow, sizeof(tickLow));

	paf::Plugin *plugin = paf::Plugin::Find("telephony_plugin");
	if (plugin != NULL) {
		TelephonyPluginInterface *iface =
			static_cast<TelephonyPluginInterface *>(plugin->GetInterface(1));
		if (iface != NULL) {
			TelephonyService *svc = iface->getService();
			if (svc != NULL) {
				paf::string imei;
				paf::string iccid;
				paf::string plmnStr;
				TelephonyPlmn plmn;
				TelephonyResult res;

				res = svc->vtable->getImei(svc, &imei);
				if (res.GetCode() == 0) {
					SceSize copyLen = imei.size();
					if (copyLen > 15) {
						copyLen = 15;
					}
					sce_paf_memcpy(raw + 4, imei.c_str(), copyLen);
				}

				res = svc->vtable->getIccid(svc, &iccid);
				if (res.GetCode() == 0) {
					SceSize copyLen = iccid.size();
					if (copyLen > 20) {
						copyLen = 20;
					}
					sce_paf_memcpy(raw + 19, iccid.c_str(), copyLen);
				}

				res = svc->vtable->getMccMncOfNetwork(svc, &plmn);
				if (res.GetCode() == 0) {
					plmnStr = plmn.GetPlmnString();
					SceSize copyLen = plmnStr.size();
					if (copyLen > 6) {
						copyLen = 6;
					}
					sce_paf_memcpy(raw + 39, plmnStr.c_str(), copyLen);
				}
			}
		}
	}

	nsxEncryptSid2(raw, sizeof(raw));
	bytesToHex(raw, sizeof(raw), hex, sizeof(hex));
	return paf::string(hex);
}

paf::string nsxBuildAccountQuerySuffix(void)
{
	unsigned char token[32];
	char hex[65];
	sce_paf_memset(token, 0, sizeof(token));
	npGenerateDeviceToken(token);
	bytesToHex(token, sizeof(token), hex, sizeof(hex));
	paf::string sid1(hex);
	paf::string sid2 = buildSid2Hex();
	return paf::string("?sid1=") + sid1 + "&sid2=" + sid2;
}

paf::rtc::Tick nsxGetFileMtimeTick(const char *path)
{
	if (path == NULL) {
		return 0;
	}
	paf::LocalFileStat st;
	if (paf::LocalFile::Getstat(path, &st) != 0) {
		return 0;
	}
	return paf::datetime::DateTime::ConvertDateTimeToRtcTick(st.st_mtime);
}

paf::rtc::Tick nsxGetFileCtimeTick(const char *path)
{
	if (path == NULL) {
		return 0;
	}
	paf::LocalFileStat st;
	if (paf::LocalFile::Getstat(path, &st) != 0) {
		return 0;
	}
	return paf::datetime::DateTime::ConvertDateTimeToRtcTick(st.st_ctime);
}

void nsxRecordWhatsNewUsage(bool succeeded)
{
	if (succeeded) {
		unsigned char flag = 0;
		if (consoleInfoFileReadFlag(1, &flag, 0) == 0) {
			switch (flag) {
			case 1:
				shellUsageCounterAdd(18, 1U, 0);
				break;
			case 2:
				shellUsageCounterAdd(19, 1U, 0);
				break;
			case 3:
				shellUsageCounterAdd(276, 1U, 0);
				break;
			default:
				break;
			}
		}
	} else {
		shellUsageCounterAdd(20, 1U, 0);
	}
}
