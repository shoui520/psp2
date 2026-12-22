/*
 * Debug settings — info views & auxiliary helpers:
 *   DebugAdClock (0x8104230c..0x81042764),
 *   DebugHardwareInfo (0x81042764..0x8104387c),
 *   DebugNatTraversalInfo (0x8104387c..0x81044b30),
 *   TOOL DevKit activation MTP downloader (0x8104d254..0x8104e48c).
 */
#include "debug_settings_plugin.h"
#include <initialsetup_plugin/initialsetup_plugin.h>
#include "../datetime_settings_plugin/datetime_settings_plugin.h"

extern void showSystemError(SceInt32 err, SceInt32 mode);
#include <std/string.h>
#include <std/stdlib.h>
#include <std/stdio.h>
#include <std/string>
#include <common/string_util.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>
#include <widget/core/handler.h>
#include <rtc/rtc.h>
#include <vshbridge.h>
#if FW_TYPE_TOOL
#include <buffer/buffer.h>
#include <file/localfile.h>
#include <kernel/iofilemgr.h>
#include <vsh/app/common/src/mtp_client/mtp_client_lib.h>
#include <bXCe/bxce_internal.h>
#endif

extern "C" {
int sceRtcGetCurrentDebugNetworkTick(SceRtcTick *tick);
int sceRtcConvertUtcToLocalTime(const SceRtcTick *utc, SceRtcTick *localTime);
int sceRtcConvertLocalTimeToUtc(const SceRtcTick *localTime, SceRtcTick *utc);
int sceRtcSetTick(SceDateTime *time, const SceRtcTick *tick);
int sceRtcGetTick(const SceDateTime *time, SceRtcTick *tick);
int vshRtcSetCurrentDebugNetworkTick(const SceRtcTick *tick);
#if FW_TYPE_TOOL
int vshRtcSetCurrentNetworkTick(const SceRtcTick *tick);
int SceMtpClient_BD00B140(MtpClient *self, int parentOhfi, const char *name, int nameSize,
			  int *outHandle);
int SceMtpClient_38855715(MtpClient *self, int handle);
int SceMtpClient_E59BD57C(MtpClient *self, int ohfi, SceUInt64 offset, SceUInt64 size,
			  int *outHandle);
int SceMtpClient_FD780F8B(MtpClient *self, int handle);
#endif
int sceTouchGetDeviceInfo(SceUInt32 port, SceUInt16 *info);
int sceMotionDevGetDeviceInfo(SceUInt16 *info);
int sceNetSocket(const char *name, int domain, int type, int protocol);
int sceNetSocketClose(int s);
int sceNetInetNtop(int af, const void *src, char *dst, SceSize size);
int SceNetInternal_93F2FF08(int s, int flag);
int SceNetCtl_F30365D6(void *info);
}

#define DEBUG_ERROR_VALIDATION_FAILED   ((SceInt32)0x8010084C)
#define DEBUG_MSG_AM                    0xB43853C8u
#define DEBUG_MSG_PM                    0x2701888Fu
#define DEBUG_TEMPLATE_SYSTEM_INFO      0x9CE06BF8u
#define DEBUG_TEMPLATE_NAT_INFO         0x87705479u
#define DEBUG_ID_INFO_LABEL             0xA48CC657u
#define DEBUG_ID_INFO_VALUE             0xDDCC2D42u

/* Hardware info text widget ID hashes */
#define DEBUG_ID_TOUCH_FRONT_VER0       0x74730949u
#define DEBUG_ID_TOUCH_FRONT_VER1       0x3D99809Du
#define DEBUG_ID_TOUCH_FRONT_VER2       0x10F0C5C0u
#define DEBUG_ID_TOUCH_BACK_VER0        0x74E201CFu
#define DEBUG_ID_TOUCH_BACK_VER1        0x56440706u
#define DEBUG_ID_TOUCH_BACK_VER2        0x71924346u
#define DEBUG_ID_MOTION_VER0            0x88BE76F7u
#define DEBUG_ID_MOTION_VER1            0x24B55ABEu
#define DEBUG_ID_MOTION_LOADER_REV      0xF8443B52u

/* =========================================================================
 * DebugAdClock (0x8104230c..0x81042764)
 * ========================================================================= */

static DateTimeSettingView *s_adClockView = NULL;

static SceInt32 getDebugNetworkTick(SceRtcTick *outTick)
{
	SceRtcTick tick;
	tick.tick = 0;
	SceInt32 ret = sceRtcGetCurrentDebugNetworkTick(&tick);
	if (ret == 0) {
		if (outTick != NULL)
			outTick->tick = tick.tick;
		return 0;
	}
	return ret;
}

