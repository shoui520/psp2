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
	src/calendar_review_dialog.cpp
	src/calendar_review_view.cpp
	src/avatar_model.cpp
	src/calendar_review_model_manager.cpp
	src/calendar_review_model.cpp
	src/calendar_schedule_list.cpp
	src/calendar_select_view.cpp
	src/calendar_view_base.cpp
	src/schedule_detail_view.cpp
	src/schedule_list_view.cpp
	../photoreview_dialog/src/gui_dialog.cpp
	../photoreview_dialog/src/input_listener.cpp
	../photoreview_dialog/src/dialog_page.cpp
	../photoreview_dialog/src/plugin_app.cpp
	src/calendar_color_util.cpp
	src/calendar_date_util.cpp
	src/calendar_review_jobs.cpp
	src/schedule_list_visualizer.cpp
	src/content_image_job.cpp
	../msg_dialog/msg_dialog_util.cpp
	src/calendar_date_str_util.cpp
	src/calendar_collection.cpp
	src/calendar_filter.cpp
	src/calendar_list.cpp
	src/calendar_module_loader.cpp
	src/cal_heap_string.cpp
	src/calendar_system_info.cpp
	src/calendar_rtc_util.cpp
	src/calendar_alarm.cpp
	src/calendar_schedule.cpp
	src/calendar_filter_impl.cpp
	../photoreview_dialog/src/event_dispatcher.cpp
	src/calendar_ical_serializer.cpp
	src/calendar_ics_parser.cpp
	src/calendar_core_manager.cpp
	src/calendar_core_proxy.cpp
	src/calendar_core_impl.cpp
	src/calendar_utility_factory.cpp
	src/calendar_nsx_log_url_base.cpp
	src/calendar_nsx_cal_event_url.cpp
	src/calendar_nsx_log_event_url.cpp
	src/calendar_np_session_id.cpp
	src/calendar_account.cpp
	src/calendar_datetime.cpp
	src/calendar_storage_proxy.cpp
	src/calendar_storage_impl.cpp
	src/calendar_tz_util.cpp
	src/cal_rtc_tz_table.cpp
	src/calendar_schedule_map.cpp
	src/calendar_caldav_collection_dao.cpp
	src/calendar_caldav_client.cpp
	src/calendar_caldav_request_builder.cpp
	src/calendar_caldav_response_parser.cpp
	src/calendar_db_pool.cpp
	src/calendar_db_holder.cpp
	src/calendar_np_util.cpp
	src/calendar_url_query_builder.cpp
	src/calendar_http_icon.cpp
	src/calendar_http_downloader.cpp
	src/calendar_log_sender_locator.cpp
	src/calendar_dao_factory.cpp
	src/calendar_caldav_schedule_dao.cpp
	src/calendar_local_schedule_dao.cpp
	src/calendar_notification_mgr.cpp
	src/calendar_notification_dao.cpp
	src/calendar_app_auth_checker.cpp
	src/calendar_account_auth_locator.cpp
	src/calendar_account_auth_mgr.cpp
	src/calendar_auth_handler_factory.cpp
	src/calendar_basic_auth.cpp
	src/calendar_oauth2_auth.cpp
	src/calendar_url_sync_helper.cpp
	src/calendar_collection_dao_base.cpp
	src/calendar_collection_cache.cpp
	src/calendar_local_collection_dao.cpp
	src/calendar_google_collection_dao.cpp
	src/calendar_caldav_sax_handler.cpp
	src/calendar_google_schedule_dao.cpp
	src/calendar_sql_util.cpp
	src/calendar_icon_image_dao.cpp
	src/calendar_db_handle.cpp
	src/calendar_db_connection_pool.cpp
	src/calendar_google_api_client.cpp
	src/calendar_log_sender.cpp
	src/calendar_schedule_dao_locator.cpp
	src/calendar_schedule_dao_base.cpp
	src/calendar_schedule_dao_sql.cpp
	src/calendar_notification_base.cpp
	src/calendar_nsx_catalog.cpp
	src/calendar_nsx_xml_parser.cpp
	src/calendar_account_dao.cpp
	src/calendar_account_dao_impl.cpp
	src/calendar_google_oauth2.cpp
	src/calendar_collection_dao_locator.cpp
	src/calendar_db_validator.cpp
	src/calendar_day_color_map.cpp
	src/calendar_dao_base.cpp
	src/calendar_schedule_row_mapper.cpp
	src/calendar_schedule_query_param.cpp
	src/calendar_collection_dao.cpp
	src/calendar_value_cipher.cpp
	src/calendar_log_tmp_dao.cpp
	src/calendar_log_sender_dao.cpp
	src/calendar_schedule_dao_sql_base.cpp
	src/calendar_nsx_sax_handler.cpp
	${CALREV_LIBICAL_PATCHED}/src/libical/icalcomponent.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icalderivedparameter.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icalderivedproperty.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icalderivedvalue.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icalduration.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icalerror.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icallangbind.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icalmemory.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icalparameter.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icalperiod.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icalproperty.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icalrecur.c
	${CALREV_LIBICAL_PATCHED}/src/libical/icaltime.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icaltimezone.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icaltypes.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icaltz-util.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icalvalue.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/pvl.c
	${CALREV_LIBICAL_DIR}/libical_time.c
	${CALREV_LIBICAL_DIR}/libical_sce.cpp
	${CALREV_LIBICAL_DIR}/libical_libc.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/caldate.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icalarray.c
	${CALREV_LIBICAL_CONTRIB}/src/libical/icalattach.c
	../tw_login_dialog/tw_lx_util.cpp
	../tw_login_dialog/tw_lx_variant.cpp
	../twitter_dialog/tw_lx_json.cpp
	../../../../sys/sdk/target/src/sha1/libsha1.c
	../../../../sys/internal/kernel/src/sysmem/sha1_transform.S
	../../../app/shell/src/filelist/basic_segment_source.cpp
	../../../app/shell/src/filelist/basic_visualizer.cpp
	../../../app/shell/src/filelist/null_cell_source.cpp
	../../../app/shell/popup_list.cpp
	../../../app/common/src/dbrecovery_plugin/value_cipher.cpp
	../../../app/common/src/dbrecovery_plugin/aes_cipher.cpp
	../../../app/common/src/dbrecovery_plugin/block_cipher.cpp
	../../../app/common/src/np/np_community/np_community.c
	../../../app/common/src/np/np_community/np_community_profile.c
	../../../../sys/sdk/target/src/base64/base64.c
	../../../../sys/sdk/target/src/aes/aes.S
	../../../../sys/sdk/target/src/aes/libaes.c
	../../../../sys/sdk/target/src/libSceVshBridge_stub/vshbridge_sbl_stub.c
	src/vshbridge_rtc_conf_stub.c
	../../../../sys/sdk/target/src/libSceSysmodule_stub/sysmodule_internal_arg.c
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
	"${PSP2_SRC}/vsh/app/common/src/np/np_community"
	"${PSP2_SRC}/vsh/app/shell"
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
target_link_options(vs0_sys_external_libcdlg_calendar_review PRIVATE
	-Wl,--gc-sections
	-Wl,--undefined=sceBase64Decoder
	-Wl,--undefined=vshRtcSetCurrentTick
	-Wl,--undefined=vshAppMgrSystemParamDateTimeSetConf
	-Wl,--undefined=_ZN12CalDavClient5ResetEv
	-Wl,--undefined=_ZN20CalendarNpAuthHelper11ExecuteAuthEv
	-Wl,--undefined=sceSha1BlockInit
	-Wl,--undefined=sceSysmoduleUnloadModuleInternalWithArgUser
	-Wl,--undefined=_ZN27ICalendarAppAuthCheckerImplD0Ev
)

