enable_language(CXX)
# SceCalendarBg (vs0:app/NPXS10092/eboot.bin), built by Sony with SNC 3.57 in C++:
# Calendar background service for periodic/manual schedule sync, LiveArea updates,
# and scheduled reminder incoming dialogs. Shares CalendarCore, libical, and sync
# clients with libcdlg_calendar_review.
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/app/common/src/dbutil/exports.yml
	vsh/app/common/src/bXCe/exports.yml
	vsh/app/common/src/libical/libicalss/exports.yml
	vsh/app/shell/src/trigger_util/exports.yml
	vsh/app/common/src/dbrecovery/utility/exports.yml
)

set(CALBG_CALREV_DIR "${PSP2_SRC}/vsh/cdlg/src/calendar_review_dialog/src")
set(CALBG_LIBICAL_DIR "${PSP2_SRC}/vsh/app/common/src/libical")
set(CALBG_LIBICAL_CONTRIB "${PSP2_SRC}/contrib/sce-libical-0.48")
set(CALBG_LIBICAL_PATCH "${CALBG_LIBICAL_DIR}/libical-0.48-sce.patch")
set(CALBG_LIBICAL_PATCHED "${CMAKE_BINARY_DIR}/calbg-sce-libical-0.48-patched")

file(MD5 "${CALBG_LIBICAL_PATCH}" calbg_libical_patch_md5)
set(calbg_libical_patch_stamp "")
if(EXISTS "${CALBG_LIBICAL_PATCHED}/.patched")
	file(READ "${CALBG_LIBICAL_PATCHED}/.patched" calbg_libical_patch_stamp)
endif()
if(NOT calbg_libical_patch_stamp STREQUAL calbg_libical_patch_md5)
	file(REMOVE_RECURSE "${CALBG_LIBICAL_PATCHED}")
	file(MAKE_DIRECTORY "${CALBG_LIBICAL_PATCHED}/include/libical" "${CALBG_LIBICAL_PATCHED}/src/libical")
	file(GLOB calbg_libical_inc_h "${CALBG_LIBICAL_CONTRIB}/include/libical/*.h")
	file(COPY ${calbg_libical_inc_h} DESTINATION "${CALBG_LIBICAL_PATCHED}/include/libical")
	file(GLOB calbg_libical_src_h "${CALBG_LIBICAL_CONTRIB}/src/libical/*.h")
	file(COPY ${calbg_libical_src_h}
		"${CALBG_LIBICAL_CONTRIB}/src/libical/icaltime.c"
		"${CALBG_LIBICAL_CONTRIB}/src/libical/icalcomponent.c"
		DESTINATION "${CALBG_LIBICAL_PATCHED}/src/libical")
	execute_process(COMMAND patch -s -p1 -d "${CALBG_LIBICAL_PATCHED}" -i "${CALBG_LIBICAL_PATCH}"
		RESULT_VARIABLE calbg_libical_patch_rc ERROR_VARIABLE calbg_libical_patch_err)
	if(NOT calbg_libical_patch_rc EQUAL 0)
		message(FATAL_ERROR "calbg libical SCE patch failed: ${calbg_libical_patch_err}")
	endif()
	file(WRITE "${CALBG_LIBICAL_PATCHED}/.patched" "${calbg_libical_patch_md5}")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CALBG_LIBICAL_PATCH}")

set(CALBG_CRT "${PSP2_SRC}/sys/internal/usermode/src/crt")