bool debugAdClockIsEnabled(void)
{
	return getDebugNetworkTick(NULL) != 0;
}

SceInt32 debugAdClockReset(void)
{
	return vshRtcSetCurrentDebugNetworkTick(NULL);
}

#if FW_TYPE_TOOL
SceInt32 debugAdClockResetNetwork(void)
{
	return vshRtcSetCurrentNetworkTick(NULL);
}
#endif

void debugAdClockCreateWidget(paf::ui::Widget *parent)
{
	SceDateTime dt;
	sce_paf_memset(&dt, 0, sizeof(dt));
	dt.month = 1;
	dt.day = 1;

	DateTimeSettingsModel *model = DateTimeSettingsModel::Instance();
	SceInt32 err = model->LoadFromRegistry();
	if (err != 0) {
		showSystemError(err, 1);
		return;
	}

	SceRtcTick utc;
	utc.tick = 0;
	SceInt32 tickErr = getDebugNetworkTick(&utc);
	if (tickErr >= 0) {
		SceRtcTick localTick;
		localTick.tick = 0;
		if (sceRtcConvertUtcToLocalTime(&utc, &localTick) == 0) {
			SceDateTime localDt;
			sce_paf_memset(&localDt, 0, sizeof(localDt));
			if (sceRtcSetTick(&localDt, &localTick) == 0)
				dt = localDt;
		}
	} else {
		model->GetCurrentDateTime(&dt);
	}

	paf::ui::Plane *plane = new paf::ui::Plane(parent, NULL);
	paf::math::v4 size(960.0f, 352.0f, 0.0f, 0.0f);
	plane->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL, NULL);
	paf::math::v4 color(0.0f, 0.0f, 0.0f, 0.0f);
	plane->SetColor(color, NULL, 0x10001, 0, 0.0f, NULL, NULL);

	paf::Plugin *plugin = paf::Plugin::Find("debug_settings_plugin");
	DateTimeSettingParam param;
	param.dateTime = dt;
	param.mode = 0;
	param.dateFormat = model->GetDateFormat();
	param.timeFormat = model->GetTimeFormat();
	param.minYear = model->GetMinYear();
	param.maxYear = model->GetMaxYear();
	param.amText = plugin->GetString(paf::IDParam(DEBUG_MSG_AM));
	param.pmText = plugin->GetString(paf::IDParam(DEBUG_MSG_PM));
	param.plugin = plugin;
	param.parentPlane = plane;

	if (s_adClockView == NULL)
		s_adClockView = new DateTimeSettingView();
	s_adClockView->Build(param);
}

SceInt32 debugAdClockOnButton(bool isCancel)
{
	if (s_adClockView->IsBusy())
		return DEBUG_ERROR_VALIDATION_FAILED;

	SceInt32 err = 0;
	if (!isCancel) {
		SceDateTime dt;
		sce_paf_memset(&dt, 0, sizeof(dt));
		dt.month = 1;
		dt.day = 1;
		s_adClockView->GetSelectedDateTime(&dt);
		SceRtcTick localTick;
		SceRtcTick utcTick;
		localTick.tick = 0;
		utcTick.tick = 0;
		err = sceRtcGetTick(&dt, &localTick);
		if (err == 0)
			err = sceRtcConvertLocalTimeToUtc(&localTick, &utcTick);
		if (err == 0)
			err = vshRtcSetCurrentDebugNetworkTick(&utcTick);
	}
	if (s_adClockView != NULL) {
		s_adClockView->Cancel();
		s_adClockView = NULL;
	}
	return err;
}

/* =========================================================================
 * DebugHardwareInfo (0x81042764..0x8104387c)
 * ========================================================================= */

static inline __attribute__((always_inline)) void setHexTextWidget(paf::ui::Widget *root, SceUInt32 idHash, SceUInt16 value)
{
	paf::ui::Text *text = NULL;
	if (root->FindChild(paf::IDParam(idHash), 0) != NULL) {
		paf::ui::Widget *w = root->FindChild(paf::IDParam(idHash), 0);
		if (w->IsInherit(paf::ui::Text::TypeName()))
			text = static_cast<paf::ui::Text *>(root->FindChild(paf::IDParam(idHash), 0));
	}
	if (text != NULL) {
		char buf[8];
		sce_paf_snprintf(buf, 5, "%04X", value);
		paf::wstring wstr;
		paf::common::Utf8ToUtf16(buf, &wstr);
		text->SetString(wstr);
	}
}

