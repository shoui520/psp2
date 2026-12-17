#include "host_export_view.h"

#include <string.h>
#include <std/stdio.h>
#include <common/string_util.h>
#include <datetime/datetime.h>
#include <file/localfile.h>
#include <file/openurl.h>
#include <timer/timer.h>
#include <graphics/drawobj/plane_obj.h>
#include <graphics/drawobj/text_obj.h>
#include <widget/w_appicon_simple.h>
#include <widget/w_button.h>
#include <widget/w_check_box.h>
#include <widget/w_image_button.h>
#include <livespace_db/appinfo_sclient_g.h>
#include <livespace_db/lsdb_keys.h>

extern void shellSizeText(paf::wstring *text, SceUInt64 size);

/* gamedata_util.cpp helpers */
extern int32_t gamedataGetAppInfo(const char *titleId,
				  paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > &outMap);
extern int32_t gamedataCheckSaveDataWritable(const char *titleId, bool *outWritable);
extern bool gamedataIsParentalRestricted(int32_t level);
extern int32_t gamedataFormatUtcTick(const paf::rtc::Tick *utcTick, paf::string *out);
extern paf::string gamedataFormatDateTime(const paf::datetime::DateTime &dt);
extern paf::string gamedataGetLocalizedTitle(const char *titleId);
extern void gamedataReplaceNewlines(paf::string &str);
extern int32_t gamedataGetPromoterAppSize(const char *titleId, uint64_t *outSize);
extern int32_t gamedataGetPromoterUpdateInfo(const char *titleId, uint32_t *outFlags,
					     uint64_t *outSize);
extern bool gamedataIsSpecialSystemApp(const paf::string &titleId);
extern bool gamedataIsSpecialUpdateApp(const paf::string &titleId);
extern void gamedataSetupIconLoadOption(int32_t iconType, paf::graph::Surface::LoadOption *opt);

/* gamedata_calc_size.cpp helpers */
extern int32_t gamedataCalcDirSize(const char *dirPath, uint64_t *outSize,
				   int32_t (*cancelCb)(void *), void *cancelArg,
				   int32_t flags, uint64_t blockSize);
extern int32_t gamedataCalcAppSize(const char *titleId, uint64_t *outSize,
				   bool includePatch, bool includeAddcont,
				   int32_t (*cancelCb)(void *), void *cancelArg);

/* gamedata_plus_util helpers */
struct SceNpUbsSaveDataEntry {
	char dirName[0x20];
	char title[0x500];
	uint64_t size;
	uint8_t reserved[0x10];
	paf::rtc::Tick mtime;
	uint8_t tail[0x630 - 0x540];
};
typedef char SceNpUbsSaveDataEntrySize[sizeof(SceNpUbsSaveDataEntry) == 0x630 ? 1 : -1];

extern int32_t plusFindServerListEntry(const char *dirName, SceNpUbsSaveDataEntry *outEntry,
				       bool *outFound);
extern int32_t plusParseServerEntryMtime(const SceNpUbsSaveDataEntry *entry, uint64_t *outTick);
extern int32_t plusDownloadIconToCache(const char *dirName, paf::string &outPath,
				       paf::job::JobItem *job, bool *outCached);

/* BasicVisualizer methods are provided by savedata_dialog/basic_visualizer.cpp */

/* Local SFO / icon / savedata helpers (0x81088bfa..0x81088f30) */
extern int32_t gamedataReadLocalSfo(const char *dirPath, int32_t parseType, LocalSfoInfo *outInfo);
extern int32_t gamedataReadLocalIcon(const char *dirPath, uint32_t maxSize, void *outBuf,
				     uint32_t *outReadSize);
extern int32_t gamedataCalcSaveDataDirSize(const char *dirPath, uint64_t *outSize,
					   int32_t (*cancelCb)(void *), void *cancelArg);

static const paf::math::v4 s_defaultVisualSize(80.0f, 80.0f, 80.0f, 80.0f);
static paf::IDParam s_checkBoxId("filelist_widget_common_check_box");
static paf::IDParam s_checkBoxBodyId("filelist_widget_common_check_box_body");

static const char s_appdataVisualizerTypeName[] = "appdata_dirname_item_visualizer";

static const uint32_t kHashAppIconWidget     = 0xB88BCE53u;
static const uint32_t kHashInfoButton        = 0x274A95B7u;
static const uint32_t kHashItemButton        = 0x334875E4u;
static const uint32_t kHashTexCorruptDefault = 0xE14EE8B7u;
static const uint32_t kHashTexCorruptPsp     = 0x36281653u;
static const uint32_t kHashTexParentalPsp    = 0xBF95896Bu;
static const uint32_t kHashTexParentalVita   = 0x6F57E251u;
static const uint32_t kHashTemplateAddcont   = 0x1796A1A0u;
static const uint32_t kHashTemplatePspSaveBk = 0x4E73526Bu;
static const uint32_t kHashTemplateDefault   = 0x67A2DDCEu;
static const uint32_t kHashTemplateAppBk     = 0xE4D8B351u;
static const uint32_t kHashTemplateApp       = 0x22F0A910u;
static const uint32_t kHashTemplatePlus      = 0xDF29DFC7u;
static const uint32_t kHashTemplatePspGameBk = 0xC614E080u;

namespace {

class UpdateItemCountJob : public paf::common::SlotJobItem {
public:
	UpdateItemCountJob(const paf::string &fullPath, const paf::string &name,
			   const paf::string &subDir, int32_t type, paf::Plugin *plugin,
			   paf::map<paf::string, AppDataMapEntry> *itemMap)
		: paf::common::SlotJobItem("UpdateItemCountJob", NULL),
		  m_fullPath(fullPath),
		  m_name(name),
		  m_subDir(subDir),
		  m_iconPath(),
		  m_type(type),
		  m_reservedA(0),
		  m_reservedB(0),
		  m_isVitaOrPlus(false),
		  m_extraStr(),
		  m_info(),
		  m_addcontPaths(),
		  m_plugin(plugin),
		  m_itemMap(itemMap)
	{
		sce_paf_memset(&m_info, 0, sizeof(m_info));
	}

	virtual ~UpdateItemCountJob() {}

	__attribute__((noinline)) int32_t ReadLocalSfoInfo()
	{
		const char *fullPath = m_fullPath.c_str();
		LocalSfoInfo *sfoInfo = static_cast<LocalSfoInfo *>(sce_paf_malloc(sizeof(LocalSfoInfo)));
		if (sfoInfo == NULL) {
			return -1;
		}
		sce_paf_memset(sfoInfo, 0, sizeof(LocalSfoInfo));

		int32_t parseType = 0;
		switch (m_type) {
		case 1:
		case 2:
		case 7:
			parseType = 0;
			break;
		case 6:
			parseType = 1;
			break;
		case 8:
			parseType = 2;
			break;
		case 3:
		case 4:
		case 5:
		case 9:
		case 10:
		default:
			m_iconPath = (m_fullPath + "/") + "ICON0.PNG";
			parseType = 0;
			break;
		}

		int32_t ret = gamedataReadLocalSfo(fullPath, parseType, sfoInfo);
		sce_paf_strncpy(m_info.title, sfoInfo->param.title, sizeof(m_info.title));
		sce_paf_strncpy(m_info.subtitle, sfoInfo->param.savedataTitle, sizeof(m_info.subtitle));
		sce_paf_strncpy(m_info.description, sfoInfo->param.savedataDetail, sizeof(m_info.description));
		m_info.dateStr = gamedataFormatDateTime(sfoInfo->mtime);
		m_info.isProtected = (sfoInfo->isCorrupted == 1);
		sce_paf_free(sfoInfo);

		if (m_type == 6 || m_type == 8) {
			paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > appInfo(
				new paf::map<uint32_t, LsdbValue>());
			if (gamedataGetAppInfo(m_name.c_str(), appInfo) == 0) {
				uint32_t key = LSDB_KEY_HASH("PARENTAL_LEVEL");
				LsdbValue &val = (*appInfo)[key];
				int64_t level = (val.type == 0) ? val.integer : 0;
				m_info.isAddcont = gamedataIsParentalRestricted(static_cast<int32_t>(level));
			}
		}
		return ret;
	}

