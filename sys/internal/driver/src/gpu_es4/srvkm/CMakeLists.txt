psp2_module(os0_kd_bootimage_gpu_es4 KIND kernel COMPILER gcc48 SOURCES
	bridged/sgx/bridged_sgx_bridge_sce.c
	bridged/bridged_pvr_bridge.c
	common/buffer_manager_sce.c
	handle.c
	hash.c
	lists.c
	mem.c
	common/memorymanager.c
	common/perproc.c
	common/power.c
	common/pvrsrv.c
	common/resman.c
	common/sharedsync.c
	pb_sce.c
	sgxinit_sce.c
	sgxkick_sce.c
	sgxpower_sce.c
	sgxreset_sce.c
	sgxtransfer_sce.c
	sgxutils_sce.c
	devices/sgx/mmu_sce.c
	env/playstation/mutex.c
	env/playstation/osfunc.c
	osperproc.c
	env/playstation/process.c
	pvr_bridge_k.c
	env/playstation/pvr_debug.c
	gpu_es4.c
	../../gpu/lockup/signal-lockup.c
	../../gpu/memory/hostmem.c
	../../gpu/memory/memorycontext.c
	register-map.c
	lockup-history.c
	../../gpu/memory/heap.c
	../../gpu/memory/mmu.c
	../../gpu/memory/blockmgr.c
	cache_sce.c
	../../gpu/misc/waitmodobj.c
	device_sce.c
	suspend_sce.c
	../../gpu/lockup/registerdump.c
	../../gpu/lockup/registerdump_analysis.c
	client_kick.c
	client_pb.c
	client_render.c
	client_ccb.c
	sysconfig_sce.c
	handle-base.c
)

# Recovered bodies use the original explicit guard frames in their wrappers.
# Adding a second compiler guard changes observable native caller-frame words.
set_source_files_properties(
	handle-base.c
	PROPERTIES COMPILE_OPTIONS "-fno-stack-protector"
)

# Sony built this module with -Os (literal pools, push for the frame) and without strict
# aliasing (fields reloaded after every store), as gpucoredump_es4
target_compile_options(os0_kd_bootimage_gpu_es4 PRIVATE -Os -fno-strict-aliasing)

# Shared GPU sources compiled from srvkm's 4-deep dir with Sony's relative path so native __FILE__ matches
foreach(gpu_src IN ITEMS
	lockup/signal-lockup.c
	memory/hostmem.c
	memory/memorycontext.c
	memory/heap.c
	memory/mmu.c
	memory/blockmgr.c
	misc/waitmodobj.c
	lockup/registerdump.c
	lockup/registerdump_analysis.c
)
	set_property(SOURCE "../../gpu/${gpu_src}" APPEND PROPERTY COMPILE_DEFINITIONS
		"PSP2_COMPILE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
		"PSP2_COMPILE_SRC=../../../../driver/src/gpu/${gpu_src}")
endforeach()

include(${CMAKE_CURRENT_LIST_DIR}/../../gpu/sgx_ddk.cmake)
target_include_directories(os0_kd_bootimage_gpu_es4 PRIVATE ${PSP2_SGX_DDK_INCLUDE_DIRS})
