enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/app/common/src/dbutil/exports.yml
	vsh/app/common/src/sqlite/exports.yml
	vsh/lowlayer/src/shell_svc/exports.yml
)
psp2_module(${PSP2_TARGET} KIND user COMPILER snc SOURCES
	main.cpp
	near_util_service_impl.cpp
	near_util_ipmi_server.cpp
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_main.c
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_start.S
	../near_common/near_gift_path.cpp
	../near_common/title_app_data_mount.cpp
	../near_common/near_common_util.cpp
	../near_common/near_common_ext.cpp
	../near_common/near_db_helpers.cpp
	../near_common/near_db_manager.cpp
	../near_common/near_db_migrator.cpp
	${PSP2_SRC}/sys/sdk/target/src/base64/base64.c
	${PSP2_SRC}/vsh/app/common/src/dbsetup/dbsetup.cpp
	${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp
	${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub/sysmodule_internal_arg.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
)
target_include_directories(${PSP2_TARGET} PRIVATE
	"${PSP2_SRC}"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/lowlayer/src"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/vsh/app/common/src/dbutil"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
	"${PSP2_SRC}/sys/sdk/target/include"
	"${PSP2_SRC}/sys/internal/include"
	"${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub"
)
target_compile_definitions(${PSP2_TARGET} PRIVATE
	PSP2_STRIP_UNUSED
	DBSETUP_STATIC
	NEAR_COMMON_DB_ONLY
)
target_link_options(${PSP2_TARGET} PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=sceProcessParam=__sce_process_param
	-Wl,--defsym,ScePafStdc_FC5CD359=_Znwj
	-Wl,--defsym,ScePafStdc_1B77082E=_ZdlPv
	-Wl,--defsym,ScePafStdc_D8CC1AFE=_Znaj
	-Wl,--defsym,ScePafStdc_5C468294=_ZdaPv
	-Wl,--undefined=sceSysmoduleUnloadModuleInternalWithArgUser
	-Wl,--undefined=_stop
	-Wl,--undefined=getargc
	-Wl,--undefined=getargv
	-Wl,--undefined=sceBase64Encoder
	-Wl,--undefined=sceBase64Decoder
	-Wl,--undefined=_ZN11near_common12AppDataMount15ReleaseInstanceEv
	-Wl,--undefined=_ZN11near_common17TitleAppDataMount15ReleaseInstanceEv
	-Wl,--undefined=_ZN11near_common16logSqlWithParamsERKN3paf12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEERKNS0_6vectorIN6dbutil5ValueENS4_ISB_EEEE
)
set_source_files_properties(${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_PRX_LOADER_HEAP_SIZE=0x100000;PAF_PRX_LOADER_STUB_SYSMODULE"
)
# the sysmodule wrappers come from libSceSysmodule_stub, built without stack guards
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub/sysmodule_internal_arg.c PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-ffunction-sections")
set_source_files_properties(${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_main.c PROPERTIES
	COMPILE_DEFINITIONS "SCE_CRT0_SDK_VERSION=0x03650011;exit=sce_paf_private_exit"
)