	__attribute__((noinline)) int32_t LoadVitaAppInfo()
	{
		AppInfoSClientG client;
		if (client.Initialize() == 0) {
			paf::common::SharedPtr<LsdbIcon> icon(new LsdbIcon());
			if (client.FindTitleIcon(&m_name, &icon, false) == 0) {
				m_iconPath = icon->iconPath;
			}

			uint32_t addcontKeys[8];
			addcontKeys[0] = LSDB_KEY_HASH("INSTALL_DIR_ADDCONT");
			addcontKeys[1] = LSDB_KEY_HASH("INSTALL_DIR_ADDCONT_ADD_1");
			addcontKeys[2] = LSDB_KEY_HASH("INSTALL_DIR_ADDCONT_ADD_2");
			addcontKeys[3] = LSDB_KEY_HASH("INSTALL_DIR_ADDCONT_ADD_3");
			addcontKeys[4] = LSDB_KEY_HASH("INSTALL_DIR_ADDCONT_ADD_4");
			addcontKeys[5] = LSDB_KEY_HASH("INSTALL_DIR_ADDCONT_ADD_5");
			addcontKeys[6] = LSDB_KEY_HASH("INSTALL_DIR_ADDCONT_ADD_6");
			addcontKeys[7] = LSDB_KEY_HASH("INSTALL_DIR_ADDCONT_ADD_7");

			paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > appInfo(
				new paf::map<uint32_t, LsdbValue>());
			if (client.GetAppInfo(&m_name, &appInfo) == 0) {
				uint32_t orgPathKey = LSDB_KEY_HASH("#org_path");
				LsdbValue &orgPathVal = (*appInfo)[orgPathKey];
				const char *orgPath = (orgPathVal.type == 1 && orgPathVal.text != NULL)
					? orgPathVal.text->c_str() : "";
				bool isCard = false;
				if (orgPath != NULL &&
				    sce_paf_strncmp(orgPath, "gro0:", sce_paf_strlen("gro0:")) == 0) {
					uint32_t attrKey = LSDB_KEY_HASH("ATTRIBUTE");
					LsdbValue &attrVal = (*appInfo)[attrKey];
					int64_t attr = (attrVal.type == 0) ? attrVal.integer : 0;
					if ((attr & 1) == 0) {
						isCard = true;
						m_info.hasSaveData = true;
					}
				}

				for (int32_t i = 0; i < 8; ++i) {
					LsdbValue &val = (*appInfo)[addcontKeys[i]];
					const char *dir = (val.type == 1 && val.text != NULL)
						? val.text->c_str() : "";
					if (dir != NULL && dir[0] != '\0') {
						paf::string addcontPath;
						if (isCard) {
							addcontPath = (paf::string("grw0:addcont") + '/') + paf::string(dir);
						} else {
							addcontPath = (paf::string("ux0:addcont") + '/') + paf::string(dir);
						}
						m_addcontPaths.push_back(addcontPath);
					}
				}

				uint32_t parentalKey = LSDB_KEY_HASH("PARENTAL_LEVEL");
				LsdbValue &parentalVal = (*appInfo)[parentalKey];
				int64_t level = (parentalVal.type == 0) ? parentalVal.integer : 0;
				m_info.isAddcont = gamedataIsParentalRestricted(static_cast<int32_t>(level));
			}
		}

		paf::string title = gamedataGetLocalizedTitle(m_name.c_str());
		sce_paf_strncpy(m_info.title, title.c_str(), sizeof(m_info.title));
		return 0;
	}

	virtual int32_t Run()
	{
		if (m_type == 3 || m_type == 5) {
			m_isVitaOrPlus = true;
			LoadVitaAppInfo();
		} else if (m_type == 11 || m_type == 13 || m_type == 0) {
			m_isVitaOrPlus = true;
			AppInfoSClientG client;
			if (client.Initialize() == 0) {
				paf::common::SharedPtr<LsdbIcon> icon(new LsdbIcon());
				if (client.FindTitleIcon(&m_name, &icon, false) == 0) {
					m_iconPath = icon->iconPath;
				}
				paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > appInfo(
					new paf::map<uint32_t, LsdbValue>());
				if (client.GetAppInfo(&m_name, &appInfo) == 0) {
					uint32_t key = LSDB_KEY_HASH("PARENTAL_LEVEL");
					LsdbValue &val = (*appInfo)[key];
					int64_t level = (val.type == 0) ? val.integer : 0;
					m_info.isAddcont = gamedataIsParentalRestricted(static_cast<int32_t>(level));
				}
			}
			if (m_itemMap != NULL) {
				paf::map<paf::string, AppDataMapEntry>::iterator it =
					m_itemMap->find(paf::string(m_name.c_str()));
				if (it != m_itemMap->end()) {
					m_info.hasSaveData = (it->second.locationType == 0);
					sce_paf_strncpy(m_info.title, it->second.title.c_str(), sizeof(m_info.title));
					SceNpUbsSaveDataEntry entry;
					sce_paf_memset(&entry, 0, sizeof(entry));
					if (plusFindServerListEntry(m_name.c_str(), &entry, NULL) >= 0 &&
					    entry.mtime != 0) {
						gamedataFormatUtcTick(&entry.mtime, &m_info.sizeStr);
					}
				}
			}
			return 0;
		} else if ((m_type == 6 || m_type == 8) && m_isVitaOrPlus) {
			AppInfoSClientG client;
			if (client.Initialize() == 0) {
				paf::common::SharedPtr<LsdbIcon> icon(new LsdbIcon());
				if (client.FindTitleIcon(&m_name, &icon, false) == 0) {
					m_iconPath = icon->iconPath;
				}
			}
			paf::string title = gamedataGetLocalizedTitle(m_name.c_str());
			sce_paf_strncpy(m_info.title, title.c_str(), sizeof(m_info.title));
			paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > appInfo(
				new paf::map<uint32_t, LsdbValue>());
			if (client.GetAppInfo(&m_name, &appInfo) == 0) {
				uint32_t key = LSDB_KEY_HASH("PARENTAL_LEVEL");
				LsdbValue &val = (*appInfo)[key];
				int64_t level = (val.type == 0) ? val.integer : 0;
				m_info.isAddcont = gamedataIsParentalRestricted(static_cast<int32_t>(level));
			}
			uint64_t appSize = 0;
			if (gamedataCalcAppSize(m_name.c_str(), &appSize, true, true, NULL, NULL) == 0) {
				m_info.size = appSize;
			}
		} else if (m_type == 9) {
			AppInfoSClientG client;
			if (client.Initialize() == 0) {
				paf::common::SharedPtr<LsdbIcon> icon(new LsdbIcon());
				if (client.FindTitleIcon(&m_name, &icon, false) == 0) {
					m_iconPath = icon->iconPath;
				}
				paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > appInfo(
					new paf::map<uint32_t, LsdbValue>());
				if (client.GetAppInfo(&m_name, &appInfo) == 0) {
					uint32_t key = LSDB_KEY_HASH("PARENTAL_LEVEL");
					LsdbValue &val = (*appInfo)[key];
					int64_t level = (val.type == 0) ? val.integer : 0;
					m_info.isAddcont = gamedataIsParentalRestricted(static_cast<int32_t>(level));
				}
			}
			paf::string title = gamedataGetLocalizedTitle(m_name.c_str());
			sce_paf_strncpy(m_info.title, title.c_str(), sizeof(m_info.title));
		} else {
			ReadLocalSfoInfo();
		}

		if (!IsCanceled()) {
			for (char *p = m_info.title; *p != '\0'; ++p) {
				if (*p == '\n') {
					*p = ' ';
				}
			}
		}
		return 0;
	}

