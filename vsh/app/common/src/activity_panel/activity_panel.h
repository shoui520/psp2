/*
 * ActivityPanel shared GXM shaders for user/activity panels.
 * Sony path: app/common/src/activity_panel/
 * Used by np_message_dialog_impl, libcdlg_game_custom_data_impl, libcdlg_invitation_impl.
 */
#ifndef ACTIVITY_PANEL_H
#define ACTIVITY_PANEL_H

#include <common/shared_ptr.h>
#include <graphics/drawobj/plane_obj.h>

void ActivityPanelInit(void);
void ActivityPanelTerm(void);
void ActivityPanelApplyUserPanel(paf::graph::PlaneObj *plane);
paf::common::SharedPtr<paf::graph::Shader> ActivityPanelGetShader(void);
paf::common::SharedPtr<paf::graph::Shader> ActivityPanelGetUserPanelShader(void);

#endif /* ACTIVITY_PANEL_H */
