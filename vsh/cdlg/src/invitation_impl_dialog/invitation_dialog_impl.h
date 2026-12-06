/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * plugin lifecycle declarations.
 */
#ifndef INVITATION_IMPL_DIALOG_H
#define INVITATION_IMPL_DIALOG_H

#include <scetypes.h>
#include <plugin.h>

namespace si_dlg {

class SiDialogApp;

SiDialogApp *GetApp();
void OnPluginInit(paf::Plugin *plugin);
void OnPluginStart(paf::Plugin *plugin);
void OnPluginStop(paf::Plugin *plugin);
void OnPluginExit(paf::Plugin *plugin);

} /* namespace si_dlg */

#endif /* INVITATION_IMPL_DIALOG_H */