void debugCreateSystemHardwareInfoWidget(paf::ui::Widget *parent)
{
	paf::Plugin *plugin = paf::Plugin::Find("debug_settings_plugin");
	paf::Plugin::TemplateOpenParam openParam;
	plugin->TemplateOpen(parent, paf::IDParam(DEBUG_TEMPLATE_SYSTEM_INFO), openParam);

	SceUInt16 *touchInfo = static_cast<SceUInt16 *>(sce_paf_malloc(0x0C));
	if (touchInfo != NULL) {
		sce_paf_memset(touchInfo, 0, 0x0C);
		if (sceTouchGetDeviceInfo(0, touchInfo) == 0) {
			setHexTextWidget(parent, DEBUG_ID_TOUCH_FRONT_VER0, touchInfo[0]);
			setHexTextWidget(parent, DEBUG_ID_TOUCH_FRONT_VER1, touchInfo[1]);
			setHexTextWidget(parent, DEBUG_ID_TOUCH_FRONT_VER2, touchInfo[2]);
		}
		sce_paf_memset(touchInfo, 0, 0x0C);
		if (sceTouchGetDeviceInfo(1, touchInfo) == 0) {
			setHexTextWidget(parent, DEBUG_ID_TOUCH_BACK_VER0, touchInfo[0]);
			setHexTextWidget(parent, DEBUG_ID_TOUCH_BACK_VER1, touchInfo[1]);
			setHexTextWidget(parent, DEBUG_ID_TOUCH_BACK_VER2, touchInfo[2]);
		}
		sce_paf_free(touchInfo);
	}

	SceUInt16 *motionInfo = static_cast<SceUInt16 *>(sce_paf_malloc(0x10));
	if (motionInfo != NULL) {
		sce_paf_memset(motionInfo, 0, 0x10);
		if (sceMotionDevGetDeviceInfo(motionInfo) == 0) {
			setHexTextWidget(parent, DEBUG_ID_MOTION_VER0, motionInfo[0]);
			setHexTextWidget(parent, DEBUG_ID_MOTION_VER1, motionInfo[1]);
			setHexTextWidget(parent, DEBUG_ID_MOTION_LOADER_REV, motionInfo[4]);
		}
		sce_paf_free(motionInfo);
	}
}

/* =========================================================================
 * DebugNatTraversalInfo (0x8104387c..0x81044b30)
 * ========================================================================= */

struct NatTraversalInfo {
	SceUInt32 size;
	SceInt32 stunStatus;
	SceInt32 stunError;
	SceInt32 stunState;
	SceInt32 natType;
	SceUInt32 mappedAddr;
	SceInt32 mappingPolicy;
	SceInt32 portPreservation;
	SceInt32 delta;
	SceInt32 natFlags;
};

static inline __attribute__((always_inline)) paf::ui::Text *findInfoRowText(paf::ui::Widget *listRoot, SceInt32 rowIdx, SceUInt32 childHash)
{
	paf::ui::Widget *row = listRoot->GetChild(rowIdx);
	if (row == NULL || !row->IsInherit(paf::ui::Widget::TypeName()))
		return NULL;
	if (row->FindChild(paf::IDParam(childHash), 0) != NULL) {
		paf::ui::Widget *w = row->FindChild(paf::IDParam(childHash), 0);
		if (w->IsInherit(paf::ui::Text::TypeName()))
			return static_cast<paf::ui::Text *>(row->FindChild(paf::IDParam(childHash), 0));
	}
	return NULL;
}

