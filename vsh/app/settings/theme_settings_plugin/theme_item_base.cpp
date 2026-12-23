/*
 * ThemeItemInterface, ThemeItemBase, ApplyThemeJob, ThemeWallpaperState,
 * PhotoWallpaperJob, RestoreStartScreenJob, ApplyCurrentThemeJob
 * (0x8111353c..0x81113de0, 0x8111402c..0x81115b60, 0x811171ac..0x81117228).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/stdio.h>
#include <appmgr.h>
#include <kernel/appmgr.h>
#include <kernel/iofilemgr.h>
#include <kernel/regmgr.h>
#include <rtc/rtc.h>
#include <file/localfile.h>
#include <dir/dir.h>
#include <image/image.h>
#include <vsh/app/settings/datetime_settings_plugin/datetime_settings_plugin.h>
#include <vsh/app/settings/common/theme_util.h>
#include "theme_settings_plugin.h"

using namespace paf;

extern void showSystemError(int32_t err, int32_t flag);
extern void formatByteSize(paf::wstring *out, SceUInt64 bytes);

extern "C" {
int32_t sceAppMgrUmount(const char *mountPoint);
}

/* --------------------------------------------------------------------------
 * ThemeItemInterface (0x811171ac..0x81117228)
 * -------------------------------------------------------------------------- */
ThemeItemInterface::ThemeItemInterface(Plugin *plugin)
	: m_plugin(plugin)
{
}

ThemeItemInterface::~ThemeItemInterface()
{
}

intrusive_ptr<graph::Surface> ThemeItemInterface::GetIconSurface()
{
	return intrusive_ptr<graph::Surface>();
}

string ThemeItemInterface::GetId()
{
	return string("");
}

wstring ThemeItemInterface::GetTitle()
{
	return wstring(L"");
}

string ThemeItemInterface::GetPackageImagePath()
{
	return string("");
}

/* --------------------------------------------------------------------------
 * ApplyThemeJob (0x81113d34..0x81113ddf)
 * -------------------------------------------------------------------------- */
namespace {

class ApplyThemeJob : public job::JobItem {
public:
	ApplyThemeJob(ThemeItemBase *item)
		: job::JobItem("SceCustomSettingsApplyThemeJob", NULL),
		  m_item(item)
	{
	}

	virtual ~ApplyThemeJob() {}

	virtual int Run()
	{
		ThemeShellUtilLock *lock = ThemeShellUtilLock::Instance();
		lock->PowerLock();
		int ret = lock->Lock();
		if (ret != 0) {
			lock->PowerUnlock();
			return ret;
		}

		thread::Mutex *mtx = ThemeModel::Instance()->GetMountMutex();
		mtx->Lock();
		ret = sceThemeUtilChange(m_item->m_theme.id);
		ThemeModel::Instance()->GetMountMutex()->Unlock();

		lock->Unlock();
		lock->PowerUnlock();
		return ret;
	}

	virtual void Finish(int result)
	{
		m_item->OnApplyThemeDone(result);
	}

	ThemeItemBase *m_item;
};

} /* namespace */

/* --------------------------------------------------------------------------
 * ThemeItemBase (0x8111353c..0x81113d33)
 * -------------------------------------------------------------------------- */
ThemeItemBase::ThemeItemBase(Plugin *plugin, const LsdbTheme &theme)
	: ThemeItemInterface(plugin),
	  m_theme(theme),
	  m_observer(NULL)
{
}

ThemeItemBase::~ThemeItemBase()
{
}

int ThemeItemBase::GetOptionActionAt(unsigned int index)
{
	vector<int> actions;
	unsigned int flags = GetOptionFlags();
	if ((flags & 1) != 0)
		actions.push_back(0);
	if ((flags & 2) != 0)
		actions.push_back(1);
	if ((flags & 0x1000) != 0)
		actions.push_back(2);

	if (index >= actions.size())
		return -1;
	return actions[index];
}