set_source_files_properties(
	../../../app/shell/popup_list.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=0"
	COMPILE_DEFINITIONS "POPUP_LIST_CDLG_HASHES;POPUP_LIST_INLINE_COL_DTOR;PAF_HANDLER_NOINLINE_CB;PAF_IDPARAM_NOINLINE_DEFAULT;PAF_IDPARAM_NOINLINE_HASH;PAF_WIDGET_NOINLINE_HIDE"
)
set_source_files_properties(
	src/calendar_review_view.cpp
	PROPERTIES COMPILE_DEFINITIONS "PAF_VECTOR_INLINE_WSTRING_DTOR"
)
set_source_files_properties(
	src/calendar_review_dialog_plugin.cpp
	PROPERTIES COMPILE_DEFINITIONS "PAF_STRING_NOINLINE_APPEND"
)
set_source_files_properties(
	src/calendar_ical_serializer.cpp
	PROPERTIES COMPILE_DEFINITIONS "PAF_STRING_NOINLINE_APPEND;PAF_VECTOR_NOINLINE_ASSIGN_STRING"
)
set_source_files_properties(
	src/calendar_schedule_list.cpp
	src/calendar_alarm.cpp
	PROPERTIES COMPILE_DEFINITIONS "PAF_VECTOR_O2_ITER_DTOR"
)
set_source_files_properties(
	../../../app/shell/src/filelist/basic_segment_source.cpp
	PROPERTIES COMPILE_DEFINITIONS "FILELIST_NULL_CELL_STATIC_PTR"
)
set_source_files_properties(
	src/calendar_url_query_builder.cpp
	src/calendar_schedule_dao_sql.cpp
	PROPERTIES COMPILE_DEFINITIONS "PAF_VECTOR_NOINLINE_ASSIGN_STRING"
)
set_source_files_properties(
	src/calendar_nsx_sax_handler.cpp
	PROPERTIES COMPILE_DEFINITIONS "PAF_MAP_NOINLINE_INDEX"
)
set_source_files_properties(
	src/calendar_schedule_map.cpp
	PROPERTIES COMPILE_DEFINITIONS "PAF_TREE_NOINLINE_LOWER_BOUND"
)
set_source_files_properties(
	../../../../sys/sdk/target/src/sha1/libsha1.c
	../../../../sys/sdk/target/src/aes/libaes.c
	../../../../sys/sdk/target/src/base64/base64.c
	../../../../sys/sdk/target/src/libSceVshBridge_stub/vshbridge_sbl_stub.c
	src/vshbridge_rtc_conf_stub.c
	../../../../sys/sdk/target/src/libSceSysmodule_stub/sysmodule_internal_arg.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections"
)
# libSceAes as Sony built it: GCC -O3 with loop prefetching and no memcpy loop distribution.
set_property(SOURCE ../../../../sys/sdk/target/src/aes/libaes.c APPEND PROPERTY COMPILE_OPTIONS
	-O3 -fprefetch-loop-arrays -fno-tree-loop-distribute-patterns)
