#include "second_screen.h"
#include <std/string.h>
#include <common/main_thread_call_list.h>
#include <kernel/sysmodule_ids.h>
#include <cameraimport_dialog.h>
#include <photoimport_dialog.h>

extern "C" {
void *sceClibMemset(void *dst, int ch, SceSize len);
int sceSysmoduleLoadModule(uint16_t id);
int sceSysmoduleUnloadModule(uint16_t id);
int sceSysmoduleLoadModuleInternal(uint32_t id);
int sceSysmoduleUnloadModuleInternal(uint32_t id);
SceInt32 scePhotoImportDialogInit(const ScePhotoImportDialogParam *param);
SceCommonDialogStatus scePhotoImportDialogGetStatus(void);
SceInt32 scePhotoImportDialogGetResult(ScePhotoImportDialogResult *result);
SceInt32 scePhotoImportDialogTerm(void);
SceInt32 scePhotoImportDialogAbort(void);
}

static inline void InitPhotoImportDialogParam(ScePhotoImportDialogParam *param)
{
	sceClibMemset(param, 0, sizeof(ScePhotoImportDialogParam));
	_sceCommonDialogSetMagicNumber(&param->commonParam);
	param->sdkVersion = SCE_PSP2_SDK_VERSION;
}

#define SCE_SYSMODULE_SHUTTER_SOUND 0x0027

using paf::string;
using paf::ui::WebView;
using paf::job::JobItem;
using paf::common::SharedPtr;
using paf::common::MainThreadCallList;

/* ---------- CommonDialogBase ---------- */

__attribute__((noinline)) CommonDialogBase::CommonDialogBase()
	: m_abortRequested(false), m_callback(NULL), m_userdata(NULL)
{
}

__attribute__((noinline)) int CommonDialogBase::Open(DialogCallback cb, void *userdata)
{
	int ret = OnOpen(cb, userdata);
	if (ret >= 0) {
		MainThreadCallList::Register(OnMainThreadUpdate, this);
		return 0;
	}
	return ret;
}

void CommonDialogBase::Abort()
{
	if (m_callback != NULL)
		m_abortRequested = true;
}

void CommonDialogBase::OnMainThreadUpdate(void *userdata)
{
	CommonDialogBase *self = static_cast<CommonDialogBase *>(userdata);
	if (!self->OnUpdate()) {
		MainThreadCallList::Unregister(OnMainThreadUpdate, self);
		self->OnFinish();
	}
}

/* ---------- CameraImportDialog ---------- */

class CameraImportDialog : public CommonDialogBase {
public:
	CameraImportDialog(WebBridgeMemBlock *jpegBuf)
		: m_jpegBuf(jpegBuf), m_workBuf(NULL), m_result(NULL)
	{
	}

	virtual ~CameraImportDialog();
	virtual void Abort();
	virtual bool OnUpdate();
	virtual int OnOpen(DialogCallback cb, void *userdata);
	virtual void OnFinish();

	static size_t GetJpegBufferSize();
	static CameraImportDialog *Create(WebBridgeMemBlock *jpegBuf);
	SceSize GetOutputSize() const;
	ImageExportInfo GetImageInfo() const;

	WebBridgeMemBlock *m_jpegBuf;
	WebBridgeMemBlock *m_workBuf;
	SceCameraImportDialogResult *m_result;
};

__attribute__((noinline)) size_t CameraImportDialog::GetJpegBufferSize()
{
	return 0x144000;
}

CameraImportDialog *CameraImportDialog::Create(WebBridgeMemBlock *jpegBuf)
{
	CameraImportDialog *dlg = new CameraImportDialog(jpegBuf);
	if (dlg == NULL)
		return NULL;
	dlg->m_workBuf = WebBridgeMemBlock::Create("SceSecondScreenCameraWork", 2, 0x200000);
	dlg->m_result = new SceCameraImportDialogResult();
	sce_paf_memset(dlg->m_result, 0, sizeof(SceCameraImportDialogResult));
	if (dlg->m_workBuf != NULL && dlg->m_result != NULL)
		return dlg;
	delete dlg;
	return NULL;
}