int ThemeItemBase::ApplyStartScreen(ThemeModelObserver *observer)
{
	m_observer = observer;
	ApplyStartScreenWallpaper();
	observer->OnApplyStart();
	return 0;
}

string ThemeItemBase::GetPackageImagePath()
{
	return m_theme.packageImageFilePath;
}

string ThemeItemBase::GetHomePreviewPath()
{
	return m_theme.homePreviewFilePath;
}

string ThemeItemBase::GetStartPreviewPath()
{
	return m_theme.startPreviewFilePath;
}

wstring ThemeItemBase::GetProviderText()
{
	if (m_theme.providerDefault.size() != 0)
		return m_theme.providerDefault;
	return wstring(L"-");
}

wstring ThemeItemBase::GetUpdatedText()
{
	if (m_theme.lastModifiedTime == 0)
		return wstring(L"-");

	SceRtcTick utc;
	SceRtcTick localTime;
	utc.tick = m_theme.lastModifiedTime;
	localTime.tick = 0;

	SceDateTime dt;
	if (sceRtcConvertUtcToLocalTime(&utc, &localTime) != 0)
		return wstring(L"-");
	sce_paf_memset(&dt, 0, sizeof(dt));
	if (sceRtcSetTick(&dt, &localTime) != 0)
		return wstring(L"-");

	dt.second = 0;
	dt.microsecond = 0;

	wstring formatted;
	DateTimeSettingsModel::Instance()->FormatDateTime(&dt, &formatted, false);
	return formatted;
}

string ThemeItemBase::GetVersionText()
{
	if (m_theme.contentVer == 0)
		return string("-");

	char buf[16];
	sce_paf_memset(buf, 0, sizeof(buf));
	sce_paf_snprintf(buf, sizeof(buf), "%03d", m_theme.contentVer);
	string ver(buf);
	ver.insert(ver.size() - 2, ".");
	return ver;
}

wstring ThemeItemBase::GetSizeText()
{
	if (m_theme.size == 0)
		return wstring(L"-");

	wstring text;
	formatByteSize(&text, (SceUInt64)(uint32_t)m_theme.size);
	return text;
}

int ThemeItemBase::OnSelect(ThemeModelObserver *observer)
{
	observer->OnItemSelected();
	return 0;
}

void ThemeItemBase::EnqueueApplyThemeJob()
{
	common::SharedPtr<job::JobItem> item(new ApplyThemeJob(this));
	ThemeJobQueueManager::Instance()->GetQueue(0)->Enqueue(item);
}

int ThemeItemBase::Apply(ThemeModelObserver *observer)
{
	m_observer = observer;
	EnqueueApplyThemeJob();
	observer->OnApplyStart();
	return 0;
}

string ThemeItemBase::GetId()
{
	return m_theme.id;
}

wstring ThemeItemBase::GetTitle()
{
	if (m_theme.titleDefault.size() != 0)
		return m_theme.titleDefault;
	return wstring(L"-");
}

int ThemeItemBase::OnApplyThemeDone(int result)
{
	m_observer->OnApplyFinish(result);
	m_observer = NULL;
	return 0;
}

int ThemeItemBase::OnWallpaperApplied(int result)
{
	m_observer->OnApplyFinish(result);
	m_observer = NULL;
	return 0;
}

/* --------------------------------------------------------------------------
 * Wallpaper Jobs & ThemeWallpaperState (0x8111402c..0x81115b60)
 * -------------------------------------------------------------------------- */
namespace {

static inline int roundUpPow2Clamped(int v)
{
	if (v <= 4)
		return 4;
	for (int shift = 10; shift >= 0; shift--) {
		int p = 1 << shift;
		if (p == v)
			return p;
		if (p < v)
			return p * 2;
	}
	return 0;
}

class PhotoWallpaperJob : public job::JobItem {
public:
	PhotoWallpaperJob(const string &path, int orientation, int offset, int size,
			  memory::HeapAllocator *heap, ThemeWallpaperState *state)
		: job::JobItem("SceThemeSettingsPhotoWallpaperJob", NULL),
		  m_path(path),
		  m_orientation(orientation),
		  m_offset(offset),
		  m_size(size),
		  m_heap(heap),
		  m_state(state)
	{
	}

