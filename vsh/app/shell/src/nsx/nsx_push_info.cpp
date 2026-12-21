/*
 * nsx_push_info.cpp
 * NSX PushInfo fetcher, XML parser, icon downloader, and NewEvent poster
 * (3.650.011-CEX: 0x8122B04C..0x8122CC57).
 */
#include "nsx_internal.h"
#include <common/string_util.h>
#include "src/livespace_db/lsdb_keys.h"
#include "../shell_svc/src/shell_svc_newevent.h"
#include <std/stdio.h>
#include <std/string.h>
#include <file/localfile.h>
#include <file/httpfile.h>
#include <buffer/buffer.h>
#include <datetime/datetime.h>
#include <system/system.h>
#include <kernel/module_info.h>

extern "C" {
extern int SceLsdb_C2B7D81B(paf::string *outLang);
extern int SceLsdb_88FDC55C(paf::string *outCountry, int mode);
extern int SceLsdb_1673AD48(void);
extern int SceLsdb_315B9FD6(NewEventDbEntry *entry, SceUInt8 popupFlag);
extern int SceLsdb_D322A870(void *ctx);
extern int SceLsdb_76EC65E3(void *ctx, const paf::string *titleId);
extern int SceLsdb_56D8DCF0(void *ctx);
extern int sce_paf_toupper(int ch);
extern double sce_paf_atof(const char *str);
}

extern paf::rtc::Tick nsxGetNextRefreshTick(void);
extern int nsxHttpOpenIfModified(paf::HttpFile *httpFile, const char *url,
				 const SceUInt64 *ifModifiedTick);
extern SceUInt64 nsxHttpGetLastModifiedTick(const paf::HttpFile *httpFile);
extern int nsxGetAnnotationInt(const paf::map<paf::string, paf::string> &annotations,
			       const paf::string &key, int defaultValue);

/* Helper: compare min-sys-ver attribute against current firmware version (0x81232022) */
class NsxPushInfoXmlParser : public NsxXmlParserBase {
public:
	__attribute__((noinline)) NsxPushInfoXmlParser(const paf::rtc::Tick *referenceTick)
		: NsxXmlParserBase(referenceTick),
		  m_accountAge(SceLsdb_1673AD48())
	{
	}
	virtual ~NsxPushInfoXmlParser() {}

	virtual bool ValidateRootNode(const NsxXmlNode *rootNode)
	{
		if (!NsxXmlParserBase::ValidateRootNode(rootNode)) {
			return false;
		}
		return CheckMinSystemVersion(rootNode);
	}

	virtual bool ValidateMaterial(const NsxMaterialItem *material)
	{
		if (!NsxXmlParserBase::ValidateMaterial(material)) {
			return false;
		}
		int deviceType = nsxGetAnnotationInt(material->annotations, paf::string("device"), 0);
		if (deviceType != 0 &&
		    !(deviceType == 1 && paf::system::Model::GetType() == 0) &&
		    !(deviceType == 2 && paf::system::Model::GetType() == 1)) {
			return false;
		}
		if (material->targetType != NSX_TARGET_URI ||
		    material->description.size() > 0x100 ||
		    material->targetUri.size() > 0x3C0) {
			return false;
		}
		if (m_accountAge >= 0 &&
		    (material->minAge > m_accountAge || m_accountAge > material->maxAge)) {
			return false;
		}
		return true;
	}

private:
	int m_accountAge;			/* +0x54 */
};

static int setPushInfoTimestamps(const char *path, paf::rtc::Tick mtime, paf::rtc::Tick ctime)
{
	paf::LocalFileStat st;
	int ret = paf::LocalFile::Getstat(path, &st);
	if (ret != 0) {
		return ret;
	}
	unsigned int flags = 0;
	if (ctime != 0) {
		st.st_ctime = paf::datetime::DateTime::ConvertRtcTickToDateTime(&ctime);
		flags = 8U;
	}
	if (mtime != 0) {
		st.st_mtime = paf::datetime::DateTime::ConvertRtcTickToDateTime(&mtime);
		flags |= 0x20U;
	}
	if (flags != 0) {
		ret = paf::LocalFile::Chstat(path, &st, flags);
		if (ret != 0) {
			return ret;
		}
	}
	return 0;
}

class NsxPushInfoChecker {
public:
	__attribute__((noinline)) NsxPushInfoChecker()
		: m_nowTick(nsxGetNextRefreshTick()),
		  m_localMtime(0)
	{
		paf::string lang;
		paf::string country;
		SceLsdb_C2B7D81B(&lang);
		SceLsdb_88FDC55C(&country, 1);
		char pathBuf[256];
		sce_paf_snprintf(pathBuf, sizeof(pathBuf),
				 "ur0:shell/push_info/%s_%s.xml",
				 lang.c_str(), country.c_str());
		m_path = pathBuf;
	}