static void updateNatTraversalInfoValues(paf::ui::Widget *parent)
{
	paf::ui::Widget *listRoot = parent->GetChild(0);
	if (listRoot == NULL || !listRoot->IsInherit(paf::ui::Widget::TypeName()))
		return;

	NatTraversalInfo *info = static_cast<NatTraversalInfo *>(sce_paf_malloc(sizeof(NatTraversalInfo)));
	if (info == NULL)
		return;

	sce_paf_memset(info, 0, sizeof(NatTraversalInfo));
	info->size = sizeof(NatTraversalInfo);
	if (SceNetCtl_F30365D6(info) == 0) {
		paf::wstring val;

		/* Row 0: STUN status */
		paf::ui::Text *row0 = findInfoRowText(listRoot, 0, DEBUG_ID_INFO_VALUE);
		if (row0 != NULL) {
			if (info->stunStatus == 0)
				val = L"Checking...";
			else if (info->stunStatus == 1)
				val = L"Failed";
			else if (info->stunStatus == 2)
				val = L"Succeeded";
			row0->SetString(val);
		}
		val.clear();

		/* Row 1: NAT type */
		paf::ui::Text *row1 = findInfoRowText(listRoot, 1, DEBUG_ID_INFO_VALUE);
		if (row1 != NULL) {
			if (info->natType == 3)
				val = L"Type1";
			else if (info->natType == 4)
				val = L"Type2";
			else if (info->natType == 5)
				val = L"Type3";
			else
				val = L"-";
			row1->SetString(val);
		}

		/* Row 2: Mapped address */
		paf::ui::Text *row2 = findInfoRowText(listRoot, 2, DEBUG_ID_INFO_VALUE);
		if (row2 != NULL) {
			if (info->stunStatus == 2) {
				char ipBuf[16];
				sceNetInetNtop(2, &info->mappedAddr, ipBuf, sizeof(ipBuf));
				paf::wstring wstr;
				paf::common::Utf8ToUtf16(ipBuf, &wstr);
				row2->SetString(wstr);
			} else {
				row2->SetString(paf::wstring(L"-"));
			}
		}

		/* Row 3: Mapping policy */
		val.clear();
		paf::ui::Text *row3 = findInfoRowText(listRoot, 3, DEBUG_ID_INFO_VALUE);
		if (row3 != NULL) {
			if (info->stunStatus == 2) {
				if (info->mappingPolicy == 0)
					val = L"Endpoint Independent";
				else if (info->mappingPolicy == 1)
					val = L"Address Dependent";
				else if (info->mappingPolicy == 2)
					val = L"Address and Port Dependent";
				row3->SetString(val);
			} else {
				row3->SetString(paf::wstring(L"-"));
			}
		}

		/* Row 4: Port preservation */
		val.clear();
		paf::ui::Text *row4 = findInfoRowText(listRoot, 4, DEBUG_ID_INFO_VALUE);
		if (row4 != NULL) {
			if (info->stunStatus == 2) {
				if (info->portPreservation == 0)
					val = L"False";
				else if (info->portPreservation == 1)
					val = L"True";
				row4->SetString(val);
			} else {
				row4->SetString(paf::wstring(L"-"));
			}
		}

		/* Row 5: Delta */
		paf::ui::Text *row5 = findInfoRowText(listRoot, 5, DEBUG_ID_INFO_VALUE);
		if (row5 != NULL) {
			if (info->stunStatus == 2) {
				char deltaBuf[0x20];
				sce_paf_snprintf(deltaBuf, sizeof(deltaBuf), "%d", info->delta);
				paf::wstring wstr;
				paf::common::Utf8ToUtf16(deltaBuf, &wstr);
				row5->SetString(wstr);
			} else {
				row5->SetString(paf::wstring(L"-"));
			}
		}
	}
	sce_paf_free(info);
}

static void initNatTraversalInfoLabels(paf::ui::Widget *parent, paf::Plugin *plugin)
{
	static const char *kLabelKeys[6] = {
		"msg_stun_status",
		"msg_nat_type",
		"msg_mapped_address",
		"msg_mapping_policy",
		"msg_port_preservation",
		"msg_delta"
	};

	paf::ui::Widget *listRoot = parent->GetChild(0);
	if (listRoot == NULL || !listRoot->IsInherit(paf::ui::Widget::TypeName()))
		return;

	for (SceInt32 i = 0; i < 6; ++i) {
		paf::ui::Text *label = findInfoRowText(listRoot, i, DEBUG_ID_INFO_LABEL);
		if (label != NULL) {
			const wchar_t *str = plugin->GetString(paf::IDParam(paf::string(kLabelKeys[i])));
			label->SetString(paf::wstring(str));
		}
	}
}

static void onNatTraversalTimer(SceInt32 eventId, paf::ui::Handler *handler,
				paf::ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)ev;
	(void)userData;
	if (handler != NULL &&
	    static_cast<paf::ui::Widget *>(handler)->IsInherit(paf::ui::Widget::TypeName()))
		updateNatTraversalInfoValues(static_cast<paf::ui::Widget *>(handler));
}

void debugCreateNatTraversalInfoWidget(paf::ui::Widget *parent)
{
	paf::Plugin *plugin = paf::Plugin::Find("debug_settings_plugin");
	paf::Plugin::TemplateOpenParam openParam;
	plugin->TemplateOpen(parent, paf::IDParam(DEBUG_TEMPLATE_NAT_INFO), openParam);

	int sock = sceNetSocket("SceSettingNatTraversal", 2, 2, 0);
	if (sock >= 0) {
		SceNetInternal_93F2FF08(sock, 128);
		sceNetSocketClose(sock);
	}
	initNatTraversalInfoLabels(parent, plugin);
	updateNatTraversalInfoValues(parent);
	parent->SetTimerListener(0x2000000, 1000.0f,
				 new paf::ui::EventCBListener(onNatTraversalTimer, NULL));
}

