enable_language(CXX)
# SceAuthPlugin (vs0:vsh/common/auth_plugin.suprx), built by Sony with SNC 3.57 in C++:
# parental control and screen lock 4-digit passcode UI plugin.
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	sys/internal/usermode/src/common_gui_dialog/exports.yml
)
psp2_module(vs0_vsh_common_auth_plugin KIND user COMPILER snc SOURCES
	module.cpp
	auth_plugin.cpp
	auth_controller.cpp
	change_passcode_controller.cpp
	verify_passcode_controller.cpp
	set_passcode_controller.cpp
	parental_passcode_model.cpp
	screen_lock_passcode_model.cpp
	auth_view.cpp
	dialog_auth_view.cpp
	page_auth_view.cpp
	${PSP2_SRC}/vsh/cdlg/src/msg_dialog/msg_dialog_util.cpp
	passcode_model.cpp
	${PSP2_SRC}/vsh/app/shell/shell_regmgr_error.cpp
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i64ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i32ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr1.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/aeabi_div0.c
)
target_include_directories(vs0_vsh_common_auth_plugin BEFORE PRIVATE
	"${PSP2_SRC}/vsh/paf/include" "${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/cdlg/src/msg_dialog")
# Sony linked with psp2ld --strip-unused: a section per SNC function, and --gc-sections
target_compile_definitions(vs0_vsh_common_auth_plugin PRIVATE PSP2_STRIP_UNUSED)
target_link_options(vs0_vsh_common_auth_plugin PRIVATE -Wl,--gc-sections)
set_source_files_properties(auth_plugin.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=0)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i64ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i32ops.c
	PROPERTIES COMPILE_DEFINITIONS "LIBSNC_OMIT_SIGNED_DIVISION;LIBSNC_OMIT_MODULO")
