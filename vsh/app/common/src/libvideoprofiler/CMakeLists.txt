# SceVideoProfiler (vs0:vsh/common/libvideoprofiler.suprx), built by Sony with SNC: a video's
# profile (its MP4 file, timed text and DRM) for the video player and content_operation. The
# SDK's libSceCes links after its files: the UTF-16 to UTF-8 conversion of a Marlin content id.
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
	videoprofiler_mgv.cpp
	videoprofiler_drm_mnv.cpp
	videoprofiler_file_list.cpp
	videoprofiler_file_list_layout.cpp
	videoprofiler_avc_parser.cpp
	videoprofiler_mpeg4_parser.cpp
	videoprofiler_playback_checker.cpp
	videoprofiler_ets_hndl.cpp
	videoprofiler.cpp
	videoprofiler_content.cpp
	videoprofiler_mp4_movie.cpp
	videoprofiler_mp4_media.cpp
	videoprofiler_mp4_check.cpp
	videoprofiler_byte_order.cpp
	videoprofiler_stream.cpp
	videoprofiler_read_cache.cpp
	videoprofiler_io.cpp
	videoprofiler_path.cpp
	videoprofiler_path_layout.cpp
	videoprofiler_mp4_ffl_hndl.cpp
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/ces_ucs_context.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/Str_UTF16_UTF8.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/UTF16_UTF8.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/UTF16BE_UTF8.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/UTF8.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/ces_context.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/ces_ucs_callback.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/UTF16.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/UTF16BE.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i64ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i32ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/aeabi_div0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/weak_calls.c
	${PSP2_SRC}/sys/sdk/target/src/libSceVshBridge_stub/vshbridge_rtc_stub.c
	${PSP2_SRC}/sys/sdk/target/src/libSceMgVideo_stub/mgvideo_stub.c
)
target_include_directories(vs0_vsh_common_libvideoprofiler BEFORE PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
)
target_compile_definitions(vs0_vsh_common_libvideoprofiler PRIVATE PSP2_STRIP_UNUSED)
# psp2ld kept weak_calls.c's forwarders, which nothing calls
target_link_options(vs0_vsh_common_libvideoprofiler PRIVATE -Wl,--gc-sections
	-Wl,--undefined=screenShotForwardOff -Wl,--undefined=screenShotForwardOn)

# SDK stubs (GCC 4.8 without SSP)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/libSceVshBridge_stub/vshbridge_rtc_stub.c
	${PSP2_SRC}/sys/sdk/target/src/libSceMgVideo_stub/mgvideo_stub.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder")

# SNC's runtime forwarders: the original has the flag 1 form too
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/libsnc/weak_calls.c
	PROPERTIES COMPILE_DEFINITIONS SNC_WEAK_CALLS_ON)

# the Marlin DRM uses libSceCes's UTF-16 endian setting, which only the library's own header declares
set_source_files_properties(videoprofiler_drm_mnv.cpp
	PROPERTIES INCLUDE_DIRECTORIES "${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src")

# the movie reads the profile boxes into libSceMp4Rec's FF4 parameter structures
set_source_files_properties(videoprofiler_mp4_movie.cpp
	PROPERTIES INCLUDE_DIRECTORIES "${PSP2_SRC}/sys/internal/usermode/src/libSceMp4Rec")

# libSceCes's files, with libpaf's inlining budget for them
set_source_files_properties(
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/ces_ucs_context.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/Str_UTF16_UTF8.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/UTF16_UTF8.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/UTF16BE_UTF8.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/UTF8.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/ces_context.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/ces_ucs_callback.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/UTF16.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/UTF16BE.c
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=40)