set_source_files_properties(
	../../../app/common/src/dbrecovery_plugin/value_cipher.cpp
	PROPERTIES COMPILE_DEFINITIONS VALUE_CIPHER_WITH_DECRYPT
)
set_source_files_properties(
	../../../../sys/internal/kernel/src/sysmem/sha1_transform.S
	../../../../sys/sdk/target/src/aes/aes.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
)
set_source_files_properties(
	../../../app/shell/src/filelist/null_cell_source.cpp
	PROPERTIES COMPILE_DEFINITIONS FILELIST_NULL_CELL_GET_VISUAL_SIZE
)
set_source_files_properties(
	src/calendar_core_impl.cpp
	src/calendar_account_dao_impl.cpp
	src/calendar_caldav_collection_dao.cpp
	src/calendar_storage_impl.cpp
	PROPERTIES COMPILE_OPTIONS "-O0"
	COMPILE_DEFINITIONS "PAF_SHARED_PTR_EXACT_O0;PAF_VECTOR_EXACT_ITERATOR;PAF_V4_INLINE_SETTERS;_SCE_ATOMIC_DEFAULT_ACQREL;DBUTIL_RESULT_GET_ROW_COUNT;DBUTIL_REFPTR_CHECK_NULL"
)
set_source_files_properties(
	src/calendar_date_util.cpp
	src/calendar_schedule.cpp
	src/calendar_tz_util.cpp
	src/calendar_review_view.cpp
	src/avatar_model.cpp
	src/calendar_review_model.cpp
	src/schedule_detail_view.cpp
	src/schedule_list_view.cpp
	src/schedule_list_visualizer.cpp
	src/calendar_review_jobs.cpp
	src/calendar_module_loader.cpp
	src/calendar_icon_image_dao.cpp
	src/calendar_log_sender.cpp
	src/calendar_notification_mgr.cpp
	src/calendar_account_auth_mgr.cpp
	src/calendar_google_api_client.cpp
	src/calendar_google_collection_dao.cpp
	src/calendar_collection_dao.cpp
	src/calendar_schedule_dao_sql.cpp
	src/calendar_schedule_map.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=10"
)
set_source_files_properties(
	src/calendar_filter_impl.cpp
	src/calendar_app_auth_checker.cpp
	src/calendar_oauth2_auth.cpp
	src/calendar_google_oauth2.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=0"
)
set_source_files_properties(
	../twitter_dialog/tw_lx_json.cpp
	PROPERTIES COMPILE_DEFINITIONS "TW_LX_USE_HEAP_ALLOC;TW_LX_JSON_PARSE_BUFFER"
)
set_source_files_properties(
	src/calendar_google_oauth2.cpp
	src/calendar_google_api_client.cpp
	PROPERTIES COMPILE_DEFINITIONS "TW_LX_JSON_PARSE_BUFFER;TW_LX_JSON_DEFAULT_ARRAY_CB"
)
set_source_files_properties(
	../tw_login_dialog/tw_lx_util.cpp
	PROPERTIES COMPILE_DEFINITIONS TW_LX_USE_HEAP_ALLOC
)
set_source_files_properties(
	../tw_login_dialog/tw_lx_variant.cpp
	PROPERTIES COMPILE_DEFINITIONS "TW_LX_USE_HEAP_ALLOC;TW_LX_NOINLINE_STRING_CTOR"
)