	virtual ~PhotoWallpaperJob() {}

	static int PrepareWallpaperDir()
	{
		static const char *const kDirs[2] = {
			"ur0:shell/",
			"ur0:shell/wallpaper/",
		};
		for (int i = 0; i < 2; i++) {
			if (!Dir::IsExist(kDirs[i])) {
				if (Dir::Create(kDirs[i], 6) != 0)
					return -1;
			}
		}
		if (LocalFile::Exists("ur0:shell/wallpaper/lock.dds.tmp"))
			LocalFile::RemoveFile("ur0:shell/wallpaper/lock.dds.tmp");
		if (LocalFile::Exists("ur0:shell/wallpaper/lock.png.tmp"))
			LocalFile::RemoveFile("ur0:shell/wallpaper/lock.png.tmp");
		return 0;
	}

	int CommitWallpaperFiles(int texW, int texH)
	{
		if (LocalFile::Exists("ur0:shell/wallpaper/lock.dds"))
			LocalFile::RemoveFile("ur0:shell/wallpaper/lock.dds");
		if (LocalFile::RenameFile("ur0:shell/wallpaper/lock.dds.tmp",
					  "ur0:shell/wallpaper/lock.dds") != 0) {
			ThemeShellUtilLock::Instance()->PowerUnlock();
			return -1;
		}
		if (LocalFile::Exists("ur0:shell/wallpaper/lock.png"))
			LocalFile::RemoveFile("ur0:shell/wallpaper/lock.png");
		if (LocalFile::RenameFile("ur0:shell/wallpaper/lock.png.tmp",
					  "ur0:shell/wallpaper/lock.png") != 0) {
			ThemeShellUtilLock::Instance()->PowerUnlock();
			return -1;
		}

		RegMgrKeyInfo keys[3];
		sce_paf_memset(keys, 0, sizeof(keys));
		keys[0].size = sizeof(RegMgrKeyInfo);
		keys[0].name = "wallpaper";
		keys[0].type = 0;
		keys[0].valueSize = 4;
		keys[0].value = 1;

		keys[1].size = sizeof(RegMgrKeyInfo);
		keys[1].name = "wallpaper_tex_w";
		keys[1].type = 0;
		keys[1].valueSize = 4;
		keys[1].value = texW;

		keys[2].size = sizeof(RegMgrKeyInfo);
		keys[2].name = "wallpaper_tex_h";
		keys[2].type = 0;
		keys[2].valueSize = 4;
		keys[2].value = texH;

		int ret = sceRegMgrSetKeys("/CONFIG/THEME", keys, 3);
		if (ret != 0) {
			ThemeShellUtilLock::Instance()->PowerUnlock();
			showSystemError(ret, 1);
			return -1;
		}

		m_state->SetValues(1, texW, texH);
		return 0;
	}

	int SavePreviewPng(common::SharedPtr<image::Image> img)
	{
		image::ImageExtent dstExt(226, 128);
		image::ImageExtent srcExt = img->GetExtent();

		float sx = (float)srcExt.w / 226.0f;
		float sy = (float)srcExt.h / 128.0f;
		if (sy > sx) {
			int clipH = (int)(sx * 128.0f);
			image::ImageRect rect(0, (srcExt.h - clipH) / 2, srcExt.w, clipH);
			img->SetClip(rect);
		} else {
			int clipW = (int)(sy * 226.0f);
			image::ImageRect rect((srcExt.w - clipW) / 2, 0, clipW, srcExt.h);
			img->SetClip(rect);
		}

		common::SharedPtr<image::Image> resized =
			img->Resize(dstExt, (image::ImageResizeType)8);
		image::ImageBuffer buf = resized->ToBuffer(true);
		int ret = image::Image::SaveAsPng("ur0:shell/wallpaper/lock.png.tmp", buf.buff,
						  dstExt.w, dstExt, (ImageMode)4, 6, m_heap);
		return ret;
	}

