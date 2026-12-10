# SceVideoProfiler (vs0:vsh/common/libvideoprofiler.suprx), built by Sony with SNC: a video's
# profile (its MP4 file, timed text and DRM) for the video player and content_operation.
enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	sys/internal/usermode/src/libSceXml/exports.yml
)
psp2_module(vs0_vsh_common_libvideoprofiler KIND user COMPILER snc SOURCES
	libvideoprofiler.c
	ttml_element.cpp
	ttml.cpp
	videoprofiler_memory.cpp
	videoprofiler_file.cpp
	videoprofiler_os.cpp
	videoprofiler_media.cpp
	videoprofiler_mp4_check.cpp
	videoprofiler_byte_order.cpp
	videoprofiler_stream.cpp
	videoprofiler_read_cache.cpp
	videoprofiler_io.cpp
	videoprofiler_path.cpp
	videoprofiler_path_layout.cpp
	videoprofiler_mp4_ffl_hndl.cpp
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i64ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i32ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/aeabi_div0.c
)
target_include_directories(vs0_vsh_common_libvideoprofiler BEFORE PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
)
target_compile_definitions(vs0_vsh_common_libvideoprofiler PRIVATE PSP2_STRIP_UNUSED)
target_link_options(vs0_vsh_common_libvideoprofiler PRIVATE -Wl,--gc-sections)
