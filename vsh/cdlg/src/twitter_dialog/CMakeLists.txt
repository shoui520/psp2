enable_language(CXX)
# SceTwitterDialogPlugin (vs0:sys/external/libcdlg_twitter.suprx), built by Sony with SNC 3.57
# in C++: the Twitter tweet common dialog plugin. Its paf imports take libpaf's link names.
set(MODULE_IMPORT_NAMES vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/cdlg/src/npeula_dialog/state_check.imports.yml)
psp2_module(vs0_sys_external_libcdlg_twitter KIND user COMPILER snc SOURCES
	twitter_dialog_plugin.cpp
	twitter_dialog_app.cpp
	twitter_session.cpp
	tweet_page.cpp
	tw_lx_json.cpp
	tw_lx_multipart.cpp
	tw_lx_api.cpp
	tw_appinfo_client.cpp
	tw_appinfo_ipc.cpp
	tw_image_loader.cpp
	../tw_login_dialog/tw_lx_util.cpp
	../tw_login_dialog/tw_lx_node_list.cpp
	../tw_login_dialog/tw_lx_variant.cpp
	../tw_login_dialog/tw_lx_http.cpp
	../tw_login_dialog/tw_lx_oauth.cpp
	../tw_login_dialog/tw_lx_session.cpp
	../tw_login_dialog/tw_dialog_common.cpp
	../msg_dialog/msg_dialog_util.cpp
	../../../../sys/sdk/target/src/hmac/sha1.c
	../../../../sys/sdk/target/src/hmac/libhmac.c
	../../../../sys/sdk/target/src/sha1/libsha1.c
	../../../../sys/internal/kernel/src/sysmem/sha1_transform.S
	../../../../sys/sdk/target/src/libsnc/i64ops.c
	../../../../sys/sdk/target/src/libsnc/i64shr.c
	../../../../sys/sdk/target/src/libsnc/i32ops.c
	../../../../sys/sdk/target/src/libsnc/aeabi_div0.c
	../../../../sys/sdk/target/src/libsnc/unwind_pr0.c
	../../../../sys/sdk/target/src/libsnc/unwind_pr1.c
)
target_include_directories(vs0_sys_external_libcdlg_twitter PRIVATE "${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf")
# Sony linked with psp2ld --strip-unused: a section per SNC function, and --gc-sections
target_compile_definitions(vs0_sys_external_libcdlg_twitter PRIVATE PSP2_STRIP_UNUSED)
target_link_options(vs0_sys_external_libcdlg_twitter PRIVATE -Wl,--gc-sections)
# The SDK's libSceHmac and libSceSha1, which Sony built with GCC and without stack guards
set_source_files_properties(
	../../../../sys/sdk/target/src/hmac/sha1.c
	../../../../sys/sdk/target/src/hmac/libhmac.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector")
set_source_files_properties(
	../../../../sys/sdk/target/src/sha1/libsha1.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-ffunction-sections")
set_source_files_properties(../tw_login_dialog/tw_lx_http.cpp PROPERTIES
	COMPILE_DEFINITIONS TW_LX_USE_HEAP_ALLOC
	COMPILE_OPTIONS "-Xautoinlinesize=28")
set_source_files_properties(
	twitter_session.cpp
	tw_lx_json.cpp
	tw_lx_multipart.cpp
	tw_lx_api.cpp
	../tw_login_dialog/tw_lx_util.cpp
	../tw_login_dialog/tw_lx_node_list.cpp
	../tw_login_dialog/tw_lx_session.cpp
	PROPERTIES COMPILE_DEFINITIONS TW_LX_USE_HEAP_ALLOC)
set_source_files_properties(../tw_login_dialog/tw_lx_variant.cpp PROPERTIES
	COMPILE_DEFINITIONS "TW_LX_USE_HEAP_ALLOC;TW_LX_NOINLINE_STRING_CTOR")
set_source_files_properties(../tw_login_dialog/tw_lx_oauth.cpp PROPERTIES
	COMPILE_DEFINITIONS "TW_LX_USE_HEAP_ALLOC;PAF_MAP_NOINLINE_INDEX")
set_source_files_properties(tweet_page.cpp PROPERTIES
	COMPILE_DEFINITIONS TW_NOINLINE_WSTRING_DTOR)
set_source_files_properties(../../../../sys/internal/kernel/src/sysmem/sha1_transform.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48)