	inline void ComputeDecodeExtent(image::ImageExtent *outExt,
					const image::ImageExtent &origExt,
					image::ImageFormat fmt)
	{
		int w = origExt.w;
		int h = origExt.h;
		if (w <= 1024 && h <= 1024) {
			outExt->w = w;
			outExt->h = h;
			return;
		}
		if (fmt == (image::ImageFormat)2) {
			for (int s = 0; s < 3; s++) {
				int div = 2 << s;
				if ((w % div) == 0 && (h % div) == 0) {
					int rw = w / div;
					int rh = h / div;
					if (rw <= 1024 && rh <= 1024) {
						outExt->w = rw;
						outExt->h = rh;
						return;
					}
				}
			}
		}

		float fx = (float)w / 960.0f;
		int nw = (int)((float)w / fx);
		int nh = (int)((float)h / fx);
		if (nh <= 0)
			nh = 1;
		if (nw <= 960 && nh <= 544) {
			outExt->w = nw;
			outExt->h = nh;
			return;
		}

		float fy = (float)h / 544.0f;
		int fw = (int)((float)w / fy);
		int fh = (int)((float)h / fy);
		if (fw <= 0)
			fw = 1;
		outExt->w = fw;
		outExt->h = fh;
	}

	int ConvertAndSave(int *outW, int *outH)
	{
		common::SharedPtr<image::Image> img = image::Image::Open(
			m_path.c_str(), m_heap, (image::ImageFormat)0, m_offset, m_size);
		if (img.get() == NULL)
			return -1;

		image::ImageFormat fmt = img->GetFormat();
		ImageMode mode = img->GetMode();
		image::ImageExtent origExt = img->GetOriginalExtent();
		(void)img->GetCLUTSize();

		image::ImageExtent decExt(0, 0);
		int finalW = 0;
		int finalH = 0;
		int rotateType = 0;
		int flipType = 0;

		switch (m_orientation - 2) {
		case 0:
			ComputeDecodeExtent(&decExt, origExt, fmt);
			finalW = decExt.w;
			finalH = decExt.h;
			rotateType = 0;
			flipType = 1;
			break;
		case 1:
			ComputeDecodeExtent(&decExt, origExt, fmt);
			finalW = decExt.w;
			finalH = decExt.h;
			rotateType = 2;
			flipType = 0;
			break;
		case 2:
			ComputeDecodeExtent(&decExt, origExt, fmt);
			finalW = decExt.w;
			finalH = decExt.h;
			rotateType = 2;
			flipType = 1;
			break;
		case 3: {
			image::ImageExtent swapped(origExt.h, origExt.w);
			image::ImageExtent tmp(0, 0);
			ComputeDecodeExtent(&tmp, swapped, fmt);
			finalW = tmp.w;
			finalH = tmp.h;
			decExt.w = tmp.h;
			decExt.h = tmp.w;
			rotateType = 1;
			flipType = 1;
			break;
		}
		case 4: {
			image::ImageExtent swapped(origExt.h, origExt.w);
			image::ImageExtent tmp(0, 0);
			ComputeDecodeExtent(&tmp, swapped, fmt);
			finalW = tmp.w;
			finalH = tmp.h;
			decExt.w = tmp.h;
			decExt.h = tmp.w;
			rotateType = 1;
			flipType = 0;
			break;
		}
		case 5: {
			image::ImageExtent swapped(origExt.h, origExt.w);
			image::ImageExtent tmp(0, 0);
			ComputeDecodeExtent(&tmp, swapped, fmt);
			finalW = tmp.w;
			finalH = tmp.h;
			decExt.w = tmp.h;
			decExt.h = tmp.w;
			rotateType = 3;
			flipType = 1;
			break;
		}
		case 6: {
			image::ImageExtent swapped(origExt.h, origExt.w);
			image::ImageExtent tmp(0, 0);
			ComputeDecodeExtent(&tmp, swapped, fmt);
			finalW = tmp.w;
			finalH = tmp.h;
			decExt.w = tmp.h;
			decExt.h = tmp.w;
			rotateType = 3;
			flipType = 0;
			break;
		}
		default:
			ComputeDecodeExtent(&decExt, origExt, fmt);
			finalW = decExt.w;
			finalH = decExt.h;
			rotateType = 0;
			flipType = 0;
			break;
		}

		image::ImageExtent ddsExt(roundUpPow2Clamped(finalW), roundUpPow2Clamped(finalH));

		common::SharedPtr<image::Image> workImg;
		if (mode == (ImageMode)4) {
			if (origExt.w != decExt.w || origExt.h != decExt.h) {
				if (!img->SetDecExtent(decExt, (image::ImageResizeType)8))
					return -1;
			}
			workImg = img;
		} else {
			common::SharedPtr<image::Image> conv =
				img->ConvertMode((ImageMode)4, (image::ImageConvertModeType)0);
			if (conv.get() == NULL)
				return -1;
			if (origExt.w == decExt.w && origExt.h == decExt.h) {
				workImg = conv;
			} else {
				workImg = conv->Resize(decExt, (image::ImageResizeType)8);
				if (workImg.get() == NULL)
					return -1;
			}
		}

		common::SharedPtr<image::Image> rotImg;
		if (rotateType != 0)
			rotImg = workImg->Rotate((image::ImageRotateType)rotateType);
		else
			rotImg = workImg;
		if (rotImg.get() == NULL)
			return -1;

		common::SharedPtr<image::Image> flipImg;
		if (flipType != 0)
			flipImg = rotImg->Flip((image::ImageFlipType)flipType);
		else
			flipImg = rotImg;
		if (flipImg.get() == NULL)
			return -1;

		common::SharedPtr<image::Image> copyImg = flipImg->Copy();
		int ret = SavePreviewPng(copyImg);
		if (ret != 0)
			return ret;

		common::SharedPtr<image::Image> ddsImg =
			flipImg->ConvertMode((ImageMode)16, (image::ImageConvertModeType)1);
		if (ddsImg.get() == NULL)
			return -1;

		image::ImageBuffer buf = ddsImg->ToBuffer(true);
		if (buf.buff == NULL) {
			ret = -1;
		} else {
			if (image::Image::SaveAsDds("ur0:shell/wallpaper/lock.dds.tmp", buf.buff,
						    ddsExt.w, ddsExt, (ImageMode)16, 6,
						    m_heap) == 0)
				ret = -1;
		}
		*outW = finalW;
		*outH = finalH;
		return ret;
	}