/* =========================================================================
 * TOOL DevKit Activation MTP Downloader (0x8104d254..0x8104e48c)
 * ========================================================================= */

#if FW_TYPE_TOOL
static MtpClient *s_actMtpClient = NULL;
static SceInt32 s_actMtpCancelFlag = 0;

static SceInt32 actMtpConnect(void)
{
	s_actMtpClient = new MtpClient();
	if (s_actMtpClient == NULL)
		return -1;
	return s_actMtpClient->Bgdl_81137CF0();
}

static SceInt32 actMtpDisconnect(void)
{
	SceInt32 ret = s_actMtpClient->Bgdl_81137ADE();
	if (s_actMtpClient != NULL) {
		delete s_actMtpClient;
		s_actMtpClient = NULL;
	}
	return ret;
}

static SceInt32 actMtpHttpGetToFile(const char *url, const char *dstPath)
{
	int handle = 0;
	SceInt32 ret = s_actMtpClient->BeginHttpGetDataWithUrl(url, sce_paf_strlen(url) + 1, 0, &handle);
	if (ret < 0)
		return ret;

	SceInt32 err = 0;
	s_actMtpCancelFlag = 0;
	paf::common::SharedPtr<paf::File> file = paf::LocalFile::Open(dstPath, 0x203, 0707, &err);
	if (err >= 0) {
		void *buf = sce_paf_malloc(0x4000);
		if (buf != NULL) {
			SceSize recvSize = 0;
			SceUInt64 remain = 0;
			do {
				err = s_actMtpClient->RecvData(handle, buf, 0x4000, &recvSize, &remain);
				if (err < 0)
					break;
				file->Write(buf, recvSize);
			} while (remain != 0);
			file->Close();
			sce_paf_free(buf);
		} else {
			file->Close();
		}
	} else {
		file->Close();
	}

	ret = s_actMtpClient->EndHttpGetDataWithUrl(handle);
	s_actMtpCancelFlag = 0;
	return (err < 0) ? err : ret;
}

SceInt32 debugDownloadActivationByUrl(char *outPath, SceSize outSize)
{
	static const char kDstPath[] = "ur0:/temp/activation/vita_activation.afv";
	if (outSize < sce_paf_strlen(kDstPath) + 1)
		return (SceInt32)0x80010016;

	SceInt32 ret = actMtpConnect();
	if (ret < 0)
		return ret;

	ret = sceIoMkdir("ur0:/temp/", 6);
	if (ret >= 0 || ret == (SceInt32)0x80010011) {
		ret = sceIoMkdir("ur0:/temp/activation/", 6);
		if (ret >= 0 || ret == (SceInt32)0x80010011) {
			ret = actMtpHttpGetToFile("file:///package/activate/vita_activation.afv", kDstPath);
			if (ret >= 0) {
				SceSize len = sce_paf_strlen(kDstPath);
				sce_paf_memcpy(outPath, kDstPath, len);
				outPath[len] = '\0';
			}
		}
	}
	actMtpDisconnect();
	return ret;
}

struct ActMtpObjectEntry {
	SceUInt32 ohfiParent;
	SceUInt32 index;
	SceUInt32 ohfi;
	SceInt64 size;
	const char *title;
	const char *dirPath;
	SceInt32 itemType;
	SceInt32 attribute;
};

struct ActMtpObjectInfo {
	SceUInt32 ohfiParent;
	SceUInt32 ohfi;
	SceInt32 sizeLow;
	SceInt32 itemType;
	char title[0x100];
	char dirPath[0x100];
};

typedef void (*ActMtpObjectCallback)(const ActMtpObjectEntry *entry, void *userData);

static void onActMtpObjectParsed(const ActMtpObjectEntry *entry, void *userData)
{
	ActMtpObjectInfo *info = static_cast<ActMtpObjectInfo *>(userData);
	info->ohfiParent = entry->ohfiParent;
	info->ohfi = entry->ohfi;
	info->sizeLow = static_cast<SceInt32>(entry->size);
	info->itemType = entry->itemType;
	sce_paf_strncpy(info->dirPath, entry->dirPath, sizeof(info->dirPath));
	sce_paf_strncpy(info->title, entry->title, sizeof(info->title));
}

struct ActMtpElemName {
	const char *name;
	SceSize len;
};

class ActMtpObjectStatusHandler : public bXCe::Sax::DocumentHandler {
public:
	ActMtpObjectStatusHandler(ActMtpObjectCallback cb, void *userData)
		: m_ohfiParent(0), m_index(0), m_ohfi(0), m_size(0),
		  m_callback(cb), m_userData(userData)
	{
	}