	__attribute__((noinline)) ~NsxPushInfoChecker() {}

	int Download(void)
	{
		if (m_nowTick == 0) {
			return static_cast<int>(0x80109408U);
		}
		int openErr = 0;
		m_localFile = paf::LocalFile::Open(m_path.c_str(), 0x10001U, 0, &openErr);
		paf::rtc::Tick ifModifiedTick = 0;
		if (m_localFile.get() != NULL) {
			paf::FileStat st;
			if (m_localFile->Getstat(&st) == 0) {
				ifModifiedTick = paf::datetime::DateTime::ConvertDateTimeToRtcTick(st.st_ctime);
				m_localMtime = paf::datetime::DateTime::ConvertDateTimeToRtcTick(st.st_mtime);
			}
		}
		paf::string lang;
		paf::string country;
		SceLsdb_C2B7D81B(&lang);
		SceLsdb_88FDC55C(&country, 1);
		for (SceSize i = 0; i < country.size(); ++i) {
			country[i] = static_cast<char>(sce_paf_toupper(country[i]));
		}
		char urlBuf[256];
		sce_paf_snprintf(urlBuf, sizeof(urlBuf),
				 "https://nsx.sec.%s.dl.playstation.net/nsx/sec/Xz78TMQ1Uf31VCYr/"
				 "c/NSXVID/NSXVID-PN.VT.%s-PUSHINFORMATION.xml",
				 lang.c_str(), country.c_str());
		paf::string url(urlBuf);
		nsxHttpOpenIfModified(&m_httpFile, url.c_str(), &ifModifiedTick);
		return 0;
	}

	__attribute__((noinline)) int ParseXmls(paf::vector<NsxMaterialItem *> *outLocal,
		      paf::vector<NsxMaterialItem *> *outRemote)
	{
		paf::common::SharedPtr<paf::MallocBuffer> buf = paf::MallocBuffer::Allocate(0x2000U);
		if (buf.get() == NULL) {
			return static_cast<int>(0x80109403U);
		}
		void *raw = buf->GetAddr();
		paf::File *localPtr = m_localFile.get();
		paf::File *remotePtr = m_httpFile.IsOpened() ? static_cast<paf::File *>(&m_httpFile) : localPtr;

		NsxPushInfoXmlParser localParser(&m_localMtime);
		NsxPushInfoXmlParser remoteParser(&m_nowTick);

		if (localPtr != NULL) {
			bool isFinal = false;
			do {
				int n = localPtr->Read(raw, 0x2000);
				if (n < 0) {
					return static_cast<int>(0x80109406U);
				}
				isFinal = (n < 0x2000);
				int ret = localParser.ParseChunk(static_cast<const char *>(raw), n, isFinal, outLocal);
				if (ret != 0) {
					return ret;
				}
				if (remotePtr == localPtr) {
					ret = remoteParser.ParseChunk(static_cast<const char *>(raw), n, isFinal, outRemote);
					if (ret != 0) {
						return ret;
					}
				}
			} while (!isFinal);
		}

		if (remotePtr != NULL && remotePtr != localPtr) {
			paf::common::SharedPtr<paf::File> tmpFile;
			int err = 0;
			tmpFile = paf::LocalFile::Open("ur0:shell/push_info/temp.xml", 0x10602U, 6U, &err);
			bool isFinal = false;
			do {
				int n = remotePtr->Read(raw, 0x2000);
				if (n < 0) {
					return static_cast<int>(0x80109406U);
				}
				if (tmpFile.get() != NULL && n > 0) {
					tmpFile->Write(raw, n);
				}
				isFinal = (n < 0x2000);
				int ret = remoteParser.ParseChunk(static_cast<const char *>(raw), n, isFinal, outRemote);
				if (ret != 0) {
					return ret;
				}
			} while (!isFinal);
			if (tmpFile.get() != NULL) {
				tmpFile->Close();
			}
		}
		return 0;
	}

	static __attribute__((noinline)) paf::string BuildNotificationActionUrl(const NsxMaterialItem *item)
	{
		if (sce_paf_memcmp(item->targetUri.c_str(), "psns:", 5U) != 0) {
			return item->targetUri;
		}
		paf::string::size_type qpos = item->targetUri.find('?');
		if (qpos == paf::string::npos) {
			return item->targetUri;
		}
		paf::map<paf::string, paf::string> params;
		paf::string uriCopy(item->targetUri.c_str());
		paf::common::string_util::mapping(params, uriCopy, qpos + 1U, '&', '=');
		const char *prdId = NULL;
		for (paf::map<paf::string, paf::string>::iterator it = params.begin();
		     it != params.end(); ++it) {
			if (it->first == "product" || it->first == "content") {
				prdId = it->second.c_str();
				break;
			}
		}
		paf::string out = item->targetUri + "&_vita_internal_=notification&matid=";
		char idBuf[64];
		sce_paf_snprintf(idBuf, sizeof(idBuf), "%lld",
				 static_cast<long long>(item->materialId));
		out = out + paf::string(idBuf);
		if (prdId != NULL) {
			out = out + "&prdid=" + prdId;
		}
		return out;
	}