	virtual int Run()
	{
		if (PrepareWallpaperDir() != 0)
			return (int)0x80103514;

		int texW = 0;
		int texH = 0;
		if (ConvertAndSave(&texW, &texH) == 0) {
			sceIoSync("ur0:shell/wallpaper/lock.dds.tmp", 0);
			sceIoSync("ur0:shell/wallpaper/lock.png.tmp", 0);
			if (CommitWallpaperFiles(texW, texH) != 0)
				return (int)0x80103514;
			sceIoSync("ur0:shell/wallpaper/lock.dds", 0);
			sceIoSync("ur0:shell/wallpaper/lock.png", 0);
			SceShellUtil_0B066FAD();
			return 0;
		}

		int errType = image::Image::GetErrorType();
		if (errType == (int)0x80AF5500)
			return (int)0x80103511;
		if (errType == (int)0x80AF5501)
			return (int)0x80103512;
		if (errType == (int)0x80AF5507)
			return (int)0x80103513;
		return (int)0x80103514;
	}

	virtual void Finish(int result)
	{
		if (m_state->m_decHeap != NULL) {
			delete m_state->m_decHeap;
			m_state->m_decHeap = NULL;
		}
		sceAppMgrUmount(m_state->m_mountPoint);
		ThemeShellUtilLock::Instance()->PowerUnlock();
		if (m_state->m_callback != NULL) {
			m_state->m_callback->OnWallpaperApplied(result);
			m_state->m_callback = NULL;
		}
	}

