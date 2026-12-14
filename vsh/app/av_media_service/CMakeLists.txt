# SceAvMediaService (vs0:app/NPXS10036/eboot.bin)
# Background AV media promotion service (photo, video, music) over IPMI, built with SNC 3.57.
enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/lowlayer/src/shell_svc/exports.yml
	vsh/app/common/src/meta_gen/MDGenerator/exports.yml
	vsh/app/common/src/dbutil/exports.yml
	vsh/app/common/src/sqlite/exports.yml
	vsh/app/common/src/content_operation/exports.yml
	vsh/app/common/src/dbrecovery/utility/exports.yml
	sys/internal/driver/src/mgvideo/exports.yml
)
psp2_module(${PSP2_TARGET} KIND user COMPILER snc SOURCES
	av_media_service.cpp
	av_media_util.cpp
	photo_promote.cpp
	video_promote.cpp
	music_promote.cpp
	ipmi_handler.cpp
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_main.c
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_start.S
	${PSP2_SRC}/vsh/app/common/src/mpo/mpo.c
	${PSP2_SRC}/sys/internal/usermode/src/fsutil/fs_util.c
	${PSP2_SRC}/vsh/app/common/src/dbsetup/dbsetup.cpp
	${PSP2_SRC}/vsh/app/common/src/dbsetup/dbsetup_recovery.cpp
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/UTF8.c
	${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp
	${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub/sysmodule_internal_arg.c
	${PSP2_SRC}/sys/sdk/target/src/sfmt19937/sfmt19937.S
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
)
target_include_directories(${PSP2_TARGET} PRIVATE
	"${PSP2_SRC}"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf/src"
	"${PSP2_SRC}/vsh/lowlayer/src"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/vsh/app/shell/src"
	"${PSP2_SRC}/sys/sdk/target/include"
	"${PSP2_SRC}/sys/internal/include"
	"${PSP2_SRC}/sys/internal/usermode/src"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
	"${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub"
)
target_compile_definitions(${PSP2_TARGET} PRIVATE
	PSP2_STRIP_UNUSED
	DBSETUP_STATIC
)
target_compile_options(${PSP2_TARGET} PRIVATE
	$<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti>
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
	-Wl,--undefined=sceSfmt19937InitByArray
	-Wl,--undefined=sceSfmt19937GenRand64
	-Wl,--undefined=sceSfmt19937FillArray32
	-Wl,--undefined=sceSfmt19937FillArray64
	-Wl,--undefined=__aeabi_unwind_cpp_pr0
	-Wl,--undefined=__aeabi_unwind_cpp_pr1
	# the original keeps the file helper's empty base-object constructor and destructor
	-Wl,--undefined=_ZN17AvMediaFileHelperC2Ev
	-Wl,--undefined=_ZN17AvMediaFileHelperD2Ev
)
set_source_files_properties(av_media_service.cpp photo_promote.cpp video_promote.cpp music_promote.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=0
)
set_source_files_properties(${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_PRX_LOADER_HEAP_SIZE=0x80000;PAF_PRX_LOADER_STUB_SYSMODULE"
)
# the sysmodule wrappers come from libSceSysmodule_stub, built without stack guards
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub/sysmodule_internal_arg.c PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-ffunction-sections")
set_source_files_properties(${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_main.c PROPERTIES
	COMPILE_DEFINITIONS "SCE_CRT0_SDK_VERSION=0x03650011;exit=sce_paf_private_exit"
)
