enable_language(CXX)
# ScePartyMemberListPlugin (vs0:sys/external/party_member_list.suprx), built by Sony
# with SNC 3.57 in C++: PAF party member selection plugin used by invitation dialog.
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/lowlayer/src/shell_svc/exports.yml
)
psp2_module(vs0_sys_external_party_member_list KIND user COMPILER snc SOURCES
	party_member_list_module.cpp
	pml_trace.cpp
	pml_gui_state_machine.cpp
	pml_gui_state_machine_sm.cpp
	pml_plugin.cpp
	pml_avatar_loader.cpp
	pml_party_lib_wrapper.cpp
	pml_observable.cpp
	pml_list_gui.cpp
	pml_message_dialog.cpp
	party_invitelist_client.cpp
	pml_locale_format.cpp
	../np/np_community/np_community.c
	../np/np_community/np_community_profile.c
	../../../../../sys/sdk/target/src/libsnc/unwind_pr0.c
	../../../../../sys/sdk/target/src/libsnc/unwind_pr1.c
)
target_include_directories(vs0_sys_external_party_member_list PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
)
target_compile_definitions(vs0_sys_external_party_member_list PRIVATE PSP2_STRIP_UNUSED)
target_link_options(vs0_sys_external_party_member_list PRIVATE -Wl,--gc-sections)