	paf::string m_fullPath;
	paf::string m_name;
	paf::string m_subDir;
	paf::string m_iconPath;
	int32_t m_type;
	uint32_t m_reservedA;
	uint32_t m_reservedB;
	bool m_isVitaOrPlus;
	paf::string m_extraStr;
	AppDataVisualizerInfo m_info;
	paf::vector<paf::string> m_addcontPaths;
	paf::Plugin *m_plugin;
	paf::map<paf::string, AppDataMapEntry> *m_itemMap;
};

typedef char UpdateItemCountJobSize[sizeof(UpdateItemCountJob) == 0x638 ? 1 : -1];

class IconDecodeJob : public paf::common::SlotJobItem {
public:
	IconDecodeJob(const paf::string &fullPath, const paf::string &iconPath,
		      int32_t type, paf::Plugin *plugin)
		: paf::common::SlotJobItem("IconDecodeJob", NULL),
		  m_fullPath(fullPath),
		  m_iconPath(iconPath),
		  m_type(type),
		  m_surface(),
		  m_plugin(plugin)
	{
	}

	virtual ~IconDecodeJob() {}

	virtual int32_t Run()
	{
		int32_t ret = 0;
		uint32_t readSize = 0;
		if (m_iconPath.empty()) {
			void *buf = sce_paf_malloc(0xB400);
			if (buf == NULL) {
				return -1;
			}
			sce_paf_memset(buf, 0, 0xB400);
			ret = gamedataReadLocalIcon(m_fullPath.c_str(), 0xB400, buf, &readSize);
			if (ret == 0) {
				paf::graph::Surface::LoadOption opt;
				opt.decode_heap = m_plugin->m_private_heap;
				opt.data_load_heap = opt.decode_heap;
				gamedataSetupIconLoadOption(1, &opt);
				m_surface = paf::graph::Surface::Load(
					m_plugin->m_surface_pool, buf, static_cast<int64_t>(readSize), &opt);
			}
			sce_paf_free(buf);
		} else {
			paf::OpenUrl openUrl;
			openUrl.RegisterOpenFunc(&paf::LocalFile::OpenUrl);
			int32_t err = 0;
			paf::common::SharedPtr<paf::File> file =
				openUrl.Open(m_iconPath.c_str(), 1, 0, &err);
			paf::graph::Surface::LoadOption opt;
			opt.decode_heap = m_plugin->m_private_heap;
			opt.data_load_heap = opt.decode_heap;
			opt.extra_flag = true;
			int32_t iconType = 0;
			if (m_type == 1 || m_type == 2 || m_type == 6 || m_type == 7 || m_type == 8) {
				iconType = 1;
			}
			gamedataSetupIconLoadOption(iconType, &opt);
			m_surface = paf::graph::Surface::Load(m_plugin->m_surface_pool, file, &opt);
		}
		return ret;
	}

	paf::string m_fullPath;
	paf::string m_iconPath;
	int32_t m_type;
	paf::intrusive_ptr<paf::graph::Surface> m_surface;
	paf::Plugin *m_plugin;
};

typedef char IconDecodeJobSize[sizeof(IconDecodeJob) == 0x44 ? 1 : -1];

class GetSizeJob : public paf::common::SlotJobItem {
public:
	GetSizeJob(const paf::string &fullPath, int32_t type, const paf::string &name,
		   bool isExcluded, paf::Plugin *plugin,
		   paf::map<paf::string, AppDataMapEntry> *itemMap)
		: paf::common::SlotJobItem("GetSizeJob", NULL),
		  m_fullPath(fullPath),
		  m_type(type),
		  m_name(name),
		  m_size(0),
		  m_isExcluded(isExcluded),
		  m_plugin(plugin),
		  m_dateTime(0, 0, 0, 0, 0, 0, 0),
		  m_itemMap(itemMap)
	{
	}

	virtual ~GetSizeJob() {}

	static int32_t IsCanceledCallback(void *userData)
	{
		GetSizeJob *job = static_cast<GetSizeJob *>(userData);
		if (job != NULL) {
			return job->IsCanceled() ? 1 : 0;
		}
		return 0;
	}

	virtual int32_t Run()
	{
		int32_t ret = 0;
		switch (m_type) {
		case 0:
		case 11:
		case 13:
			if (m_itemMap == NULL) {
				return static_cast<int32_t>(0x80104800u);
			}
			{
				paf::map<paf::string, AppDataMapEntry>::iterator it =
					m_itemMap->find(paf::string(m_name.c_str()));
				if (it == m_itemMap->end()) {
					return static_cast<int32_t>(0x80104800u);
				}
				m_size = it->second.saveSize;
				m_dateTime = it->second.saveDate;
			}
			break;
		case 1:
			ret = gamedataCalcSaveDataDirSize(m_fullPath.c_str(), &m_size,
							  IsCanceledCallback, this);
			break;
		case 5:
		case 9:
			if (m_isExcluded) {
				uint64_t appSize = 0;
				ret = gamedataGetPromoterAppSize(m_name.c_str(), &appSize);
				if (ret >= 0) {
					m_size = appSize;
				}
			} else {
				ret = gamedataCalcAppSize(m_name.c_str(), &m_size, true, true,
							  IsCanceledCallback, this);
			}
			if (g_mode == GAMEDATA_MODE_BACKUP_RESTORE &&
			    (gamedataIsSpecialSystemApp(m_name) || gamedataIsSpecialUpdateApp(m_name))) {
				uint32_t flags = 0;
				uint64_t updateSize = 0;
				ret = gamedataGetPromoterUpdateInfo(m_name.c_str(), &flags, &updateSize);
				if (ret >= 0) {
					m_size += updateSize;
				}
			}
			break;
		case 6:
		case 8:
			ret = gamedataCalcDirSize(m_fullPath.c_str(), &m_size,
						  IsCanceledCallback, this, 0, 0x400ULL);
			break;
		default:
			break;
		}
		return ret;
	}

	paf::string m_fullPath;
	int32_t m_type;
	paf::string m_name;
	uint64_t m_size;
	bool m_isExcluded;
	paf::Plugin *m_plugin;
	paf::datetime::DateTime m_dateTime;
	paf::map<paf::string, AppDataMapEntry> *m_itemMap;
};

typedef char GetSizeJobSize[sizeof(GetSizeJob) == 0x70 ? 1 : -1];

class GetUploadStatusJob : public paf::common::SlotJobItem {
public:
	GetUploadStatusJob(const char *titleId)
		: paf::common::SlotJobItem("GetUploadStatusJob", NULL),
		  m_reserved(0),
		  m_uploadStatus(2),
		  m_titleId(titleId)
	{
	}

	virtual ~GetUploadStatusJob() {}