	virtual ~ActMtpObjectStatusHandler() {}

	virtual int startElement(void *, const char *name, int length,
				 const bXCe::AttributeList *attrList)
	{
		if (sce_paf_strncmp("dir", name, length) == 0) {
			resetFields();
		} else if (sce_paf_strncmp("container", name, length) == 0 ||
			   sce_paf_strncmp("folder", name, length) == 0) {
			resetFields();
			int count = attrList->getLength();
			for (int i = 0; i < count; i++) {
				const bXCe::Attr *attr = reinterpret_cast<const bXCe::Attr *>(attrList->getAttribute(i));
				if (attr != NULL) {
					const char *aname = attr->getName();
					SceSize alen = attr->getNameLength() + 1;
					if (!parseCommonAttr(aname, alen, attr))
						sce_paf_strncmp(aname, "type", alen);
				}
			}
		} else if (sce_paf_strncmp("game", name, length) == 0) {
			resetFields();
			parseGameAttrs(attrList);
		}
		m_text.assign(NULL, 0);
		return 0;
	}

	virtual int characters(void *, const char *ch, int length)
	{
		m_text.append(ch, length);
		return 0;
	}

	virtual int endElement(void *, const char *name, int length)
	{
		SceSize cmpLen = static_cast<SceSize>(length + 1);
		if (sce_paf_strncmp("Parent", name, cmpLen) == 0 ||
		    sce_paf_strncmp("index", name, cmpLen) == 0 ||
		    sce_paf_strncmp("ObjectHandlerForInitiator", name, cmpLen) == 0 ||
		    sce_paf_strncmp("title", name, cmpLen) == 0 ||
		    sce_paf_strncmp("dir_path", name, cmpLen) == 0 ||
		    sce_paf_strncmp("size", name, cmpLen) == 0)
			return 0;
		if (sce_paf_strncmp("dirFilePath", name, cmpLen) == 0 ||
		    sce_paf_strncmp("dirPath", name, cmpLen) == 0) {
			m_dirPath = m_text;
			return 0;
		}
		if (sce_paf_strncmp("numOfItems", name, cmpLen) == 0 ||
		    sce_paf_strncmp("objectMetadata", name, cmpLen) == 0 ||
		    sce_paf_strncmp("drm", name, cmpLen) == 0 ||
		    sce_paf_strncmp("file", name, cmpLen) == 0 ||
		    sce_paf_strncmp("thumbnail", name, cmpLen) == 0)
			return 0;

		static const ActMtpElemName kElemNames[7] = {
			{ "dir", 3 },
			{ "container", 9 },
			{ "folder", 6 },
			{ "photo", 5 },
			{ "music", 5 },
			{ "video", 5 },
			{ "game", 4 },
		};
		for (int i = 0; i < 7; i++) {
			if (sce_paf_strncmp(kElemNames[i].name, name, kElemNames[i].len) == 0) {
				m_kind.assign(kElemNames[i].name, sce_paf_strlen(kElemNames[i].name));
				notifyEntry();
				break;
			}
		}
		return 0;
	}

private:
	void resetFields()
	{
		m_ohfiParent = 0;
		m_index = 0;
		m_ohfi = 0;
		m_title.assign(NULL, 0);
		m_dirPath.assign(NULL, 0);
		m_kind.assign(NULL, 0);
	}

	static SceUInt32 parseDecimalAttr(const bXCe::Attr *attr)
	{
		const char *val = attr->getValue();
		if (attr->getValueLength() != 0 && val[0] >= '0' && val[0] <= '9')
			return static_cast<SceUInt32>(sce_paf_atoi(val));
		return 0;
	}

	bool parseCommonAttr(const char *name, SceSize len, const bXCe::Attr *attr)
	{
		if (sce_paf_strncmp(name, "ohfiParent", len) == 0 ||
		    sce_paf_strncmp(name, "objectHandleForInitiatorParent", len) == 0) {
			m_ohfiParent = parseDecimalAttr(attr);
			return true;
		}
		if (sce_paf_strncmp(name, "ohfi", len) == 0 ||
		    sce_paf_strncmp(name, "objectHandleForInitiator", len) == 0) {
			m_ohfi = parseDecimalAttr(attr);
			return true;
		}
		if (sce_paf_strncmp(name, "containerType", len) == 0 ||
		    sce_paf_strncmp(name, "subtitle", len) == 0 ||
		    sce_paf_strncmp(name, "origin", len) == 0 ||
		    sce_paf_strncmp(name, "createdDate", len) == 0)
			return true;
		if (sce_paf_strncmp(name, "title", len) == 0) {
			m_title.append(attr->getValue(), attr->getValueLength());
			return true;
		}
		if (sce_paf_strncmp(name, "size", len) == 0) {
			m_size = sce_paf_atoll(attr->getValue());
			return true;
		}
		if (sce_paf_strncmp(name, "index", len) == 0) {
			m_index = static_cast<SceUInt32>(sce_paf_atoi(attr->getValue()));
			return true;
		}
		return false;
	}

