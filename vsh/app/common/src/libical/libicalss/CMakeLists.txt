# SceLibicalss (vs0:vsh/common/libicalss.suprx): Sony's libical 0.48 storage
# subsystem (icalstringset + core libical), built with SNC 3.57 against ScePafStdc.
set(MODULE_IMPORT_NAMES vsh/paf/fw/3.650.011-CEX.exports.yml)
set(LIBICAL_CONTRIB "${PSP2_SRC}/contrib/sce-libical-0.48")

psp2_module(vs0_vsh_common_libicalss KIND user COMPILER snc SOURCES
	../module.c
	${LIBICAL_CONTRIB}/src/libicalss/icalset.c
	${LIBICAL_CONTRIB}/src/libicalss/icalstringset.c
	${LIBICAL_CONTRIB}/src/libicalss/icalcluster.c
	${LIBICAL_CONTRIB}/src/libicalss/icalgauge.c
	${LIBICAL_CONTRIB}/src/libical/icalcomponent.c
	${LIBICAL_CONTRIB}/src/libical/icalderivedparameter.c
	${LIBICAL_CONTRIB}/src/libical/icalderivedproperty.c
	${LIBICAL_CONTRIB}/src/libical/icalderivedvalue.c
	${LIBICAL_CONTRIB}/src/libical/icalduration.c
	${LIBICAL_CONTRIB}/src/libical/icalenums.c
	${LIBICAL_CONTRIB}/src/libical/icalerror.c
	${LIBICAL_CONTRIB}/src/libical/icalmemory.c
	${LIBICAL_CONTRIB}/src/libical/icalparameter.c
	${LIBICAL_CONTRIB}/src/libical/icalparser.c
	${LIBICAL_CONTRIB}/src/libical/icalperiod.c
	${LIBICAL_CONTRIB}/src/libical/icalproperty.c
	${LIBICAL_CONTRIB}/src/libical/icalrecur.c
	${LIBICAL_CONTRIB}/src/libical/icaltime.c
	${LIBICAL_CONTRIB}/src/libical/icaltimezone.c
	${LIBICAL_CONTRIB}/src/libical/icaltypes.c
	${LIBICAL_CONTRIB}/src/libical/icaltz-util.c
	${LIBICAL_CONTRIB}/src/libical/icalvalue.c
	${LIBICAL_CONTRIB}/src/libical/pvl.c
	${LIBICAL_CONTRIB}/src/libical/caldate.c
	${LIBICAL_CONTRIB}/src/libical/icalarray.c
	${LIBICAL_CONTRIB}/src/libical/icalattach.c
	../libical_time.c
	../libical_libc.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i64ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i32ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/aeabi_div0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr1.c
)

target_include_directories(vs0_vsh_common_libicalss PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}/..
	${LIBICAL_CONTRIB}/include
	${LIBICAL_CONTRIB}/include/libical
	${LIBICAL_CONTRIB}/src/libical
	${LIBICAL_CONTRIB}/src/libicalss
)
target_compile_definitions(vs0_vsh_common_libicalss PRIVATE
	PSP2_STRIP_UNUSED
	HAVE_CONFIG_H
	SCE_PLATFORM
	NDEBUG
)
target_link_options(vs0_vsh_common_libicalss PRIVATE -Wl,--gc-sections)
set_source_files_properties(${LIBICAL_CONTRIB}/src/libicalss/icalset.c
	PROPERTIES COMPILE_OPTIONS "-O0")
set_source_files_properties(${LIBICAL_CONTRIB}/src/libicalss/icalgauge.c
	PROPERTIES COMPILE_OPTIONS "-include;${CMAKE_CURRENT_SOURCE_DIR}/../config.h")