	virtual int32_t Run()
	{
		bool writable = false;
		if (gamedataCheckSaveDataWritable(m_titleId.c_str(), &writable) >= 0) {
			m_uploadStatus = writable ? 0 : 1;
		} else {
			m_uploadStatus = 2;
		}
		return 0;
	}

	uint32_t m_reserved;
	int32_t m_uploadStatus;
	paf::string m_titleId;
};

typedef char GetUploadStatusJobSize[sizeof(GetUploadStatusJob) == 0x34 ? 1 : -1];

class UpdatePsp2SaveDataPlusInfoJob : public paf::common::SlotJobItem {
public:
	UpdatePsp2SaveDataPlusInfoJob(const paf::string &dirName)
		: paf::common::SlotJobItem("UpdatePsp2SaveDataPlusInfoJob", NULL),
		  m_dirName(dirName),
		  m_titleId(),
		  m_info()
	{
		sce_paf_memset(m_info.title, 0, sizeof(m_info.title));
		sce_paf_memset(m_info.subtitle, 0, sizeof(m_info.subtitle));
		sce_paf_memset(m_info.description, 0, sizeof(m_info.description));
		m_info.size = 0;
		m_info.isProtected = false;
		m_info.isAddcont = false;
		m_info.isInstalled = false;
		m_info.hasSaveData = false;
		m_info.appType = 2;
	}

	virtual ~UpdatePsp2SaveDataPlusInfoJob() {}

	virtual int32_t Run()
	{
		SceNpUbsSaveDataEntry entry;
		sce_paf_memset(&entry, 0, sizeof(entry));
		int32_t ret = plusFindServerListEntry(m_dirName.c_str(), &entry, NULL);
		if (ret < 0) {
			return ret;
		}
		gamedataFormatUtcTick(&entry.mtime, &m_info.dateStr);
		uint64_t parsedMtime = 0;
		int32_t parseRet = plusParseServerEntryMtime(&entry, &parsedMtime);
		if (parseRet == 0 && parsedMtime != 0) {
			paf::rtc::Tick tick = parsedMtime;
			gamedataFormatUtcTick(&tick, &m_info.sizeStr);
		}
		sce_paf_strncpy(m_info.title, entry.title, 0x7F);
		m_info.size = entry.size;

		paf::string dirStr(entry.dirName);
		size_t pos = dirStr.find("_");
		if (pos != paf::string::npos) {
			m_titleId = dirStr.substr(0, pos);
		}
		return parseRet;
	}

	paf::string m_dirName;
	paf::string m_titleId;
	AppDataVisualizerInfo m_info;
};

typedef char UpdatePsp2SaveDataPlusInfoJobSize[sizeof(UpdatePsp2SaveDataPlusInfoJob) == 0x5E8 ? 1 : -1];

class UpdatePsp2SaveDataPlusIconJob : public paf::common::SlotJobItem {
public:
	UpdatePsp2SaveDataPlusIconJob(const paf::string &dirName)
		: paf::common::SlotJobItem("UpdatePsp2SaveDataPlusIconJob", NULL),
		  m_dirName(dirName),
		  m_iconPath()
	{
	}

	virtual ~UpdatePsp2SaveDataPlusIconJob() {}

	virtual int32_t Run()
	{
		return plusDownloadIconToCache(m_dirName.c_str(), m_iconPath, this, NULL);
	}

	paf::string m_dirName;
	paf::string m_iconPath;
};

typedef char UpdatePsp2SaveDataPlusIconJobSize[sizeof(UpdatePsp2SaveDataPlusIconJob) == 0x38 ? 1 : -1];

} /* anonymous namespace */

bool AppDataItemVisualizer::IsInherit(const char *type) const
{
	if (type == s_appdataVisualizerTypeName) {
		return true;
	}
	return filelist::BasicVisualizer::IsInherit(type);
}

const char *AppDataItemVisualizer::GetTypeName() const
{
	return s_appdataVisualizerTypeName;
}

const char *AppDataItemVisualizer::TypeName()
{
	return s_appdataVisualizerTypeName;
}

AppDataItemVisualizer::AppDataItemVisualizer(
	paf::ui::Widget *parent, paf::Plugin *plugin,
	const paf::IDParam &templateId, const paf::IDParam &itemId,
	const paf::string &dir, const paf::string &name,
	int32_t type, LoadedCallback onLoaded, void *onLoadedArg,
	paf::map<paf::string, AppDataMapEntry> *itemMap)
	: filelist::BasicVisualizer(parent, plugin, templateId, itemId),
	  m_buttonSize(0.0f, 0.0f),
	  m_type(type),
	  m_icon(),
	  m_dirPath(),
	  m_contentId(name),
	  m_subDir(),
	  m_titleId(),
	  m_onLoaded(onLoaded),
	  m_onLoadedArg(onLoadedArg),
	  m_jobSlots(),
	  m_info(),
	  m_addcontPaths(),
	  m_itemMap(itemMap),
	  m_sizeLoaded(false),
	  m_isVitaOrPlus(false),
	  m_isUnwritable(false),
	  m_isExcluded(false),
	  m_allJobsDone(false)
{
	m_dirPath = (dir + '/') + m_contentId;

	paf::ui::ListItem *listItem = GetListItem();
	if (listItem != NULL) {
		paf::intrusive_ptr<paf::graph::Surface> bgTex =
			m_plugin->GetTexture(paf::IDParam("tex_list_80px"));
		listItem->SetTexture(bgTex, 0, 0);

		paf::ui::AppIconSimple *appIcon = NULL;
		if (listItem->FindChild(paf::IDParam(kHashAppIconWidget), 0) != NULL) {
			paf::ui::Widget *w = listItem->FindChild(paf::IDParam(kHashAppIconWidget), 0);
			if (w->IsInherit(paf::ui::AppIconSimple::TypeName())) {
				appIcon = static_cast<paf::ui::AppIconSimple *>(
					listItem->FindChild(paf::IDParam(kHashAppIconWidget), 0));
			}
		}
		if (appIcon != NULL) {
			appIcon->Hide(0.0f, 0.0f);
		}

		paf::IDParam btnId("filelist_widget_appdata_item_button");
		if (listItem->FindChild(btnId, 0) != NULL) {
			paf::ui::Widget *w = listItem->FindChild(btnId, 0);
			if (w->IsInherit(paf::ui::ImageButton::TypeName())) {
				paf::ui::ImageButton *btn = static_cast<paf::ui::ImageButton *>(
					listItem->FindChild(btnId, 0));
				if (btn != NULL) {
					listItem->AddEventListener(
						0x00100004,
						new paf::ui::EventCBListener(OnLayoutEvent, NULL),
						false);
					paf::graph::DrawObj *drawObj = btn->GetDrawObj(3);
					if (drawObj != NULL) {
						m_buttonSize.set_x(drawObj->m_size.extract_x());
						m_buttonSize.set_y(drawObj->m_size.extract_y());
					}
					btn->EnableLongPressTextAutoScroll(500);
					listItem->SetTextAutoScrollTarget(
						paf::IDParam("filelist_widget_appdata_item_button"));
					btn->SetClipChildren(true);
				}
			}
		}

		paf::ui::Widget *infoBtn = listItem->FindChild(paf::IDParam(kHashInfoButton), 0);
		if (infoBtn != NULL) {
			infoBtn->Hide(0.0f, 0.0f);
		}
	}

	sce_paf_memset(&m_info, 0, sizeof(m_info));
	m_jobSlots.SetRemovedFunction(OnJobRemovedCallback, this);

	if (m_type == 12) {
		paf::common::SharedPtr<paf::job::JobItem> job(
			new UpdatePsp2SaveDataPlusInfoJob(m_contentId));
		m_jobSlots.Enqueue(4, paf::ui::filelist::Manager::GetJobQueue(
					paf::ui::filelist::Manager::QUEUE_TYPE_FAST),
				   job);
	} else {
		paf::common::SharedPtr<paf::job::JobItem> job(
			new UpdateItemCountJob(m_dirPath, m_contentId, paf::string(""),
					       m_type, m_plugin, m_itemMap));
		m_jobSlots.Enqueue(0, paf::ui::filelist::Manager::GetJobQueue(
					paf::ui::filelist::Manager::QUEUE_TYPE_FAST),
				   job);
	}
}