CameraImportDialog::~CameraImportDialog()
{
	delete m_result;
	m_result = NULL;
	if (m_workBuf != NULL) {
		WebBridgeMemBlock::Destroy(m_workBuf);
		m_workBuf = NULL;
	}
}

void CameraImportDialog::Abort()
{
	CommonDialogBase::Abort();
}

__attribute__((noinline)) SceSize CameraImportDialog::GetOutputSize() const
{
	return m_result->output.size;
}

ImageExportInfo CameraImportDialog::GetImageInfo() const
{
	ImageExportInfo info;
	info.format = 1;
	switch (m_result->output.orientation) {
	case 1:
		info.orientation = 6;
		break;
	case 2:
		info.orientation = 3;
		break;
	case 3:
		info.orientation = 8;
		break;
	default:
		info.orientation = 1;
		break;
	}
	info.width = m_result->output.width;
	info.height = m_result->output.height;
	return info;
}

bool CameraImportDialog::OnUpdate()
{
	SceCommonDialogUpdateParam updateParam;
	sce_paf_memset(&updateParam, 0, sizeof(updateParam));
	sceCommonDialogUpdate(&updateParam);
	if (m_abortRequested) {
		m_abortRequested = false;
		sceCameraImportDialogAbort();
	}
	return sceCameraImportDialogGetStatus() != SCE_COMMON_DIALOG_STATUS_FINISHED;
}

int CameraImportDialog::OnOpen(DialogCallback cb, void *userdata)
{
	sce_paf_memset(m_result, 0, sizeof(SceCameraImportDialogResult));
	int ret = sceSysmoduleLoadModule(SCE_SYSMODULE_SHUTTER_SOUND);
	if (ret < 0)
		return ret;

	SceCameraImportDialogParam param;
	sceCameraImportDialogParamInit(&param);
	param.outputMode = 1;

	SceCameraImportDialogMemoryJpegParam jpegParam;
	sce_paf_memset(&jpegParam, 0, sizeof(jpegParam));
	jpegParam.buffer = m_jpegBuf->m_base;
	jpegParam.bufferSize = m_jpegBuf->m_size;
	param.memJpegParam = &jpegParam;
	param.workingBuffer = m_workBuf->m_base;
	param.workingBufferSize = (SceInt32)m_workBuf->m_size;
	param.availableResolution = 7;
	param.initialResolution = 1;
	param.availableDevice = 3;
	param.initialDevice = 2;
	param.rotationMode = 1;
	param.overlayMode = 0;
	param.overlayImage = NULL;

	ret = sceCameraImportDialogInit(&param);
	if (ret < 0) {
		sceSysmoduleUnloadModule(SCE_SYSMODULE_SHUTTER_SOUND);
		return ret;
	}
	m_callback = cb;
	m_userdata = userdata;
	return 0;
}

void CameraImportDialog::OnFinish()
{
	DialogCallback cb = m_callback;
	void *ud = m_userdata;
	m_callback = NULL;
	m_userdata = NULL;

	int ret = sceCameraImportDialogGetResult(m_result);
	int r = sceCameraImportDialogTerm();
	if (ret == 0)
		ret = r;
	r = sceSysmoduleUnloadModule(SCE_SYSMODULE_SHUTTER_SOUND);
	if (ret == 0)
		ret = r;

	if (ret != 0)
		cb(ud, ret);
	else if (m_result->result != 0)
		cb(ud, m_result->result);
	else
		cb(ud, 0);
}

/* ---------- PhotoImportDialog ---------- */

class PhotoImportDialog : public CommonDialogBase {
public:
	PhotoImportDialog()
		: m_itemData(NULL)
	{
	}

	virtual ~PhotoImportDialog();
	virtual void Abort();
	virtual bool OnUpdate();
	virtual int OnOpen(DialogCallback cb, void *userdata);
	virtual void OnFinish();

	static PhotoImportDialog *Create();
	const char *GetFileName() const;
	ImageExportInfo GetImageInfo() const;

	ScePhotoImportDialogItemData *m_itemData;
};