psp2_module(vs0_app_NPXS10092_eboot KIND user COMPILER snc SOURCES
	calendar_bg_sync.cpp
	calendar_bg_main.cpp
	calendar_bg_notification.cpp
	calendar_bg_reg_util.cpp
	calendar_bg_date_util.cpp
	calendar_bg_livearea.cpp
	${CALBG_CRT}/crt0_main.c
	${CALBG_CRT}/crt0_start.S
	${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
	${CALBG_CALREV_DIR}/calendar_date_str_util.cpp
	${CALBG_CALREV_DIR}/calendar_collection.cpp
	${CALBG_CALREV_DIR}/calendar_filter.cpp
	${CALBG_CALREV_DIR}/calendar_list.cpp
	${CALBG_CALREV_DIR}/calendar_module_loader.cpp
	${CALBG_CALREV_DIR}/cal_heap_string.cpp
	${CALBG_CALREV_DIR}/calendar_system_info.cpp
	${CALBG_CALREV_DIR}/calendar_rtc_util.cpp
	${CALBG_CALREV_DIR}/calendar_alarm.cpp
	${CALBG_CALREV_DIR}/calendar_schedule.cpp
	${CALBG_CALREV_DIR}/calendar_filter_impl.cpp
	${CALBG_CALREV_DIR}/calendar_schedule_map.cpp
	${CALBG_CALREV_DIR}/calendar_sql_util.cpp
	${CALBG_CALREV_DIR}/calendar_core_manager.cpp
	${CALBG_CALREV_DIR}/calendar_core_proxy.cpp
	calendar_bg_core_impl.cpp
	${CALBG_CALREV_DIR}/calendar_utility_factory.cpp
	${CALBG_CALREV_DIR}/calendar_dao_factory.cpp
	${CALBG_CALREV_DIR}/calendar_notification_mgr.cpp
	${CALBG_CALREV_DIR}/calendar_notification_dao.cpp
	${CALBG_CALREV_DIR}/calendar_nsx_log_url_base.cpp
	${CALBG_CALREV_DIR}/calendar_nsx_cal_event_url.cpp
	${CALBG_CALREV_DIR}/calendar_nsx_log_event_url.cpp
	${CALBG_CALREV_DIR}/calendar_np_session_id.cpp
	${CALBG_CALREV_DIR}/calendar_account.cpp
	${CALBG_CALREV_DIR}/calendar_datetime.cpp
	${CALBG_CALREV_DIR}/calendar_storage_proxy.cpp
	${CALBG_CALREV_DIR}/calendar_storage_impl.cpp
	${CALBG_CALREV_DIR}/calendar_tz_util.cpp
	${CALBG_CALREV_DIR}/cal_rtc_tz_table.cpp
	${CALBG_CALREV_DIR}/calendar_caldav_collection_dao.cpp
	${CALBG_CALREV_DIR}/calendar_caldav_client.cpp
	${CALBG_CALREV_DIR}/calendar_caldav_request_builder.cpp
	${CALBG_CALREV_DIR}/calendar_caldav_response_parser.cpp
	${CALBG_CALREV_DIR}/calendar_db_pool.cpp
	${CALBG_CALREV_DIR}/calendar_db_holder.cpp
	${CALBG_CALREV_DIR}/calendar_np_util.cpp
	${CALBG_CALREV_DIR}/calendar_url_query_builder.cpp
	${CALBG_CALREV_DIR}/calendar_http_icon.cpp
	${CALBG_CALREV_DIR}/calendar_http_downloader.cpp
	${CALBG_CALREV_DIR}/calendar_log_sender_locator.cpp
	${CALBG_CALREV_DIR}/calendar_ical_serializer.cpp
	calendar_bg_ics_parser.cpp
	${CALBG_CALREV_DIR}/calendar_caldav_schedule_dao.cpp
	${CALBG_CALREV_DIR}/calendar_local_schedule_dao.cpp
	${CALBG_CALREV_DIR}/calendar_notification_base.cpp
	${CALBG_CALREV_DIR}/calendar_app_auth_checker.cpp
	${CALBG_CALREV_DIR}/calendar_account_auth_locator.cpp
	${CALBG_CALREV_DIR}/calendar_account_auth_mgr.cpp
	${CALBG_CALREV_DIR}/calendar_auth_handler_factory.cpp
	${CALBG_CALREV_DIR}/calendar_basic_auth.cpp
	${CALBG_CALREV_DIR}/calendar_oauth2_auth.cpp
	${CALBG_CALREV_DIR}/calendar_url_sync_helper.cpp
	${CALBG_CALREV_DIR}/calendar_collection_dao_base.cpp
	${CALBG_CALREV_DIR}/calendar_collection_cache.cpp
	${CALBG_CALREV_DIR}/calendar_local_collection_dao.cpp
	${CALBG_CALREV_DIR}/calendar_google_collection_dao.cpp
	${CALBG_CALREV_DIR}/calendar_caldav_sax_handler.cpp
	${CALBG_CALREV_DIR}/calendar_google_schedule_dao.cpp
	${CALBG_CALREV_DIR}/calendar_icon_image_dao.cpp
	${CALBG_CALREV_DIR}/calendar_db_handle.cpp
	${CALBG_CALREV_DIR}/calendar_db_connection_pool.cpp
	${CALBG_CALREV_DIR}/calendar_google_api_client.cpp
	${CALBG_CALREV_DIR}/calendar_log_sender.cpp
	${CALBG_CALREV_DIR}/calendar_schedule_dao_locator.cpp
	${CALBG_CALREV_DIR}/calendar_schedule_dao_base.cpp
	${CALBG_CALREV_DIR}/calendar_schedule_dao_sql.cpp
	${CALBG_CALREV_DIR}/calendar_nsx_catalog.cpp
	${CALBG_CALREV_DIR}/calendar_nsx_xml_parser.cpp
	${CALBG_CALREV_DIR}/calendar_account_dao.cpp
	${CALBG_CALREV_DIR}/calendar_account_dao_impl.cpp
	${CALBG_CALREV_DIR}/calendar_google_oauth2.cpp
	${CALBG_CALREV_DIR}/calendar_collection_dao_locator.cpp
	${CALBG_CALREV_DIR}/calendar_db_validator.cpp
	${CALBG_CALREV_DIR}/calendar_day_color_map.cpp
	${CALBG_CALREV_DIR}/calendar_dao_base.cpp
	${CALBG_CALREV_DIR}/calendar_schedule_row_mapper.cpp
	${CALBG_CALREV_DIR}/calendar_schedule_query_param.cpp
	${CALBG_CALREV_DIR}/calendar_collection_dao.cpp
	${CALBG_CALREV_DIR}/calendar_value_cipher.cpp
	${CALBG_CALREV_DIR}/calendar_log_tmp_dao.cpp
	${CALBG_CALREV_DIR}/calendar_log_sender_dao.cpp
	${CALBG_CALREV_DIR}/calendar_schedule_dao_sql_base.cpp
	${CALBG_CALREV_DIR}/calendar_nsx_sax_handler.cpp
	basic_segment_source_inline.cpp
	${PSP2_SRC}/vsh/cdlg/src/photoreview_dialog/src/event_dispatcher.cpp
	${PSP2_SRC}/vsh/cdlg/src/photoreview_dialog/src/plugin_app.cpp
	${PSP2_SRC}/vsh/cdlg/src/msg_dialog/msg_dialog_util.cpp
	${CALBG_LIBICAL_PATCHED}/src/libical/icalcomponent.c
	${CALBG_LIBICAL_CONTRIB}/src/libical/icalderivedparameter.c
	${CALBG_LIBICAL_CONTRIB}/src/libical/icalderivedproperty.c
	${CALBG_LIBICAL_CONTRIB}/src/libical/icalderivedvalue.c
	${CALBG_LIBICAL_CONTRIB}/src/libical/icalduration.c
	${CALBG_LIBICAL_CONTRIB}/src/libical/icalerror.c
	${CALBG_LIBICAL_CONTRIB}/src/libical/icallangbind.c
	${CALBG_LIBICAL_CONTRIB}/src/libical/icalmemory.c
	${CALBG_LIBICAL_CONTRIB}/src/libical/icalparameter.c
	${CALBG_LIBICAL_CONTRIB}/src/libical/icalperiod.c
	${CALBG_LIBICAL_CONTRIB}/src/libical/icalproperty.c
	${CALBG_LIBICAL_CONTRIB}/src/libical/icalrecur.c
	${CALBG_LIBICAL_PATCHED}/src/libical/icaltime.c
	${CALBG_LIBICAL_CONTRIB}/src/libical/icaltimezone.c
	${CALBG_LIBICAL_CONTRIB}/src/libical/icaltypes.c
	${CALBG_LIBICAL_CONTRIB}/src/libical/icaltz-util.c
	${CALBG_LIBICAL_CONTRIB}/src/libical/icalvalue.c
	${CALBG_LIBICAL_CONTRIB}/src/libical/pvl.c
	${CALBG_LIBICAL_DIR}/libical_time.c
	${CALBG_LIBICAL_DIR}/libical_sce.cpp
	${CALBG_LIBICAL_DIR}/libical_libc.c
	${CALBG_LIBICAL_CONTRIB}/src/libical/caldate.c
	${CALBG_LIBICAL_CONTRIB}/src/libical/icalarray.c
	${CALBG_LIBICAL_CONTRIB}/src/libical/icalattach.c
	${PSP2_SRC}/vsh/cdlg/src/tw_login_dialog/tw_lx_util.cpp
	${PSP2_SRC}/vsh/cdlg/src/tw_login_dialog/tw_lx_variant.cpp
	${PSP2_SRC}/vsh/cdlg/src/twitter_dialog/tw_lx_json.cpp
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	${PSP2_SRC}/vsh/app/common/src/dbrecovery/value_cipher.cpp
	${PSP2_SRC}/vsh/app/common/src/dbrecovery/aes_cipher.cpp
	${PSP2_SRC}/vsh/app/common/src/dbrecovery/block_cipher.cpp
	${PSP2_SRC}/vsh/app/common/src/np/np_community/np_community.c
	${PSP2_SRC}/vsh/app/common/src/np/np_community/np_community_profile.c
	${PSP2_SRC}/sys/sdk/target/src/base64/base64.c
	${PSP2_SRC}/sys/internal/usermode/src/libaes/aes.S
	${PSP2_SRC}/sys/internal/usermode/src/libaes/libaes.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceVshBridge_stub/vshbridge_sbl_stub.c
	${CALBG_CALREV_DIR}/vshbridge_rtc_conf_stub.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub/sysmodule_internal_arg.c
	${PSP2_SRC}/toolchains/libsnc/aeabi_div0.c
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	${PSP2_SRC}/toolchains/libsnc/i64ops.c
)

target_include_directories(vs0_app_NPXS10092_eboot PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}
	${CALBG_CALREV_DIR}
	${PSP2_SRC}/vsh/paf/include
	${PSP2_SRC}/vsh/paf
	${PSP2_SRC}/sys/internal/include
	${PSP2_SRC}/sys/internal/usermode/src
	${PSP2_SRC}/sys/sdk/target/include
	${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub
	${PSP2_SRC}/vsh/app/common/src
	${PSP2_SRC}/vsh/app/common/src/np/np_community
	${PSP2_SRC}/vsh/app/shell
	${PSP2_SRC}/vsh/app/shell/src
	${PSP2_SRC}/vsh/app/common/src/sqlite_sdk
	${PSP2_SRC}/contrib/sqlite-3.7.6.3
	${PSP2_SRC}/vsh/cdlg/src/msg_dialog
	${PSP2_SRC}/vsh/cdlg/src/tw_login_dialog
	${CALBG_LIBICAL_DIR}
	${CALBG_LIBICAL_PATCHED}/include
	${CALBG_LIBICAL_PATCHED}/include/libical
	${CALBG_LIBICAL_PATCHED}/src/libical
	${CALBG_LIBICAL_CONTRIB}/include
	${CALBG_LIBICAL_CONTRIB}/include/libical
	${CALBG_LIBICAL_CONTRIB}/src/libical
)

target_compile_definitions(vs0_app_NPXS10092_eboot PRIVATE
	PSP2_STRIP_UNUSED
	HAVE_CONFIG_H
	SCE_PLATFORM
	NDEBUG
	CALENDAR_BG_BUILD
)

target_link_options(vs0_app_NPXS10092_eboot PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=module_start=_start
	-Wl,--defsym=sceProcessParam=__sce_process_param
	-Wl,-u,_stop
	-Wl,-u,getargc
	-Wl,-u,getargv
	-Wl,--undefined=sceBase64Decoder
	-Wl,--undefined=vshRtcSetCurrentTick
	-Wl,--undefined=vshAppMgrSystemParamDateTimeSetConf
	-Wl,--undefined=_ZN12CalDavClient5ResetEv
	-Wl,--undefined=_ZN20CalendarNpAuthHelper11ExecuteAuthEv
	-Wl,--undefined=sceSha1BlockInit
	-Wl,--undefined=sceSysmoduleUnloadModuleInternalWithArgUser
	-Wl,--undefined=_ZN27ICalendarAppAuthCheckerImplD0Ev
	-Wl,--undefined=_ZN3paf9allocatorI19CollectionSyncEntryE7destroyEPS1_
)

set_source_files_properties(${CALBG_CRT}/crt0_main.c PROPERTIES
	COMPILE_DEFINITIONS "SCE_CRT0_SDK_VERSION=0x03650011;exit=sce_paf_private_exit")
set_source_files_properties(${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_PRX_LOADER_HEAP_SIZE=0x100000;PAF_PRX_LOADER_STUB_SYSMODULE")
set_source_files_properties(calendar_bg_main.cpp PROPERTIES
	COMPILE_OPTIONS "-Xautoinlinesize=0")
set_source_files_properties(calendar_bg_reg_util.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_STRING_NOINLINE_APPEND")
set_source_files_properties(${CALBG_CALREV_DIR}/calendar_collection.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN3paf6vectorI19CollectionSyncEntryNS_9allocatorIS1_EEE5clearEv")
set_source_files_properties(${CALBG_CALREV_DIR}/calendar_notification_mgr.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN27CalendarNotificationLocator10GetManagerEv")

set_source_files_properties(
	${CALBG_CALREV_DIR}/calendar_ical_serializer.cpp
	PROPERTIES COMPILE_DEFINITIONS "PAF_VECTOR_NOINLINE_ASSIGN_STRING"
	COMPILE_OPTIONS "-Xnoinline=_ZN3paf6vectorI18CalendarEventImageNS_9allocatorIS1_EEEaSERKS4_"
)
set_source_files_properties(
	${CALBG_CALREV_DIR}/calendar_schedule_row_mapper.cpp
	${CALBG_CALREV_DIR}/calendar_schedule_query_param.cpp
	PROPERTIES COMPILE_OPTIONS "-Xnoinline=_ZN3paf6vectorI18CalendarEventImageNS_9allocatorIS1_EEEaSERKS4_"
)
set_source_files_properties(
	${CALBG_CALREV_DIR}/calendar_schedule_list.cpp
	${CALBG_CALREV_DIR}/calendar_alarm.cpp
	PROPERTIES COMPILE_DEFINITIONS "PAF_VECTOR_O2_ITER_DTOR"
)
set_source_files_properties(
	${CALBG_CALREV_DIR}/calendar_url_query_builder.cpp
	${CALBG_CALREV_DIR}/calendar_schedule_dao_sql.cpp
	PROPERTIES COMPILE_DEFINITIONS "PAF_VECTOR_NOINLINE_ASSIGN_STRING"
)
set_source_files_properties(
	${CALBG_CALREV_DIR}/calendar_nsx_sax_handler.cpp
	PROPERTIES COMPILE_DEFINITIONS "PAF_MAP_NOINLINE_INDEX"
)
set_source_files_properties(
	basic_segment_source_inline.cpp
	PROPERTIES COMPILE_DEFINITIONS "FILELIST_NULL_CELL_STATIC_PTR"
)
set_source_files_properties(
	${CALBG_CALREV_DIR}/calendar_schedule_map.cpp
	PROPERTIES COMPILE_DEFINITIONS "PAF_TREE_NOINLINE_LOWER_BOUND"
)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	${PSP2_SRC}/sys/internal/usermode/src/libaes/libaes.c
	${PSP2_SRC}/sys/sdk/target/src/base64/base64.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceVshBridge_stub/vshbridge_sbl_stub.c
	${CALBG_CALREV_DIR}/vshbridge_rtc_conf_stub.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub/sysmodule_internal_arg.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections"
)
set_property(SOURCE ${PSP2_SRC}/sys/internal/usermode/src/libaes/libaes.c APPEND PROPERTY COMPILE_OPTIONS
	-O3 -fprefetch-loop-arrays -fno-tree-loop-distribute-patterns)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/common/src/dbrecovery/value_cipher.cpp
	PROPERTIES COMPILE_DEFINITIONS VALUE_CIPHER_WITH_DECRYPT
)
set_source_files_properties(
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	${PSP2_SRC}/sys/internal/usermode/src/libaes/aes.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
)
set_source_files_properties(
	calendar_bg_core_impl.cpp
	${CALBG_CALREV_DIR}/calendar_account_dao_impl.cpp
	${CALBG_CALREV_DIR}/calendar_caldav_collection_dao.cpp
	${CALBG_CALREV_DIR}/calendar_storage_impl.cpp
	PROPERTIES COMPILE_OPTIONS "-O0"
	COMPILE_DEFINITIONS "PAF_SHARED_PTR_EXACT_O0;PAF_VECTOR_EXACT_ITERATOR;PAF_V4_INLINE_SETTERS;_SCE_ATOMIC_DEFAULT_ACQREL;DBUTIL_RESULT_GET_ROW_COUNT;DBUTIL_REFPTR_CHECK_NULL;PAF_STRING_PLUS_ADD_ASSIGN"
)
set_source_files_properties(
	${CALBG_CALREV_DIR}/calendar_schedule.cpp
	${CALBG_CALREV_DIR}/calendar_tz_util.cpp
	${CALBG_CALREV_DIR}/calendar_module_loader.cpp
	${CALBG_CALREV_DIR}/calendar_icon_image_dao.cpp
	${CALBG_CALREV_DIR}/calendar_log_sender.cpp
	${CALBG_CALREV_DIR}/calendar_account_auth_mgr.cpp
	${CALBG_CALREV_DIR}/calendar_google_api_client.cpp
	${CALBG_CALREV_DIR}/calendar_google_collection_dao.cpp
	${CALBG_CALREV_DIR}/calendar_collection_dao.cpp
	${CALBG_CALREV_DIR}/calendar_schedule_dao_sql.cpp
	${CALBG_CALREV_DIR}/calendar_schedule_map.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=10"
)
set_source_files_properties(
	${CALBG_CALREV_DIR}/calendar_filter_impl.cpp
	${CALBG_CALREV_DIR}/calendar_app_auth_checker.cpp
	${CALBG_CALREV_DIR}/calendar_oauth2_auth.cpp
	${CALBG_CALREV_DIR}/calendar_google_oauth2.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=0"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/cdlg/src/twitter_dialog/tw_lx_json.cpp
	PROPERTIES COMPILE_DEFINITIONS "TW_LX_USE_HEAP_ALLOC;TW_LX_JSON_PARSE_BUFFER"
)
set_source_files_properties(
	${CALBG_CALREV_DIR}/calendar_google_oauth2.cpp
	${CALBG_CALREV_DIR}/calendar_google_api_client.cpp
	PROPERTIES COMPILE_DEFINITIONS "TW_LX_JSON_PARSE_BUFFER;TW_LX_JSON_DEFAULT_ARRAY_CB"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/cdlg/src/tw_login_dialog/tw_lx_util.cpp
	PROPERTIES COMPILE_DEFINITIONS TW_LX_USE_HEAP_ALLOC
)
set_source_files_properties(
	${PSP2_SRC}/vsh/cdlg/src/tw_login_dialog/tw_lx_variant.cpp
	PROPERTIES COMPILE_DEFINITIONS "TW_LX_USE_HEAP_ALLOC;TW_LX_NOINLINE_STRING_CTOR"
)
