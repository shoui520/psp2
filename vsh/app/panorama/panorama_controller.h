/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): main controller (PanoramaController).
 */
#ifndef PANORAMA_CONTROLLER_H
#define PANORAMA_CONTROLLER_H

#include <stdint.h>
#include <plugin.h>
#include <std/string>
#include <vsh/cdlg/src/cameraimport_dialog/src/camera_core.h>
#include <vsh/cdlg/src/photoreview_dialog/src/event_dispatcher.h>
#include <vsh/cdlg/src/photoreview_dialog/src/gui_dialog.h>
#include "panorama_camera_page.h"
#include "panorama_settings.h"

class PanoramaController : public EventListener, public EventDispatcher, public CameraCoreListener {
public:
	PanoramaController(paf::Plugin *plugin);
	virtual ~PanoramaController();

	virtual void OnEvent(EventDispatcher *sender, int32_t event, void *arg);
	virtual void OnCameraEvent(int event, int arg, int result);

	int Initialize(paf::Plugin *plugin, PanoramaSettings *settings);
	int SetCommand(const paf::string &command);
	int Open(const paf::string &command);
	int Close(paf::Plugin *plugin);
	int Terminate(paf::Plugin *plugin);
	int ResetCamera();
	int ResetSettings(PanoramaSettings *settings);

private:
	void OnPageEvent(int32_t event, void *arg);
	void ShowExportError(int errorCode);
	void ShowError(int errorCode);

	paf::Plugin *m_plugin;
	int m_reserved;
	PanoramaCameraPage m_cameraPage;
	GuiMessageDialog m_messageDialog;
	GuiImageDialog m_imageDialog;
	PanoramaSettings *m_settings;
	bool m_launched;
	uint32_t m_flags;
};

#endif /* PANORAMA_CONTROLLER_H */