__attribute__((noinline)) PhotoImportDialog *PhotoImportDialog::Create()
{
	PhotoImportDialog *dlg = new PhotoImportDialog();
	if (dlg == NULL)
		return NULL;
	dlg->m_itemData = new ScePhotoImportDialogItemData();
	sce_paf_memset(dlg->m_itemData, 0, sizeof(ScePhotoImportDialogItemData));
	if (dlg->m_itemData != NULL)
		return dlg;
	delete dlg;
	return NULL;
}

PhotoImportDialog::~PhotoImportDialog()
{
	delete m_itemData;
	m_itemData = NULL;
}

void PhotoImportDialog::Abort()
{
	CommonDialogBase::Abort();
}

__attribute__((noinline)) const char *PhotoImportDialog::GetFileName() const
{
	return reinterpret_cast<const char *>(m_itemData->fileData.fileName);
}

ImageExportInfo PhotoImportDialog::GetImageInfo() const
{
	ImageExportInfo info;
	switch (m_itemData->dataSub.format) {
	case SCE_PHOTOIMPORT_DIALOG_FORMAT_TYPE_JPEG:
		info.format = 1;
		break;
	case SCE_PHOTOIMPORT_DIALOG_FORMAT_TYPE_PNG:
		info.format = 2;
		break;
	default:
		info.format = 0;
		break;
	}
	switch (m_itemData->dataSub.orientation) {
	case SCE_PHOTOIMPORT_DIALOG_ORIENTATION_TOP_LEFT:
		info.orientation = 1;
		break;
	case SCE_PHOTOIMPORT_DIALOG_ORIENTATION_TOP_RIGHT:
		info.orientation = 2;
		break;
	case SCE_PHOTOIMPORT_DIALOG_ORIENTATION_BOTTOM_RIGHT:
		info.orientation = 3;
		break;
	case SCE_PHOTOIMPORT_DIALOG_ORIENTATION_BOTTOM_LEFT:
		info.orientation = 4;
		break;
	case SCE_PHOTOIMPORT_DIALOG_ORIENTATION_LEFT_TOP:
		info.orientation = 5;
		break;
	case SCE_PHOTOIMPORT_DIALOG_ORIENTATION_RIGHT_TOP:
		info.orientation = 6;
		break;
	case SCE_PHOTOIMPORT_DIALOG_ORIENTATION_RIGHT_BOTTOM:
		info.orientation = 7;
		break;
	case SCE_PHOTOIMPORT_DIALOG_ORIENTATION_LEFT_BOTTOM:
		info.orientation = 8;
		break;
	default:
		info.orientation = 0;
		break;
	}
	info.width = m_itemData->dataSub.width;
	info.height = m_itemData->dataSub.height;
	return info;
}

bool PhotoImportDialog::OnUpdate()
{
	SceCommonDialogUpdateParam updateParam;
	sce_paf_memset(&updateParam, 0, sizeof(updateParam));
	sceCommonDialogUpdate(&updateParam);
	if (m_abortRequested) {
		m_abortRequested = false;
		scePhotoImportDialogAbort();
	}
	return scePhotoImportDialogGetStatus() != SCE_COMMON_DIALOG_STATUS_FINISHED;
}

int PhotoImportDialog::OnOpen(DialogCallback cb, void *userdata)
{
	sce_paf_memset(m_itemData, 0, sizeof(ScePhotoImportDialogItemData));
	int ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_SQLITE_VSH);
	if (ret < 0)
		return ret;
	ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_DBUTIL);
	if (ret < 0)
		return ret;
	ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_DB_RECOVERY_UTILITY);
	if (ret < 0)
		return ret;

	ScePhotoImportDialogParam param;
	InitPhotoImportDialogParam(&param);
	param.mode = SCE_PHOTOIMPORT_DIALOG_MODE_DEFAULT;
	param.visibleCategory = 7;
	param.itemCount = 1;
	param.itemData = m_itemData;

	ret = scePhotoImportDialogInit(&param);
	if (ret >= 0) {
		m_callback = cb;
		m_userdata = userdata;
		return 0;
	}
	return ret;
}