int32_t AppDataItemVisualizer::GetIcon(paf::intrusive_ptr<paf::graph::Surface> *outIcon)
{
	int32_t ret = 0;
	if (m_type == 0 || m_type == 12 || m_type == 11 || m_type == 13) {
		*outIcon = m_icon;
		return 0;
	}
	paf::ui::Widget *listItem = GetListItem();
	if (listItem != NULL) {
		paf::ui::Widget *w =
			listItem->FindChild(paf::IDParam("filelist_widget_appdata_item_button"), 0);
		if (w != NULL && w->IsInherit(paf::ui::ImageButton::TypeName())) {
			ret = w->GetTexture(*outIcon, 3, 0);
		}
	}
	return ret;
}

void AppDataItemVisualizer::SetEnabled(bool enabled)
{
	if (m_listItem == NULL) {
		return;
	}
	paf::ui::Widget *cbContainer = m_listItem->FindChild(s_checkBoxId, 0);
	if (cbContainer == NULL) {
		return;
	}
	if (cbContainer->FindChild(s_checkBoxBodyId, 2) == NULL) {
		return;
	}
	paf::ui::Widget *w = cbContainer->FindChild(s_checkBoxBodyId, 2);
	if (!w->IsInherit(paf::ui::CheckBox::TypeName())) {
		return;
	}
	paf::ui::CheckBox *cb =
		static_cast<paf::ui::CheckBox *>(cbContainer->FindChild(s_checkBoxBodyId, 2));
	if (cb != NULL) {
		cb->EnableFocusEvent(false);
		if (enabled) {
			cb->Enable(false);
		} else {
			cb->Disable(false);
		}
	}
}

bool AppDataItemVisualizer::IsCheckBoxActive()
{
	paf::ui::Widget *cbContainer = m_listItem->FindChild(s_checkBoxId, 0);
	if (cbContainer == NULL) {
		return false;
	}
	if (cbContainer->FindChild(s_checkBoxBodyId, 2) == NULL) {
		return false;
	}
	paf::ui::Widget *w = cbContainer->FindChild(s_checkBoxBodyId, 2);
	if (!w->IsInherit(paf::ui::CheckBox::TypeName())) {
		return false;
	}
	paf::ui::CheckBox *cb =
		static_cast<paf::ui::CheckBox *>(cbContainer->FindChild(s_checkBoxBodyId, 2));
	if (cb == NULL) {
		return false;
	}
	return cb->IsButtonEnabled();
}

void AppDataItemVisualizer::OnJobRemoved(uint32_t slotIndex,
					 paf::common::SharedPtr<paf::job::JobItem> job)
{
	if (slotIndex == 0) {
		UpdateItemCountJob *itemJob = static_cast<UpdateItemCountJob *>(job.get());
		m_info = itemJob->m_info;
		UpdateText(&m_info);
		m_addcontPaths = itemJob->m_addcontPaths;
		m_subDir = itemJob->m_iconPath;
		m_isVitaOrPlus = itemJob->m_isVitaOrPlus;

		if (m_type == 1 || m_info.isProtected || m_info.isAddcont) {
			UpdateIcon();
		} else {
			m_jobSlots.SetRemovedFunction(OnJobRemovedCallback, this);
			paf::common::SharedPtr<paf::job::JobItem> iconJob(
				new IconDecodeJob(m_dirPath, m_subDir, m_type, m_plugin));
			m_jobSlots.Enqueue(1, paf::ui::filelist::Manager::GetJobQueue(
						paf::ui::filelist::Manager::QUEUE_TYPE_FAST),
					   iconJob);
		}

		if (m_type == 5 || m_type == 1 || m_type == 6 || m_type == 8 ||
		    m_type == 9 || m_type == 0 || m_type == 11 || m_type == 13) {
			m_jobSlots.SetRemovedFunction(OnJobRemovedCallback, this);
			paf::common::SharedPtr<paf::job::JobItem> sizeJob(
				new GetSizeJob(m_dirPath, m_type, m_contentId,
					       m_isExcluded, m_plugin, m_itemMap));
			m_jobSlots.Enqueue(2, g_jobQueue, sizeJob);
		}

		if (m_type == 11 || m_type == 13) {
			m_jobSlots.SetRemovedFunction(OnJobRemovedCallback, this);
			paf::common::SharedPtr<paf::job::JobItem> statusJob(
				new GetUploadStatusJob(m_contentId.c_str()));
			m_jobSlots.Enqueue(3, paf::ui::filelist::Manager::GetJobQueue(
						paf::ui::filelist::Manager::QUEUE_TYPE_NORMAL),
					   statusJob);
		}
	} else {
		switch (slotIndex) {
		case 1: {
			IconDecodeJob *iconJob = static_cast<IconDecodeJob *>(job.get());
			m_icon = iconJob->m_surface;
			UpdateIcon();
			break;
		}
		case 2: {
			m_sizeLoaded = true;
			GetSizeJob *sizeJob = static_cast<GetSizeJob *>(job.get());
			m_info.size = sizeJob->m_size;
			if (m_type == 0 || m_type == 11 || m_type == 13) {
				m_info.dateStr = gamedataFormatDateTime(sizeJob->m_dateTime);
			}
			UpdateText(&m_info);
			break;
		}
		case 3: {
			GetUploadStatusJob *statusJob = static_cast<GetUploadStatusJob *>(job.get());
			if (statusJob != NULL) {
				m_info.appType = statusJob->m_uploadStatus;
			}
			break;
		}
		case 4: {
			UpdatePsp2SaveDataPlusInfoJob *plusJob =
				static_cast<UpdatePsp2SaveDataPlusInfoJob *>(job.get());
			if (plusJob == NULL) {
				return;
			}
			m_titleId = plusJob->m_titleId;
			m_info = plusJob->m_info;
			UpdateText(&m_info);
			m_jobSlots.SetRemovedFunction(OnJobRemovedCallback, this);
			paf::common::SharedPtr<paf::job::JobItem> plusIconJob(
				new UpdatePsp2SaveDataPlusIconJob(m_contentId));
			m_jobSlots.Enqueue(5, paf::ui::filelist::Manager::GetJobQueue(
						paf::ui::filelist::Manager::QUEUE_TYPE_FAST),
					   plusIconJob);
			break;
		}
		case 5: {
			UpdatePsp2SaveDataPlusIconJob *plusIconJob =
				static_cast<UpdatePsp2SaveDataPlusIconJob *>(job.get());
			if (plusIconJob == NULL) {
				return;
			}
			m_jobSlots.SetRemovedFunction(OnJobRemovedCallback, this);
			paf::common::SharedPtr<paf::job::JobItem> iconJob(
				new IconDecodeJob(m_dirPath, plusIconJob->m_iconPath, m_type, m_plugin));
			m_jobSlots.Enqueue(1, paf::ui::filelist::Manager::GetJobQueue(
						paf::ui::filelist::Manager::QUEUE_TYPE_FAST),
					   iconJob);
			break;
		}
		default:
			break;
		}
	}

	if (!m_jobSlots.Contains(0) && !m_jobSlots.Contains(1) && !m_jobSlots.Contains(2) &&
	    !m_jobSlots.Contains(3) && !m_jobSlots.Contains(4) && !m_jobSlots.Contains(5)) {
		m_allJobsDone = true;
		if (m_onLoaded != NULL) {
			m_onLoaded(this, m_onLoadedArg);
		}
		paf::ui::Widget *listItem = GetListItem();
		if (listItem != NULL && !m_info.isProtected && !m_info.isAddcont) {
			paf::ui::Widget *infoBtn =
				listItem->FindChild(paf::IDParam(kHashInfoButton), 0);
			if (infoBtn != NULL) {
				infoBtn->Show(0xFF, NULL, NULL, 0.0f);
				infoBtn->SetParent(infoBtn->m_parent, NULL, 6);
			}
		}
	}
}

