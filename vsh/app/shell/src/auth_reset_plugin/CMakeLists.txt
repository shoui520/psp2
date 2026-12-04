enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
)
psp2_module(${PSP2_TARGET} KIND user COMPILER snc SOURCES
	auth_reset_plugin.cpp
	auth_reset_controller.cpp
	auth_reset_job_queue.cpp
	auth_reset_factory.cpp
	${PSP2_SRC}/vsh/app/common/src/format_util/format_partition.c
	${PSP2_SRC}/sys/internal/kernel/src/appmgr/fat_format.c
	${PSP2_SRC}/sys/internal/kernel/src/appmgr/fat_format_storage.c
	${PSP2_SRC}/sys/internal/usermode/src/fsutil/partition.c
	${PSP2_SRC}/sys/sdk/target/src/libSceNpDrm_stub/npdrm_act_stub.c
	${PSP2_SRC}/sys/sdk/target/src/libSceVshBridge_stub/vshbridge_format_stub.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i64ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i32ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/aeabi_div0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr1.c
)
set_source_files_properties(
	${PSP2_SRC}/sys/internal/kernel/src/appmgr/fat_format.c
	PROPERTIES
	COMPILE_DEFINITIONS "memset=sceClibMemset;memcpy=sceClibMemcpy_safe"
	COMPILE_OPTIONS "-UFW_DEBUG;-DFW_DEBUG=1;-include;${CMAKE_CURRENT_SOURCE_DIR}/auth_reset_fat_compat.h;-Xautoinlinesize=50")
set_source_files_properties(
	${PSP2_SRC}/sys/internal/kernel/src/appmgr/fat_format_storage.c
	${PSP2_SRC}/sys/internal/usermode/src/fsutil/partition.c
	PROPERTIES
	COMPILE_DEFINITIONS "memset=sceClibMemset;memcpy=sceClibMemcpy_safe"
	COMPILE_OPTIONS "-UFW_DEBUG;-DFW_DEBUG=1;-include;${CMAKE_CURRENT_SOURCE_DIR}/auth_reset_fat_compat.h")
target_include_directories(${PSP2_TARGET} BEFORE PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/app/common/src/format_util"
	"${PSP2_SRC}/sys/internal/kernel/src/appmgr"
	"${PSP2_SRC}/sys/internal/usermode/src/fsutil"
)
target_compile_definitions(${PSP2_TARGET} PRIVATE
	PSP2_STRIP_UNUSED
	sceClibMemcpy=sceClibMemcpy_safe
)
target_link_options(${PSP2_TARGET} PRIVATE
	-Wl,--gc-sections
	-Wl,--undefined=_ZN19AuthResetControllerD2Ev
	-Wl,--undefined=appmgrPrepareFat32RootCluster
	-Wl,--undefined=sceNpDrmCheckActData
	-Wl,--undefined=sceNpDrmGetRifInfo
	-Wl,--undefined=sceNpDrmGetRifName
	-Wl,--undefined=sceNpDrmGetFixedRifName
	-Wl,--undefined=sceNpDrmGetRifNameForInstall
	-Wl,--undefined=sceNpDrmCheckDrmReset
	-Wl,--undefined=sceNpDrmPresetRifProvisionalFlag
)