void PhotoImportDialog::OnFinish()
{
	DialogCallback cb = m_callback;
	void *ud = m_userdata;
	m_callback = NULL;
	m_userdata = NULL;

	ScePhotoImportDialogResult res;
	sce_paf_memset(&res, 0, sizeof(res));
	int ret = scePhotoImportDialogGetResult(&res);
	int r = scePhotoImportDialogTerm();
	if (ret == 0)
		ret = r;
	r = sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_DB_RECOVERY_UTILITY);
	if (ret == 0)
		ret = r;
	r = sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_DBUTIL);
	if (ret == 0)
		ret = r;
	r = sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_SQLITE_VSH);
	if (ret == 0)
		ret = r;

	if (ret < 0)
		cb(ud, ret);
	else if (res.result != 0)
		cb(ud, res.result);
	else
		cb(ud, 0);
}

/* ---------- WebBridgeDialogTask ---------- */

__attribute__((noinline)) WebBridgeDialogTask::WebBridgeDialogTask(WebBridge *bridge, WebView *view, const char *callbackName)
	: WebBridgeTask(bridge, view), m_dialog(NULL), m_callback(callbackName)
{
}

void WebBridgeDialogTask::Cancel(bool abort)
{
	if (m_dialog != NULL && !abort)
		m_dialog->Abort();
	m_view = NULL;
}

bool WebBridgeDialogTask::Start()
{
	int access = m_bridge->CheckAccess();
	if (access > 0) {
		if (access == 3) {
			SendErrorJs(m_view, m_callback, 3);
			return false;
		}
		SendErrorJs(m_view, m_callback, 6);
		return false;
	}
	if (access < 0) {
		SendErrorJs(m_view, m_callback, 6);
		return false;
	}

	m_dialog = CreateDialog();
	if (m_dialog == NULL) {
		SendErrorJs(m_view, m_callback, 6);
		return false;
	}
	int ret = m_dialog->Open(OnDialogFinished, this);
	if (ret < 0) {
		SendErrorJs(m_view, m_callback, ret < 0 ? 6 : ret);
		return false;
	}
	return true;
}

__attribute__((noinline)) void WebBridgeDialogTask::FinishWithError(int errCode)
{
	if (errCode != 0 && m_view != NULL)
		SendErrorJs(m_view, m_callback, errCode < 0 ? 6 : errCode);
	CloseWaitDialog();
	m_bridge->FinishTask(false);
}

__attribute__((noinline)) void WebBridgeDialogTask::HandleDialogResult(int result)
{
	if (m_view == NULL) {
		m_bridge->FinishTask(false);
		return;
	}
	if (result != 0) {
		int errCode;
		if (result == 1)
			errCode = 2;
		else if (result == 2)
			errCode = 1;
		else
			errCode = 6;
		SendErrorJs(m_view, m_callback, errCode < 0 ? 6 : errCode);
		m_bridge->FinishTask(false);
		return;
	}
	OpenWaitCancelDialog();
	OnDialogSuccess();
}

void WebBridgeDialogTask::OnDialogFinished(void *userdata, int result)
{
	static_cast<WebBridgeDialogTask *>(userdata)->HandleDialogResult(result);
}

/* ---------- TakePictureTask ---------- */

class TakePictureTask : public WebBridgeDialogTask {
public:
	TakePictureTask(WebBridge *bridge, WebView *view, bool reduction, int maxSize)
		: WebBridgeDialogTask(bridge, view, "scePsApp2ndScreenEx.setResultForTakePicture2"),
		  m_reduction(reduction), m_maxSize(maxSize), m_jpegBuf(NULL)
	{
	}

	virtual ~TakePictureTask();
	virtual void Cancel(bool abort);
	virtual CommonDialogBase *CreateDialog();
	virtual void OnDialogSuccess();

	static void OnExportFinished(WebBridgeJobItem *, void *userdata, int result);

	bool m_reduction;
	int m_maxSize;
	WebBridgeMemBlock *m_jpegBuf;
	SharedPtr<JobItem> m_job;
};

TakePictureTask::~TakePictureTask()
{
	if (m_jpegBuf != NULL) {
		WebBridgeMemBlock::Destroy(m_jpegBuf);
		m_jpegBuf = NULL;
	}
}

void TakePictureTask::Cancel(bool abort)
{
	if (m_job.get() != NULL)
		m_job->Cancel();
	WebBridgeDialogTask::Cancel(abort);
}

