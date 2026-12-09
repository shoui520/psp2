enable_language(CXX)
# SceCalendarDialogPlugin (vs0:sys/external/libcdlg_calendar_review.suprx), built by Sony
# with SNC 3.57 in C++: calendar event review common dialog plugin, iCalendar/libical,
# CalDAV/Google/NSX sync engine, and calendar.db SQLite DAO.
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/app/common/src/dbutil/exports.yml
	sys/internal/usermode/src/bXCe/exports.yml
	vsh/app/common/src/libical/libicalss/exports.yml
	sys/internal/usermode/src/common_gui_dialog/exports.yml
	vsh/app/shell/src/trigger_util/exports.yml
	sys/internal/usermode/src/dbrecovery_utility/exports.yml
)

set(CALREV_LIBICAL_DIR "${PSP2_SRC}/vsh/app/common/src/libical")
set(CALREV_LIBICAL_CONTRIB "${PSP2_SRC}/contrib/sce-libical-0.48")
set(CALREV_LIBICAL_PATCH "${CALREV_LIBICAL_DIR}/libical-0.48-sce.patch")
set(CALREV_LIBICAL_PATCHED "${CMAKE_BINARY_DIR}/calrev-sce-libical-0.48-patched")

file(MD5 "${CALREV_LIBICAL_PATCH}" calrev_libical_patch_md5)
set(calrev_libical_patch_stamp "")
if(EXISTS "${CALREV_LIBICAL_PATCHED}/.patched")
	file(READ "${CALREV_LIBICAL_PATCHED}/.patched" calrev_libical_patch_stamp)
endif()
if(NOT calrev_libical_patch_stamp STREQUAL calrev_libical_patch_md5)
	file(REMOVE_RECURSE "${CALREV_LIBICAL_PATCHED}")
	file(MAKE_DIRECTORY "${CALREV_LIBICAL_PATCHED}/include/libical" "${CALREV_LIBICAL_PATCHED}/src/libical")
	file(GLOB calrev_libical_inc_h "${CALREV_LIBICAL_CONTRIB}/include/libical/*.h")
	file(COPY ${calrev_libical_inc_h} DESTINATION "${CALREV_LIBICAL_PATCHED}/include/libical")
	file(GLOB calrev_libical_src_h "${CALREV_LIBICAL_CONTRIB}/src/libical/*.h")
	file(COPY ${calrev_libical_src_h}
		"${CALREV_LIBICAL_CONTRIB}/src/libical/icaltime.c"
		"${CALREV_LIBICAL_CONTRIB}/src/libical/icalcomponent.c"
		DESTINATION "${CALREV_LIBICAL_PATCHED}/src/libical")
	execute_process(COMMAND patch -s -p1 -d "${CALREV_LIBICAL_PATCHED}" -i "${CALREV_LIBICAL_PATCH}"
		RESULT_VARIABLE calrev_libical_patch_rc ERROR_VARIABLE calrev_libical_patch_err)
	if(NOT calrev_libical_patch_rc EQUAL 0)
		message(FATAL_ERROR "calrev libical SCE patch failed: ${calrev_libical_patch_err}")
	endif()
	file(WRITE "${CALREV_LIBICAL_PATCHED}/.patched" "${calrev_libical_patch_md5}")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CALREV_LIBICAL_PATCH}")

psp2_module(vs0_sys_external_libcdlg_calendar_review KIND user COMPILER snc SOURCES
	src/calendar_review_dialog_plugin.cpp
	src/calrev_ui_pages.cpp
	src/calrev_ical_bridge.cpp
	src/calrev_database.cpp
	src/calrev_sync_caldav.cpp
	src/calrev_np_util.cpp
	../photoreview_dialog/src/gui_dialog.cpp
	../photoreview_dialog/src/dialog_page.cpp
	../photoreview_dialog/src/event_dispatcher.cpp
	../photoreview_dialog/src/plugin_app.cpp
	${CALREV_LIBICAL_PATCHED}/src/libical/icalcomponent.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icalderivedparameter.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icalderivedproperty.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icalderivedvalue.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icalduration.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icalenums.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icalerror.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icallangbind.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icalmemory.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icalparameter.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icalparser.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icalperiod.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icalproperty.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icalrecur.c
	${CALREV_LIBICAL_PATCHED}/src/libical/icaltime.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icaltimezone.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icaltypes.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icaltz-util.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icalvalue.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/pvl.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/caldate.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icalarray.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icalattach.c
	${CALREV_LIBICAL_DIR}/libical_time.c
	${CALREV_LIBICAL_DIR}/libical_sce.cpp
	${CALREV_LIBICAL_DIR}/libical_libc.c
	../../../../sys/sdk/target/src/sha1/libsha1.c
	../../../app/shell/src/filelist/basic_segment_source.cpp
	../../../app/shell/src/filelist/basic_visualizer.cpp
	../../../app/shell/src/filelist/null_cell_source.cpp
	../../../app/shell/popup_list.cpp
	../msg_dialog/msg_dialog_util.cpp
	../../../../sys/sdk/target/src/libsnc/aeabi_div0.c
	../../../../sys/sdk/target/src/libsnc/i32ops.c
	../../../../sys/sdk/target/src/libsnc/i64ops.c
	../../../../sys/sdk/target/src/libsnc/unwind_pr0.c
	../../../../sys/sdk/target/src/libsnc/unwind_pr1.c
)

target_include_directories(vs0_sys_external_libcdlg_calendar_review PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/sys/internal/include"
	"${PSP2_SRC}/sys/internal/usermode/src"
	"${PSP2_SRC}/sys/sdk/target/include"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/vsh/app/shell/src"
	"${PSP2_SRC}/vsh/app/common/src/sqlite_sdk"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
	"${CALREV_LIBICAL_DIR}"
	"${CALREV_LIBICAL_PATCHED}/include"
	"${CALREV_LIBICAL_PATCHED}/include/libical"
	"${CALREV_LIBICAL_PATCHED}/src/libical"
	"${CALREV_LIBICAL_CONTRIB}/include"
	"${CALREV_LIBICAL_CONTRIB}/include/libical"
	"${CALREV_LIBICAL_CONTRIB}/src/libical"
)
target_compile_definitions(vs0_sys_external_libcdlg_calendar_review PRIVATE
	PSP2_STRIP_UNUSED
	HAVE_CONFIG_H
	SCE_PLATFORM
	NDEBUG
)
target_link_options(vs0_sys_external_libcdlg_calendar_review PRIVATE -Wl,--gc-sections)

set_source_files_properties(
	../../../app/shell/popup_list.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=0"
	COMPILE_DEFINITIONS "POPUP_LIST_CDLG_HASHES;POPUP_LIST_INLINE_COL_DTOR;PAF_HANDLER_NOINLINE_CB;PAF_IDPARAM_NOINLINE_DEFAULT"
)
set_source_files_properties(
	../../../../sys/sdk/target/src/sha1/libsha1.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-ffunction-sections"
)