	string m_path;
	int m_orientation;
	int m_offset;
	int m_size;
	memory::HeapAllocator *m_heap;
	ThemeWallpaperState *m_state;
};

class RestoreStartScreenJob : public job::JobItem {
public:
	RestoreStartScreenJob(ThemeWallpaperState *state)
		: job::JobItem("SceThemeSettingsRestoreStartScreenJob", NULL),
		  m_state(state)
	{
	}

	virtual ~RestoreStartScreenJob() {}

	virtual int Run()
	{
		static const char *const kRegKeys[4] = {
			"/CONFIG/THEME/wallpaper",
			"/CONFIG/THEME/wallpaper_tex_w",
			"/CONFIG/THEME/wallpaper_tex_h",
			NULL,
		};
		static const char *const kFiles[5] = {
			"ur0:shell/wallpaper/lock.dds.tmp",
			"ur0:shell/wallpaper/lock.dds",
			"ur0:shell/wallpaper/lock.png.tmp",
			"ur0:shell/wallpaper/lock.png",
			NULL,
		};

		int firstErr = 0;
		for (int i = 0; kRegKeys[i] != NULL; i++) {
			int err = SceSystemSettingsCore_51A8F9FA()->remove(kRegKeys[i]);
			if (err != 0 && firstErr == 0)
				firstErr = err;
		}
		for (int i = 0; kFiles[i] != NULL; i++) {
			int err = LocalFile::RemoveFile(kFiles[i]);
			if (err != (int)0x80AF5022 && err != 0 && firstErr == 0)
				firstErr = err;
		}
		SceShellUtil_0B066FAD();
		m_state->SetValues(0, 0, 0);
		return firstErr;
	}

	virtual void Finish(int result)
	{
		ThemeShellUtilLock::Instance()->PowerUnlock();
		if (m_state->m_callback != NULL) {
			m_state->m_callback->OnWallpaperApplied(result);
			m_state->m_callback = NULL;
		}
	}

	ThemeWallpaperState *m_state;
};

class ApplyCurrentThemeJob : public job::JobItem {
public:
	ApplyCurrentThemeJob(ThemeWallpaperState *state)
		: job::JobItem("SceThemeSettingsApplyCurrentThemeJob", NULL),
		  m_state(state)
	{
	}

	virtual ~ApplyCurrentThemeJob() {}

	virtual int Run()
	{
		static const char *const kRegKeys[3] = {
			"/CONFIG/THEME/wallpaper_tex_w",
			"/CONFIG/THEME/wallpaper_tex_h",
			NULL,
		};
		static const char *const kFiles[5] = {
			"ur0:shell/wallpaper/lock.dds.tmp",
			"ur0:shell/wallpaper/lock.dds",
			"ur0:shell/wallpaper/lock.png.tmp",
			"ur0:shell/wallpaper/lock.png",
			NULL,
		};

		int firstErr = SceSystemSettingsCore_51A8F9FA()->setInt("/CONFIG/THEME/wallpaper", 2);
		for (int i = 0; kRegKeys[i] != NULL; i++) {
			int err = SceSystemSettingsCore_51A8F9FA()->remove(kRegKeys[i]);
			if (err != 0 && firstErr == 0)
				firstErr = err;
		}
		for (int i = 0; kFiles[i] != NULL; i++) {
			int err = LocalFile::RemoveFile(kFiles[i]);
			if (err != (int)0x80AF5022 && err != 0 && firstErr == 0)
				firstErr = err;
		}
		SceShellUtil_0B066FAD();
		m_state->SetValues(2, 0, 0);
		return firstErr;
	}

