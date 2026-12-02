# SceLibical (vs0:vsh/common/libical.suprx): Sony's libical 0.48 core library,
# built with SNC 3.57 against ScePafStdc and ScePafThread.
# Uses pristine contrib/sce-libical-0.48 plus SCE recurrence patch
# (libical-0.48-sce.patch: adds is_start_only to icalcomponent_foreach_recurrence
# and icaltime_span_overlaps).
enable_language(CXX)
set(MODULE_IMPORT_NAMES vsh/paf/fw/3.650.011-CEX.exports.yml)
set(LIBICAL_CONTRIB "${PSP2_SRC}/contrib/sce-libical-0.48")
set(LIBICAL_PATCH "${CMAKE_CURRENT_SOURCE_DIR}/libical-0.48-sce.patch")
set(LIBICAL_PATCHED "${CMAKE_BINARY_DIR}/sce-libical-0.48-patched")

file(MD5 "${LIBICAL_PATCH}" libical_patch_md5)
set(libical_patch_stamp "")
if(EXISTS "${LIBICAL_PATCHED}/.patched")
	file(READ "${LIBICAL_PATCHED}/.patched" libical_patch_stamp)
endif()
if(NOT libical_patch_stamp STREQUAL libical_patch_md5)
	file(REMOVE_RECURSE "${LIBICAL_PATCHED}")
	file(MAKE_DIRECTORY "${LIBICAL_PATCHED}/include/libical" "${LIBICAL_PATCHED}/src/libical")
	file(GLOB libical_inc_h "${LIBICAL_CONTRIB}/include/libical/*.h")
	file(COPY ${libical_inc_h} DESTINATION "${LIBICAL_PATCHED}/include/libical")
	file(GLOB libical_src_h "${LIBICAL_CONTRIB}/src/libical/*.h")
	file(COPY ${libical_src_h}
		"${LIBICAL_CONTRIB}/src/libical/icaltime.c"
		"${LIBICAL_CONTRIB}/src/libical/icalcomponent.c"
		DESTINATION "${LIBICAL_PATCHED}/src/libical")
	execute_process(COMMAND patch -s -p1 -d "${LIBICAL_PATCHED}" -i "${LIBICAL_PATCH}"
		RESULT_VARIABLE libical_patch_rc ERROR_VARIABLE libical_patch_err)
	if(NOT libical_patch_rc EQUAL 0)
		message(FATAL_ERROR "libical SCE patch failed: ${libical_patch_err}")
	endif()
	file(WRITE "${LIBICAL_PATCHED}/.patched" "${libical_patch_md5}")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${LIBICAL_PATCH}")

psp2_module(vs0_vsh_common_libical KIND user COMPILER snc SOURCES
	module.c
	${LIBICAL_PATCHED}/src/libical/icalcomponent.c
	${LIBICAL_CONTRIB}/src/libical/icalderivedparameter.c
	${LIBICAL_CONTRIB}/src/libical/icalderivedproperty.c
	${LIBICAL_CONTRIB}/src/libical/icalderivedvalue.c
	${LIBICAL_CONTRIB}/src/libical/icalduration.c
	${LIBICAL_CONTRIB}/src/libical/icalenums.c
	${LIBICAL_CONTRIB}/src/libical/icalerror.c
	${LIBICAL_CONTRIB}/src/libical/icallangbind.c
	${LIBICAL_CONTRIB}/src/libical/icalmemory.c
	${LIBICAL_CONTRIB}/src/libical/icalparameter.c
	${LIBICAL_CONTRIB}/src/libical/icalperiod.c
	${LIBICAL_CONTRIB}/src/libical/icalproperty.c
	${LIBICAL_CONTRIB}/src/libical/icalrecur.c
	${LIBICAL_PATCHED}/src/libical/icaltime.c
	${LIBICAL_CONTRIB}/src/libical/icaltimezone.c
	${LIBICAL_CONTRIB}/src/libical/icaltypes.c
	${LIBICAL_CONTRIB}/src/libical/icaltz-util.c
	${LIBICAL_CONTRIB}/src/libical/icalvalue.c
	${LIBICAL_CONTRIB}/src/libical/pvl.c
	${LIBICAL_CONTRIB}/src/libical/caldate.c
	${LIBICAL_CONTRIB}/src/libical/icalarray.c
	${LIBICAL_CONTRIB}/src/libical/icalattach.c
	libical_time.c
	libical_sce.cpp
	libical_libc.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i64ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i32ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/aeabi_div0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr1.c
)

target_include_directories(vs0_vsh_common_libical PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}
	${LIBICAL_PATCHED}/include
	${LIBICAL_PATCHED}/include/libical
	${LIBICAL_PATCHED}/src/libical
	${LIBICAL_CONTRIB}/include
	${LIBICAL_CONTRIB}/include/libical
	${LIBICAL_CONTRIB}/src/libical
)
target_compile_definitions(vs0_vsh_common_libical PRIVATE
	PSP2_STRIP_UNUSED
	HAVE_CONFIG_H
	SCE_PLATFORM
	NDEBUG
)
target_link_options(vs0_vsh_common_libical PRIVATE -Wl,--gc-sections)