	void parseGameAttrs(const bXCe::AttributeList *attrList)
	{
		int count = attrList->getLength();
		for (int i = 0; i < count; i++) {
			const bXCe::Attr *attr = reinterpret_cast<const bXCe::Attr *>(attrList->getAttribute(i));
			if (attr == NULL)
				continue;
			const char *aname = attr->getName();
			SceSize alen = attr->getNameLength() + 1;
			if (!parseCommonAttr(aname, alen, attr) &&
			    sce_paf_strncmp(aname, "gameType", alen) != 0 &&
			    sce_paf_strncmp(aname, "version", alen) != 0 &&
			    sce_paf_strncmp(aname, "production", alen) != 0 &&
			    sce_paf_strncmp(aname, "objectHandleForInitiatorLicense", alen) != 0 &&
			    sce_paf_strncmp(aname, "name", alen) == 0) {
				m_dirPath.append(attr->getValue(), attr->getValueLength());
			}
		}
	}

	void notifyEntry()
	{
		if (m_callback == NULL)
			return;
		ActMtpObjectEntry entry;
		entry.ohfiParent = m_ohfiParent;
		entry.index = m_index;
		entry.ohfi = m_ohfi;
		entry.size = m_size;
		entry.title = m_title.c_str();
		entry.dirPath = m_dirPath.c_str();
		const char *k = m_kind.c_str();
		if (sce_paf_strcmp(k, "dir") == 0 ||
		    sce_paf_strcmp(k, "container") == 0 ||
		    sce_paf_strcmp(k, "folder") == 0)
			entry.itemType = 1;
		else if (sce_paf_strcmp(k, "photo") == 0)
			entry.itemType = 2;
		else if (sce_paf_strcmp(k, "music") == 0)
			entry.itemType = 3;
		else if (sce_paf_strcmp(k, "video") == 0)
			entry.itemType = 4;
		else if (sce_paf_strcmp(k, "comic") == 0)
			entry.itemType = 5;
		else if (sce_paf_strcmp(k, "game") == 0)
			entry.itemType = 6;
		else
			entry.itemType = 0;
		entry.attribute = 0;
		m_callback(&entry, m_userData);
	}

	paf::string m_text;
	SceUInt32 m_ohfiParent;
	SceUInt32 m_index;
	SceUInt32 m_ohfi;
	paf::string m_title;
	paf::string m_dirPath;
	paf::string m_kind;
	SceInt64 m_size;
	ActMtpObjectCallback m_callback;
	void *m_userData;
};

class ActMtpObjectStatusParser {
public:
	ActMtpObjectStatusParser() : m_parser(NULL), m_handler(NULL) {}

	~ActMtpObjectStatusParser()
	{
		if (m_handler != NULL)
			delete m_handler;
		if (m_parser != NULL) {
			m_parser->terminate();
			delete m_parser;
		}
	}

	SceInt32 Initialize(ActMtpObjectCallback cb, void *userData)
	{
		bXCe::Sax::Parser *parser = new bXCe::Sax::Parser();
		if (parser == NULL)
			return -1;
		SceInt32 ret = parser->initialize(NULL);
		if (ret < 0) {
			delete parser;
			return ret;
		}
		parser->setResolveEntity(true);
		parser->setSkipIgnorableWhiteSpace(true);
		ActMtpObjectStatusHandler *handler = new ActMtpObjectStatusHandler(cb, userData);
		if (handler == NULL) {
			delete parser;
			return -1;
		}
		parser->setDocumentHandler(handler);
		m_parser = parser;
		m_handler = handler;
		return 0;
	}

	SceInt32 Terminate()
	{
		SceInt32 ret = 0;
		if (m_handler != NULL) {
			delete m_handler;
			m_handler = NULL;
		}
		if (m_parser != NULL) {
			ret = m_parser->terminate();
			delete m_parser;
			m_parser = NULL;
		}
		return ret;
	}

	SceInt32 Parse(const char *data, int length, bool isFinal)
	{
		if (isFinal && length != 0 && data[length - 1] == '\0')
			length--;
		return m_parser->parse(data, length, isFinal);
	}

private:
	bXCe::Sax::Parser *m_parser;
	bXCe::Sax::DocumentHandler *m_handler;
};