void AppDataItemVisualizer::OnJobRemovedCallback(
	uint32_t slotIndex, paf::common::SharedPtr<paf::job::JobItem> job, void *userData)
{
	if (!job->IsCanceled()) {
		AppDataItemVisualizer *self = static_cast<AppDataItemVisualizer *>(userData);
		self->OnJobRemoved(slotIndex, job);
	}
}

void AppDataItemVisualizer::OnLayoutEvent(int32_t type, paf::ui::Handler *handler,
					  paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)event;
	(void)userData;

	paf::ui::Widget *listItem = static_cast<paf::ui::Widget *>(handler);
	if (listItem == NULL) {
		return;
	}

	paf::ui::Button *infoBtn = NULL;
	if (listItem->FindChild(paf::IDParam(kHashInfoButton), 0) != NULL) {
		paf::ui::Widget *w = listItem->FindChild(paf::IDParam(kHashInfoButton), 0);
		if (w->IsInherit(paf::ui::Button::TypeName())) {
			infoBtn = static_cast<paf::ui::Button *>(
				listItem->FindChild(paf::IDParam(kHashInfoButton), 0));
		}
	}

	paf::ui::ImageButton *itemBtn = NULL;
	if (listItem->FindChild(paf::IDParam(kHashItemButton), 0) != NULL) {
		paf::ui::Widget *w = listItem->FindChild(paf::IDParam(kHashItemButton), 0);
		if (w->IsInherit(paf::ui::ImageButton::TypeName())) {
			itemBtn = static_cast<paf::ui::ImageButton *>(
				listItem->FindChild(paf::IDParam(kHashItemButton), 0));
		}
	}

	if (infoBtn != NULL && itemBtn != NULL) {
		float itemW = itemBtn->GetSize(0)->extract_x();
		float itemX = itemBtn->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_x();
		float infoW = infoBtn->GetSize(0)->extract_x();
		float infoX = infoBtn->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_x();
		float marginLeft = infoBtn->GetAdjustParam().m_left_margin;
		float overlap = (itemX + itemW * 0.5f) - ((infoX - infoW * 0.5f) - marginLeft);
		if (overlap > 0.0f) {
			itemBtn->Hide(0.0f, 0.0f);
			paf::math::v4 newSize(itemW - overlap,
					      itemBtn->GetSize(0)->extract_y(),
					      itemBtn->GetSize(0)->extract_z(),
					      itemBtn->GetSize(0)->extract_w());
			itemBtn->SetSize(newSize, NULL, 0x10004, 0, 0.0f, NULL, NULL);
			paf::math::v4 newPos(itemX - overlap * 0.5f,
					     itemBtn->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_y(),
					     itemBtn->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_z(),
					     itemBtn->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_w());
			itemBtn->SetPos(newPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
			itemBtn->UpdateSize();
			itemBtn->Show(0xFF, NULL, NULL, 0.0f);
		}
	}
	listItem->DeleteEventCallback(0x00100004, OnLayoutEvent, NULL);
}

void AppDataItemVisualizer::SetAppIcon(paf::ui::Widget *root,
				       const paf::intrusive_ptr<paf::graph::Surface> &icon)
{
	if (root == NULL) {
		return;
	}
	paf::ui::AppIconSimple *appIcon = NULL;
	if (root->FindChild(paf::IDParam(kHashAppIconWidget), 0) != NULL) {
		paf::ui::Widget *w = root->FindChild(paf::IDParam(kHashAppIconWidget), 0);
		if (w->IsInherit(paf::ui::AppIconSimple::TypeName())) {
			appIcon = static_cast<paf::ui::AppIconSimple *>(
				root->FindChild(paf::IDParam(kHashAppIconWidget), 0));
		}
	}
	if (appIcon != NULL) {
		appIcon->Hide(0.0f, 0.0f);
		appIcon->SetTexture(icon, 0, 0);
		appIcon->Show(0xFF, new paf::Timer(400.0f), NULL, 0.0f);
	}
}

void AppDataItemVisualizer::UpdateText(const AppDataVisualizerInfo *info)
{
	paf::ui::Widget *listItem = GetListItem();
	paf::ui::Widget *btn =
		listItem->FindChild(paf::IDParam("filelist_widget_appdata_item_button"), 0);
	if (btn == NULL) {
		return;
	}

	if (info->isProtected) {
		paf::wstring corruptedStr(m_plugin->GetString(paf::IDParam("msg_corrupted_file")));
		SetText(paf::IDParam("filelist_widget_appdata_item_button"),
			corruptedStr, -1);
		return;
	}

	paf::string line1;
	paf::string line2;

	switch (m_type) {
	case 0:
	case 11:
	case 13:
		line1 = paf::string(info->title);
		gamedataReplaceNewlines(line1);
		if (m_sizeLoaded && info->size != 0) {
			line2 = info->dateStr;
			paf::wstring sizeW;
			paf::string sizeUtf8;
			shellSizeText(&sizeW, info->size);
			paf::common::Utf16ToUtf8(sizeW, &sizeUtf8);
			line2 += "   ";
			line2.append(sizeUtf8);
		} else {
			line2 = "-";
		}
		break;
	case 1:
		line1 = paf::string(info->title);
		line2 = info->dateStr;
		if (m_sizeLoaded && info->size != 0) {
			paf::wstring sizeW;
			paf::string sizeUtf8;
			shellSizeText(&sizeW, info->size);
			paf::common::Utf16ToUtf8(sizeW, &sizeUtf8);
			line2 += "   ";
			line2.append(sizeUtf8);
		} else {
			line2 = "-";
		}
		break;
	case 3:
	case 4:
	case 10:
		line1 = paf::string(info->title);
		break;
	case 5:
	case 9:
	case 6:
	case 8:
		line1 = paf::string(info->title);
		if (m_sizeLoaded && info->size != 0) {
			paf::wstring sizeW;
			paf::string sizeUtf8;
			shellSizeText(&sizeW, info->size);
			paf::common::Utf16ToUtf8(sizeW, &sizeUtf8);
			line2 = sizeUtf8;
		} else {
			line2 = "-";
		}
		break;
	case 12:
		line1 = paf::string(info->title);
		gamedataReplaceNewlines(line1);
		if (info->size != 0) {
			line2 = info->dateStr;
			paf::wstring sizeW;
			paf::string sizeUtf8;
			shellSizeText(&sizeW, info->size);
			paf::common::Utf16ToUtf8(sizeW, &sizeUtf8);
			line2 += "   ";
			line2.append(sizeUtf8);
		} else {
			line2 = "-";
		}
		break;
	default:
		break;
	}

	if (!line2.empty()) {
		if (m_type == 1 || m_type == 6 || m_type == 8) {
			paf::wstring fullW;
			paf::wstring titleWide;
			paf::wstring subWide;
			paf::common::Utf8ToUtf16(line1.c_str(), &titleWide, 2);
			paf::common::Utf8ToUtf16(line2.c_str(), &subWide, 0);
			fullW = (titleWide + L"\n") + subWide;
			btn->SetString(fullW);
			if (btn->IsInherit(paf::ui::Button::TypeName()) &&
			    btn->GetDrawObj(1) != NULL &&
			    btn->GetDrawObj(1)->IsInherit(paf::graph::TextObj::DrawObjType())) {
				paf::graph::TextObj *textObj =
					static_cast<paf::graph::TextObj *>(btn->GetDrawObj(1));
				if (textObj != NULL) {
					textObj->SetStyleAttribute(
						static_cast<paf::graph::TextStyleAttribute>(1),
						titleWide.length() + 1, subWide.length(), 20.0f);
				}
			}
		} else {
			paf::string combined = (line1 + "\n") + line2;
			SetText(paf::IDParam("filelist_widget_appdata_item_button"),
				combined, -1);
			if (btn->IsInherit(paf::ui::Button::TypeName()) &&
			    btn->GetDrawObj(1) != NULL &&
			    btn->GetDrawObj(1)->IsInherit(paf::graph::TextObj::DrawObjType())) {
				paf::graph::TextObj *textObj =
					static_cast<paf::graph::TextObj *>(btn->GetDrawObj(1));
				if (textObj != NULL) {
					paf::wstring titleWide;
					paf::common::Utf8ToUtf16(line1, &titleWide, 0);
					paf::wstring subWide;
					paf::common::Utf8ToUtf16(line2, &subWide, 0);
					textObj->SetStyleAttribute(
						static_cast<paf::graph::TextStyleAttribute>(1),
						titleWide.length() + 1, subWide.length(), 20.0f);
				}
			}
		}
	} else {
		SetText(paf::IDParam("filelist_widget_appdata_item_button"), line1, -1);
	}
}