CommonDialogBase *TakePictureTask::CreateDialog()
{
	m_jpegBuf = WebBridgeMemBlock::Create(
		"SceSecondScreenCameraJpeg", 1, CameraImportDialog::GetJpegBufferSize());
	if (m_jpegBuf == NULL)
		return NULL;
	return CameraImportDialog::Create(m_jpegBuf);
}

void TakePictureTask::OnDialogSuccess()
{
	CameraImportDialog *dlg = static_cast<CameraImportDialog *>(m_dialog);
	SceSize outSize = dlg->GetOutputSize();
	ImageExportInfo info = dlg->GetImageInfo();
	delete m_dialog;
	m_dialog = NULL;

	m_job = EnqueueExportMemJob(
		m_jpegBuf, outSize, info, m_reduction, (uint32_t)m_maxSize,
		m_view, string("scePsApp2ndScreenEx.setResultForTakePicture2"),
		OnExportFinished, this);
	if (m_job.get() == NULL)
		FinishWithError(-1);
}

void TakePictureTask::OnExportFinished(WebBridgeJobItem *, void *userdata, int result)
{
	static_cast<TakePictureTask *>(userdata)->FinishWithError(result);
}

WebBridgeTask *CreateTakePictureTask(WebBridge *bridge, WebView *view, bool reduction, int maxSize)
{
	TakePictureTask *task = new TakePictureTask(bridge, view, reduction, maxSize);
	if (task == NULL) {
		WebBridgeTask::SendError(view, string("scePsApp2ndScreenEx.setResultForTakePicture2"), -1);
		return NULL;
	}
	if (task->Start())
		return task;
	delete task;
	return NULL;
}

/* ---------- SelectPhotoTask ---------- */

class SelectPhotoTask : public WebBridgeDialogTask {
public:
	SelectPhotoTask(WebBridge *bridge, WebView *view, bool reduction, int maxSize)
		: WebBridgeDialogTask(bridge, view, "scePsApp2ndScreenEx.setResultForSelectPhoto2"),
		  m_reduction(reduction), m_maxSize(maxSize)
	{
	}

	virtual ~SelectPhotoTask();
	virtual void Cancel(bool abort);
	virtual CommonDialogBase *CreateDialog();
	virtual void OnDialogSuccess();

	static void OnExportFinished(WebBridgeJobItem *, void *userdata, int result);

	bool m_reduction;
	int m_maxSize;
	string m_filePath;
	string m_photoTitle;
	SharedPtr<JobItem> m_job;
};

SelectPhotoTask::~SelectPhotoTask()
{
}

void SelectPhotoTask::Cancel(bool abort)
{
	if (m_job.get() != NULL)
		m_job->Cancel();
	WebBridgeDialogTask::Cancel(abort);
}

CommonDialogBase *SelectPhotoTask::CreateDialog()
{
	return PhotoImportDialog::Create();
}

void SelectPhotoTask::OnDialogSuccess()
{
	PhotoImportDialog *dlg = static_cast<PhotoImportDialog *>(m_dialog);
	string filePath(dlg->GetFileName());
	ImageExportInfo info = dlg->GetImageInfo();
	delete m_dialog;
	m_dialog = NULL;

	m_job = EnqueueExportFileJob(
		filePath, info, m_reduction, (uint32_t)m_maxSize,
		m_view, string("scePsApp2ndScreenEx.setResultForSelectPhoto2"),
		OnExportFinished, this);
	if (m_job.get() == NULL)
		FinishWithError(-1);
}

void SelectPhotoTask::OnExportFinished(WebBridgeJobItem *, void *userdata, int result)
{
	static_cast<SelectPhotoTask *>(userdata)->FinishWithError(result);
}

WebBridgeTask *CreateSelectPhotoTask(WebBridge *bridge, WebView *view, bool reduction, int maxSize)
{
	SelectPhotoTask *task = new SelectPhotoTask(bridge, view, reduction, maxSize);
	if (task == NULL) {
		WebBridgeTask::SendError(view, string("scePsApp2ndScreenEx.setResultForSelectPhoto2"), -1);
		return NULL;
	}
	if (task->Start())
		return task;
	delete task;
	return NULL;
}
