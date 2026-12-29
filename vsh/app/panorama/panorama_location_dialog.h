/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): retry/cancel confirmation dialog.
 */
#ifndef PANORAMA_LOCATION_DIALOG_H
#define PANORAMA_LOCATION_DIALOG_H

#include <scetypes.h>
#include <vsh/cdlg/src/photoreview_dialog/src/gui_dialog.h>

class GuiRetryDialog : public GuiDialog {
public:
	GuiRetryDialog();
	virtual ~GuiRetryDialog();

	virtual int Open(const GuiDialogParam &param);
	virtual void OnResult(SceInt32 value, SceInt32 button);
};

#endif /* PANORAMA_LOCATION_DIALOG_H */