static SceInt32 actMtpRecvAndParseXml(int handle, ActMtpObjectCallback cb,
				      void *userData, int sendStatus)
{
	ActMtpObjectStatusParser parser;
	SceInt32 ret = parser.Initialize(cb, userData);
	if (ret < 0) {
		s_actMtpClient->Bgdl_81138068(handle, 0x2002);
		return ret;
	}

	void *buf = sce_paf_malloc(0x4000);
	if (buf == NULL) {
		s_actMtpClient->Bgdl_81138068(handle, 0x2002);
		return -1;
	}

	int statusCode = 0x2001;
	bool parseFailed = false;
	for (;;) {
		SceSize recvSize = 0;
		SceUInt64 remain = 0;
		ret = s_actMtpClient->RecvData(handle, buf, 0x4000, &recvSize, &remain);
		if (ret < 0)
			break;
		ret = parser.Parse(static_cast<const char *>(buf),
				   static_cast<int>(recvSize), remain == 0);
		if (ret < 0) {
			statusCode = 0xA004;
			parseFailed = true;
			break;
		}
		if (remain == 0)
			break;
	}

	if (parseFailed || sendStatus != 0)
		s_actMtpClient->Bgdl_81138068(handle, statusCode);
	sce_paf_free(buf);
	parser.Terminate();
	return ret;
}

static SceInt32 actMtpGetObjectOhfi(int parentOhfi, const char *name, int nameSize, int *outOhfi)
{
	int handle = 0;
	ActMtpObjectInfo info;
	sce_paf_memset(&info, 0, sizeof(info));

	SceInt32 ret = SceMtpClient_BD00B140(s_actMtpClient, parentOhfi, name, nameSize, &handle);
	if (ret < 0)
		return ret;

	SceInt32 parseRet = actMtpRecvAndParseXml(handle, onActMtpObjectParsed, &info, 1);
	if (parseRet == 0 && outOhfi != NULL)
		*outOhfi = static_cast<int>(info.ohfi);
	return SceMtpClient_38855715(s_actMtpClient, handle);
}

SceInt32 debugDownloadActivationByMtp(char *outPath, SceSize outSize)
{
	static const char kDstPath[] = "ur0:/temp/activation/vita_activation.afv";
	static const char kSrcName[] = "activate/vita_activation.pkg";
	int ohfi = 0;

	if (outSize < sce_paf_strlen(kDstPath) + 1)
		return (SceInt32)0x80010016;

	SceInt32 ret = actMtpConnect();
	if (ret < 0)
		return ret;

	ret = actMtpGetObjectOhfi(5, kSrcName, static_cast<int>(sce_paf_strlen(kSrcName) + 1), &ohfi);
	if (ret >= 0) {
		ret = sceIoMkdir("ur0:/temp/", 6);
		if (ret >= 0 || ret == (SceInt32)0x80010011) {
			ret = sceIoMkdir("ur0:/temp/activation/", 6);
			if (ret >= 0 || ret == (SceInt32)0x80010011) {
				paf::common::SharedPtr<paf::MallocBuffer> buf = paf::MallocBuffer::Allocate(0x8000);
				if (buf.get() != NULL) {
					int handle = 0;
					ret = SceMtpClient_E59BD57C(s_actMtpClient, ohfi, 0,
								    static_cast<SceUInt64>(-1), &handle);
					if (ret >= 0) {
						sce_paf_FILE *fp = sce_paf_fopen(kDstPath, "wb");
						if (fp != NULL) {
							for (;;) {
								SceSize recvSize = 0;
								SceUInt64 remain = 0;
								ret = s_actMtpClient->RecvData(
									handle, buf->GetAddr(), 0x8000,
									&recvSize, &remain);
								if (ret < 0)
									break;
								if (sce_paf_fwrite(buf->GetAddr(), 1, recvSize, fp) != recvSize) {
									ret = (SceInt32)0x80010005;
									break;
								}
								if (remain == 0)
									break;
							}
							sce_paf_fclose(fp);
						} else {
							ret = (SceInt32)0x80010005;
						}
						SceMtpClient_FD780F8B(s_actMtpClient, handle);
					}
				} else {
					ret = -1;
				}
				if (ret >= 0) {
					SceSize len = sce_paf_strlen(kDstPath);
					sce_paf_memcpy(outPath, kDstPath, len);
					outPath[len] = '\0';
				}
			}
		}
	}
	actMtpDisconnect();
	return ret;
}
#endif
