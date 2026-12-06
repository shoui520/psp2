/*
 * SceCompatDialogPlugin (vs0:sys/external/libcdlg_compat.suprx):
 * Standalone CommonGuiDialog popups for modes 2..8 (0x81026292..0x81027AEA).
 */
#ifndef COMPAT_DIALOGS_H
#define COMPAT_DIALOGS_H

#include <scetypes.h>
#include <versatileparam/idparam.h>

static const paf::IDParam kCompatDialogSharedIds[11] = {
	paf::IDParam(0xE605C570u),
	paf::IDParam(0x4B17F812u),
	paf::IDParam(0xAD402B43u),
	paf::IDParam(0x147AEFFBu),
	paf::IDParam(0xF48E0C1Eu),
	paf::IDParam(0x07F40832u),
	paf::IDParam(0xDAE47455u),
	paf::IDParam(0x1D92234Au),
	paf::IDParam(0x1DB888B8u),
	paf::IDParam(0xF67ACA92u),
	paf::IDParam(0x74FB776Du),
};

void CompatShowErrorDialog(SceInt32 errorCode);
void CompatShowInfoDialog(SceInt32 mode);
void CompatShowMessageDialog(void);
void CompatShowManualConfirmDialog(void);
void CompatShowNoticeConfirmDialog(void);
void CompatShowDisconnectDialog(void);

#endif /* COMPAT_DIALOGS_H */