	int PostNotification(const NsxMaterialItem *item)
	{
		NewEventDbEntry entry;
		entry.m_titleId = "NSX";
		char idBuf[64];
		sce_paf_snprintf(idBuf, sizeof(idBuf), "%lld",
				 static_cast<long long>(item->materialId));
		entry.m_itemId = idBuf;
		entry.m_msgType = 256;
		entry.m_newFlag = 0;
		entry.m_actType = 11;
		entry.m_execMode = 0x00120000;
		entry.m_execArg = BuildNotificationActionUrl(item);
		entry.m_popupNo = 1;
		entry.m_title = item->description;

		paf::common::SharedPtr<paf::MallocBuffer> iconBuf;
		if (item->iconUrl.size() != 0 &&
		    nsxGetAnnotationInt(item->annotations, paf::string("customIcon"), 0) == 1) {
			int err = 0;
			paf::common::SharedPtr<paf::File> iconFile =
				paf::HttpFile::Open(item->iconUrl.c_str(), &err, 0);
			if (err != 0) {
				return err;
			}
			iconBuf = paf::MallocBuffer::Allocate(0x8000U);
			if (iconBuf.get() == NULL) {
				return static_cast<int>(0x80109403U);
			}
			int n = iconFile->Read(iconBuf->GetAddr(), iconBuf->GetSize());
			if (n < 0) {
				return n;
			}
			entry.m_iconData = iconBuf->GetAddr();
			entry.m_iconDataSize = static_cast<unsigned int>(n);
		}
		SceLsdb_315B9FD6(&entry, 1);
		return 0;
	}

	__attribute__((noinline)) int ProcessEntries(const paf::vector<NsxMaterialItem *> &localList,
			   const paf::vector<NsxMaterialItem *> &remoteList)
	{
		for (unsigned int i = 0; i < remoteList.size(); ++i) {
			const NsxMaterialItem *remote = remoteList[i];
			bool seen = false;
			for (unsigned int j = 0; j < localList.size(); ++j) {
				if (remote->materialId == localList[j]->materialId) {
					seen = true;
					break;
				}
			}
			if (seen) {
				continue;
			}
			paf::map<paf::string, paf::string> &annoMap =
				const_cast<paf::map<paf::string, paf::string> &>(remote->annotations);
			paf::map<paf::string, paf::string>::iterator it =
				annoMap.find(paf::string("doNotPushTitleId"));
			if (it != annoMap.end() && it->second.size() != 0) {
				unsigned int guard[1] = { 0 };
				SceLsdb_D322A870(guard);
				int installed = SceLsdb_76EC65E3(guard, &it->second);
				SceLsdb_56D8DCF0(guard);
				if (installed != 0) {
					continue;
				}
			}
			int ret = PostNotification(remote);
			if (ret != 0) {
				return ret;
			}
		}
		return 0;
	}

	__attribute__((noinline)) int Commit(void)
	{
		if (m_httpFile.IsOpened()) {
			paf::rtc::Tick ctime = nsxHttpGetLastModifiedTick(&m_httpFile);
			int ret = setPushInfoTimestamps("ur0:shell/push_info/temp.xml", m_nowTick, ctime);
			if (ret != 0) {
				return ret;
			}
			if (m_localFile.get() != NULL) {
				m_localFile->Close();
				paf::LocalFile::RemoveFile(m_path.c_str());
			}
			return paf::LocalFile::RenameFile("ur0:shell/push_info/temp.xml", m_path.c_str());
		}
		if (m_localFile.get() != NULL) {
			return setPushInfoTimestamps(m_path.c_str(), m_nowTick, 0);
		}
		return 0;
	}

	__attribute__((noinline)) int Run(void)
	{
		paf::vector<NsxMaterialItem *> localList;
		paf::vector<NsxMaterialItem *> remoteList;
		int ret = Download();
		if (ret != 0) {
			return ret;
		}
		ret = ParseXmls(&localList, &remoteList);
		if (ret != 0) {
			return ret;
		}
		ret = ProcessEntries(localList, remoteList);
		if (ret != 0) {
			return ret;
		}
		return Commit();
	}

private:
	paf::string m_path;				/* +0x00 */
	paf::common::SharedPtr<paf::File> m_localFile;	/* +0x0C */
	unsigned int m_pad;				/* +0x14 */
	paf::HttpFile m_httpFile;			/* +0x18 */
	paf::rtc::Tick m_nowTick;			/* +0x68 */
	paf::rtc::Tick m_localMtime;			/* +0x70 */
};

void nsxPushInfoCheckRun(void)
{
	NsxPushInfoChecker checker;
	checker.Run();
}
