enable_language(CXX)
# SceNpProfile2DialogPlugin (vs0:sys/external/libcdlg_npprofile2.suprx), built by Sony
# with SNC 3.57 in C++: NP profile common dialog plugin (friend_profile_plugin,
# contacts_pa_plugin, contacts_near_plugin, friends_image_cacheman, grief_report,
# npbasic/impsutility, activity_drawobj, filelist visualizers, appdb, popup_list,
# and SceFriendLib).
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/cdlg/src/cdlg_main/exports.yml
	sys/internal/usermode/src/common_gui_dialog/exports.yml
	sys/internal/usermode/src/activity_db/exports.yml
	vsh/app/common/src/np/activity/exports.yml
	vsh/app/common/src/np/np_common_ps4/exports.yml
	vsh/app/common/src/np/np_webapi/exports.yml
	vsh/app/near/profile/exports.yml
	vsh/app/common/src/dbutil/exports.yml
	vsh/lowlayer/src/shell_svc/exports.yml
)

psp2_module(vs0_sys_external_libcdlg_npprofile2 KIND user COMPILER snc SOURCES
	npprofile2_dialog_plugin.cpp
	npp2_page_base.cpp
	npp2_data_webapi.cpp
	npp2_history_empty.cpp
	npp2_myhistory_empty.cpp
	npp2_session_empty.cpp
	npp2_profile_ui.cpp
	npp2_list_factories.cpp
	npp2_profile_cards.cpp
	${PSP2_SRC}/vsh/app/common/src/np/npbasic/exports.cpp
	${PSP2_SRC}/vsh/app/common/src/np/npbasic/error.cpp
	${PSP2_SRC}/vsh/app/common/src/np/npbasic/ipmi_client.cpp
	${PSP2_SRC}/vsh/app/common/src/np/npbasic/jga_response.cpp
	${PSP2_SRC}/vsh/app/common/src/np/npbasic/setup.cpp
	npp2_flbl_wrapper.cpp
	npp2_flbl_json.cpp
	npp2_jga_reqsys.cpp
	${PSP2_SRC}/vsh/app/common/src/np/npbasic/jga_ipc.cpp
	${PSP2_SRC}/vsh/app/common/src/np/impsutility/raw_message_client.cpp
	${PSP2_SRC}/vsh/app/common/src/np/impsutility_ipc/np_imps_utility_ipc_message_client.cpp
	npp2_grief_report.cpp
	npp2_contacts_near.cpp
	npp2_contacts_pa.cpp
	${PSP2_SRC}/vsh/app/shell/src/activity_drawobj/activity_drawobj.cpp
	${PSP2_SRC}/vsh/app/shell/src/activity_drawobj/activity_shader.cpp
	${PSP2_SRC}/vsh/app/shell/src/activity_drawobj/cg/programs.S
	${PSP2_SRC}/vsh/app/shell/src/filelist/base_activity2_visualizer.cpp
	${PSP2_SRC}/vsh/app/shell/src/filelist/basic_segment_source.cpp
	${PSP2_SRC}/vsh/app/shell/src/filelist/basic_visualizer.cpp
	${PSP2_SRC}/vsh/app/shell/src/filelist/live2_cell_source.cpp
	${PSP2_SRC}/vsh/app/shell/src/filelist/live2_visualizer.cpp
	${PSP2_SRC}/vsh/app/shell/src/filelist/lv1status_activity2_visualizer.cpp
	${PSP2_SRC}/vsh/app/shell/src/filelist/lv2comment_activity_visualizer.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appdb.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appinfo_sclient_g.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appinfo_sclient_impl_g.cpp
	${PSP2_SRC}/vsh/app/shell/popup_list.cpp
	${PSP2_SRC}/vsh/app/shell/shell_text_util.cpp
	${PSP2_SRC}/sys/internal/usermode/src/friend_select/friend_lib_list.cpp
	${PSP2_SRC}/sys/internal/usermode/src/friend_select/friend_lib_core.cpp
	${PSP2_SRC}/sys/internal/usermode/src/friend_select/friend_lib_update_button.cpp
	${PSP2_SRC}/sys/internal/usermode/src/friend_select/friend_lib_http.cpp
	${PSP2_SRC}/sys/sdk/target/src/libSceSysmodule_stub/sysmodule_internal_arg.c
	${PSP2_SRC}/sys/sdk/target/src/md5/md5.S
	${PSP2_SRC}/sys/sdk/target/src/md5/libmd5.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/aeabi_div0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i32ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i64ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr1.c
)

target_include_directories(vs0_sys_external_libcdlg_npprofile2 BEFORE PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
)
target_include_directories(vs0_sys_external_libcdlg_npprofile2 PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/vsh/app/common/src/np"
	"${PSP2_SRC}/vsh/app/shell"
	"${PSP2_SRC}/vsh/app/shell/src"
	"${PSP2_SRC}/vsh/app/shell/src/activity_drawobj"
	"${PSP2_SRC}/vsh/app/shell/src/filelist"
	"${PSP2_SRC}/vsh/app/shell/src/livespace_db"
	"${PSP2_SRC}/sys/internal/include"
	"${PSP2_SRC}/sys/internal/usermode/src"
	"${PSP2_SRC}/sys/sdk/target/src/libSceSysmodule_stub"
	"${PSP2_SRC}/vsh/lowlayer/src"
)

