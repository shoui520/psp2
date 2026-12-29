/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): main controller (PanoramaController).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/string>
#include <graphics/color.h>
#include <vsh/cdlg/src/photoreview_dialog/src/input_listener.h>
#include "panorama_controller.h"
#include "panorama_space_sensor.h"

using namespace paf;

#define SCE_PHOTO_EXPORT_ERROR_MEDIA_FULL	((int)0x80101A07)
#define SCE_PHOTO_EXPORT_ERROR_CREATE_FILE	((int)0x80101A08)

#define RCO_MSG_PANORAMIC_CAMERA		0x05DD4218u
#define RCO_MSG_CANNOT_ACCESS_MC		0xC1DD3600u
#define RCO_MSG_COULD_NOT_SAVE_IMAGE		0x640EE6A7u
#define RCO_MSG_MC_FULL				0xE2A2DDCCu
#define RCO_MSG_ERROR_OCCURRED			0xC51AA4A4u
#define RCO_MSG_LOCATION_PERMISSION		0x73360D7Fu
#define RCO_MSG_LOCATION_SETTING_INFO		0xDF706CAAu

#define PANORAMA_CAMERA_PAGE_ID			0xD963B64Au
#define PANORAMA_SETTING_MODE_KEY		"panorama_mode"

PanoramaController::PanoramaController(Plugin *plugin)
	: m_plugin(plugin),
	  m_reserved(0),
	  m_cameraPage(plugin, IDParam("", PANORAMA_CAMERA_PAGE_ID), Plugin::PageOpenParam()),
	  m_settings(NULL),
	  m_launched(false),
	  m_flags(0)
{
}

PanoramaController::~PanoramaController()
{
}

int PanoramaController::Initialize(Plugin *plugin, PanoramaSettings *settings)
{
	CameraCoreInit(this);
	if (plugin != NULL) {
		const wchar_t *msg = plugin->GetString(IDParam("", RCO_MSG_LOCATION_PERMISSION));
		const wchar_t *info = plugin->GetString(IDParam("", RCO_MSG_LOCATION_SETTING_INFO));

		SpaceSensorLocationInit(msg, info);
	}
	m_cameraPage.AddListener(this);
	m_messageDialog.AddListener(this);
	m_settings = settings;
	m_cameraPage.SetSettings(settings);
	m_cameraPage.OnCreate();
	return 0;
}

int PanoramaController::SetCommand(const string &command)
{
	(void)command;
	return 0;
}

int PanoramaController::Open(const string &command)
{
	(void)command;
	m_launched = true;
	if ((m_flags & 1) == 0)
		m_cameraPage.Open();
	return 0;
}

int PanoramaController::Close(Plugin *plugin)
{
	(void)plugin;
	m_launched = false;
	m_cameraPage.Close();
	return 0;
}

int PanoramaController::Terminate(Plugin *plugin)
{
	(void)plugin;
	m_cameraPage.OnDestroy();
	m_cameraPage.RemoveListener(this);
	m_messageDialog.RemoveListener(this);
	SpaceSensorLocationTerm();
	CameraCoreTerm();
	m_settings = NULL;
	return 0;
}

int PanoramaController::ResetCamera()
{
	m_cameraPage.Activate();
	return 0;
}

int PanoramaController::ResetSettings(PanoramaSettings *settings)
{
	if (settings != NULL)
		settings->SetInt(PANORAMA_SETTING_MODE_KEY, 0);
	return 0;
}

void PanoramaController::ShowExportError(int errorCode)
{
	if (m_plugin == NULL)
		return;

	if (errorCode == SCE_PHOTO_EXPORT_ERROR_CREATE_FILE) {
		if (m_imageDialog.IsOpen())
			m_imageDialog.Close();
		GuiDialogParam param(IDParam("", RCO_MSG_CANNOT_ACCESS_MC));

		param.plugin = m_plugin;
		param.headingId = IDParam("", RCO_MSG_PANORAMIC_CAMERA);
		param.standalone = false;
		if (m_imageDialog.Open(param) == 0) {
			m_cameraPage.LockInput();
			LockInputListener();
		}
	} else if (!m_messageDialog.IsOpen()) {
		GuiDialogParam param("");

		param.plugin = m_plugin;
		param.type = errorCode;
		if (errorCode == SCE_PHOTO_EXPORT_ERROR_MEDIA_FULL) {
			param.textId = IDParam(RCO_MSG_MC_FULL);
		} else {
			param.buttonCount = 1;
			param.textId = IDParam(RCO_MSG_COULD_NOT_SAVE_IMAGE);
		}
		if (param.buttonCount == 1 || param.textId.m_idhash == RCO_MSG_ERROR_OCCURRED)
			param.option.flags = 1;
		if (m_messageDialog.Open(param) == 0) {
			m_cameraPage.LockInput();
			LockInputListener();
		}
	}
}

void PanoramaController::ShowError(int errorCode)
{
	if (m_plugin == NULL || m_messageDialog.IsOpen())
		return;

	GuiDialogParam param("");

	param.plugin = m_plugin;
	param.type = errorCode;
	param.buttonCount = 1;
	param.option.flags = 1;
	param.textId = IDParam(RCO_MSG_ERROR_OCCURRED);
	if (m_messageDialog.Open(param) == 0) {
		m_cameraPage.LockInput();
		LockInputListener();
	}
}

void PanoramaController::OnPageEvent(int32_t event, void *arg)
{
	switch (event) {
	case 1:
		if (arg != NULL) {
			int errorCode = *((int *)arg + 2);

			if (errorCode < 0)
				ShowExportError(errorCode);
		}
		break;
	case 5:
		Notify(0, NULL);
		break;
	case 6:
		Notify(1, NULL);
		break;
	default:
		break;
	}
}

void PanoramaController::OnEvent(EventDispatcher *sender, int32_t event, void *arg)
{
	if (sender == &m_cameraPage) {
		OnPageEvent(event, arg);
	} else if (sender == &m_messageDialog) {
		switch (event) {
		case GUI_DIALOG_EVENT_CLOSED:
		case 0:
			m_cameraPage.UnlockInput();
			UnlockInputListener();
			break;
		default:
			break;
		}
	}
}

void PanoramaController::OnCameraEvent(int event, int arg, int result)
{
	(void)arg;
	if (event == CAMERA_CORE_EVENT_DEVICE_ERROR && result != 0)
		ShowError(result);
}
