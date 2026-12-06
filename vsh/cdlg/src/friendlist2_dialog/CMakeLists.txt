enable_language(CXX)
# SceFriendList2DialogPlugin (vs0:sys/external/libcdlg_friendlist2.suprx), built by Sony with
# SNC 3.57 in C++: the friend list 2 dialog's plugin and embedded SceFriendSelect / SceFriendLib.
set(MODULE_IMPORT_NAMES vsh/paf/fw/3.650.011-CEX.exports.yml)
psp2_module(vs0_sys_external_libcdlg_friendlist2 KIND user COMPILER snc SOURCES
	src/friendlist2_dialog_plugin.cpp
	../../../../sys/internal/usermode/src/friend_select/friend_select_module.cpp
	../../../../sys/internal/usermode/src/friend_select/friend_select_app.cpp
	../../../../sys/internal/usermode/src/friend_select/friend_select_webapi.cpp
	../../../../sys/internal/usermode/src/friend_select/friend_select_ui.cpp
	../../../../sys/internal/usermode/src/friend_select/friend_select_item.cpp
	../../../../sys/internal/usermode/src/friend_select/friend_lib_list.cpp
	../../../../sys/internal/usermode/src/friend_select/friend_lib_core.cpp
	../../../../sys/internal/usermode/src/friend_select/friend_lib_update_button.cpp
	../../../../sys/internal/usermode/src/friend_select/friend_lib_http.cpp
	../../../../sys/internal/usermode/src/friend_select/popup_list_view.cpp
	../../../../sys/sdk/target/src/libsnc/unwind_pr0.c
	../../../../sys/sdk/target/src/libsnc/unwind_pr1.c
)
target_include_directories(vs0_sys_external_libcdlg_friendlist2 PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
)
# Sony linked with psp2ld --strip-unused: a section per SNC function, and --gc-sections
target_compile_definitions(vs0_sys_external_libcdlg_friendlist2 PRIVATE
	PSP2_STRIP_UNUSED
	FRIEND_SELECT_EMBEDDED
)
target_compile_options(vs0_sys_external_libcdlg_friendlist2 PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-Xautoinlinesize=0>)
target_link_options(vs0_sys_external_libcdlg_friendlist2 PRIVATE -Wl,--gc-sections)