void AppDataItemVisualizer::UpdateIcon()
{
	if (m_type == 11 || m_type == 12 || m_type == 13) {
		UpdatePlusIcon();
		return;
	}

	paf::ui::Widget *listItem = GetListItem();
	if (listItem != NULL) {
		paf::IDParam btnId("filelist_widget_appdata_item_button");
		if (listItem->FindChild(btnId, 0) != NULL) {
			paf::ui::Widget *w = listItem->FindChild(btnId, 0);
			if (w->IsInherit(paf::ui::ImageButton::TypeName())) {
				paf::ui::ImageButton *btn = static_cast<paf::ui::ImageButton *>(
					listItem->FindChild(btnId, 0));
				if (btn != NULL) {
					btn->SetTextureCrossFadeAnim(false, 400.0f);
				}
			}
		}
	}

	if (m_info.isProtected) {
		uint32_t texHash = kHashTexCorruptDefault;
		if (m_type == 6 || m_type == 7 || m_type == 1 || m_type == 8 || m_type == 2) {
			texHash = kHashTexCorruptPsp;
		}
		paf::intrusive_ptr<paf::graph::Surface> tex =
			m_plugin->GetTexture(paf::IDParam(texHash));
		SetImageSurface(
			paf::IDParam("filelist_widget_appdata_item_button"), tex, 3);
	} else if (m_info.isAddcont) {
		if (m_type == 6 || m_type == 7 || m_type == 1 || m_type == 8 || m_type == 2) {
			m_icon = m_plugin->GetTexture(paf::IDParam(kHashTexParentalPsp));
			SetImageSurface(
				paf::IDParam("filelist_widget_appdata_item_button"),
				m_icon, 3);
		} else {
			m_icon = m_plugin->GetTexture(paf::IDParam(kHashTexParentalVita));
			SetAppIcon(GetListItem(), m_icon);
		}
	} else if (m_icon.get() != NULL) {
		if (m_type == 3 || m_type == 5 || m_type == 9 || m_type == 0 ||
		    m_type == 12 || m_type == 11 || m_type == 13 || m_isVitaOrPlus) {
			SetAppIcon(GetListItem(), m_icon);
		} else {
			SetImageSurface(
				paf::IDParam("filelist_widget_appdata_item_button"),
				m_icon, 3);
		}
	} else if (m_buttonSize.extract_x() != 0.0f || m_buttonSize.extract_y() != 0.0f) {
		paf::intrusive_ptr<paf::graph::Surface> defaultTex =
			m_plugin->GetTexture(paf::IDParam("filelist_texture_appdata_item_default"));
		paf::string dirCopy(m_dirPath);
		if (!dirCopy.empty()) {
			paf::string iconFile;
			if (!m_subDir.empty()) {
				iconFile = m_subDir;
			} else {
				iconFile = (dirCopy + "/") + "ICON0.PNG";
			}
			paf::graph::Surface::LoadOption opt;
			opt.decode_heap = m_plugin->m_private_heap;
			opt.data_load_heap = opt.decode_heap;
			opt.resize_type = static_cast<paf::image::ImageResizeType>(2);
			if (m_type == 3 || m_type == 5 || m_type == 0 ||
			    m_type == 12 || m_type == 11 || m_type == 13) {
				opt.scale.w = 128;
				opt.scale.h = 128;
			} else {
				opt.scale.w = static_cast<int32_t>(m_buttonSize.extract_x());
				opt.scale.h = static_cast<int32_t>(m_buttonSize.extract_y());
			}
			opt.direct_load = true;
			SetImageFromPath(
				paf::IDParam("filelist_widget_appdata_item_button"),
				iconFile, NULL, &opt, 3, defaultTex, NULL, 0);
		} else {
			SetImageSurface(
				paf::IDParam("filelist_widget_appdata_item_button"),
				defaultTex, 3);
		}
	}
}