	virtual void Finish(int result)
	{
		ThemeShellUtilLock::Instance()->PowerUnlock();
		if (m_state->m_callback != NULL) {
			m_state->m_callback->OnWallpaperApplied(result);
			m_state->m_callback = NULL;
		}
	}

	ThemeWallpaperState *m_state;
};

} /* namespace */

ThemeWallpaperState::ThemeWallpaperState()
	: m_callback(NULL),
	  m_decHeap(NULL),
	  m_memGrown(false),
	  m_wallpaper(0),
	  m_texW(0),
	  m_texH(0)
{
	sce_paf_memset(m_mountPoint, 0, sizeof(m_mountPoint));
}

ThemeWallpaperState *ThemeWallpaperState::Instance()
{
	static ThemeWallpaperState s_instance;
	return &s_instance;
}

int ThemeWallpaperState::LoadFromRegistry()
{
	int ret = SceSystemSettingsCore_51A8F9FA()->getInt("/CONFIG/THEME/wallpaper", &m_wallpaper);
	if (ret != 0)
		return ret;
	ret = SceSystemSettingsCore_51A8F9FA()->getInt("/CONFIG/THEME/wallpaper_tex_w", &m_texW);
	if (ret != 0)
		return ret;
	return SceSystemSettingsCore_51A8F9FA()->getInt("/CONFIG/THEME/wallpaper_tex_h", &m_texH);
}

void ThemeWallpaperState::SetValues(int wallpaper, int texW, int texH)
{
	m_wallpaper = wallpaper;
	m_texW = texW;
	m_texH = texH;
}

int ThemeWallpaperState::ApplyPhotoWallpaper(const string &path, int format, int orientation,
					     ThemeWallpaperCallback *cb)
{
	if (format == 0)
		return (int)0x80103512;

	m_callback = cb;
	if (!m_memGrown) {
		if (sceAppMgrGrowMemory(0x800000, 1) != 0)
			return (int)0x80103513;
		m_memGrown = true;
	}

	m_decHeap = new memory::HeapAllocator(NULL, 0xA00000, "SceThemeSettingsPhotoDecHeap", NULL);
	if (m_decHeap == NULL)
		return (int)0x80103513;

	sce_paf_memset(m_mountPoint, 0, sizeof(m_mountPoint));
	int ret = sceAppMgrAppDataMount(100, (ScePfsRndDriveId *)m_mountPoint);
	if (ret != 0)
		return ret;

	ThemeShellUtilLock::Instance()->PowerLock();

	int offset = 0;
	int size = 0;
	if (format == 6) {
		MpoExifHelper helper(m_decHeap);
		MpoInfoResult info;
		info.type = 0;
		info.offset = 0;
		info.size = 0;
		helper.Parse(path, &info);
		offset = info.offset;
		size = info.size;
	}

	common::SharedPtr<job::JobItem> item(
		new PhotoWallpaperJob(path, orientation, offset, size, m_decHeap, this));
	job::JobQueue::default_queue->Enqueue(item);
	return 0;
}

int ThemeWallpaperState::RestoreDefault(ThemeWallpaperCallback *cb)
{
	m_callback = cb;
	ThemeShellUtilLock::Instance()->PowerLock();
	common::SharedPtr<job::JobItem> item(new RestoreStartScreenJob(this));
	job::JobQueue::default_queue->Enqueue(item);
	return 0;
}

int ThemeWallpaperState::ApplyCurrentTheme(ThemeWallpaperCallback *cb)
{
	m_callback = cb;
	ThemeShellUtilLock::Instance()->PowerLock();
	common::SharedPtr<job::JobItem> item(new ApplyCurrentThemeJob(this));
	job::JobQueue::default_queue->Enqueue(item);
	return 0;
}