target_compile_definitions(vs0_sys_external_libcdlg_npprofile2 PRIVATE
	PSP2_STRIP_UNUSED
	FRIEND_SELECT_EMBEDDED
	FRIEND_SELECT_INLINE_PAGE_CACHE
	FRIEND_SELECT_USE_SHELL_POPUP_LIST
	POPUP_LIST_INLINE_HELPERS
)
target_link_options(vs0_sys_external_libcdlg_npprofile2 PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=SceIpmi_006EFA9D=_ZN11IpmiWrapper6Client13getBufferSizeEPKNS0_6ConfigE
	-Wl,--defsym=SceIpmi_22625598=_ZN11IpmiWrapper6Client6createEPPS0_PKNS0_6ConfigEPv
	-Wl,--defsym=SceIpmi_9EE9496B=_ZN11IpmiWrapper6Client9getClientEv
	-Wl,--defsym=SceIpmi_B56BAC7F=_ZN11IpmiWrapper6Client7connectEv
	-Wl,--defsym=SceIpmi_B943F5D9=_ZN11IpmiWrapper6Client10disconnectEv
	-Wl,--defsym=SceIpmi_D73C03D2=_ZN11IpmiWrapper6Client7destroyEv
	-Wl,--defsym=_ZN24CommonGuiListDialogParamC1Ev=_ZN24CommonGuiListDialogParamC2Ev
	-Wl,--defsym=_ZN3paf5graph7TextObj17SetStyleAttributeENS0_18TextStyleAttributeEjjb=_ZN3paf5graph7TextObj17SetStyleAttributeENS0_18TextStyleAttributeEjjf
	-Wl,--defsym=_ZN3paf2ui8ListView13SetScrollTypeENS1_10ScrollTypeE=_ZN4npp220ContactsNearSetParamEPN3paf6Plugin10InitParam2E
	-Wl,--defsym=_Z18PopupListViewPopToi=_Z19shellPopupListClosej
	-Wl,--defsym=_Z17PopupListViewPushRK19PopupListViewConfigji=_Z18shellPopupListOpenP19ShellPopupListParamji
)

set_source_files_properties(
	${PSP2_SRC}/sys/internal/usermode/src/friend_select/friend_lib_list.cpp
	${PSP2_SRC}/sys/internal/usermode/src/friend_select/friend_lib_core.cpp
	${PSP2_SRC}/sys/internal/usermode/src/friend_select/friend_lib_update_button.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=0;-include;${CMAKE_CURRENT_SOURCE_DIR}/npp2_friend_dtors.h"
)
set_source_files_properties(
	npp2_profile_cards.cpp
	${PSP2_SRC}/sys/internal/usermode/src/friend_select/friend_lib_http.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=0"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/shell/popup_list.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=0"
	COMPILE_DEFINITIONS "PAF_HANDLER_NOINLINE_TIMEOUT;POPUP_LIST_CDLG_HASHES"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/shell/src/activity_drawobj/activity_drawobj.cpp
	PROPERTIES COMPILE_DEFINITIONS "PAF_GRAPHICS_DRAWOBJ_EFFECT_PATH_H"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/shell/src/activity_drawobj/activity_shader.cpp
	PROPERTIES COMPILE_DEFINITIONS "ACTIVITY_SHADER_CDLG"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/shell/src/filelist/base_activity2_visualizer.cpp
	${PSP2_SRC}/vsh/app/shell/src/filelist/live2_cell_source.cpp
	${PSP2_SRC}/vsh/app/shell/src/filelist/lv2comment_activity_visualizer.cpp
	npp2_contacts_pa.cpp
	PROPERTIES COMPILE_DEFINITIONS "FILELIST_CDLG_NPPROFILE2"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/shell/src/filelist/lv1status_activity2_visualizer.cpp
	PROPERTIES COMPILE_DEFINITIONS "PAF_WIDGET_NOINLINE_HIDE_FLOAT;FILELIST_CDLG_NPPROFILE2"
)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/libSceSysmodule_stub/sysmodule_internal_arg.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/common/src/np/npbasic/setup.cpp
	PROPERTIES COMPILE_DEFINITIONS "module_start=npbasic_module_start;module_stop=npbasic_module_stop"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/shell/shell_text_util.cpp
	PROPERTIES
	COMPILE_DEFINITIONS "SHELL_TEXT_UTIL_FORMAT_NUMBER"
	COMPILE_OPTIONS "-include;${PSP2_SRC}/vsh/paf/include/rtc/rtc.h"
)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/md5/libmd5.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector"
)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/libSceSysmodule_stub/sysmodule_internal_arg.c
	${PSP2_SRC}/sys/sdk/target/src/md5/md5.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
)

include("${PSP2_SRC}/vsh/paf/cg/cg.cmake")
psp2_paf_cg(vs0_sys_external_libcdlg_npprofile2 "${PSP2_SRC}/vsh/app/shell/src/activity_drawobj/cg")