void AppDataItemVisualizer::UpdatePlusIcon()
{
	if (m_info.isAddcont) {
		m_icon = m_plugin->GetTexture(paf::IDParam(kHashTexParentalVita));
	}

	if (m_info.isProtected) {
		paf::ui::Widget *listItem = GetListItem();
		if (listItem != NULL) {
			paf::IDParam btnId("filelist_widget_appdata_item_button");
			if (listItem->FindChild(btnId, 0) != NULL) {
				paf::ui::Widget *w = listItem->FindChild(btnId, 0);
				if (w->IsInherit(paf::ui::ImageButton::TypeName())) {
					paf::ui::ImageButton *btn =
						static_cast<paf::ui::ImageButton *>(
							listItem->FindChild(btnId, 0));
					if (btn != NULL && btn->GetDrawObj(3) != NULL &&
					    btn->GetDrawObj(3)->IsInherit(
						    paf::graph::PlaneObj::DrawObjType())) {
						paf::graph::PlaneObj *plane =
							static_cast<paf::graph::PlaneObj *>(
								btn->GetDrawObj(3));
						if (plane != NULL) {
							paf::intrusive_ptr<paf::graph::Surface> empty;
							plane->SetTexture(empty, 1);
						}
					}
				}
			}
			if (listItem->FindChild(btnId, 0) != NULL) {
				paf::ui::Widget *w = listItem->FindChild(btnId, 0);
				if (w->IsInherit(paf::ui::ImageButton::TypeName())) {
					paf::ui::ImageButton *btn =
						static_cast<paf::ui::ImageButton *>(
							listItem->FindChild(btnId, 0));
					if (btn != NULL) {
						btn->SetTextureCrossFadeAnim(false, 400.0f);
					}
				}
			}
		}
		paf::intrusive_ptr<paf::graph::Surface> tex =
			m_plugin->GetTexture(paf::IDParam(kHashTexCorruptDefault));
		SetImageSurface(
			paf::IDParam("filelist_widget_appdata_item_button"), tex, 3);
		return;
	}

	paf::ui::Widget *listItem = GetListItem();
	if (listItem != NULL) {
		paf::IDParam btnId("filelist_widget_appdata_item_button");
		if (listItem->FindChild(btnId, 0) != NULL) {
			paf::ui::Widget *w = listItem->FindChild(btnId, 0);
			if (w->IsInherit(paf::ui::ImageButton::TypeName())) {
				paf::ui::ImageButton *btn = static_cast<paf::ui::ImageButton *>(
					listItem->FindChild(btnId, 0));
				if (btn != NULL) {
					btn->SetTextureCrossFadeAnim(false, 400.0f);
				}
			}
		}
	}

	if (m_icon.get() != NULL) {
		SetAppIcon(GetListItem(), m_icon);
	} else if (m_buttonSize.extract_x() != 0.0f || m_buttonSize.extract_y() != 0.0f) {
		paf::string dirCopy(m_dirPath);
		paf::intrusive_ptr<paf::graph::Surface> defaultTex =
			m_plugin->GetTexture(paf::IDParam("filelist_texture_appdata_item_default"));
		if (!dirCopy.empty()) {
			paf::string iconFile;
			if (!m_subDir.empty()) {
				iconFile = m_subDir;
			} else {
				iconFile = (dirCopy + "/") + "ICON0.PNG";
			}
			paf::graph::Surface::LoadOption opt;
			opt.decode_heap = m_plugin->m_private_heap;
			opt.data_load_heap = opt.decode_heap;
			opt.resize_type = static_cast<paf::image::ImageResizeType>(2);
			opt.scale.w = 128;
			opt.scale.h = 128;
			opt.direct_load = true;
			SetImageFromPath(
				paf::IDParam("filelist_widget_appdata_item_button"),
				iconFile, NULL, &opt, 3, defaultTex, NULL, 0);
		} else {
			SetImageSurface(
				paf::IDParam("filelist_widget_appdata_item_button"),
				defaultTex, 3);
		}
	}
}

void AppDataItemVisualizer::Stop()
{
	m_jobSlots.CancelAll();
	filelist::BasicVisualizer::Stop();
}

AppDataItemVisualizerFactory::AppDataItemVisualizerFactory(const AppDataVisualizerParam &param)
	: m_param(param),
	  m_itemMap(NULL),
	  m_excludedList(NULL)
{
}

paf::intrusive_ptr<paf::ui::filelist::Visualizer> AppDataItemVisualizerFactory::Create(
	paf::ui::Widget *parent, const paf::string &dir, const paf::string &name)
{
	paf::intrusive_ptr<AppDataItemVisualizer> vis(
		new AppDataItemVisualizer(parent, m_param.plugin, m_param.templateId,
					  m_param.itemId, dir, name, m_param.type,
					  m_param.onLoaded, m_param.onLoadedArg, m_itemMap));
	if (vis.get() != NULL) {
		if (m_param.checkBoxMode == 1) {
			if (m_param.type == 0 || m_param.type == 11 || m_param.type == 13) {
				filelist::CheckBoxStateParam cbParam(paf::IDParam(), false, false, NULL);
				vis->SetCheckBoxState(-1, cbParam);
			} else {
				filelist::CheckBoxStateParam cbParam(paf::IDParam(), false, false, NULL);
				vis->SetCheckBoxState(0, cbParam);
				if (m_excludedList != NULL) {
					for (paf::vector<paf::string>::iterator it = m_excludedList->begin();
					     it != m_excludedList->end(); ++it) {
						if (sce_paf_strcmp(it->c_str(), name.c_str()) == 0) {
							vis->SetEnabled(false);
							vis->m_isExcluded = true;
						}
					}
				}
			}
		} else {
			filelist::CheckBoxStateParam cbParam(paf::IDParam(), false, false, NULL);
			vis->SetCheckBoxState(-1, cbParam);
		}

		paf::ui::Widget *listItem = vis->GetListItem();
		if (listItem != NULL) {
			paf::ui::Widget *itemBtn =
				listItem->FindChild(paf::IDParam(kHashItemButton), 0);
			paf::ui::Widget *infoBtn =
				listItem->FindChild(paf::IDParam(kHashInfoButton), 0);
			if (itemBtn != NULL && infoBtn != NULL) {
				itemBtn->SetFocusDirectionWidget(3, infoBtn);
				infoBtn->SetFocusDirectionWidget(2, itemBtn);
			}
		}

		if (m_param.onCreated != NULL) {
			m_param.onCreated(vis.get(), m_param.onCreatedArg);
		}
	}
	return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(vis.get());
}

paf::math::v4 AppDataItemVisualizerFactory::GetVisualSize()
{
	return m_param.size;
}

void AppDataItemVisualizerFactory::SetCheckBoxEnabled(int32_t enabled)
{
	m_param.checkBoxMode = enabled;
}

AppDataVisualizerParam::AppDataVisualizerParam(
	paf::Plugin *pluginIn, int32_t typeIn,
	Callback onCreatedIn, void *onCreatedArgIn,
	Callback onLoadedIn, void *onLoadedArgIn)
	: plugin(pluginIn),
	  templateId("filelist_template_psp2addcont_title_item"),
	  itemId("filelist_widget_appdata_item"),
	  size(s_defaultVisualSize),
	  checkBoxMode(0),
	  type(typeIn),
	  onCreated(onCreatedIn),
	  onLoaded(onLoadedIn),
	  onCreatedArg(onCreatedArgIn),
	  onLoadedArg(onLoadedArgIn)
{
	switch (typeIn) {
	case 3:
		templateId.m_idhash = kHashTemplateAddcont;
		break;
	case 1:
	case 2:
		if (g_mode == GAMEDATA_MODE_HOST_IMPORT || g_mode == GAMEDATA_MODE_BACKUP_RESTORE) {
			templateId.m_idhash = kHashTemplatePspSaveBk;
			if (typeIn == 2) {
				templateId.m_idhash = kHashTemplateDefault;
				type = 1;
			}
		} else {
			templateId.m_idhash = kHashTemplateDefault;
		}
		break;
	case 5:
	case 9:
		if (g_mode == GAMEDATA_MODE_HOST_IMPORT || g_mode == GAMEDATA_MODE_BACKUP_RESTORE) {
			templateId.m_idhash = kHashTemplateAppBk;
		} else {
			templateId.m_idhash = kHashTemplateApp;
		}
		break;
	case 0:
	case 11:
	case 12:
	case 13:
		templateId.m_idhash = kHashTemplatePlus;
		break;
	case 6:
	case 7:
	case 8:
		if (g_mode == GAMEDATA_MODE_HOST_IMPORT || g_mode == GAMEDATA_MODE_BACKUP_RESTORE) {
			templateId.m_idhash = kHashTemplatePspGameBk;
		} else {
			templateId.m_idhash = kHashTemplateDefault;
		}
		break;
	default:
		templateId.m_idhash = kHashTemplateDefault;
		break;
	}
}
